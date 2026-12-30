#ifndef ENGINE_DS_LAYOUT_H
#define ENGINE_DS_LAYOUT_H

#include <ds_save.h>

#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine::ds::detail {

constexpr size_t kFileSize = 0x80000;
constexpr size_t kSecondCopy = 0x40000;

inline uint32_t R32(const std::vector<uint8_t>& f, size_t at) {
  return static_cast<uint32_t>(f[at]) | static_cast<uint32_t>(f[at + 1]) << 8 | static_cast<uint32_t>(f[at + 2]) << 16 |
         static_cast<uint32_t>(f[at + 3]) << 24;
}
inline uint16_t R16(const std::vector<uint8_t>& f, size_t at) { return static_cast<uint16_t>(f[at] | f[at + 1] << 8); }
inline void Put32(std::vector<uint8_t>& f, size_t at, uint32_t v) {
  for (int i = 0; i < 4; i++) f[at + static_cast<size_t>(i)] = static_cast<uint8_t>(v >> (8 * i));
}
inline void Put16(std::vector<uint8_t>& f, size_t at, uint16_t v) {
  f[at] = static_cast<uint8_t>(v);
  f[at + 1] = static_cast<uint8_t>(v >> 8);
}

struct Gen4Layout {
  Game game;
  size_t generalSize;
  size_t storageAt, storageSize;
  size_t footerSize;
  size_t partyCount;
  size_t trainerName;
  size_t boxStart, boxStride;
};
extern const Gen4Layout kGen4Layouts[3];

struct Gen5Layout {
  Game game;
  size_t copyAt;
  size_t tableAt, tableSize;
  size_t tableCrcAt;
};
extern const Gen5Layout kGen5Layouts[2];
constexpr size_t kGen5BoxAt = 0x400, kGen5BoxStride = 0x1000, kGen5BoxBytes = 0xFF0, kGen5BoxCrc = 0xFF2;
constexpr size_t kGen5PartyCount = 0x18E04, kGen5Trainer = 0x19404;

struct Block {
  bool ok = false;
  size_t start = 0, footer = 0, crcAt = 0;
  uint32_t save = 0;
  uint32_t block = 0;
};

struct Gen4Map {
  const Gen4Layout* lay = nullptr;
  Block general[2], storage[2];
  int useGeneral = -1, useStorage = -1;
  bool loads = false;
};
bool MapGen4(const std::vector<uint8_t>& f, Gen4Map& out);

struct Gen5Map {
  const Gen5Layout* lay = nullptr;
  bool table[2] = {false, false};
};
bool MapGen5(const std::vector<uint8_t>& f, Gen5Map& out);
bool Gen5BoxOk(const std::vector<uint8_t>& f, const Gen5Map& m, int copy, int box);

}

#endif
