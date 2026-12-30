#ifndef XD_DSTRADE_FIXTURE_H
#define XD_DSTRADE_FIXTURE_H

#include <xd_colosseum.h>
#include <xd_dstrade.h>
#include <xd_save_write.h>

#include <algorithm>
#include <cstdio>
#include <string>

using namespace xd::dstrade;
using xd::legality::Rules;

inline Rules MakeRules(bool pack) {
  Rules r;
  r.vanillaSpecies = 415;
  r.vanillaMoves = 375;
  r.vanillaItems = 100;
  r.species.resize(pack ? 520 : 415);
  r.moves.resize(pack ? 488 : 375);
  r.items.resize(100);
  r.expCurves.resize(1);
  for (int l = 0; l <= 100; l++) r.expCurves[0][static_cast<size_t>(l)] = static_cast<uint32_t>(l * l * l);
  for (size_t i = 1; i < r.moves.size(); i++) {
    r.moves[i].exists = true;
    r.moves[i].basePp = 20;
  }
  for (size_t i = 355; i <= 374 && i < r.moves.size(); i++) r.moves[i].exists = false;
  auto make = [&](size_t id, uint16_t national, uint8_t ratio) {
    auto& s = r.species[id];
    s.exists = true;
    s.national = national;
    for (int i = 0; i < 6; i++) s.baseStats[i] = 50;
    s.abilities[0] = 1;
    s.abilities[1] = 2;
    s.sexRatio = ratio;
    s.levelUp = {{1, 33}, {1, 45}, {10, 98}, {15, 40}};
  };
  make(133, 133, 31);
  make(25, 25, 127);
  make(150, 150, 0xFF);
  if (pack) {
    make(415, 387, 31);
    make(430, 448, 31);
    r.species[430].hiddenAbility = 9;
  }
  return r;
}

inline Target MakeTarget(const Rules& r) {
  Target t;
  t.rules = &r;
  t.order = xd::save::ByteOrder::GameCube;
  t.abilityName = [](uint16_t id) { return "Ability" + std::to_string(id); };
  t.natureName = [](uint8_t id) { return "Nature" + std::to_string(id); };
  t.speciesName = [](uint16_t id) { return "Species" + std::to_string(id); };
  t.moveName = [](uint16_t id) { return "Move" + std::to_string(id); };
  return t;
}

inline bool Has(const Candidate& c, const std::string& part) {
  for (const Change& ch : c.changes) {
    if (ch.text.find(part) != std::string::npos) return true;
  }
  return false;
}

inline bool HasO(const Outgoing& o, const std::string& part) {
  for (const Change& ch : o.changes) {
    if (ch.text.find(part) != std::string::npos) return true;
  }
  return false;
}

struct XdSpec {
  uint16_t species = 133;
  uint32_t pid = 0x0000A0F0u;
  std::array<uint16_t, 4> moves{33, 45, 0, 0};
  uint16_t item = 0;
  std::u16string nick = u"SPECIES133", ot = u"MICHAEL";
  uint16_t shadow = 0;
  bool egg = false, second = false, hidden = false, event = false;
  std::array<uint8_t, 4> origin{11, 3, 2, 2};
  uint16_t hp = 30;
};

inline xd::save::Pokemon XdMon(const Rules& r, const XdSpec& s) {
  engine::colo::PokemonCore c;
  c.species = s.species;
  c.pid = s.pid;
  c.otId = 54321u << 16 | 12345u;
  c.origin = s.origin;
  c.otGender = 1;
  c.otName = s.ot;
  c.nickname = s.nick;
  c.exp = 8000;
  c.level = 20;
  c.heldItem = s.item;
  c.evs = {4, 8, 12, 16, 20, 24};
  c.ivs = {1, 2, 3, 4, 5, 6};
  c.friendship = 200;
  for (size_t i = 0; i < 4; i++) {
    if (s.moves[i] != 0) c.moves[i] = {s.moves[i], 7, static_cast<uint8_t>(i == 0 ? 2 : 0)};
  }
  c.metLevel = 11;
  c.ball = 3;
  c.contest = {1, 2, 3, 4, 5};
  c.contestRanks = {2, 0, 4, 0, 1};
  c.sheen = 9;
  c.ribbons[0] = 1;
  c.ribbons[9] = 1;
  c.pokerus = 0x12;
  c.mark = 2 | 8;
  c.egg = s.egg;
  c.secondAbility = s.second;
  c.shadowId = s.shadow;
  c.eventFlag = s.event ? 1 : 0;
  std::array<uint8_t, xd::save::kPokemonSize> rec{};
  c.hp = 1;
  xd::colosseum::XdFromCore(c, rec.data(), xd::save::ByteOrder::GameCube);
  std::array<uint16_t, 6> st{};
  if (xd::legality::ExpectedStats(r, xd::save::ParsePokemon(rec.data(), xd::save::ByteOrder::GameCube), st)) c.stats = st;
  c.hp = s.hp;
  xd::colosseum::XdFromCore(c, rec.data(), xd::save::ByteOrder::GameCube);
  if (s.hidden) rec[0x1A] |= 0x80;
  return xd::save::ParsePokemon(rec.data(), xd::save::ByteOrder::GameCube);
}

constexpr size_t kBoxStride = 0x14 + xd::save::kBoxSlots * xd::save::kPokemonSize;

inline xd::save::Save XdSave(const std::vector<xd::save::Pokemon>& party, const std::vector<std::pair<int, xd::save::Pokemon>>& boxes) {
  xd::save::Save s;
  s.order = xd::save::ByteOrder::GameCube;
  const uint32_t hero = 0x100, pc = 0x1000, shadow = static_cast<uint32_t>(pc + xd::save::kBoxCount * kBoxStride + 0x100);
  s.sections = {{2, "hero", hero, 0x800, 0x800}, {3, "pc", pc, static_cast<uint32_t>(xd::save::kBoxCount * kBoxStride), 0}, {15, "shadow", shadow, 0x2400, 0x2400}};
  s.slotBytes.assign(shadow + 0x4000, 0);
  for (size_t i = 0; i < party.size(); i++) {
    s.party[i] = party[i];
    std::copy(party[i].raw.begin(), party[i].raw.end(), s.slotBytes.begin() + static_cast<std::ptrdiff_t>(xd::save::SectionOffsetInSlot(s, 2) + 0x30 + i * xd::save::kPokemonSize));
  }
  for (const auto& [place, p] : boxes) {
    s.boxes[static_cast<size_t>(place / 30)].slots[static_cast<size_t>(place % 30)] = p;
    std::copy(p.raw.begin(), p.raw.end(), s.slotBytes.begin() + static_cast<std::ptrdiff_t>(xd::save::SectionOffsetInSlot(s, 3) + static_cast<size_t>(place / 30) * kBoxStride + 0x14 +
                                                                                          static_cast<size_t>(place % 30) * xd::save::kPokemonSize));
  }
  return s;
}

#endif
