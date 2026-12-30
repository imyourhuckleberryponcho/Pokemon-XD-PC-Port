#include "boss_phases.h"

#include <algorithm>
#include <cstdio>

#include "mega_fx.h"
#include "script_ext.h"
#include "xd_mod_battle.h"

extern "C" {
void PortXD_RealSetHp(void* pokemon, uint16_t hp);
void* fightFloorGetFightOutBanmeToValidFightOutPokemon(void* floor, uint8_t banme);
void* fightOutPokemonGetPokemonPtr(void* fop);
void* fightOutPokemon_GetMotoFightPokemonPtr(void* fop);
void* fightPokemon_GetMotoPokemonPtr(void* fp);
uint8_t fightOutPokemonCheckFightOut(void* fop);
uint32_t pokemon_GetRnd(void* pokemon);
uint8_t fightOutPokemonIsGcHeroFightOutPokemon(void* fop);
uint16_t pokemon_GetHp(void* pokemon);
uint16_t pokemon_GetMaxHp(void* pokemon);
void pokemon_SetMaxHp(void* pokemon, uint16_t hp);
uint16_t pokemon_GetDarkpokemonDataId(void* pokemon);
uint16_t pokemon_GetPokemonDataId(void* pokemon);
void pokemonInitDarkPokemon(void* pokemon);
void pokemonSetDarkPokemonStatus(void* pokemon, uint16_t row);
void pokemonWazaCreate(void* pokemon, uint16_t slot, uint16_t move);
void* fightSeq_GetWazaSeq(void);
void* fightTargetGetPtrAsNowFightType(uint32_t kind, uint32_t arg);
void* fightOutPokemon_GetFightWazaPtr(void* fop);
int32_t fightWaza_GetDamage(void* waza);
void fightWaza_SetDamage(void* waza, int32_t value);
bool fightWazaIsHit(void* waza);
int32_t fightOutPokemonGetJoutaiMigawariHp(void* fop);
extern uint32_t ServerStatusFlag;
extern uint8_t ServerWork[8];
uint8_t fightOutPokemonIsJoutaiDataId(void* fop, uint16_t id);
void fightOutPokemonInitJoutaiDataId(void* fop, uint16_t id);
uint16_t fightOutPokemonDoItemSoubi(void* fop, uint16_t item, uint8_t mode, uint8_t update);
const char16_t* fightOutPokemonGetNicknamePtr(void* fop);
uint32_t fightOutPokemonGetVoiceSndId(void* fop);
uint8_t GSsndPlayVolume(uint32_t id, int32_t time, uint8_t vol, uint32_t flag);
int32_t fightFloor_GetFightType(void* floor);
void* fightFloor_GetAttackPokemonPtr(void* floor);
void fightFloor_SetAttackPokemonPtr(void* floor, void* fop);
uint16_t fightGetFightResultId(void);
void fightSeqFightOutPokemonEffect(uint16_t id, void* fop, uint8_t wait, uint8_t openMenu);
uint8_t fightSeqOpenMsg(uint32_t msg);
void fightMainWaitFrame(uint32_t frames);
void fightMenuCloseMsg(void);
void fightMenuFightOutPokemonOpenStatusMenu(void* fop, uint16_t type, bool flag);
void fightMenuFightOutPokemonRenewStatusMenu(void* fop, uint16_t type, bool flag);
void fightMenuFightOutPokemonCloseStatusMenu(void* fop, uint16_t type, bool flag);
void fightMenuFightOutPokemonCloseStatusMenuAnotherMine(void* floor, void* fop, uint16_t type, uint8_t a, uint8_t b);
uint32_t fightMenuGetFightOutPokemonPtrToStatusMenuId(void* fop, uint16_t type, bool flag);
void menuFightStatusStartAnimHP(int32_t menu, int16_t hp);
int32_t menuFightStatusWaitAnimeHP(int32_t menu, uint8_t wait);
uint8_t menuIsCheck(uint32_t id);
void PortXD_RebuildBattlerModel(void* fop);
int32_t menuFaceLoadFightPokemon(void* fp, int32_t a, intptr_t b);
}

