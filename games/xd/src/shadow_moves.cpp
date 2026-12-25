#include "xd_shadow_moves.h"

#include "xd_spare.h"

#include <array>

namespace {
struct MoveRecord {
  uint16_t dataId;
  uint8_t pp, ppCount;
};
constexpr int32_t kFirstAdded = 375;
std::array<MoveRecord, XD_PC_SPARE_MOVES> sRecords{};
}

extern "C" {
uint32_t PortXD_RealCheckDarkWaza(uint16_t waza);
void* wazaDataBiosGetPtr(uint16_t waza);
uint8_t pokemonBiosGetDarkFlag(void* pokemon);
uint16_t pokemonBiosGetDarkpokemonDataId(void* pokemon);
uint16_t darkPokemonBiosGetTemotiDarkWaza(uint16_t id, int32_t index);
}

bool xd::shadowmoves::Added(int32_t move) {
  if (move < kFirstAdded || move >= kFirstAdded + XD_PC_SPARE_MOVES) return false;
  const auto* row = static_cast<const uint8_t*>(wazaDataBiosGetPtr(static_cast<uint16_t>(move)));
  return row != nullptr && row[kMarkOffset] == kMark;
}

bool xd::shadowmoves::Is(int32_t move) { return (move >= 0x164 && move <= 0x175) || Added(move); }

static MoveRecord* AddedRecord(void* pokemon, uint32_t place) {
  place &= 0xFFFF;
  if (pokemon == nullptr || place >= 4 || pokemonBiosGetDarkFlag(pokemon) != 1) return nullptr;
  const uint16_t move = darkPokemonBiosGetTemotiDarkWaza(pokemonBiosGetDarkpokemonDataId(pokemon), static_cast<int32_t>(place));
  if (!xd::shadowmoves::Added(move)) return nullptr;
  MoveRecord& r = sRecords[move - kFirstAdded];
  r = {move, 5, 0};
  return &r;
}

extern "C" {
uint32_t wazaCheckDarkWaza(uint16_t waza) {
  const uint32_t game = PortXD_RealCheckDarkWaza(waza);
  return game != 0 ? game : xd::shadowmoves::Added(waza) ? 1u : 0u;
}

void* PortXD_RealWazaPtr(void* pokemon, uint32_t place, uint8_t unk);
uint8_t PortXD_RealWazaPp(void* pokemon, uint32_t place);
uint8_t PortXD_RealWazaPpCount(void* pokemon, uint32_t place);
uint32_t PortXD_RealWazaDataId(void* pokemon, uint32_t place);
void PortXD_RealSetWazaPp(void* pokemon, uint32_t place, uint8_t value);
void PortXD_RealSetWazaPpCount(void* pokemon, uint32_t place, uint8_t value);
void PortXD_RealSetWazaDataId(void* pokemon, uint32_t place, uint32_t value);

void* pokemonBiosGetPokemonWazaPtr(void* pokemon, uint32_t place, uint8_t unk) {
  MoveRecord* r = AddedRecord(pokemon, place);
  return r != nullptr ? r : PortXD_RealWazaPtr(pokemon, place, unk);
}
uint8_t pokemonBiosGetPokemonWazaPp(void* pokemon, uint32_t place) {
  const MoveRecord* r = AddedRecord(pokemon, place);
  return r != nullptr ? r->pp : PortXD_RealWazaPp(pokemon, place);
}
uint8_t pokemonBiosGetPokemonWazaPpCount(void* pokemon, uint32_t place) {
  const MoveRecord* r = AddedRecord(pokemon, place);
  return r != nullptr ? r->ppCount : PortXD_RealWazaPpCount(pokemon, place);
}
uint32_t pokemonBiosGetPokemonWazaDataId(void* pokemon, uint32_t place) {
  const MoveRecord* r = AddedRecord(pokemon, place);
  return r != nullptr ? r->dataId : PortXD_RealWazaDataId(pokemon, place);
}
void pokemonBiosSetPokemonWazaPp(void* pokemon, uint32_t place, uint8_t value) {
  if (AddedRecord(pokemon, place) == nullptr) PortXD_RealSetWazaPp(pokemon, place, value);
}
void pokemonBiosSetPokemonWazaPpCount(void* pokemon, uint32_t place, uint8_t value) {
  if (AddedRecord(pokemon, place) == nullptr) PortXD_RealSetWazaPpCount(pokemon, place, value);
}
void pokemonBiosSetPokemonWazaDataId(void* pokemon, uint32_t place, uint32_t value) {
  if (AddedRecord(pokemon, place) == nullptr) PortXD_RealSetWazaDataId(pokemon, place, value);
}
}
