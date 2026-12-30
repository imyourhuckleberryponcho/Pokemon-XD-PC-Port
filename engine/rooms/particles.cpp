#include "room_particles.h"

namespace engine::rooms {

namespace {
uint32_t Be32(const uint8_t* p) { return uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3]; }
uint16_t Be16(const uint8_t* p) { return uint16_t(p[0] << 8 | p[1]); }
}

bool ParticleBankRead(const uint8_t* b, size_t size, ParticleBankInfo& out, std::string& why) {
  out = ParticleBankInfo{};
  if (b == nullptr || size < 0x14) {
    why = "too short for a particle file";
    return false;
  }
  const uint32_t magic = Be32(b);
  if (magic == 0x01F056DAu) {
    out.native = true;
    why = "it is a particle file of the other kind (one effect per file, made for scenes and moves); only the kind the game's maps use (\"GPT1\") can be placed";
    return false;
  }
  if (magic != 0x47505431u) {
    why = "not a particle file (no \"GPT1\" at its start)";
    return false;
  }
  const uint32_t cmd = Be32(b + 4), tex = Be32(b + 8), texSize = Be32(b + 12);
  if (uint64_t(cmd) + 12 > size || uint64_t(tex) + 4 > size || uint64_t(tex) + texSize > size) {
    why = "its parts lie outside the file";
    return false;
  }
  if (Be16(b + cmd) != 0x43) {
    why = "particle file version " + std::to_string(Be16(b + cmd)) + " (the game reads version 67 only)";
    return false;
  }
  const int32_t first = int32_t(Be32(b + cmd + 4)), count = int32_t(Be32(b + cmd + 8));
  if (first < 0 || count < 0 || count > 4096 || uint64_t(cmd) + 12 + uint64_t(count) * 4 > size) {
    why = "its list of effects does not fit the file";
    return false;
  }
  for (int32_t i = 0; i < count; i++) {
    const uint32_t o = Be32(b + cmd + 12 + 4 * uint32_t(i));
    if (o == 0) continue;
    if (uint64_t(cmd) + o + 0x40 > size) {
      why = "an effect's block lies outside the file";
      return false;
    }
    const uint8_t* g = b + cmd + o;
    ParticleGenerator pg;
    pg.id = first + i, pg.texGroup = Be16(g + 2), pg.genLife = Be16(g + 4), pg.life = Be16(g + 6);
    if (Be16(g) == 8 && pg.genLife == 1 && Be32(g + 40) == 0x80000000u)
      pg.dormantRate = size_t(g - b) + 40;
    if (pg.genLife == 1 && Be16(g) == 0 && size - size_t(g - b) >= 90) {
      const auto* code = g + 60;
      if (code[0] == 0x40 && code[2] == 0xa0 && code[3] == 0 && code[8] == 0xb1 &&
          code[9] == 0xcf && code[10] == 0 && code[15] == 0xad && code[16] == 0xdf &&
          code[17] == 0 && code[22] == 0xcf && code[23] == 3 && code[27] == 0 &&
          code[28] == 1 && code[29] == 0xff)
        pg.flashWait = size_t(code - b) + 28;
    }
    out.generators.push_back(pg);
  }
  if (out.generators.empty()) {
    why = "it has no effects";
    return false;
  }
  return true;
}

}
