#include <port_frame_rate.h>

#include <port_audio.h>
#include <port_freeze.h>
#include <port_photo.h>
#include <port_video.h>

#include <settings.h>

#include <aurora/gfx.h>
#include <aurora/time.hpp>
#include <dolphin/gx.h>
#include <dolphin/gx/GXAurora.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <string>

namespace {

bool sOn = false;
bool sStarted = false;
size_t sSetting = engine::settings::kNoSetting;
int32_t sChoiceOriginal = 0;
void (*sPresentAndBegin)(void) = nullptr;
constexpr double kGameHz = 60000.0 / 1001.0;
double sPerField = 1.0;
double sCarry = 0.0;
double sFieldDuration = 1.0;
double sExactInterval = 0.0;
int sHighHz = 0;
bool sExactNext = false;
uint32_t (*sField)(void) = nullptr;
float sBlend = 0.5f;
uint32_t sLogFields = 0;

uint32_t sPictures = 0;
uint32_t sPictureField = 0;
bool sHavePicture = false;
bool sBetween = false;
bool sBetweenShown = false;
bool sLastHadBetween = false;
double sHookPreMs = 0.0;
double sHookStartMs = 0.0;
double sHookMs[3] = {0.0, 0.0, 0.0};
uint32_t sBetweenTotal = 0;
double sBetweenStart = 0.0;
double sHandoverMs = 0.0;
uint32_t sBetweenDraws = 1;
uint32_t sBetweenWanted = 1;
constexpr double kSlowMs = 8.0;
double sBudgetMs = 8.0;
bool sCut = true;
double sTestCostMs = 0.0;
uint32_t sTestCostEvery = 1, sTestCostHook = 0;
bool sBudgetRead = false;
double sPerPictureMs = 0.0;
constexpr uint32_t kPausePictures = 150;
constexpr uint32_t kStrikePictures = 60;
constexpr uint32_t kHoldFirst = 15;
constexpr uint32_t kHoldMax = 30;
constexpr uint32_t kHoldAgain = 300;
constexpr double kBlameMs = 10.0;
double kHeavyMs = 0.0;
double sLastWorkMs = 0.0;
uint32_t sPause = 0;
bool sPauseSoft = false;
uint32_t sHoldLen = kHoldFirst;
uint32_t sSinceHold = 1u << 30;
const char* sPauseWhy = nullptr;
uint32_t sStrikeAge = kStrikePictures;

struct FieldDelay {
  bool pending = false;
  bool Late(double hz, bool between, uint32_t fresh, uint32_t gap) {
    const double ratio = hz / kGameHz;
    const bool fractional = hz >= kGameHz && std::abs(ratio - std::round(ratio)) > 0.0001;
    const bool candidate = between && fresh == 1 && gap == 3;
    const bool recovered = fresh == 1 && gap == 1;
    const bool late = (pending && !recovered) || (candidate && !fractional);
    pending = candidate && fractional;
    return late;
  }
};
FieldDelay sDelay;

bool Strike(const char* why, bool soft = false) {
  const bool again = sStrikeAge < kStrikePictures;
  sStrikeAge = 0;
  if (again) {
    if (soft) {
      sHoldLen = sSinceHold < kHoldAgain ? std::min(sHoldLen * 2, kHoldMax) : kHoldFirst;
      sPause = sHoldLen;
    } else {
      sPause = kPausePictures;
    }
    sPauseSoft = soft;
    sPauseWhy = why;
  }
  return again;
}
bool AdvanceHold(uint32_t fresh) {
  if (sPause == 0) {
    sSinceHold = sSinceHold + fresh < (1u << 30) ? sSinceHold + fresh : (1u << 30);
    return false;
  }
  sPause = fresh >= sPause ? 0 : sPause - fresh;
  if (sPause != 0) return false;
  sSinceHold = 0;
  return true;
}
bool BlamesInBetween(double hookMs) {
  const float hz = PortVideo_MonitorHz();
  return hookMs >= kBlameMs + (hz > 1.f ? 1000.0 / hz : 1000.0 / kGameHz);
}
struct Switch {
  uint32_t field;
  int hz;
};
Switch sSwitches[8];
int sSwitchCount = 0;
bool sFastToo = false;
bool sFastSound = false;

constexpr uint32_t kSoundPauseFirst = 60, kSoundPauseMax = 900, kSoundAgainPictures = 600;
constexpr uint32_t kSoundWindowPictures = 300, kSoundNeedEvents = 3, kSoundNeedMs10 = 300, kSoundBigMs10 = 1000;
constexpr uint32_t kSoundDrawnWithin = 30, kSoundSettlePictures = 120, kSoundSettleFast = 120;
constexpr uint32_t kNever = 1u << 30;
uint32_t sTroubleSeen = 0, sMsSeen = 0, sSoundPauseLen = 0, sSinceSoundPause = ~0u;
uint32_t sDrawnAge = kNever;
uint32_t sSettle = kSoundSettlePictures;
uint32_t sWinAge = 0, sWinEvents = 0, sWinMs10 = 0;
uint32_t sTestSoundCount = 0, sTestSoundEvery = 0, sTestSoundMs10 = 0, sTestSoundEvents = 0, sTestSoundMs10Total = 0;
uint32_t sSoundSaid[4] = {};
bool sTroubleInit = false;
int sSoundRule = -1;
void SoundNote(int kind, const char* what, uint32_t events, uint32_t ms10) {
  if (sSoundSaid[kind] >= 8) return;
  sSoundSaid[kind]++;
  std::fprintf(stderr, "[frame rate] sound trouble left alone: %u gap(s), %.1f ms lost; %s\n", events, ms10 / 10.0, what);
}
void SoundCheck(uint32_t fresh) {
  if (sSoundRule < 0) {
    const char* e = std::getenv("XD_FRAME_RATE_SOUND");
    sSoundRule = e != nullptr && e[0] == '0' ? 0 : 1;
    if (const char* t = std::getenv("XD_FRAME_RATE_TEST_SOUND")) {
      sTestSoundEvery = static_cast<uint32_t>(std::max(0, std::atoi(t)));
      if (const char* colon = std::strchr(t, ':')) sTestSoundMs10 = static_cast<uint32_t>(std::atof(colon + 1) * 10.0);
    }
  }
  if (sSinceSoundPause != ~0u) sSinceSoundPause += fresh;
  if (sDrawnAge < kNever) sDrawnAge += fresh;
  sWinAge += fresh;
  uint32_t trouble = PortAudio_TroubleCount();
  uint32_t ms10 = PortAudio_TroubleMs10();
  if (sTestSoundEvery != 0) {
    sTestSoundCount += fresh;
    while (sTestSoundCount >= sTestSoundEvery) {
      sTestSoundCount -= sTestSoundEvery;
      sTestSoundEvents++;
      sTestSoundMs10Total += sTestSoundMs10;
    }
    trouble = sTestSoundEvents;
    ms10 = sTestSoundMs10Total;
  }
  if (!sTroubleInit || sSoundRule == 0 || (sFastToo && !sFastSound)) {
    sTroubleInit = true;
    sTroubleSeen = trouble;
    sMsSeen = ms10;
    return;
  }
  if (aurora::time::scale() > 1.5f && !sFastSound) sSettle = std::max(sSettle, kSoundSettleFast);
  const uint32_t events = trouble - sTroubleSeen, lost = ms10 - sMsSeen;
  sTroubleSeen = trouble;
  sMsSeen = ms10;
  if (sSettle > 0) {
    sSettle = fresh >= sSettle ? 0 : sSettle - fresh;
    if (events != 0) SoundNote(0, "fast-forward, or just after it or after the start", events, lost);
    return;
  }
  if (events == 0) return;
  if (sDrawnAge > kSoundDrawnWithin) {
    SoundNote(1, sPause > 0 ? "the in-between pictures are paused" : "no in-between picture was drawn in the last second", events, lost);
    return;
  }
  if (sWinAge > kSoundWindowPictures) sWinAge = sWinEvents = sWinMs10 = 0;
  sWinEvents += events;
  sWinMs10 += lost;
  const bool big = lost >= kSoundBigMs10 || sWinMs10 >= kSoundBigMs10;
  if (!big && (sWinEvents < kSoundNeedEvents || sWinMs10 < kSoundNeedMs10)) {
    SoundNote(2, "too little to cut the in-between pictures (needs 3 gaps and 30 ms within 10 s, or 100 ms)", sWinEvents, sWinMs10);
    return;
  }
  const bool again = sSinceSoundPause != ~0u && sSinceSoundPause < sSoundPauseLen + kSoundAgainPictures;
  sSoundPauseLen = again ? std::min<uint32_t>(sSoundPauseLen * 2, kSoundPauseMax) : kSoundPauseFirst;
  sSinceSoundPause = 0;
  sPause = std::max(sPause, sSoundPauseLen);
  sPauseWhy = "the sound broke";
  std::fprintf(stderr,
               "[frame rate] the sound broke while in-between pictures were drawn: %u gap(s), %.1f ms of sound lost within %.0f s; "
               "in-between pictures left out for %u game pictures (about %u s)%s\n",
               sWinEvents, sWinMs10 / 10.0, sWinAge / 30.0, sSoundPauseLen, sSoundPauseLen / 30, again ? " (again soon after the last cut: longer)" : "");
  sWinAge = sWinEvents = sWinMs10 = 0;
}

struct Counts {
  uint32_t fields = 0, pictures = 0, between = 0;
  uint32_t rhythm = 0, partial = 0, unmatched = 0, fast = 0, busy = 0, full = 0, slow = 0, held = 0;
  uint32_t heavy = 0;
  uint32_t lateOther = 0;
  double hookSumMs = 0.0, hookMaxMs = 0.0;
  double lateHookMs = 0.0;
  uint32_t budgetHooks = 0, budgetDropped = 0, cutShort = 0;
  uint64_t blended = 0, plain = 0;
  float use = 0.f;
  double ms = 0.0;
  AuroraInterpInfo last{};
} sCounts;
uint32_t sLogField = 0;
int sLogPictures = 0;

void Why(const char* why, uint32_t field, uint32_t fresh, uint32_t gap, const AuroraInterpInfo& i) {
  if (sLogPictures == 0) return;
  std::fprintf(stderr,
               "[frame rate] picture %u field %u: %s%s%s; new pictures %u, fields since the last %u; %u transform "
               "sets, %u 3D, %u found, %u moved, %u jumped, %u new, %u unknown; sprites: %u in steady motion, %u moved "
               "otherwise\n",
               i.pictures, field, why == nullptr ? "in-between" : "none (", why == nullptr ? "" : why,
               why == nullptr ? "" : ")", fresh, gap, i.draws, i.perspective, i.matched, i.moved, i.jumped, i.fresh,
               i.unknown, i.sprites, i.unsteady);
}

double NowMs() {
  return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

bool sQuietLog = false;
void Log(uint32_t field) {
  if (sLogFields == 0) {
    sLogFields = 3600;
    sQuietLog = true;
  }
  if (field - sLogField < sLogFields) return;
  const Counts& c = sCounts;
  if (sQuietLog && c.slow + c.held + c.heavy + c.lateOther + c.budgetHooks + c.full + c.busy == 0) {
    sCounts = Counts{};
    sLogField = field;
    return;
  }
  std::fprintf(stderr,
               "[frame rate] %u fields: %u game pictures, %u in-between pictures (%.0f%%); none because: rhythm %u, "
               "next picture begun %u, no match %u, fast-forward %u, frozen %u, no room %u, PC too slow %u, short hold after late pictures %u, after a dear picture %u; late pictures not blamed on the in-between pictures %u (slowest hook up to %.1f ms); whole in-between hooks %.1f ms typical, %.1f ms longest; left out for the sound budget: %u pictures in %u hooks (%u hooks cut short while drawing); per in-between picture %.0f draws "
               "blended, %.0f as they are, %.2f ms of extra work; fullest frame buffer %.0f%%; last comparison: %u transform sets, %u 3D, %u found, %u moved, %u jumped, %u new, %u unknown, %u unsteady; slipped %u\n",
               c.fields, c.pictures, c.between, c.pictures ? 100.0 * c.between / c.pictures : 0.0, c.rhythm, c.partial,
               c.unmatched, c.fast, c.busy, c.full, c.slow, c.held, c.heavy, c.lateOther, c.lateHookMs, c.between ? c.hookSumMs / c.between : 0.0, c.hookMaxMs, c.budgetDropped, c.budgetHooks, c.cutShort, c.between ? static_cast<double>(c.blended) / c.between : 0.0,
               c.between ? static_cast<double>(c.plain) / c.between : 0.0, c.between ? c.ms / c.between : 0.0, c.use * 100.0, c.last.draws, c.last.perspective,
               c.last.matched, c.last.moved, c.last.jumped, c.last.fresh, c.last.unknown, c.last.unsteady, c.last.slipped);
  std::fflush(stderr);
  sCounts = Counts{};
  sLogField = field;
}

}

extern "C" {

static int WantedHz() {
  const engine::settings::Registry& r = engine::settings::Global();
  const engine::settings::Value v = r.ValueOf(sSetting);
  int hz = 0;
  if (v.i != sChoiceOriginal) {
    const std::string& id = r.Get(sSetting).choices[static_cast<size_t>(v.i)].id;
    hz = id == "monitor" ? -1 : std::atoi(id.c_str());
  }
  if (r.Bool("video.performance").Get()) hz = 0;
  for (int i = 0; i < sSwitchCount; i++) {
    if (sField() >= sSwitches[i].field) hz = sSwitches[i].hz;
  }
  return hz;
}

static double PerFieldFor(int hz) {
  if (hz > 0 && hz <= 61) return 1.0;
  const float monitor = PortVideo_MonitorHz();
  double target = hz < 0 ? static_cast<double>(monitor) : static_cast<double>(hz);
  if (monitor > 0.f && target > monitor * 1.01) target = monitor;
  return std::max(1.0, target / kGameHz);
}

static uint32_t TakeSlots() {
  sCarry += sPerField;
  const uint32_t whole = static_cast<uint32_t>(std::floor(sCarry + 1e-6));
  sCarry -= whole;
  return std::max<uint32_t>(whole, 1);
}

static void FollowSetting() {
  if (!sStarted || sSetting == engine::settings::kNoSetting) return;
  int hz = WantedHz();
  if (hz == 0 && PortPhoto_LiveActive() && aurora::time::scale() < 1.f) hz = 60;
  const bool want = hz != 0;
  if (want) {
    const float speed = aurora::time::scale();
    sFieldDuration = speed > 0.f && speed < 1.f ? 1.0 / std::max(speed, 0.25f) : 1.0;
    const double now = PerFieldFor(hz) * sFieldDuration;
    if (now != sPerField || hz != sHighHz) {
      sPerField = now;
      sHighHz = hz;
      if (sOn) {
        aurora_set_frame_slots(sPerField > 1.0 ? 3 : 2);
        sCarry = 0.0;
        std::fprintf(stderr, "[frame rate] now %.2f pictures per game field (%d: %s)\n", sPerField, hz,
                     hz < 0 ? "the monitor's rate" : "chosen");
      }
    }
  }
  if (want == sOn) return;
  AuroraInterpInfo info{};
  AuroraInterpGetInfo(&info);
  sOn = want;
  sHavePicture = false;
  sDelay = {};
  sLastHadBetween = false;
  sPause = 0;
  sPauseWhy = nullptr;
  sSettle = kSoundSettlePictures;
  sWinAge = sWinEvents = sWinMs10 = 0;
  sStrikeAge = kStrikePictures;
  if (sOn) {
    PortFreeze_Capture();
    aurora_set_frame_slots(sPerField > 1.0 ? 3 : 2);
    AuroraInterpSetMode(AURORA_INTERP_RECORD, 1.f);
    size_t partial = 0;
    sPictures = PortFreeze_PictureCount(&partial);
    sCarry = 0.0;
    sExactNext = false;
    if (sPerField <= 1.0) {
      std::fprintf(stderr, "[frame rate] 60: an in-between picture between the game's own 30 a second (video.frame_rate; "
                           "the game itself still runs at its own speed)\n");
    } else {
      std::fprintf(stderr,
                   "[frame rate] %s: %.2f pictures per video field, %.1f in-between pictures between the game's own 30 "
                   "a second (video.frame_rate; monitor %.2f Hz; the game itself still runs at its own speed)\n",
                   sHighHz < 0 ? "monitor" : std::to_string(sHighHz).c_str(), sPerField, 2.0 * sPerField - 1.0,
                   static_cast<double>(PortVideo_MonitorHz()));
    }
  } else {
    aurora_set_frame_slots(2);
    AuroraInterpSetMode(AURORA_INTERP_OFF, 1.f);
    std::fprintf(stderr, "[frame rate] original: the game's own pictures only\n");
  }
}

void PortFrameRate_SetPresenter(void (*presentAndBegin)(void)) { sPresentAndBegin = presentAndBegin; }

bool PortFrameRate_Init(uint32_t (*field)(void)) {
  const engine::settings::Registry& r = engine::settings::Global();
  sSetting = r.Find("video.frame_rate");
  sChoiceOriginal = static_cast<int32_t>(r.ChoiceIndex("video.frame_rate", "original"));
  sField = field;
  if (field == nullptr || sSetting == engine::settings::kNoSetting) return false;
  if (const char* blend = std::getenv("XD_FRAME_RATE_BLEND"); blend != nullptr && blend[0] != '\0') {
    sBlend = std::clamp(static_cast<float>(std::atof(blend)), 0.f, 1.f);
  }
  if (const char* log = std::getenv("XD_FRAME_RATE_LOG"); log != nullptr && std::atof(log) > 0.0) {
    sLogFields = static_cast<uint32_t>(std::atof(log) * 60.0);
  }
  if (const char* test = std::getenv("XD_FRAME_RATE_TEST_HZ")) {
    const double hz = std::atof(test);
    FieldDelay phase, slow;
    int slips = 0, lost = 0, sustained = 0;
    double carry = 0;
    const double step = 2 * hz / kGameHz;
    for (int i = 0; i < 2700; ++i) {
      carry += step - std::floor(step);
      const bool slip = carry >= 1;
      if (slip) { carry -= 1; ++slips; }
      lost += phase.Late(hz, true, 1, slip ? 3 : 2);
      if (slip) lost += phase.Late(hz, true, 1, 1);
    }
    for (uint32_t gap : {3u, 2u, 3u, 2u}) sustained += slow.Late(hz, true, 1, gap);
    std::fprintf(stderr, "[frame rate] test %.3f Hz: %d slips, %d counted, %d sustained delays counted\n", hz, slips, lost, sustained);
  }
  if (const char* lateTest = std::getenv("XD_FRAME_RATE_TEST_LATE")) {
    uint32_t every = 40, count = 2;
    double hookMs = 40.0;
    std::sscanf(lateTest, "%u:%u:%lf", &every, &count, &hookMs);
    if (every == 0) every = 1;
    sStrikeAge = kStrikePictures; sPause = 0; sPauseSoft = false; sHoldLen = kHoldFirst; sSinceHold = 1u << 30;
    uint32_t holds = 0, longest = 0, heldPictures = 0, lates = 0, notBlamed = 0;
    const uint32_t totalPictures = every * count + 1200;
    for (uint32_t pic = 1; pic <= totalPictures; ++pic) {
      sStrikeAge = sStrikeAge > kStrikePictures ? sStrikeAge : sStrikeAge + 1;
      if (sPause > 0) {
        ++heldPictures;
        AdvanceHold(1);
        continue;
      }
      AdvanceHold(1);
      if (pic % every == 0 && lates < count) {
        ++lates;
        if (!BlamesInBetween(hookMs)) {
          ++notBlamed;
        } else if (Strike("test", true)) { ++holds; longest = std::max(longest, sPause); }
      }
    }
    std::fprintf(stderr, "[frame rate] late test %u:%u: %u holds, longest %u pictures, %u pictures held back, %u not blamed (hook %.1f ms)\n", every, count, holds, longest, heldPictures, notBlamed, hookMs);
    sStrikeAge = kStrikePictures; sPause = 0; sPauseSoft = false; sHoldLen = kHoldFirst; sSinceHold = 1u << 30; sPauseWhy = nullptr;
  }
  if (const char* pics = std::getenv("XD_FRAME_RATE_LOG_PICTURES"); pics != nullptr) sLogPictures = std::atoi(pics);
  if (const char* heavy = std::getenv("XD_FRAME_RATE_HEAVY_MS"); heavy != nullptr) kHeavyMs = std::atof(heavy);
  if (const char* fast = std::getenv("XD_FRAME_RATE_FAST"); fast != nullptr && (fast[0] == '1' || fast[0] == '2')) {
    sFastToo = true;
    sFastSound = fast[0] == '2';
  }
  if (const char* at = std::getenv("XD_FRAME_RATE_AT"); at != nullptr) {
    for (const char* q = at; *q != '\0' && sSwitchCount < 8;) {
      char* end = nullptr;
      const unsigned long f = std::strtoul(q, &end, 10);
      if (end == q || *end != ':') break;
      const char* value = end + 1;
      sSwitches[sSwitchCount++] =
          Switch{static_cast<uint32_t>(f), std::strncmp(value, "mon", 3) == 0 ? -1 : std::atoi(value)};
      q = end + 1;
      while (*q != '\0' && *q != ',') q++;
      if (*q == ',') q++;
    }
  }
  sStarted = true;
  FollowSetting();
  return sOn;
}

static bool BeforePresent(void);

static bool sLiveBetween = false;
static bool sLiveExact = false;
static float sLiveStep = 0.f;
bool PortFrameRate_BeforePresent(void) {
  const bool shownNow = sLiveExact && PortPhoto_LiveActive();
  sLiveExact = false;
  sLiveBetween = false;
  const uint32_t before = sPictures;
  const bool drew = BeforePresent();
  return (drew && sLiveBetween) || (shownNow && sPictures == before);
}

bool PortFrameRate_ShowingBetween(void) { return sBetweenShown; }

bool PortFrameRate_On(void) { return sOn; }

uint32_t PortFrameRate_BetweenCount(void) { return sBetweenTotal; }

static bool BeforePresent(void) {
  sBetweenShown = false;
  sHookStartMs = NowMs();
  FollowSetting();
  if (!sOn) return false;
  const uint32_t field = sField();
  sCounts.fields++;
  Log(field);
  AuroraInterpInfo info{};
  AuroraInterpGetInfo(&info);
  const float use = AuroraGetFrameBufferUse();
  sCounts.use = std::max(sCounts.use, use);
  if (use > 0.6f && sPause < kPausePictures) {
    sPause = kPausePictures;
    sPauseSoft = false;
    sPauseWhy = "a frame's buffers over 60 % full";
    sCounts.full++;
    std::fprintf(stderr, "[frame rate] in-between pictures left out for %u game pictures: a frame's buffers were %.0f%% full\n", kPausePictures, use * 100.0);
  }
  size_t partial = 0;
  const uint32_t pictures = PortFreeze_PictureCount(&partial);
  const uint32_t fresh = pictures - sPictures;
  sPictures = pictures;
  if (fresh == 0) {
    if (sExactNext) PortVideo_PictureComing(false, sExactInterval);
    sExactNext = false;
    return false;
  }
  sExactNext = false;
  sCounts.pictures += fresh;
  const uint32_t gap = field - sPictureField;
  sStrikeAge = sStrikeAge > kStrikePictures ? sStrikeAge : sStrikeAge + fresh;
  const bool hadPicture = sHavePicture;
  const bool lastHadBetween = sLastHadBetween;
  const double lastHookMs = std::max({sHookMs[0], sHookMs[1], sHookMs[2]});
  sLastHadBetween = false;
  sPictureField = field;
  sHavePicture = true;
  SoundCheck(fresh);
  if (sPause > 0) {
    sDelay = {};
    const bool soft = sPauseSoft;
    if (AdvanceHold(fresh) && sPauseWhy != nullptr) {
      std::fprintf(stderr, "[frame rate] in-between pictures back (the pause because of: %s ended)\n", sPauseWhy);
      sPauseWhy = nullptr;
    }
    (soft ? sCounts.held : sCounts.slow)++;
    Why(soft ? "short hold after late pictures" : "PC too slow: pause", field, fresh, gap, info);
    return false;
  }
  AdvanceHold(fresh);
  if (sDelay.Late(PortVideo_MonitorHz(), lastHadBetween, fresh, gap)) {
    if (!BlamesInBetween(lastHookMs)) {
      sCounts.lateOther++;
      sCounts.lateHookMs = std::max(sCounts.lateHookMs, lastHookMs);
      static uint32_t said = 0;
      if (said < 12) {
        said++;
        std::fprintf(stderr, "[frame rate] the game's picture came a field late after an in-between picture, but that hook took only %.1f ms (under %.0f ms plus one refresh): not held against the in-between pictures\n", lastHookMs, kBlameMs);
      }
    } else if (Strike("the game's picture came a field late right after a slow in-between hook, twice within 60 pictures", true)) {
      sCounts.held++;
      std::fprintf(stderr, "[frame rate] in-between pictures left out for %u game pictures: the game's picture came a field late right after a slow in-between hook (%.1f ms), twice within %u pictures\n", sPause, lastHookMs, kStrikePictures);
      Why("late picture, twice", field, fresh, gap, info);
      return false;
    }
  }
  if (!hadPicture || fresh != 1 || gap < 2 || gap > 4) {
    sCounts.rhythm++;
    Why("rhythm", field, fresh, gap, info);
    return false;
  }
  if (info.pending != 0) {
    sCounts.partial++;
    Why("next picture begun", field, fresh, gap, info);
    return false;
  }
  if (aurora::time::scale() > 1.5f && !sFastToo) {
    sCounts.fast++;
    return false;
  }
  sCounts.last = info;
  const bool live = PortPhoto_LiveActive();
  if (!info.usable && !live) {
    sCounts.unmatched++;
    Why(info.moved == 0 && info.jumped == 0 ? "nothing moved" : info.moved != 0 && info.moved <= info.unsteady ? "only sprites not in steady motion" : "a cut",
        field, fresh, gap, info);
    return false;
  }
  if (use > (live ? 0.2f : 0.3f)) {
    sCounts.full++;
    Why("no room", field, fresh, gap, info);
    return false;
  }
  const bool high = sPerField > 1.0 && sPresentAndBegin != nullptr;
  if (kHeavyMs > 0.0 && sLastWorkMs >= kHeavyMs && !sFastToo) {
    sLastWorkMs = 0.0;
    sCounts.heavy++;
    Why("the last in-between picture was dear to draw", field, fresh, gap, info);
    return false;
  }
  uint32_t total = high ? TakeSlots() + TakeSlots() : 2;
  if (!sBudgetRead) {
    sBudgetRead = true;
    if (const char* e = std::getenv("XD_FRAME_RATE_BUDGET")) sBudgetMs = std::atof(e);
    if (const char* e = std::getenv("XD_FRAME_RATE_CUT")) sCut = std::atoi(e) != 0;
    if (const char* e = std::getenv("XD_FRAME_RATE_TEST_COST")) {
      sTestCostMs = std::atof(e);
      if (const char* colon = std::strchr(e, ':')) sTestCostEvery = static_cast<uint32_t>(std::max(1, std::atoi(colon + 1)));
    }
  }
  const double budget = sBudgetMs * sFieldDuration;
  if (high && budget > 0.0 && sPerPictureMs > 0.0) {
    const uint32_t afford = std::max<uint32_t>(1, static_cast<uint32_t>(budget / sPerPictureMs));
    if (total - 1 > afford) {
      sCounts.budgetHooks++;
      sCounts.budgetDropped += total - 1 - afford;
      total = afford + 1;
    }
  }
  const uint32_t count = total - 1;
  sExactInterval = high && sFieldDuration > 1.0 ? 2.0 * sFieldDuration / total : 0.0;
  double hookBudget = budget;
  if (high && sCut && hookBudget > 0.0) {
    const int queued = PortAudio_QueuedMs();
    if (queued >= 0) hookBudget = std::clamp((static_cast<double>(queued) - 20.0) * 0.5, std::min(2.0, budget), budget);
  }
  if (!PortFreeze_RedrawBegin()) {
    sCounts.busy++;
    return false;
  }
  if (sLogPictures >= 2) Why(nullptr, field, fresh, gap, info);
  double spent = 0.0;
  sHandoverMs = 0.0;
  float perPicture = 0.f;
  float lastAfter = 0.f;
  uint32_t drawn = 0;
  const double hookStart = NowMs();
  sHookPreMs = hookStart - sHookStartMs;
  const bool testSlow = sTestCostMs > 0.0 && (++sTestCostHook % sTestCostEvery) == 0;
  for (uint32_t j = 1; j <= count; j++) {
    if (j > 1) {
      if (high && sCut && hookBudget > 0.0 && NowMs() - hookStart > hookBudget) {
        sCounts.budgetHooks++;
        sCounts.budgetDropped += count - drawn;
        sCounts.cutShort++;
        break;
      }
      const double handStart = NowMs();
      if (lastAfter + perPicture * 1.2f > 0.85f || !AuroraPresentPicture()) sPresentAndBegin();
      const double handed = NowMs() - handStart;
      sHandoverMs += handed;
      spent += handed;
    }
    const double start = NowMs();
    const float before = high ? AuroraGetFrameBufferUse() : 0.f;
    if (high) PortVideo_PictureComing(j == 1, sExactInterval);
    AuroraInterpSetMode(AURORA_INTERP_REPLAY, !info.usable ? 1.f : high ? static_cast<float>(j) / static_cast<float>(total) : sBlend);
    if (live) {
      sLiveStep = static_cast<float>(2.0 * sFieldDuration / kGameHz / total);
      PortPhoto_LiveStep(sLiveStep, 1.f / static_cast<float>(total - j + 1));
      PortPhoto_LiveView(true);
    }
    PortFreeze_DrawPicture();
    if (testSlow) {
      const double until = start + sTestCostMs;
      while (NowMs() < until) {
      }
    }
    sBetweenTotal++;
    sCounts.between++;
    drawn = j;
    if (count > 1) {
      lastAfter = AuroraGetFrameBufferUse();
      perPicture = std::max(perPicture, lastAfter - before);
    }
    spent += NowMs() - start;
  }
  if (sLogFields && sExactInterval > 0.0 && drawn) {
    static double lastDuration = 0;
    static int lastHz = 0;
    if (lastDuration != sFieldDuration || lastHz != sHighHz) {
      std::fprintf(stderr, "[frame rate] slow motion %gx at %d: drew %u in-between pictures, spacing %.2f ms\n",
                   1.0 / sFieldDuration, sHighHz, drawn, sExactInterval * 1000.0 / kGameHz);
      lastDuration = sFieldDuration;
      lastHz = sHighHz;
    }
  }
  sLiveBetween = live;
  sBetween = true;
  sBetweenShown = true;
  sLastHadBetween = true;
  if (drawn > 0) sDrawnAge = 0;
  if (high && drawn > 0) sPerPictureMs = sPerPictureMs == 0.0 ? spent / drawn : sPerPictureMs * 0.7 + (spent / drawn) * 0.3;
  sBetweenStart = spent;
  sBetweenDraws = drawn;
  sBetweenWanted = count;
  sCounts.ms += spent;
  sExactNext = high;
  return true;
}

void PortFrameRate_AfterBegin(void) {
  sHookMs[2] = sHookMs[1];
  sHookMs[1] = sHookMs[0];
  sHookMs[0] = NowMs() - sHookStartMs;
  if (!sBetween) return;
  sBetween = false;
  const double start = NowMs();
  AuroraInterpSetMode(AURORA_INTERP_REPLAY, 1.f);
  if (sLiveBetween) PortPhoto_LiveView(false);
  const double waited = NowMs() - start;
  u32 blended = 0, plain = 0;
  AuroraInterpGetReplayCounts(&blended, &plain);
  PortFreeze_DrawPicture();
  if (sLiveBetween && PortPhoto_LiveActive()) {
    AuroraInterpSetMode(AURORA_INTERP_REPLAY, 1.f);
    PortPhoto_LiveStep(sLiveStep, 1.f);
    PortPhoto_LiveView(true);
    PortFreeze_DrawPicture();
    AuroraInterpSetMode(AURORA_INTERP_REPLAY, 1.f);
    PortPhoto_LiveView(false);
    sLiveExact = true;
  }
  sLiveBetween = false;
  AuroraInterpSetMode(AURORA_INTERP_RECORD, 1.f);
  PortFreeze_RedrawEnd();
  const double took = NowMs() - start;
  sHookMs[0] = NowMs() - sHookStartMs;
  sCounts.hookSumMs += sHookMs[0];
  sCounts.hookMaxMs = std::max(sCounts.hookMaxMs, sHookMs[0]);
  sCounts.ms += took;
  sLastWorkMs = sBetweenStart + took;
  if (sLogPictures >= 1) std::fprintf(stderr, "[frame rate] cost: %.2f ms for %u in-between drawings (of it handing over %.2f), %.2f ms for the exact one (of it waiting for the in-between picture's commands %.2f); before the first drawing %.2f; whole hook %.2f\n", sBetweenStart, sBetweenDraws, sHandoverMs, took, waited, sHookPreMs, sHookMs[0]);
  const double extraMs = (sFieldDuration - 1.0) * 2000.0 / kGameHz;
  double slowLimit = kSlowMs * 0.5 * static_cast<double>(sBetweenWanted + 1) + std::min(sHandoverMs, extraMs);
  if (sLiveExact && sFieldDuration > 1.0) slowLimit = std::max(slowLimit, sFieldDuration * 2000.0 / kGameHz / 3.0);
  if (sBetweenStart + took > slowLimit && !sFastToo) {
    static uint32_t said = 0;
    const bool pausing = Strike("an in-between drawing took too long, twice within 60 pictures");
    if (said < 30) {
      said++;
      std::fprintf(stderr, "[frame rate] too dear: %u in-between drawings took %.1f ms (of it handing over %.1f ms), the exact one %.1f ms; limit %.1f ms%s\n",
                   sBetweenDraws, sBetweenStart, sHandoverMs, took, slowLimit,
                   pausing ? "; second time lately: in-between pictures pause for 150 game pictures" : "; first time: forgiven");
    }
  }
  sCounts.blended += blended;
  sCounts.plain += plain;
}

}
