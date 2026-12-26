#include "../audio/sound_watch.h"
#include <cstring>
#include <memory>
#include <string>
#include <vector>

using port_audio::SoundWatch;
static int bad = 0;
static void check(bool ok, const char* what) { std::printf("%s  %s\n", ok ? "ok    " : "FAILED", what); bad += !ok; }

static uint32_t feed(SoundWatch& w, const std::vector<int16_t>& s, int rate) {
  for (size_t i = 0; i + 320 <= s.size(); i += 320)
    w.Look(SoundWatch::kGame, &s[i], 160, 2, rate, 1.f / 32768.f, 1000000000ull + i / 2 * 1000000000ull / rate);
  return w.Clicks(SoundWatch::kGame);
}

int main(int argc, char** argv) {
  const int rate = 32000;
  std::vector<int16_t> s;
  for (int i = 0; i < rate * 4; i++) {
    const double t = i / double(rate), n = std::fmod(t, 0.5);
    const double v = 9000 * std::sin(6.2831853 * 440 * t) + 5000 * std::sin(6.2831853 * 1320 * t) * std::exp(-6 * n) * (n < 0.005 ? n / 0.005 : 1);
    s.push_back(int16_t(v)); s.push_back(int16_t(v * 0.7));
  }
  if (argc > 1) {
    std::FILE* f = std::fopen(argv[1], "rb");
    if (f == nullptr) return 2;
    std::fseek(f, 44, SEEK_SET);
    std::vector<int16_t> all(size_t(rate) * 2 * 110);
    all.resize(std::fread(all.data(), 2, all.size(), f));
    std::fclose(f);
    auto w = std::make_unique<SoundWatch>();
    std::printf("%u clicks in %.1f s\n", feed(*w, all, rate), all.size() / 2.0 / rate);
    w->Write(stdout, 1000000000ull + all.size() / 2 * 1000000000ull / rate);
    return 0;
  }
  { auto w = std::make_unique<SoundWatch>(); check(feed(*w, s, rate) == 0, "ordinary sound: no click"); }
  { auto t = s; std::memmove(&t[2 * 40000], &t[2 * 40037], (t.size() - 2 * 40037) * 2);
    auto w = std::make_unique<SoundWatch>(); check(feed(*w, t, rate) == 1, "37 samples cut out: one click"); }
  { auto t = s; for (int i = 70000 * 2; i < 70200 * 2; i++) t[i] = 0;
    auto w = std::make_unique<SoundWatch>(); const uint32_t n = feed(*w, t, rate); check(n >= 1 && n <= 2, "a 6 ms hole: found"); }
  { auto w = std::make_unique<SoundWatch>();
    w->Queue(5000000000ull, 400, 1.001f, false); w->Queue(5100000000ull, 250, 1.002f, true);
    w->Pull(5200000000ull, 10500, 0); w->Pull(5300000000ull, 0, 31);
    std::FILE* f = std::tmpfile(); w->Write(f, 6500000000ull); std::rewind(f);
    std::string all; char b[512]; while (std::fgets(b, sizeof b, f)) all += b; std::fclose(f);
    check(all.find("25.0 -   40.0") != std::string::npos && all.find("10.5") != std::string::npos && all.find("3.1") != std::string::npos, "the second's row holds its numbers");
    check(all.find("none") != std::string::npos, "no clicks: says none"); }
  { auto w = std::make_unique<SoundWatch>();
    for (size_t i = 0; i < 40; i++) w->Piece(1000000000ull + i * 5000000ull, &s[(i == 20 ? 16 : i) * 330], 320);
    check(w->Repeats() == 1, "an old piece played again: counted once");
    const std::vector<int16_t> quiet(320, 0);
    for (size_t i = 0; i < 40; i++) w->Piece(1300000000ull + i * 5000000ull, quiet.data(), 320);
    check(w->Repeats() == 1, "silence is not a repeat"); }
  std::printf("%s\n", bad == 0 ? "OK" : "FAILED");
  return bad != 0;
}