namespace xd::phases {
namespace {

struct Armed {
  int slot = 0, member = 0;
  std::vector<Phase> phases;
};
struct Life {
  void* record = nullptr;
  uint32_t rnd = 0;
  uint16_t species = 0;
  uint16_t shadowRow = 0;
  std::vector<Phase> phases;
  size_t next = 0;
  bool due = false;
};
std::vector<Armed> sArmed;
std::vector<Life> sLife;
bool sInScene = false;

void* RecordOf(void* fop) {
  void* fp = fop != nullptr ? fightOutPokemon_GetMotoFightPokemonPtr(fop) : nullptr;
  return fp != nullptr ? fightPokemon_GetMotoPokemonPtr(fp) : nullptr;
}
void* BattlerOf(Life& l) {
  for (uint8_t b = 0; b < 4; b++) {
    void* fop = fightFloorGetFightOutBanmeToValidFightOutPokemon(nullptr, b);
    if (fop != nullptr && fightOutPokemonCheckFightOut(fop) != 0 && RecordOf(fop) != nullptr) {
      void* r = RecordOf(fop);
      if (l.record == nullptr && fightOutPokemonIsGcHeroFightOutPokemon(fop) == 0 && pokemon_GetRnd(r) == l.rnd && pokemon_GetPokemonDataId(r) == l.species) l.record = r;
      if (l.record == r) return fop;
    }
  }
  return nullptr;
}
Life* LifeOfPokemon(void* pokemon) {
  if (pokemon == nullptr) return nullptr;
  for (Life& l : sLife) {
    if (l.next >= l.phases.size()) continue;
    void* fop = BattlerOf(l);
    if (l.record == pokemon) return &l;
    if (fop != nullptr && fightOutPokemonGetPokemonPtr(fop) == pokemon) return &l;
  }
  return nullptr;
}

std::string Utf8(const char16_t* s) {
  std::string out;
  for (int i = 0; s != nullptr && i < 24 && s[i] != 0; i++) {
    const uint32_t c = s[i];
    if (c < 0x80) out += static_cast<char>(c);
    else if (c < 0x800) out += static_cast<char>(0xC0 | c >> 6), out += static_cast<char>(0x80 | (c & 0x3F));
    else out += static_cast<char>(0xE0 | c >> 12), out += static_cast<char>(0x80 | (c >> 6 & 0x3F)), out += static_cast<char>(0x80 | (c & 0x3F));
  }
  return out;
}

void Say(void* fop, const Phase& ph) {
  std::string text = !ph.text.empty() ? ph.text : ph.shadow ? "{name} became a Shadow POK\xC3\xA9MON!" : "{name} refuses to fall!";
  for (size_t at; (at = text.find("{name}")) != std::string::npos;) text.replace(at, 6, Utf8(fightOutPokemonGetNicknamePtr(fop)));
  const uint32_t id = xd::scriptext::BattleLine(text);
  if (id == 0) { std::fprintf(stderr, "[phases] the line has no room and is left out: %s\n", text.c_str()); return; }
  fightSeqOpenMsg(id);
  fightMainWaitFrame(0x60);
  fightMenuCloseMsg();
  ServerWork[7] = 0;
}
void Cry(void* fop) { GSsndPlayVolume(fightOutPokemonGetVoiceSndId(fop), 0, 0xFF, 0); }

template <class F> void Each(const Life& l, void* fop, F&& f) {
  f(l.record);
  if (void* now = fightOutPokemonGetPokemonPtr(fop); now != nullptr && now != l.record) f(now);
}

void Stronger(const Life& l, void* fop, const Phase& ph) {
  if (ph.cure) for (uint16_t id = 3; id <= 8; id++) if (fightOutPokemonIsJoutaiDataId(fop, id)) fightOutPokemonInitJoutaiDataId(fop, id);
  if (ph.item != 0) fightOutPokemonDoItemSoubi(fop, ph.item, 1, 0);
  if (ph.moves[0] != 0) Each(l, fop, [&](void* p) { for (uint16_t i = 0; i < 4; i++) pokemonWazaCreate(p, i, ph.moves[i]); });
}

void Refill(const Life& l, void* fop, const Phase& ph) {
  const uint16_t type = static_cast<uint16_t>(fightFloor_GetFightType(nullptr));
  const uint16_t hp = ph.hp != 0 ? ph.hp : pokemon_GetMaxHp(l.record);
  Each(l, fop, [&](void* p) { pokemon_SetMaxHp(p, hp); });
  fightMenuFightOutPokemonOpenStatusMenu(fop, type, true);
  fightMenuFightOutPokemonCloseStatusMenuAnotherMine(nullptr, fop, type, 0, 1);
  fightMenuFightOutPokemonRenewStatusMenu(fop, type, true);
  fightMainWaitFrame(20);
  fightSeqFightOutPokemonEffect(0xA3, fop, 0, 0);
  Each(l, fop, [&](void* p) { PortXD_RealSetHp(p, hp); });
  const uint32_t menu = fightMenuGetFightOutPokemonPtrToStatusMenuId(fop, type, true);
  if (menuIsCheck(menu) != 0) {
    menuFightStatusStartAnimHP(static_cast<int32_t>(menu), static_cast<int16_t>(hp));
    menuFightStatusWaitAnimeHP(static_cast<int32_t>(menu), 1);
  }
  fightMainWaitFrame(30);
  fightMenuFightOutPokemonCloseStatusMenu(fop, type, false);
}

void Scene(Life& l, void* fop) {
  const Phase ph = l.phases[l.next];
  l.next++;
  l.due = false;
  void* const attacker = fightFloor_GetAttackPokemonPtr(nullptr);
  fightFloor_SetAttackPokemonPtr(nullptr, fop);
  if (ph.shadow && l.shadowRow != 0) {
    xd::megafx::ShadowGather(fop);
    fightMainWaitFrame(30);
    Cry(fop);
    fightMainWaitFrame(90);
    xd::megafx::ShadowBall(fop);
    fightSeqFightOutPokemonEffect(0x88, fop, 1, 0);
    Each(l, fop, [&](void* p) { pokemonSetDarkPokemonStatus(p, l.shadowRow); });
    menuFaceLoadFightPokemon(fightOutPokemon_GetMotoFightPokemonPtr(fop), 0, 0);
    const bool newModel = pokemon_GetPokemonDataId(l.record) == 0xF9;
    if (newModel) {
      PortXD_RebuildBattlerModel(fop);
      fightSeqFightOutPokemonEffect(0x83, fop, 0, 0);
      fightMainWaitFrame(44);
    }
    xd::megafx::ShadowBurst(fop);
    Cry(fop);
    fightMainWaitFrame(60);
  } else {
    xd::megafx::Rise(fop);
    fightMainWaitFrame(24);
    Cry(fop);
    fightMainWaitFrame(20);
  }
  Say(fop, ph);
  Stronger(l, fop, ph);
  Refill(l, fop, ph);
  xd::megafx::SceneOver(fop);
  for (int i = 0; i < 5; i++) if (ph.raise[i] != 0) xd::modbattle::ChangeStage(fop, i + 1, ph.raise[i]);
  fightFloor_SetAttackPokemonPtr(nullptr, attacker);
  std::fprintf(stderr, "[phases] life %zu of %zu: species %u, HP %u/%u%s\n", l.next + 1, l.phases.size() + 1, static_cast<unsigned>(pokemon_GetPokemonDataId(l.record)),
               static_cast<unsigned>(pokemon_GetHp(l.record)), static_cast<unsigned>(pokemon_GetMaxHp(l.record)), ph.shadow ? ", a Shadow Pokemon now" : "");
}

}

std::string Arm(int slot, int member, const std::vector<Phase>& phases, bool memberIsShadow) {
  if (phases.empty() || phases.size() > kMaxPhases) return "1 to " + std::to_string(kMaxPhases) + " phases";
  int turns = 0;
  for (const Phase& p : phases) {
    if (!p.shadow) continue;
    turns++;
    if (p.moves[0] != 0) return "a phase that turns it Shadow takes its moves from the Shadow row: no moves there";
  }
  if (turns > 1) return "it can turn Shadow only once";
  if (turns == 1 && !memberIsShadow) return "to turn Shadow, the member needs shadow = <row> in set_trainer_team";
  sArmed.erase(std::remove_if(sArmed.begin(), sArmed.end(), [&](const Armed& a) { return a.slot == slot && a.member == member; }), sArmed.end());
  sArmed.push_back({slot, member, phases});
  return "";
}

void ClearArmed(int slot) {
  sArmed.erase(std::remove_if(sArmed.begin(), sArmed.end(), [&](const Armed& a) { return a.slot == slot; }), sArmed.end());
}

void Built(int slot, int member, void* pokemon, const uint16_t moves[4]) {
  if (pokemon == nullptr) return;
  for (const Armed& a : sArmed) {
    if (a.slot != slot || a.member != member) continue;
    Life l;
    l.rnd = pokemon_GetRnd(pokemon);
    l.species = pokemon_GetPokemonDataId(pokemon);
    l.phases = a.phases;
    const bool turns = std::any_of(a.phases.begin(), a.phases.end(), [](const Phase& p) { return p.shadow; });
    if (turns) {
      l.shadowRow = pokemon_GetDarkpokemonDataId(pokemon);
      pokemonInitDarkPokemon(pokemon);
      for (uint16_t i = 0; i < 4; i++) pokemonWazaCreate(pokemon, i, moves[i]);
    }
    sLife.erase(std::remove_if(sLife.begin(), sLife.end(), [&](const Life& o) { return o.rnd == l.rnd && o.species == l.species; }), sLife.end());
    sLife.push_back(l);
    std::fprintf(stderr, "[phases] member %d of foe %d has %zu lives%s\n", member + 1, slot, a.phases.size() + 1, turns ? "; it turns Shadow later" : "");
  }
}

bool Active() { return !sLife.empty(); }

void BeforeHit() {
  if (sLife.empty()) return;
  const uint8_t* cmd = static_cast<const uint8_t*>(fightSeq_GetWazaSeq());
  void* attacker = fightTargetGetPtrAsNowFightType(0x11, 0);
  void* target = cmd != nullptr ? fightTargetGetPtrAsNowFightType(cmd[1], 0) : nullptr;
  void* waza = attacker != nullptr ? fightOutPokemon_GetFightWazaPtr(attacker) : nullptr;
  if (waza == nullptr || target == nullptr || !fightWazaIsHit(waza)) return;
  if (fightOutPokemonGetJoutaiMigawariHp(target) != 0 && (ServerStatusFlag & 0x100) == 0) return;
  void* p = fightOutPokemonGetPokemonPtr(target);
  Life* l = LifeOfPokemon(p);
  if (l == nullptr) return;
  const int32_t damage = fightWaza_GetDamage(waza), hp = pokemon_GetHp(p);
  if (hp <= 0 || damage < hp) return;
  fightWaza_SetDamage(waza, hp - 1);
  l->due = true;
}

void Checkpoint() {
  if (sLife.empty() || sInScene || fightGetFightResultId() != 0) return;
  for (size_t i = 0; i < sLife.size(); i++) {
    if (!sLife[i].due || sLife[i].next >= sLife[i].phases.size()) continue;
    void* fop = BattlerOf(sLife[i]);
    if (fop == nullptr) continue;
    sInScene = true;
    Scene(sLife[i], fop);
    sInScene = false;
  }
}

void Clear() {
  sArmed.clear();
  sLife.clear();
  sInScene = false;
  xd::megafx::SceneOver(nullptr);
}

}

extern "C" void pokemon_SetHp(void* pokemon, uint16_t hp) {
  if (hp == 0 && !xd::phases::sLife.empty()) {
    if (xd::phases::Life* l = xd::phases::LifeOfPokemon(pokemon); l != nullptr && pokemon_GetHp(pokemon) != 0) {
      l->due = true;
      hp = 1;
    }
  }
  PortXD_RealSetHp(pokemon, hp);
}
