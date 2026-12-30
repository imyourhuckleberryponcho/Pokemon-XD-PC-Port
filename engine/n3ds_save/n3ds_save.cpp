#include <n3ds_save.h>

#include <ds_save.h>

#include <algorithm>
#include <cstring>

namespace engine::n3ds {

namespace {

constexpr size_t kList = 0x200, kEntries = 0x14;
constexpr uint32_t kMark = 0x42454546;
constexpr int kSigned = 36;

constexpr const char* kChecks = "The save's own checks don't all fit, so nothing is put into it. Start the game with this save, save there once, export it again and choose the new file.";
constexpr const char* kDamaged = "A Pokemon in this save's PC boxes is damaged, so nothing is put into it.";
constexpr const char* kFull = "There is no free place in the PC boxes the game has opened. Make room in the 3DS game first.";
constexpr const char* kSignedSave = "This is a Generation 7 save. Pokemon can come from it, but none can be sent to it: these games sign their save with a secret key that this program does not have.";
constexpr const char* kWrong = "the changed copy of the 3DS save did not pass the program's own check";

struct Layout {
  Game game;
  size_t size;
  int blocks;
  int trainer, party, boxes;
  size_t trainerLength, name, region, country, consoleRegion, language;
  int boxCount;
};
constexpr Layout kLayouts[4] = {
    {Game::XY, 0x65600, 55, 17, 18, 53, 0x170, 0x48, 0x26, 0x27, 0x2C, 0x2D, 31},
    {Game::OmegaRubyAlphaSapphire, 0x76000, 58, 17, 18, 56, 0x170, 0x48, 0x26, 0x27, 0x2C, 0x2D, 31},
    {Game::SunMoon, 0x6BE00, 37, 3, 4, 14, 0xC0, 0x38, 0x2E, 0x2F, 0x34, 0x35, 32},
    {Game::UltraSunUltraMoon, 0x6CC00, 39, 3, 4, 14, 0xC0, 0x38, 0x2E, 0x2F, 0x34, 0x35, 32},
};
constexpr size_t kPartyLength = 0x61C, kPartyCount = 0x618;

uint16_t R16(const std::vector<uint8_t>& f, size_t at) { return static_cast<uint16_t>(f[at] | f[at + 1] << 8); }
uint32_t R32(const std::vector<uint8_t>& f, size_t at) { return static_cast<uint32_t>(R16(f, at)) | static_cast<uint32_t>(R16(f, at + 2)) << 16; }
void Put16(std::vector<uint8_t>& f, size_t at, uint16_t v) {
  f[at] = static_cast<uint8_t>(v);
  f[at + 1] = static_cast<uint8_t>(v >> 8);
}
void Put32(std::vector<uint8_t>& f, size_t at, uint32_t v) {
  Put16(f, at, static_cast<uint16_t>(v));
  Put16(f, at + 2, static_cast<uint16_t>(v >> 16));
}

uint16_t Crc7(const uint8_t* data, size_t size) {
  uint16_t crc = 0xFFFF;
  for (size_t i = 0; i < size; i++) {
    crc ^= data[i];
    for (int k = 0; k < 8; k++) crc = static_cast<uint16_t>((crc & 1) ? (crc >> 1) ^ 0xA001 : crc >> 1);
  }
  return static_cast<uint16_t>(~crc);
}

struct Block {
  size_t at = 0, length = 0, crcAt = 0;
};
struct Map {
  const Layout* lay = nullptr;
  std::vector<Block> blocks;
  size_t Boxes() const { return blocks[static_cast<size_t>(lay->boxes)].at; }
  size_t At(int box, int index) const { return Boxes() + static_cast<size_t>(box * 30 + index) * kBoxMonSize; }
};

uint16_t CrcOf(const std::vector<uint8_t>& f, const Map& m, size_t block) {
  const Block& b = m.blocks[block];
  return GenerationOf(m.lay->game) == 6 ? engine::ds::Crc16(f.data() + b.at, b.length) : Crc7(f.data() + b.at, b.length);
}
bool BlockOk(const std::vector<uint8_t>& f, const Map& m, size_t block) { return R16(f, m.blocks[block].crcAt) == CrcOf(f, m, block); }

const Layout* LayoutOf(size_t size) {
  for (const Layout& l : kLayouts) {
    if (l.size == size) return &l;
  }
  return nullptr;
}

bool MapOf(const std::vector<uint8_t>& f, Map& out) {
  out = Map{};
  out.lay = LayoutOf(f.size());
  if (out.lay == nullptr) return false;
  const size_t list = f.size() - kList;
  if (R32(f, list + 0x10) != kMark) return false;
  size_t at = 0;
  for (int i = 0; i < out.lay->blocks; i++) {
    const size_t e = list + kEntries + static_cast<size_t>(i) * 8;
    const size_t length = R32(f, e);
    if (R16(f, e + 4) != i || length == 0 || length > list - at) return false;
    out.blocks.push_back({at, length, e + 6});
    at += (length + 0x1FF) / 0x200 * 0x200;
    if (at > list) return false;
  }
  const auto is = [&](int number, size_t length) { return out.blocks[static_cast<size_t>(number)].length == length; };
  return at == list && is(out.lay->trainer, out.lay->trainerLength) && is(out.lay->party, kPartyLength) &&
         is(out.lay->boxes, static_cast<size_t>(out.lay->boxCount) * 30 * kBoxMonSize);
}

bool AllChecks(const std::vector<uint8_t>& f, const Map& m) {
  for (size_t i = 0; i < m.blocks.size(); i++) {
    if (GenerationOf(m.lay->game) == 7 && i == static_cast<size_t>(kSigned)) continue;
    if (!BlockOk(f, m, i)) return false;
  }
  return true;
}

bool Writable(const std::vector<uint8_t>& f, Map& m, std::string& error) {
  if (!MapOf(f, m) || !AllChecks(f, m)) {
    error = kChecks;
    return false;
  }
  if (!CanWrite(m.lay->game)) {
    error = kSignedSave;
    return false;
  }
  for (int i = 0; i < m.lay->boxCount * 30; i++) {
    const uint8_t* rec = f.data() + m.At(0, i);
    if (IsBlank(rec)) continue;
    const Mon mon = Decrypt(rec, kBoxMonSize);
    if (!mon.checksumOk || mon.Species() == 0) {
      error = kDamaged;
      return false;
    }
  }
  return true;
}

bool Free(const std::vector<uint8_t>& f, const Map& m, Place& out) {
  int open = 6;
  for (int i = 0; i < m.lay->boxCount * 30; i++) {
    if (!IsBlank(f.data() + m.At(0, i))) open = std::max(open, i / 30 + 1);
  }
  for (int i = 0; i < open * 30; i++) {
    if (IsBlank(f.data() + m.At(0, i))) {
      out = {i / 30, i % 30};
      return true;
    }
  }
  return false;
}

}

const char* GameName(Game g) {
  switch (g) {
  case Game::XY: return "X / Y";
  case Game::OmegaRubyAlphaSapphire: return "Omega Ruby / Alpha Sapphire";
  case Game::SunMoon: return "Sun / Moon";
  case Game::UltraSunUltraMoon: return "Ultra Sun / Ultra Moon";
  default: return "";
  }
}
int GenerationOf(Game g) { return g == Game::Unknown ? 0 : g == Game::XY || g == Game::OmegaRubyAlphaSapphire ? 6 : 7; }
bool CanWrite(Game g) { return GenerationOf(g) == 6; }
bool IsSaveSize(size_t bytes) { return LayoutOf(bytes) != nullptr; }

bool ReadSave(const std::vector<uint8_t>& f, Save& out, std::string& error) {
  out = Save{};
  Map m;
  if (!MapOf(f, m)) {
    error = "This file has the size of a 3DS Pokemon save, but it is not a plain one or it is damaged: its list of blocks doesn't add up. Export the save again with a save manager (Checkpoint, JKSM) and choose the file \"main\".";
    return false;
  }
  const Layout& lay = *m.lay;
  out.game = lay.game;
  out.generation = GenerationOf(lay.game);
  out.boxCount = lay.boxCount;
  out.blocksChecked = AllChecks(f, m);
  const uint8_t* t = f.data() + m.blocks[static_cast<size_t>(lay.trainer)].at;
  out.trainer = {ReadText(t + lay.name, kNameLetters), t[4], t[5], t[lay.region], t[lay.country], t[lay.consoleRegion], t[lay.language]};
  const size_t party = m.blocks[static_cast<size_t>(lay.party)].at;
  for (int i = 0; i < 6 && i < f[party + kPartyCount]; i++) {
    const uint8_t* rec = f.data() + party + static_cast<size_t>(i) * kPartyMonSize;
    if (!IsBlank(rec)) out.mons.push_back({Decrypt(rec, kPartyMonSize), -1, i});
  }
  for (int i = 0; i < lay.boxCount * 30; i++) {
    const uint8_t* rec = f.data() + m.At(0, i);
    if (!IsBlank(rec)) out.mons.push_back({Decrypt(rec, kBoxMonSize), i / 30, i % 30});
  }
  if (!out.blocksChecked) out.notes.push_back("The save's own block checks don't fit; every Pokemon was checked on its own.");
  return true;
}

const char* WhatElse(const std::vector<uint8_t>& f) {
  const auto is = [&](size_t at, const char* letters) { return f.size() >= at + 4 && std::memcmp(f.data() + at, letters, 4) == 0; };
  if (is(0x100, "NCSD") || is(0x100, "NCCH")) return "This is a dump of the 3DS game itself, not a save. Export the save with a save manager (Checkpoint, JKSM) and choose the file \"main\".";
  if (is(0x100, "DISA") || is(0x100, "DIFF")) return "This is the 3DS's closed save container, not the save inside it. Export the save with a save manager (Checkpoint, JKSM) and choose the file \"main\".";
  if (f.size() == 0xACA48) return "This is Pokemon Bank's storage, not a game's save. Move the Pokemon into a 3DS game first, export that game's save and choose the file \"main\".";
  if ((f.size() >= 0xE9828 && f.size() <= 0xF0000) || (f.size() > 0x100000 && f.size() < 0x600000)) {
    return "This is not a DS or 3DS save. If it comes from a Nintendo Switch game or Pokemon HOME: those can't be read here, only the saves of the DS games and of X, Y, Omega Ruby, Alpha Sapphire, Sun, Moon, Ultra Sun and Ultra Moon.";
  }
  if (f.size() == 0x100000 || f.size() == 0x20000) {
    return "This is no plain DS or 3DS save. A backup made straight from a 3DS cartridge is encrypted and can't be read: export the save with a save manager (Checkpoint, JKSM) and choose the file \"main\". Saves of Switch games don't work.";
  }
  return nullptr;
}

bool FindPlace(const std::vector<uint8_t>& file, Place& place, std::string& error) {
  Map m;
  if (!Writable(file, m, error)) return false;
  if (!Free(file, m, place)) {
    error = kFull;
    return false;
  }
  return true;
}

bool AddToBoxes(const std::vector<uint8_t>& file, const Mon& mon, std::vector<uint8_t>& out, Place& place, std::string& error) {
  if (!FindPlace(file, place, error)) return false;
  Map m;
  MapOf(file, m);
  std::vector<uint8_t> f = file;
  Encrypt(mon, f.data() + m.At(place.box, place.index), kBoxMonSize);
  const size_t boxes = static_cast<size_t>(m.lay->boxes);
  Put16(f, m.blocks[boxes].crcAt, CrcOf(f, m, boxes));
  if (!CheckAdded(file, f, mon, place, error)) return false;
  out = std::move(f);
  return true;
}

bool CheckAdded(const std::vector<uint8_t>& before, const std::vector<uint8_t>& after, const Mon& mon, const Place& place, std::string& error) {
  error = kWrong;
  Map a, b;
  std::string why;
  if (before.size() != after.size() || !Writable(before, a, why) || !Writable(after, b, why)) return false;
  if (place.box < 0 || place.box >= a.lay->boxCount || place.index < 0 || place.index >= 30) return false;
  const size_t at = a.At(place.box, place.index), crc = a.blocks[static_cast<size_t>(a.lay->boxes)].crcAt;
  uint8_t stored[kBoxMonSize];
  Encrypt(mon, stored, kBoxMonSize);
  if (!IsBlank(before.data() + at) || std::memcmp(after.data() + at, stored, kBoxMonSize) != 0) return false;
  for (size_t i = 0; i < before.size(); i++) {
    const bool may = (i >= at && i < at + kBoxMonSize) || i == crc || i == crc + 1;
    if (!may && before[i] != after[i]) return false;
  }
  Save was, is;
  if (!ReadSave(before, was, why) || !ReadSave(after, is, why) || is.mons.size() != was.mons.size() + 1) return false;
  const bool found = std::any_of(is.mons.begin(), is.mons.end(), [&](const SaveMon& s) {
    return s.box == place.box && s.index == place.index && s.mon.checksumOk && s.mon.EncryptionConstant() == mon.EncryptionConstant() &&
           std::memcmp(s.mon.b.data() + 8, mon.b.data() + 8, kBoxMonSize - 8) == 0;
  });
  if (!found) return false;
  error.clear();
  return true;
}

namespace {
const std::vector<uint32_t>& Lengths(Game g) {
  static const std::vector<uint32_t> xy = {
      0x2C8, 0xB88, 0x2C, 0x38, 0x150, 4, 8, 0x1C0, 0xBE, 0x24, 0x2100, 0x140, 0x440, 0x574, 0x4E28, 0x4E28, 0x4E28, 0x170, 0x61C, 0x504, 0x6A0, 0x644, 0x104, 4, 0x420, 0x64, 0x3F0, 0x70C,
      0x180, 4, 0xC, 0x48, 0x54, 0x644, 0x5C8, 0x2F8, 0x1B40, 0x1F4, 0x1F0, 0x216, 0x390, 0x1A90, 0x308, 0x618, 0x25C, 0x834, 0x318, 0x7D0, 0xC48, 0x78, 0x200, 0xC84, 0x628, 0x34AD0, 0xE058};
  static const std::vector<uint32_t> oras = {
      0x2C8, 0xB90, 0x2C, 0x38, 0x150, 4, 8, 0x1C0, 0xBE, 0x24, 0x2100, 0x130, 0x440, 0x574, 0x4E28, 0x4E28, 0x4E28, 0x170, 0x61C, 0x504, 0x11CC, 0x644, 0x104, 4, 0x420, 0x64, 0x3F0, 0x70C, 0x180,
      4, 0xC, 0x48, 0x54, 0x644, 0x5C8, 0x2F8, 0x1B40, 0x1F4, 0x3E0, 0x216, 0x640, 0x1A90, 0x400, 0x618, 0x25C, 0x834, 0x318, 0x7D0, 0xC48, 0x78, 0x200, 0xC84, 0x628, 0x400, 0x7AD0, 0x78B0, 0x34AD0, 0xE058};
  static const std::vector<uint32_t> sm = {
      0xDE0, 0x7C, 0x14, 0xC0, 0x61C, 0xE00, 0xF78, 0x228, 0x104, 0x200, 0x20, 4, 0x58, 0x5E6, 0x36600, 0x572C, 8, 0x1080, 0x1A08, 0x6408, 0x6408, 0x3998, 0x100, 0x100, 0x10528, 0x204, 0xB60,
      0x3F50, 0x358, 0x728, 0x200, 0x718, 0x1FC, 0x200, 0x120, 0x1C8, 0x200};
  static const std::vector<uint32_t> usum = {
      0xE28, 0x7C, 0x14, 0xC0, 0x61C, 0xE00, 0xF78, 0x228, 0x34C, 0x200, 0x20, 4, 0x58, 0x5E6, 0x36600, 0x572C, 8, 0x1218, 0x1A08, 0x6408, 0x6408, 0x3998, 0x100, 0x100, 0x10528, 0x204, 0xB60,
      0x3F50, 0x358, 0x728, 0x200, 0x718, 0x1FC, 0x200, 0x120, 0x1C8, 0x200, 0x39C, 0x400};
  return g == Game::OmegaRubyAlphaSapphire ? oras : g == Game::SunMoon ? sm : g == Game::UltraSunUltraMoon ? usum : xy;
}
}

std::vector<uint8_t> BuildSave(const BuildOptions& o) {
  const Layout* lay = &kLayouts[0];
  for (const Layout& l : kLayouts) {
    if (l.game == o.game) lay = &l;
  }
  std::vector<uint8_t> f(lay->size, 0);
  uint32_t seed = 99;
  for (uint8_t& v : f) {
    seed = seed * 1664525u + 1013904223u;
    v = static_cast<uint8_t>(seed >> 24);
  }
  const size_t list = lay->size - kList;
  Put32(f, list + 0x10, kMark);
  size_t at = 0, number = 0;
  Map m;
  m.lay = lay;
  for (uint32_t length : Lengths(o.game)) {
    const size_t e = list + kEntries + number * 8;
    Put32(f, e, length);
    Put16(f, e + 4, static_cast<uint16_t>(number++));
    m.blocks.push_back({at, length, e + 6});
    at += (length + 0x1FFu) / 0x200 * 0x200;
  }
  uint8_t* t = f.data() + m.blocks[static_cast<size_t>(lay->trainer)].at;
  t[4] = o.trainer.game;
  t[5] = o.trainer.gender;
  t[lay->region] = o.trainer.region;
  t[lay->country] = o.trainer.country;
  t[lay->consoleRegion] = o.trainer.consoleRegion;
  t[lay->language] = o.trainer.language;
  WriteText(t + lay->name, kNameLetters, o.trainer.name);
  const size_t party = m.blocks[static_cast<size_t>(lay->party)].at;
  for (size_t i = 0; i < 6; i++) Encrypt(i < o.party.size() ? o.party[i] : Mon{}, f.data() + party + i * kPartyMonSize, kPartyMonSize);
  f[party + kPartyCount] = static_cast<uint8_t>(std::min<size_t>(o.party.size(), 6));
  for (int i = 0; i < lay->boxCount * 30; i++) Encrypt(Mon{}, f.data() + m.At(0, i), kBoxMonSize);
  for (const auto& [place, mon] : o.boxes) Encrypt(mon, f.data() + m.At(0, place), kBoxMonSize);
  for (size_t i = 0; i < m.blocks.size(); i++) Put16(f, m.blocks[i].crcAt, CrcOf(f, m, i));
  if (o.damageBlock >= 0) f[m.blocks[static_cast<size_t>(o.damageBlock)].at] ^= 0x5A;
  return f;
}

}
