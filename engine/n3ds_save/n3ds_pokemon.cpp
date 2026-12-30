#include <n3ds_pokemon.h>

#include <ds_pokemon.h>

#include <algorithm>
#include <cstring>

namespace engine::n3ds {

namespace {
constexpr size_t kData = 0x08, kBlock = 56, kDataSize = 4 * kBlock;
}

uint16_t DataChecksum(const Mon& mon) {
  uint32_t sum = 0;
  for (size_t i = kData; i < kData + kDataSize; i += 2) sum += mon.Get16(i);
  return static_cast<uint16_t>(sum);
}

Mon Decrypt(const uint8_t* stored, size_t size) {
  Mon out;
  out.party = size >= kPartyMonSize;
  std::memcpy(out.b.data(), stored, kData);
  const uint32_t key = out.EncryptionConstant();
  uint8_t work[kDataSize];
  std::memcpy(work, stored + kData, kDataSize);
  engine::ds::CryptWords(work, kDataSize, key);
  const uint8_t* place = engine::ds::BlockPlaces(key);
  for (size_t i = 0; i < 4; i++) std::memcpy(out.b.data() + kData + i * kBlock, work + place[i] * kBlock, kBlock);
  if (out.party) {
    std::memcpy(out.b.data() + kBoxMonSize, stored + kBoxMonSize, kPartyMonSize - kBoxMonSize);
    engine::ds::CryptWords(out.b.data() + kBoxMonSize, kPartyMonSize - kBoxMonSize, key);
  }
  out.checksumOk = DataChecksum(out) == out.Get16(0x06);
  return out;
}

void Encrypt(const Mon& mon, uint8_t* stored, size_t size) {
  const uint32_t key = mon.EncryptionConstant();
  const uint16_t sum = DataChecksum(mon);
  std::memcpy(stored, mon.b.data(), 6);
  stored[6] = static_cast<uint8_t>(sum);
  stored[7] = static_cast<uint8_t>(sum >> 8);
  const uint8_t* place = engine::ds::BlockPlaces(key);
  for (size_t i = 0; i < 4; i++) std::memcpy(stored + kData + place[i] * kBlock, mon.b.data() + kData + i * kBlock, kBlock);
  engine::ds::CryptWords(stored + kData, kDataSize, key);
  if (size >= kPartyMonSize) {
    std::memcpy(stored + kBoxMonSize, mon.b.data() + kBoxMonSize, kPartyMonSize - kBoxMonSize);
    engine::ds::CryptWords(stored + kBoxMonSize, kPartyMonSize - kBoxMonSize, key);
  }
}

bool IsBlank(const uint8_t* stored) {
  if (std::all_of(stored, stored + kBoxMonSize, [](uint8_t v) { return v == 0; })) return true;
  return std::all_of(stored, stored + kData, [](uint8_t v) { return v == 0; }) && Decrypt(stored, kBoxMonSize).IsZero();
}

bool IsShiny(uint32_t pid, uint16_t trainerId, uint16_t secretId) { return (trainerId ^ secretId ^ (pid >> 16) ^ (pid & 0xFFFF)) < 16; }

std::u16string ReadText(const uint8_t* at, size_t maxLetters) {
  std::u16string out;
  for (size_t i = 0; i < maxLetters; i++) {
    const char16_t c = static_cast<char16_t>(at[i * 2] | at[i * 2 + 1] << 8);
    if (c == 0) break;
    out += c == 0xE08E ? u'\u2642' : c == 0xE08F ? u'\u2640' : c;
  }
  return out;
}

void WriteText(uint8_t* at, size_t maxLetters, const std::u16string& text) {
  for (size_t i = 0; i <= maxLetters; i++) {
    const char16_t c = i < maxLetters && i < text.size() ? text[i] : u'\0';
    at[i * 2] = static_cast<uint8_t>(c);
    at[i * 2 + 1] = static_cast<uint8_t>(c >> 8);
  }
}

}
