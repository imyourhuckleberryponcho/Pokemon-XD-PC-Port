#include "xd_forms.h"
#include "xd_gen_rules.h"
#include "xd_held_items.h"
#include "xd_hidden_ability.h"
#include "xd_playthrough.h"

#include <i18n.h>

#include <cstdio>

extern "C" {
void menuPocket2ClosePokemonMenu(int32_t slot);
int32_t menuPocket2OpenPokemonMenu(uint32_t item, int use);
void menuPocket2GetTemochiPokemon(int32_t slot, void** pokemon, void** fightPokemon);
uint8_t pokemonIsDarkPokemon(void* pokemon);
uint8_t pokemonBiosGetTamagoFlag(void* pokemon);
uint16_t pokemonBiosGetPokemonDataId(void* pokemon);
char* pokemonBiosGetNicknamePtr(void* pokemon);
uint8_t pokemonBiosGetTokuseiFlag(void* pokemon);
void pokemonBiosSetTokuseiFlag(void* pokemon, bool on);
void* pokemonDataBiosGetPtr(uint16_t row);
uint16_t pokemonDataBiosGetTokuseiDataId(void* data, uint16_t slot);
uint32_t pokemonGetTokuseiDataId(void* pokemon);
void* pokemonTokuseiDataBiosGetPtr(uint16_t ability);
uint32_t pokemonTokuseiDataBiosGetName(void* data);
void* GSmsgGetGSchar(uint32_t msg);
void msgctrlSetValue(int32_t id, uintptr_t value);
void menuPokemonUpdate(void);
void menuOffScreenSetPriority(int32_t p);
}

namespace {
constexpr uint32_t kBank = 0x7D0u << 20;
constexpr uint32_t kTextDone = kBank | 0xBF61, kTextOne = kBank | 0xBF62, kTextHidden = kBank | 0xBF63;
constexpr uint32_t kMsgNoEffect = 0xC374;
constexpr uint32_t kMsgShadow = 0xC371;

uint32_t Refusal(void* pokemon) {
  if (pokemon == nullptr || pokemonBiosGetTamagoFlag(pokemon) != 0 || !xd::pt::HeldBattleItemsActive() || !xd::rulegen::AtLeast(4)) return kMsgNoEffect;
  void* data = pokemonDataBiosGetPtr(pokemonBiosGetPokemonDataId(pokemon));
  if (data == nullptr) return kMsgNoEffect;
  if (pokemonIsDarkPokemon(pokemon) != 0) return kMsgShadow;
  if (xd::hidden::Has(pokemon)) return kTextHidden;
  const uint16_t first = pokemonDataBiosGetTokuseiDataId(data, 0), second = pokemonDataBiosGetTokuseiDataId(data, 1);
  return second == 0 || second == first ? kTextOne : 0;
}

int32_t UseCapsule(uint16_t item, int* consume) {
  const int32_t slot = menuPocket2OpenPokemonMenu(item, 1);
  if (slot < 0) { menuPocket2ClosePokemonMenu(slot); return 1; }
  void* pokemon = nullptr; void* fp = nullptr;
  menuPocket2GetTemochiPokemon(slot, &pokemon, &fp);
  int32_t result = 1;
  if (const uint32_t refuse = Refusal(pokemon); refuse != 0) {
    std::fprintf(stderr, "[capsule] refused: species row %u, message %X\n", pokemon != nullptr ? pokemonBiosGetPokemonDataId(pokemon) : 0, refuse & 0xFFFF);
    xd::forms::SayField(refuse);
  } else {
    const uint32_t before = pokemonGetTokuseiDataId(pokemon);
    pokemonBiosSetTokuseiFlag(pokemon, pokemonBiosGetTokuseiFlag(pokemon) == 0);
    menuPokemonUpdate();
    std::fprintf(stderr, "[capsule] used: species row %u, ability %u -> %u\n", pokemonBiosGetPokemonDataId(pokemon), before, pokemonGetTokuseiDataId(pokemon));
    msgctrlSetValue(0x32, reinterpret_cast<uintptr_t>(pokemonBiosGetNicknamePtr(pokemon)));
    msgctrlSetValue(0x0E, reinterpret_cast<uintptr_t>(GSmsgGetGSchar(pokemonTokuseiDataBiosGetName(pokemonTokuseiDataBiosGetPtr(static_cast<uint16_t>(pokemonGetTokuseiDataId(pokemon)))))));
    xd::forms::SayField(kTextDone);
    *consume = 1;
    result = 2;
  }
  menuOffScreenSetPriority(0);
  menuPocket2ClosePokemonMenu(slot);
  return result;
}
}

namespace xd::helditems {
int32_t (*CapsuleUse(uint32_t item))(uint16_t, int*) {
  return item != 0 && item == Id(Kind::AbilityCapsule) ? UseCapsule : nullptr;
}
void AppendCapsuleTexts(std::vector<std::pair<uint32_t, std::string>>& texts) {
  if (!Loaded()) return;
  const auto add = [&](uint32_t id, const char* text) { texts.emplace_back(id, std::string("{07 00}") + engine::i18n::Tr(text) + "{02}"); };
  add(kTextDone, "{32}'s Ability{00}is now {0E}!");
  add(kTextOne, "This species has only{00}one normal Ability.");
  add(kTextHidden, "It has its hidden Ability.{00}The capsule can't change it.");
}
}
