#ifndef ENGINE_DS_POKEMON_H
#define ENGINE_DS_POKEMON_H

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace engine::ds {

constexpr size_t kBoxMonSize = 136;
constexpr size_t kPartyMonSize = 236;
constexpr size_t kPartyMonSizeGen5 = 220;

struct PlainMon {
  std::array<uint8_t, kPartyMonSize> b{};
  bool party = false;
  bool checksumOk = true;

  uint16_t Get16(size_t at) const { return static_cast<uint16_t>(b[at] | b[at + 1] << 8); }
  uint32_t Get32(size_t at) const {
    return static_cast<uint32_t>(b[at]) | static_cast<uint32_t>(b[at + 1]) << 8 | static_cast<uint32_t>(b[at + 2]) << 16 |
           static_cast<uint32_t>(b[at + 3]) << 24;
  }
  void Set16(size_t at, uint16_t v) {
    b[at] = static_cast<uint8_t>(v);
    b[at + 1] = static_cast<uint8_t>(v >> 8);
  }
  void Set32(size_t at, uint32_t v) {
    for (int i = 0; i < 4; i++) b[at + static_cast<size_t>(i)] = static_cast<uint8_t>(v >> (8 * i));
  }

  uint32_t Pid() const { return Get32(0); }
  bool BadEggFlag() const { return (b[4] & 4) != 0; }
  uint16_t Species() const { return Get16(0x08); }
  uint16_t HeldItem() const { return Get16(0x0A); }
  uint16_t TrainerId() const { return Get16(0x0C); }
  uint16_t SecretId() const { return Get16(0x0E); }
  uint32_t Exp() const { return Get32(0x10); }
  uint8_t Friendship() const { return b[0x14]; }
  uint8_t Ability() const { return b[0x15]; }
  uint8_t Markings() const { return b[0x16]; }
  uint8_t Language() const { return b[0x17]; }
  uint32_t Ivs() const { return Get32(0x38); }
  bool IsEgg() const { return (Ivs() >> 30 & 1) != 0; }
  bool HasNickname() const { return (Ivs() >> 31 & 1) != 0; }
  uint8_t Flags() const { return b[0x40]; }
  bool Female() const { return (Flags() & 2) != 0; }
  bool Genderless() const { return (Flags() & 4) != 0; }
  uint8_t Form() const { return static_cast<uint8_t>(Flags() >> 3); }
  uint8_t NatureByte() const { return b[0x41]; }
  bool HiddenAbilityBit() const { return (b[0x42] & 1) != 0; }
  uint8_t Origin() const { return b[0x5F]; }
  uint8_t Pokerus() const { return b[0x82]; }
  uint8_t Ball() const { return b[0x83]; }
  uint8_t BallHgss() const { return b[0x86]; }
  uint8_t MetLevel() const { return b[0x84] & 0x7F; }
  bool TrainerFemale() const { return (b[0x84] & 0x80) != 0; }
  uint8_t PartyLevel() const { return b[0x8C]; }
  bool IsZero() const {
    for (size_t i = 0; i < (party ? kPartyMonSize : kBoxMonSize); i++) {
      if (b[i] != 0) return false;
    }
    return true;
  }
};

const uint8_t* BlockPlaces(uint32_t shuffleValue);
void CryptWords(uint8_t* at, size_t bytes, uint32_t seed);

uint16_t DataChecksum(const PlainMon& mon);

PlainMon Decrypt(const uint8_t* stored, size_t size);
void Encrypt(const PlainMon& mon, uint8_t* stored, size_t size);

bool IsBlank(const uint8_t* stored);

bool IsShiny(uint32_t pid, uint16_t trainerId, uint16_t secretId);

std::u16string ReadText(const uint8_t* at, size_t maxChars, int generation);
bool CanWriteText(const std::u16string& text, int generation);
void WriteText(uint8_t* at, size_t maxChars, const std::u16string& text, int generation);

}

#endif
