#ifndef ENGINE_N3DS_POKEMON_H
#define ENGINE_N3DS_POKEMON_H

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace engine::n3ds {

constexpr size_t kBoxMonSize = 232;
constexpr size_t kPartyMonSize = 260;
constexpr size_t kNameLetters = 12;

struct Mon {
  std::array<uint8_t, kPartyMonSize> b{};
  bool party = false;
  bool checksumOk = true;

  uint16_t Get16(size_t at) const { return static_cast<uint16_t>(b[at] | b[at + 1] << 8); }
  uint32_t Get32(size_t at) const { return static_cast<uint32_t>(Get16(at)) | static_cast<uint32_t>(Get16(at + 2)) << 16; }
  void Set16(size_t at, uint16_t v) {
    b[at] = static_cast<uint8_t>(v);
    b[at + 1] = static_cast<uint8_t>(v >> 8);
  }
  void Set32(size_t at, uint32_t v) {
    Set16(at, static_cast<uint16_t>(v));
    Set16(at + 2, static_cast<uint16_t>(v >> 16));
  }

  uint32_t EncryptionConstant() const { return Get32(0); }
  uint16_t Species() const { return Get16(0x08); }
  bool IsZero() const {
    for (size_t i = 0; i < (party ? kPartyMonSize : kBoxMonSize); i++) {
      if (b[i] != 0) return false;
    }
    return true;
  }
};

uint16_t DataChecksum(const Mon& mon);
Mon Decrypt(const uint8_t* stored, size_t size);
void Encrypt(const Mon& mon, uint8_t* stored, size_t size);
bool IsBlank(const uint8_t* stored);
bool IsShiny(uint32_t pid, uint16_t trainerId, uint16_t secretId);

std::u16string ReadText(const uint8_t* at, size_t maxLetters);
void WriteText(uint8_t* at, size_t maxLetters, const std::u16string& text);

}

#endif
