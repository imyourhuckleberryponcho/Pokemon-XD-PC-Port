#ifndef ENGINE_DS_TESTMON_H
#define ENGINE_DS_TESTMON_H

#include <ds_pokemon.h>

#include <array>
#include <string>

namespace engine::ds {

struct MonSpec {
  uint16_t species = 1;
  uint32_t pid = 0x12345678;
  uint16_t tid = 12345, sid = 54321;
  uint32_t exp = 1000;
  uint16_t item = 0;
  uint8_t ability = 65;
  uint8_t friendship = 70;
  uint8_t language = 2;
  std::array<uint16_t, 4> moves{33, 45, 0, 0};
  std::array<uint8_t, 4> ppUps{0, 0, 0, 0};
  std::array<uint8_t, 6> ivs{31, 20, 10, 5, 15, 25};
  std::array<uint8_t, 6> evs{0, 0, 0, 0, 0, 0};
  std::array<uint8_t, 6> contest{0, 0, 0, 0, 0, 0};
  std::u16string nickname;
  std::u16string otName = u"ASH";
  bool nicknamed = false;
  bool egg = false;
  bool female = false, genderless = false;
  uint8_t form = 0;
  uint8_t ball = 4;
  uint8_t ballHgss = 0;
  uint8_t metLevel = 5;
  bool otFemale = false;
  uint8_t origin = 12;
  uint8_t nature = 0;
  bool hiddenAbility = false;
  uint32_t ribbons1 = 0, ribbons2 = 0, ribbons3 = 0;
  uint8_t markings = 0;
  uint8_t pokerus = 0;
  bool party = false;
  uint8_t level = 5;
  int generation = 4;
};

inline PlainMon MakeMon(const MonSpec& s) {
  PlainMon m;
  m.party = s.party;
  m.Set32(0, s.pid);
  m.Set16(0x08, s.species);
  m.Set16(0x0A, s.item);
  m.Set16(0x0C, s.tid);
  m.Set16(0x0E, s.sid);
  m.Set32(0x10, s.exp);
  m.b[0x14] = s.friendship;
  m.b[0x15] = s.ability;
  m.b[0x16] = s.markings;
  m.b[0x17] = s.language;
  for (size_t i = 0; i < 6; i++) {
    m.b[0x18 + i] = s.evs[i];
    m.b[0x1E + i] = s.contest[i];
  }
  m.Set32(0x24, s.ribbons1);
  for (size_t i = 0; i < 4; i++) {
    m.Set16(0x28 + i * 2, s.moves[i]);
    m.b[0x30 + i] = s.moves[i] != 0 ? 10 : 0;
    m.b[0x34 + i] = s.ppUps[i];
  }
  uint32_t iv = 0;
  for (size_t i = 0; i < 6; i++) iv |= static_cast<uint32_t>(s.ivs[i] & 31) << (5 * i);
  if (s.egg) iv |= 1u << 30;
  if (s.nicknamed) iv |= 1u << 31;
  m.Set32(0x38, iv);
  m.Set32(0x3C, s.ribbons2);
  m.b[0x40] = static_cast<uint8_t>((s.female ? 2 : 0) | (s.genderless ? 4 : 0) | s.form << 3);
  if (s.generation == 5) {
    m.b[0x41] = s.nature;
    m.b[0x42] = s.hiddenAbility ? 1 : 0;
  }
  WriteText(m.b.data() + 0x48, 11, s.nickname, s.generation);
  m.b[0x5F] = s.origin;
  m.Set32(0x60, s.ribbons3);
  WriteText(m.b.data() + 0x68, 8, s.otName, s.generation);
  m.b[0x82] = s.pokerus;
  m.b[0x83] = s.ball;
  m.b[0x84] = static_cast<uint8_t>((s.metLevel & 0x7F) | (s.otFemale ? 0x80 : 0));
  m.b[0x86] = s.ballHgss;
  if (s.party) m.b[0x8C] = s.level;
  return m;
}

}

#endif
