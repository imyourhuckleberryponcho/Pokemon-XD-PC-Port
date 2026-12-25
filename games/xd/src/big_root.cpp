#include "xd_held_items.h"

#include <cstdio>

extern "C" {
void* PortXD_GameAddress(uint32_t address);
void* fightSeq_GetWazaSeq(void);
void* fightTargetGetPtrAsNowFightType(uint32_t code, uint32_t arg);
void* fightOutPokemon_GetFightWazaPtr(void* fop);
int32_t fightWaza_GetDamage(void* fw);
void fightWaza_SetDamage(void* fw, int32_t damage);
void WS_DAMAGE_CHG(void);
}

constexpr uint32_t kLeechSeed = 0x80416DE0, kIngrain = 0x8041732B;

int32_t xd::helditems::DrainHeal(void* holder, int32_t amount) {
  if (amount <= 0 || ActiveFor(holder) != Kind::BigRoot) return amount;
  const int32_t more = amount * 13 / 10;
  static int told = 0;
  if (told++ < 20) std::fprintf(stderr, "[held items] Big Root: %d HP instead of %d\n", more, amount);
  return more;
}

static void BoostHeal(void* holder) {
  void* fw = fightOutPokemon_GetFightWazaPtr(fightTargetGetPtrAsNowFightType(0x11, 0));
  const int32_t damage = fightWaza_GetDamage(fw);
  if (damage < 0) fightWaza_SetDamage(fw, -xd::helditems::DrainHeal(holder, -damage));
}

extern "C" {
void PortXD_DrainDamageChg(void) {
  const auto* cmd = static_cast<const uint8_t*>(fightSeq_GetWazaSeq());
  const auto* start = static_cast<const uint8_t*>(PortXD_GameAddress(kLeechSeed));
  const bool seed = cmd >= start && cmd < start + 0x52;
  WS_DAMAGE_CHG();
  if (seed) BoostHeal(fightTargetGetPtrAsNowFightType(0x12, 0));
}
void* PortXD_TurnScriptAddress(uint32_t address) {
  if (address == kIngrain) BoostHeal(fightTargetGetPtrAsNowFightType(0x11, 0));
  return PortXD_GameAddress(address);
}
}
