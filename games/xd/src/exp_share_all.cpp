#include "xd_exp_share.h"
#include "xd_gen_rules.h"

#include "savestate_features.h"

#include <i18n.h>
#include <settings.h>

#include <algorithm>
#include <any>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

extern "C" {
void* fightTrainerCheckTemotiPokemonFightEntry(void* trainer, void* pokemon);
bool fightPokemonCheckFightOut(void* fp);
uint8_t fightOutPokemonCheckMeetEnemyFightPokemon(void* target, void* fp);
uintptr_t heroGetStatus(void* hero, int32_t id, uint16_t index);
uint32_t fightMenuOpenMsg(uint32_t msg);
void fightMenuCloseMsg(void);
}
extern "C" int PortXD_ModTeamShare(void);

namespace {
std::vector<std::string> sActive;
bool sOn = false;

int SettingMode() {
  const char* o = std::getenv("XD_REQUIRE_ORIGINAL");
  if (o != nullptr && std::strcmp(o, "1") == 0) return 0;
  namespace es = engine::settings;
  const es::Registry& reg = es::Global();
  if (reg.IsOriginal()) return 0;
  const size_t i = reg.Find("gameplay.team_exp_share");
  if (i == es::kNoSetting) return 0;
  switch (reg.ValueOf(i).i) {
  case 0: return 2;
  case 2: return 1;
  default: return 0;
  }
}
}

namespace xd::expshare {

std::vector<std::string> OptionsOf(bool on) {
  std::vector<std::string> o;
  if (on) o.push_back(kOption);
  return o;
}

bool OnIn(const std::vector<std::string>& options) {
  return std::find(options.begin(), options.end(), std::string(kOption)) != options.end();
}

std::vector<std::string> TestSwitch() {
  const char* env = std::getenv("XD_EXP_SHARE_ALL");
  if (env == nullptr || std::strcmp(env, "1") != 0) return {};
  if (const char* o = std::getenv("XD_REQUIRE_ORIGINAL"); o != nullptr && std::strcmp(o, "1") == 0) return {};
  return OptionsOf(true);
}

void SetActive(const std::vector<std::string>& options, const char* why) {
  sActive = options;
  sOn = OnIn(options);
  if (sOn) std::fprintf(stderr, "[exp share] %s: Pokemon that did not battle get half the experience\n", why);
}

bool Active() {
  if (PortXD_ModTeamShare() == 1) return true;
  const int mode = SettingMode();
  if (mode == 2) return false;
  if (mode == 1) return true;
  return sOn || xd::rulegen::AtLeast(6);
}

}

extern "C" {
int PortXD_ExpAllOn(void) { return xd::expshare::Active() ? 1 : 0; }

unsigned PortXD_ExpAllBench(unsigned base, int metCount) {
  const unsigned each = metCount > 0 ? base / static_cast<unsigned>(metCount) : base;
  const unsigned half = std::max(1u, each / 2u);
  std::fprintf(stderr, "[exp share] a Pokemon that did not battle: %u (a participant's share: %u)\n", half, std::max(1u, each));
  return half;
}
}

namespace {
constexpr uint32_t kTextRest = (0x7D0u << 20) | 0xBF60;
constexpr uint32_t kTextGained = 0x4E23;
struct Short {
  bool on = false;
  bool said = false;
  int order[6] = {0, 1, 2, 3, 4, 5};
};
Short sShort;

const xd::savestate::Feature sShortState(
    "exp_share_short", [] { return std::any(sShort); }, [](const std::any& a) { sShort = std::any_cast<const Short&>(a); },
    [](const std::any& a, portstate::Out& out) {
      const Short& s = std::any_cast<const Short&>(a);
      out.pod(static_cast<int>(s.on));
      out.pod(static_cast<int>(s.said));
      for (int o : s.order) out.pod(o);
    },
    [](portstate::In& in, std::any& a) {
      Short s;
      s.on = in.pod<int>() != 0;
      s.said = in.pod<int>() != 0;
      for (int& o : s.order) {
        o = in.pod<int>();
        if (o < 0 || o > 5) return false;
      }
      if (!in.ok()) return false;
      a = s;
      return true;
    });

bool ShortWanted() {
  namespace es = engine::settings;
  const es::Registry& reg = es::Global();
  if (reg.IsOriginal()) return false;
  const size_t i = reg.Find("gameplay.short_exp_messages");
  return i != es::kNoSetting && reg.ValueOf(i).i != 0 && xd::expshare::Active();
}
}

namespace xd::expshare {
void AppendTexts(std::vector<std::pair<uint32_t, std::string>>& texts) {
  if (const char* o = std::getenv("XD_REQUIRE_ORIGINAL"); o != nullptr && std::strcmp(o, "1") == 0) return;
  texts.emplace_back(kTextRest, std::string(engine::i18n::Tr("The rest of the team gained{00}EXP. Points too!")) + "{03}");
}
}

extern "C" {
int PortXD_ExpSlot(void* target, void* trainer, void* hero, int j) {
  if (j == 0) {
    sShort = Short();
    sShort.on = ShortWanted();
    if (sShort.on) {
      int n = 0;
      bool met[6];
      for (int i = 0; i < 6; i++) {
        void* fp = fightTrainerCheckTemotiPokemonFightEntry(trainer, reinterpret_cast<void*>(heroGetStatus(hero, 3, static_cast<uint16_t>(i))));
        met[i] = fp != nullptr && fightPokemonCheckFightOut(fp) && fightOutPokemonCheckMeetEnemyFightPokemon(target, fp) == 1;
        if (met[i]) sShort.order[n++] = i;
      }
      for (int i = 0; i < 6; i++) if (!met[i]) sShort.order[n++] = i;
    }
  }
  return sShort.on && j >= 0 && j < 6 ? sShort.order[j] : j;
}

uint32_t PortXD_ExpGainedMsg(void* target, void* fp) {
  uint32_t msg = kTextGained;
  if (sShort.on && fightOutPokemonCheckMeetEnemyFightPokemon(target, fp) != 1) {
    if (sShort.said) return 0;
    sShort.said = true;
    msg = kTextRest;
    std::fprintf(stderr, "[exp share] short messages: one line for the rest of the team\n");
  }
  const uint32_t opened = fightMenuOpenMsg(msg);
  fightMenuCloseMsg();
  return opened;
}
}
