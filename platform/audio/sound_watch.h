#pragma once
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace port_audio {

class SoundWatch {
public:
  enum Stage { kGame = 0, kCard = 1 };
  static constexpr int kSeconds = 120, kEvents = 128;

  template <typename T>
  void Look(Stage stage, const T* s, int frames, int channels, int rate, float scale, uint64_t nowNs) {
    if (channels < 1 || rate <= 0) return;
    Side& d = side_[stage];
    Row& row = RowAt(nowNs);
    const int use = channels < 2 ? 1 : 2;
    const float forget = 1.f - 1.f / (0.02f * static_cast<float>(rate));
    float peak = 0.f;
    for (int i = 0; i < frames; i++) {
      if (d.hold > 0) d.hold--;
      for (int c = 0; c < use; c++) {
        const float x = static_cast<float>(s[i * channels + c]) * scale;
        const float a = std::fabs(x);
        if (a > peak) peak = a;
        const float bend = std::fabs(x - 2.f * d.x1[c] + d.x2[c]);
        if (bend > kFloor && bend > kTimes * d.mean[c] && d.hold == 0 && d.warm >= rate / 10) {
          d.hold = rate / 50;
          row.clicks[stage].fetch_add(1, std::memory_order_relaxed);
          const uint32_t n = count_.fetch_add(1, std::memory_order_relaxed);
          Event& e = events_[n % kEvents];
          e.strength.store(bend, std::memory_order_relaxed);
          e.stage.store(stage, std::memory_order_relaxed);
          e.ns.store(nowNs + static_cast<uint64_t>(i) * 1000000000ull / static_cast<uint64_t>(rate), std::memory_order_release);
        }
        d.mean[c] = d.mean[c] * forget + bend * (1.f - forget);
        d.x2[c] = d.x1[c];
        d.x1[c] = x;
      }
      if (d.warm < rate) d.warm++;
    }
    Max(row.peak[stage], static_cast<uint32_t>(peak * 1000.f));
  }

  void Piece(uint64_t nowNs, const int16_t* s, uint32_t samples) {
    if (samples > kRing) return;
    int16_t* old = ring_[ringAt_];
    ringAt_ = (ringAt_ + 1) % 4;
    bool loud = false;
    for (uint32_t i = 0; i < samples && !loud; i++) loud = s[i] > 200 || s[i] < -200;
    if (loud && std::memcmp(old, s, samples * 2) == 0) RowAt(nowNs).repeats.fetch_add(1, std::memory_order_relaxed);
    std::memcpy(old, s, samples * 2);
  }

  void Queue(uint64_t nowNs, uint32_t queuedMs10, float ratio, bool dropped) {
    Row& r = RowAt(nowNs);
    r.blocks.fetch_add(1, std::memory_order_relaxed);
    Max(r.queueMax, queuedMs10);
    Min(r.queueMin, queuedMs10);
    r.ratio.store(ratio, std::memory_order_relaxed);
    if (dropped) r.dropped.fetch_add(1, std::memory_order_relaxed);
  }
  void Pull(uint64_t nowNs, uint32_t gapUs, uint32_t missingMs10) {
    Row& r = RowAt(nowNs);
    Max(r.pullUs, gapUs);
    r.missing.fetch_add(missingMs10, std::memory_order_relaxed);
  }

  uint32_t Repeats() const {
    uint32_t n = 0;
    for (const Row& r : rows_) n += r.repeats.load(std::memory_order_relaxed);
    return n;
  }
  uint32_t Clicks(Stage stage) const {
    uint32_t n = 0;
    for (const Row& r : rows_) n += r.clicks[stage].load(std::memory_order_relaxed);
    return n;
  }

  void Write(std::FILE* f, uint64_t nowNs) const {
    std::fprintf(f, "Clicks found (seconds before this report; the card plays a moment after the game makes it):\r\n");
    const uint32_t count = count_.load(std::memory_order_relaxed);
    const uint32_t from = count > kEvents ? count - kEvents : 0;
    int shown = 0;
    for (uint32_t n = from; n < count; n++) {
      const Event& e = events_[n % kEvents];
      const uint64_t ns = e.ns.load(std::memory_order_acquire);
      if (ns == 0 || ns > nowNs || nowNs - ns > kSeconds * 1000000000ull) continue;
      std::fprintf(f, "  -%7.3f s  %s  strength %.2f\r\n", static_cast<double>(nowNs - ns) / 1e9,
                   e.stage.load(std::memory_order_relaxed) == kGame ? "game's sound" : "sound card  ",
                   static_cast<double>(e.strength.load(std::memory_order_relaxed)));
      shown++;
    }
    if (shown == 0) std::fprintf(f, "  none\r\n");
    std::fprintf(f, "\r\nSecond by second (0 = the second of the report):\r\n"
                    "  second  pieces dropped repeated  waiting for the card  speed    longest time between  missing  loudest       clicks\r\n"
                    "                                   (ms, least - most)             two requests (ms)     (ms)     game  card    game card\r\n");
    const uint64_t now = nowNs / 1000000000ull;
    for (int back = kSeconds - 1; back >= 0; back--) {
      if (now < static_cast<uint64_t>(back)) continue;
      const uint64_t sec = now - static_cast<uint64_t>(back);
      const Row& r = rows_[sec % kSeconds];
      if (r.second.load(std::memory_order_acquire) != sec + 1) continue;
      const uint32_t least = r.queueMin.load(std::memory_order_relaxed);
      std::fprintf(f, "  %5d   %5u  %5u    %5u    %6.1f - %6.1f       %.4f   %10.1f            %6.1f   %.3f %.3f   %4u %4u\r\n", -back,
                   r.blocks.load(std::memory_order_relaxed), r.dropped.load(std::memory_order_relaxed), r.repeats.load(std::memory_order_relaxed),
                   least == ~0u ? 0.0 : least / 10.0, r.queueMax.load(std::memory_order_relaxed) / 10.0,
                   static_cast<double>(r.ratio.load(std::memory_order_relaxed)), r.pullUs.load(std::memory_order_relaxed) / 1000.0,
                   r.missing.load(std::memory_order_relaxed) / 10.0, r.peak[0].load(std::memory_order_relaxed) / 1000.0,
                   r.peak[1].load(std::memory_order_relaxed) / 1000.0, r.clicks[0].load(std::memory_order_relaxed),
                   r.clicks[1].load(std::memory_order_relaxed));
    }
  }

private:
  static constexpr float kFloor = 0.05f;
  static constexpr float kTimes = 12.f;
  struct Side {
    float x1[2] = {}, x2[2] = {}, mean[2] = {};
    int hold = 0, warm = 0;
  };
  struct Event {
    std::atomic<uint64_t> ns{0};
    std::atomic<float> strength{0.f};
    std::atomic<int> stage{0};
  };
  struct Row {
    std::atomic<uint64_t> second{0};
    std::atomic<uint32_t> blocks{0}, dropped{0}, repeats{0}, queueMin{~0u}, queueMax{0}, pullUs{0}, missing{0};
    std::atomic<uint32_t> peak[2] = {}, clicks[2] = {};
    std::atomic<float> ratio{1.f};
  };
  static void Max(std::atomic<uint32_t>& a, uint32_t v) {
    uint32_t old = a.load(std::memory_order_relaxed);
    while (v > old && !a.compare_exchange_weak(old, v, std::memory_order_relaxed)) {}
  }
  static void Min(std::atomic<uint32_t>& a, uint32_t v) {
    uint32_t old = a.load(std::memory_order_relaxed);
    while (v < old && !a.compare_exchange_weak(old, v, std::memory_order_relaxed)) {}
  }
  Row& RowAt(uint64_t nowNs) {
    const uint64_t sec = nowNs / 1000000000ull;
    Row& r = rows_[sec % kSeconds];
    uint64_t old = r.second.load(std::memory_order_acquire);
    if (old != sec + 1 && r.second.compare_exchange_strong(old, sec + 1, std::memory_order_acq_rel)) {
      r.blocks = 0; r.dropped = 0; r.repeats = 0; r.queueMin = ~0u; r.queueMax = 0; r.pullUs = 0; r.missing = 0;
      r.peak[0] = 0; r.peak[1] = 0; r.clicks[0] = 0; r.clicks[1] = 0; r.ratio = 1.f;
    }
    return r;
  }
  static constexpr uint32_t kRing = 640;
  int16_t ring_[4][kRing] = {};
  int ringAt_ = 0;
  Side side_[2];
  Row rows_[kSeconds];
  Event events_[kEvents];
  std::atomic<uint32_t> count_{0};
};

}
