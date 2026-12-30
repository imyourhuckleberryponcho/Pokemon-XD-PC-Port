#include <ds_pokemon.h>

#include <algorithm>
#include <cstring>
#include <map>

namespace engine::ds {

namespace {

constexpr uint8_t kOrder[24][4] = {{0, 1, 2, 3}, {0, 1, 3, 2}, {0, 2, 1, 3}, {0, 3, 1, 2}, {0, 2, 3, 1}, {0, 3, 2, 1},
                                   {1, 0, 2, 3}, {1, 0, 3, 2}, {2, 0, 1, 3}, {3, 0, 1, 2}, {2, 0, 3, 1}, {3, 0, 2, 1},
                                   {1, 2, 0, 3}, {1, 3, 0, 2}, {2, 1, 0, 3}, {3, 1, 0, 2}, {2, 3, 0, 1}, {3, 2, 0, 1},
                                   {1, 2, 3, 0}, {1, 3, 2, 0}, {2, 1, 3, 0}, {3, 1, 2, 0}, {2, 3, 1, 0}, {3, 2, 1, 0}};

constexpr size_t kBlock = 32, kData = 0x08, kDataSize = 128;

struct Stream {
  uint32_t seed;
  uint16_t Next() {
    seed = seed * 0x41C64E6Du + 0x6073u;
    return static_cast<uint16_t>(seed >> 16);
  }
};

void Crypt(uint8_t* at, size_t bytes, uint32_t seed) {
  Stream s{seed};
  for (size_t i = 0; i + 1 < bytes; i += 2) {
    const uint16_t w = static_cast<uint16_t>((at[i] | at[i + 1] << 8) ^ s.Next());
    at[i] = static_cast<uint8_t>(w);
    at[i + 1] = static_cast<uint8_t>(w >> 8);
  }
}

uint32_t Shuffle(uint32_t pid) { return ((pid >> 13) & 0x1F) % 24; }

void AddRun(std::map<uint16_t, char16_t>& m, uint16_t first, const char16_t* letters) {
  for (size_t i = 0; letters[i] != 0; i++) m[static_cast<uint16_t>(first + i)] = letters[i];
}
void AddRange(std::map<uint16_t, char16_t>& m, uint16_t first, char16_t from, int count) {
  for (int i = 0; i < count; i++) m[static_cast<uint16_t>(first + i)] = static_cast<char16_t>(from + i);
}

const std::map<uint16_t, char16_t>& Gen4Table() {
  static const std::map<uint16_t, char16_t> t = [] {
    std::map<uint16_t, char16_t> m;
    m[0x0001] = u'\u3000';
    uint16_t at = 0x0002;
    for (char16_t c = 0x3041; c <= 0x3093; c++) {
      if (c != 0x308E && c != 0x3090 && c != 0x3091) m[at++] = c;
    }
    for (char16_t c = 0x30A1; c <= 0x30F3; c++) {
      if (c != 0x30EE && c != 0x30F0 && c != 0x30F1) m[at++] = c;
    }
    AddRange(m, 0x00A2, 0xFF10, 10);
    AddRange(m, 0x00AC, 0xFF21, 26);
    AddRange(m, 0x00C6, 0xFF41, 26);
    AddRun(m, 0x00E1, u"\uFF01\uFF1F\u3001\u3002\u22EF\u30FB\uFF0F\u300C\u300D\u300E\u300F\uFF08\uFF09\u329A\u329B\uFF0B\u30FC");
    AddRange(m, 0x0121, u'0', 10);
    AddRange(m, 0x012B, u'A', 26);
    AddRange(m, 0x0145, u'a', 26);
    AddRange(m, 0x015F, 0x00C0, 64);
    AddRun(m, 0x019F, u"\u0152\u0153\u015E\u015F\u00AA\u00BA\u00B9\u00B2\u00B3$\u00A1\u00BF!?,.\u2026\u00B7/\u2018\u2019\u201C\u201D\u201E\u300A\u300B()"
                      u"\u2642\u2640+-*#=&~:;\u2660\u2663\u2665\u2666\u2605");
    m[0x01D0] = u'@';
    m[0x01D1] = u'\u266A';
    m[0x01D2] = u'%';
    m[0x01DE] = u' ';
    m[0x01E8] = u'\u00B0';
    return m;
  }();
  return t;
}

uint16_t Gen4Code(char16_t c) {
  static const std::map<char16_t, uint16_t> back = [] {
    std::map<char16_t, uint16_t> b;
    for (const auto& [code, ch] : Gen4Table()) b[ch] = code;
    b[u'\''] = b[u'\u2019'];
    b[u'"'] = b[u'\u201D'];
    return b;
  }();
  const auto it = back.find(c);
  return it == back.end() ? 0 : it->second;
}

}

const uint8_t* BlockPlaces(uint32_t shuffleValue) { return kOrder[Shuffle(shuffleValue)]; }
void CryptWords(uint8_t* at, size_t bytes, uint32_t seed) { Crypt(at, bytes, seed); }

uint16_t DataChecksum(const PlainMon& mon) {
  uint32_t sum = 0;
  for (size_t i = kData; i < kData + kDataSize; i += 2) sum += mon.Get16(i);
  return static_cast<uint16_t>(sum);
}

PlainMon Decrypt(const uint8_t* stored, size_t size) {
  PlainMon out;
  out.party = size > kBoxMonSize;
  const size_t partyBytes = out.party ? std::min(size, kPartyMonSize) - kBoxMonSize : 0;
  std::memcpy(out.b.data(), stored, 8);
  uint8_t work[kDataSize];
  std::memcpy(work, stored + kData, kDataSize);
  const uint16_t checksum = static_cast<uint16_t>(stored[6] | stored[7] << 8);
  Crypt(work, kDataSize, checksum);
  const uint32_t pid = out.Pid();
  const uint8_t* order = kOrder[Shuffle(pid)];
  for (size_t block = 0; block < 4; block++) {
    std::memcpy(out.b.data() + kData + block * kBlock, work + order[block] * kBlock, kBlock);
  }
  if (out.party) {
    std::memcpy(out.b.data() + 0x88, stored + 0x88, partyBytes);
    Crypt(out.b.data() + 0x88, partyBytes, pid);
  }
  out.checksumOk = DataChecksum(out) == checksum;
  return out;
}

void Encrypt(const PlainMon& mon, uint8_t* stored, size_t size) {
  std::memcpy(stored, mon.b.data(), 8);
  const uint16_t checksum = DataChecksum(mon);
  stored[6] = static_cast<uint8_t>(checksum);
  stored[7] = static_cast<uint8_t>(checksum >> 8);
  const uint8_t* order = kOrder[Shuffle(mon.Pid())];
  uint8_t work[kDataSize];
  for (size_t block = 0; block < 4; block++) {
    std::memcpy(work + order[block] * kBlock, mon.b.data() + kData + block * kBlock, kBlock);
  }
  Crypt(work, kDataSize, checksum);
  std::memcpy(stored + kData, work, kDataSize);
  if (size > kBoxMonSize) {
    const size_t partyBytes = std::min(size, kPartyMonSize) - kBoxMonSize;
    std::memcpy(stored + 0x88, mon.b.data() + 0x88, partyBytes);
    Crypt(stored + 0x88, partyBytes, mon.Pid());
  }
}

bool IsBlank(const uint8_t* stored) {
  bool raw = true;
  for (size_t i = 0; i < kBoxMonSize && raw; i++) raw = stored[i] == 0;
  if (raw) return true;
  for (size_t i = 0; i < 8; i++) {
    if (stored[i] != 0) return false;
  }
  return Decrypt(stored, kBoxMonSize).IsZero();
}

bool IsShiny(uint32_t pid, uint16_t trainerId, uint16_t secretId) {
  return ((trainerId ^ secretId ^ (pid >> 16) ^ (pid & 0xFFFF)) < 8);
}

std::u16string ReadText(const uint8_t* at, size_t maxChars, int generation) {
  std::u16string out;
  for (size_t i = 0; i < maxChars; i++) {
    const uint16_t c = static_cast<uint16_t>(at[i * 2] | at[i * 2 + 1] << 8);
    if (c == 0xFFFF || (c == 0 && generation == 5)) break;
    if (generation == 5) {
      out += c == 0x246D ? u'\u2642' : c == 0x246E ? u'\u2640' : static_cast<char16_t>(c);
    } else {
      const auto& t = Gen4Table();
      const auto it = t.find(c);
      out += it == t.end() ? u'?' : it->second;
    }
  }
  return out;
}

bool CanWriteText(const std::u16string& text, int generation) {
  for (char16_t c : text) {
    if (generation == 5 ? (c < 0x20 || c == 0xFFFF || (c >= 0xD800 && c < 0xE000)) : Gen4Code(c) == 0) return false;
  }
  return true;
}

void WriteText(uint8_t* at, size_t maxChars, const std::u16string& text, int generation) {
  for (size_t i = 0; i < maxChars; i++) {
    uint16_t c = 0xFFFF;
    if (i < text.size()) {
      if (generation == 5) {
        c = static_cast<uint16_t>(text[i]);
      } else {
        c = Gen4Code(text[i]);
        if (c == 0) c = Gen4Code(u'?');
      }
    }
    at[i * 2] = static_cast<uint8_t>(c);
    at[i * 2 + 1] = static_cast<uint8_t>(c >> 8);
  }
}

}
