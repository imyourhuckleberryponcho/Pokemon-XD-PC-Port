#include <ds_save.h>

#include "ds_layout.h"

#include <algorithm>
#include <array>
#include <cstring>

namespace engine::ds {

namespace detail {

const Gen4Layout kGen4Layouts[3] = {
    {Game::DiamondPearl, 0xC100, 0xC100, 0x121E0, 0x14, 0x94, 0x64, 4, 0xFF0},
    {Game::Platinum, 0xCF2C, 0xCF2C, 0x121E4, 0x14, 0x9C, 0x68, 4, 0xFF0},
    {Game::HeartGoldSoulSilver, 0xF628, 0xF700, 0x12310, 0x10, 0x94, 0x64, 0, 0x1000},
};

const Gen5Layout kGen5Layouts[2] = {
    {Game::BlackWhite, 0x24000, 0x23F00, 0x8C, 0x23F9A},
    {Game::Black2White2, 0x26000, 0x25F00, 0x94, 0x25FA2},
};

namespace {

Block FindBlock(const std::vector<uint8_t>& f, size_t start, size_t end, size_t footerSize, uint16_t number) {
  Block b;
  b.start = start;
  for (size_t p = end - footerSize; p + 0x400 > end; p -= 4) {
    const size_t tail = p + footerSize;
    if (R32(f, tail - 12) != tail - start) continue;
    const uint32_t mark = R32(f, tail - 8);
    if (mark != 0x20060623 && mark != 0x20070903) continue;
    if (R16(f, tail - 4) != number || R16(f, tail - 2) != Crc16(f.data() + start, p - start)) continue;
    b.ok = true;
    b.footer = p;
    b.crcAt = tail - 2;
    b.save = R32(f, p);
    b.block = footerSize == 0x14 ? R32(f, p + 4) : 0;
    return b;
  }
  return b;
}

int Compare(uint32_t a, uint32_t b) {
  if (a == 0xFFFFFFFFu && b == 0) return -1;
  if (a == 0 && b == 0xFFFFFFFFu) return 1;
  return a > b ? 1 : a < b ? -1 : 0;
}

int Newest(const Block (&b)[2]) {
  if (!b[0].ok || !b[1].ok) return b[0].ok ? 0 : b[1].ok ? 1 : -1;
  const int save = Compare(b[0].save, b[1].save);
  return (save != 0 ? save : Compare(b[0].block, b[1].block)) >= 0 ? 0 : 1;
}

}

bool MapGen4(const std::vector<uint8_t>& f, Gen4Map& out) {
  for (const Gen4Layout& lay : kGen4Layouts) {
    Gen4Map m;
    m.lay = &lay;
    for (size_t c = 0; c < 2; c++) {
      const size_t base = c * kSecondCopy;
      m.general[c] = FindBlock(f, base, base + lay.storageAt, lay.footerSize, 0);
      m.storage[c] = FindBlock(f, base + lay.storageAt, base + lay.storageAt + lay.storageSize, lay.footerSize, 1);
    }
    m.useGeneral = Newest(m.general);
    if (m.useGeneral < 0) continue;
    const Block& g = m.general[m.useGeneral];
    if (lay.footerSize == 0x10) {
      const Block& s = m.storage[m.useGeneral];
      m.loads = s.ok && s.save == g.save;
      m.useStorage = s.ok ? m.useGeneral : Newest(m.storage);
    } else {
      m.useStorage = Newest(m.storage);
      m.loads = m.useStorage >= 0 && m.storage[m.useStorage].save == g.save;
      for (int c = 0; c < 2 && !m.loads && m.useStorage >= 0; c++) {
        if (m.storage[c].ok && m.storage[c].save == g.save) m.useStorage = c;
      }
    }
    out = m;
    return true;
  }
  return false;
}

bool MapGen5(const std::vector<uint8_t>& f, Gen5Map& out) {
  for (const Gen5Layout& lay : kGen5Layouts) {
    Gen5Map m;
    m.lay = &lay;
    bool any = false;
    for (size_t c = 0; c < 2; c++) {
      const size_t base = c * lay.copyAt;
      bool blank = true;
      for (size_t i = 0; i < lay.tableSize && blank; i++) blank = f[base + lay.tableAt + i] == f[base + lay.tableAt];
      m.table[c] = !blank && R16(f, base + lay.tableCrcAt) == Crc16(f.data() + base + lay.tableAt, lay.tableSize);
      m.table[c] = m.table[c] && Gen5BoxOk(f, m, static_cast<int>(c), 0);
      any = any || m.table[c];
    }
    if (any) {
      out = m;
      return true;
    }
  }
  return false;
}

bool Gen5BoxOk(const std::vector<uint8_t>& f, const Gen5Map& m, int copy, int box) {
  const size_t base = static_cast<size_t>(copy) * m.lay->copyAt;
  const size_t at = base + kGen5BoxAt + static_cast<size_t>(box) * kGen5BoxStride;
  const uint16_t crc = Crc16(f.data() + at, kGen5BoxBytes);
  return R16(f, at + kGen5BoxCrc) == crc && R16(f, base + m.lay->tableAt + 2 * (static_cast<size_t>(box) + 1)) == crc;
}

}

using namespace detail;

namespace {

bool GoodSpecies(const PlainMon& m, int generation) {
  const uint16_t s = m.Species();
  return s >= 1 && s <= (generation == 4 ? 493 : 649);
}

bool PartyAt(const std::vector<uint8_t>& f, size_t countAt, size_t limit, int generation, std::vector<PlainMon>& out) {
  const size_t size = generation == 5 ? kPartyMonSizeGen5 : kPartyMonSize;
  if (countAt + 4 > limit) return false;
  const uint32_t n = R32(f, countAt);
  if (n < 1 || n > 6 || countAt + 4 + n * size > limit) return false;
  std::vector<PlainMon> mons;
  for (uint32_t i = 0; i < n; i++) {
    PlainMon m = Decrypt(f.data() + countAt + 4 + i * size, size);
    if (!m.checksumOk || !GoodSpecies(m, generation)) return false;
    mons.push_back(m);
  }
  out = std::move(mons);
  return true;
}

int BoxScore(const std::vector<uint8_t>& f, size_t base, size_t limit, size_t start, size_t stride, int boxes) {
  int score = 0;
  for (int b = 0; b < boxes; b++) {
    for (int s = 0; s < 30; s++) {
      const size_t at = base + start + static_cast<size_t>(b) * stride + static_cast<size_t>(s) * kBoxMonSize;
      if (at + kBoxMonSize > limit) return score;
      if (IsBlank(f.data() + at)) continue;
      const PlainMon m = Decrypt(f.data() + at, kBoxMonSize);
      if (m.checksumOk && m.Species() != 0) score++;
    }
  }
  return score;
}

void AddBoxes(const std::vector<uint8_t>& f, size_t base, size_t limit, size_t start, size_t stride, int boxes, Save& out) {
  out.boxCount = boxes;
  for (int b = 0; b < boxes; b++) {
    for (int s = 0; s < 30; s++) {
      const size_t at = base + start + static_cast<size_t>(b) * stride + static_cast<size_t>(s) * kBoxMonSize;
      if (at + kBoxMonSize > limit) return;
      if (IsBlank(f.data() + at)) continue;
      SaveMon sm;
      sm.mon = Decrypt(f.data() + at, kBoxMonSize);
      sm.box = b;
      sm.index = s;
      sm.where = "Box " + std::to_string(b + 1) + ", place " + std::to_string(s + 1);
      out.mons.push_back(std::move(sm));
    }
  }
}

void AddParty(const std::vector<PlainMon>& party, Save& out) {
  for (size_t i = 0; i < party.size(); i++) {
    SaveMon sm;
    sm.mon = party[i];
    sm.box = -1;
    sm.index = static_cast<int>(i);
    sm.where = "Party " + std::to_string(i + 1);
    out.mons.push_back(std::move(sm));
  }
}

bool ReadGen4(const std::vector<uint8_t>& f, Save& out) {
  Gen4Map m;
  if (!MapGen4(f, m)) return false;
  const Gen4Layout& lay = *m.lay;
  out.game = lay.game;
  out.generation = 4;
  out.blocksChecked = true;
  if (!m.general[1 - m.useGeneral].ok) {
    out.notes.push_back(std::string("One of the two copies of the save failed its check; the other copy (copy ") + (m.useGeneral == 0 ? "1" : "2") + ") was read.");
  }
  const size_t base = static_cast<size_t>(m.useGeneral) * kSecondCopy;
  const size_t genLimit = base + lay.storageAt;
  out.trainerName = ReadText(f.data() + base + lay.trainerName, 7, 4);
  std::vector<PlainMon> party;
  bool have = PartyAt(f, base + lay.partyCount, genLimit, 4, party);
  if (R32(f, base + lay.partyCount) != 0) {
    for (size_t at = base + 0x60; !have && at < base + 0x400; at += 4) have = PartyAt(f, at, genLimit, 4, party);
  }
  AddParty(party, out);
  int stor = m.useStorage;
  if (stor < 0) {
    out.notes.push_back("The box block failed its check in both copies; each Pokemon was checked on its own.");
    out.blocksChecked = false;
    stor = m.useGeneral;
  } else if (!m.loads) {
    out.notes.push_back("The newest boxes and the newest trainer data of this save don't belong together (a save that was interrupted?). Start the DS game with it and save there once.");
  }
  const size_t sbase = static_cast<size_t>(stor) * kSecondCopy + lay.storageAt;
  const size_t slimit = sbase + lay.storageSize;
  const size_t cand[4][2] = {{lay.boxStart, lay.boxStride}, {4, 0xFF0}, {0, 0x1000}, {0x10, 0x1000}};
  size_t bs = cand[0][0], bt = cand[0][1];
  int best = BoxScore(f, sbase, slimit, bs, bt, 18);
  for (int i = 1; i < 4; i++) {
    const int sc = BoxScore(f, sbase, slimit, cand[i][0], cand[i][1], 18);
    if (sc > best) {
      best = sc;
      bs = cand[i][0];
      bt = cand[i][1];
    }
  }
  AddBoxes(f, sbase, slimit, bs, bt, 18, out);
  return true;
}

bool ReadGen5(const std::vector<uint8_t>& f, Save& out) {
  Gen5Map m;
  const bool mapped = MapGen5(f, m);
  std::vector<PlainMon> party;
  bool have = PartyAt(f, kGen5PartyCount, kFileSize, 5, party);
  for (size_t at = 0x18000; !have && at < 0x1A000; at += 4) have = PartyAt(f, at, kFileSize, 5, party);
  const int score = BoxScore(f, 0, 0x19000, kGen5BoxAt, kGen5BoxStride, 24);
  if (!have && score == 0 && !mapped) return false;
  out.generation = 5;
  out.game = Game::Generation5;
  out.trainerName = ReadText(f.data() + kGen5Trainer, 7, 5);
  AddParty(party, out);
  AddBoxes(f, 0, 0x19000, kGen5BoxAt, kGen5BoxStride, 24, out);
  if (mapped) {
    out.game = m.lay->game;
    out.blocksChecked = m.table[0];
    for (int b = 0; b < 24 && out.blocksChecked; b++) out.blocksChecked = Gen5BoxOk(f, m, 0, b);
  } else {
    int counts[4] = {0, 0, 0, 0};
    for (const SaveMon& sm : out.mons) {
      if (!sm.mon.checksumOk) continue;
      const int o = sm.mon.Origin();
      if (o >= 20 && o <= 23) counts[o - 20]++;
    }
    const int first = counts[0] + counts[1], second = counts[2] + counts[3];
    if (first > second) out.game = Game::BlackWhite;
    if (second > first) out.game = Game::Black2White2;
  }
  if (!out.blocksChecked) out.notes.push_back("The save's own block checks don't fit; every Pokemon was checked on its own.");
  return true;
}

}

const char* GameName(Game g) {
  switch (g) {
  case Game::DiamondPearl: return "Diamond / Pearl";
  case Game::Platinum: return "Platinum";
  case Game::HeartGoldSoulSilver: return "HeartGold / SoulSilver";
  case Game::BlackWhite: return "Black / White";
  case Game::Black2White2: return "Black 2 / White 2";
  case Game::Generation5: return "Black / White / Black 2 / White 2";
  default: return "";
  }
}

int GenerationOf(Game g) {
  switch (g) {
  case Game::DiamondPearl:
  case Game::Platinum:
  case Game::HeartGoldSoulSilver: return 4;
  case Game::BlackWhite:
  case Game::Black2White2:
  case Game::Generation5: return 5;
  default: return 0;
  }
}

uint16_t Crc16(const uint8_t* data, size_t size) {
  static uint16_t table[256];
  static bool made = false;
  if (!made) {
    for (int i = 0; i < 256; i++) {
      uint16_t c = static_cast<uint16_t>(i << 8);
      for (int k = 0; k < 8; k++) c = static_cast<uint16_t>((c & 0x8000) ? (c << 1) ^ 0x1021 : c << 1);
      table[i] = c;
    }
    made = true;
  }
  uint16_t crc = 0xFFFF;
  for (size_t i = 0; i < size; i++) crc = static_cast<uint16_t>((crc << 8) ^ table[(crc >> 8) ^ data[i]]);
  return crc;
}

bool ReadSave(const std::vector<uint8_t>& file, Save& out, std::string& error) {
  out = Save{};
  if (file.size() < kFileSize || file.size() > kFileSize + 0x400) {
    error = "This is not a Pokemon DS save: those files are 512 KB (524,288 bytes).";
    return false;
  }
  const std::vector<uint8_t> f(file.begin(), file.begin() + static_cast<std::ptrdiff_t>(kFileSize));
  if (ReadGen4(f, out) || (out = Save{}, ReadGen5(f, out))) return true;
  error = "This file is not a Pokemon Diamond, Pearl, Platinum, HeartGold, SoulSilver, Black, White, Black 2 or White 2 save, "
          "or it is damaged: no part of it passed its check.";
  return false;
}

namespace {

void Noise(std::vector<uint8_t>& f, size_t from, size_t to, uint32_t seed) {
  for (size_t i = from; i < to; i++) {
    seed = seed * 1664525u + 1013904223u;
    f[i] = static_cast<uint8_t>(seed >> 24);
  }
}

void PutBoxes(std::vector<uint8_t>& f, size_t at, size_t stride, int boxes, const std::vector<std::pair<int, PlainMon>>& mons) {
  const PlainMon blank;
  for (int i = 0; i < boxes * 30; i++) {
    Encrypt(blank, f.data() + at + static_cast<size_t>(i / 30) * stride + static_cast<size_t>(i % 30) * kBoxMonSize, kBoxMonSize);
  }
  for (const auto& [place, mon] : mons) {
    Encrypt(mon, f.data() + at + static_cast<size_t>(place / 30) * stride + static_cast<size_t>(place % 30) * kBoxMonSize, kBoxMonSize);
  }
}

void PutFooter(std::vector<uint8_t>& f, size_t start, size_t size, size_t footerSize, uint32_t save, uint32_t block, uint16_t number) {
  const size_t p = start + size - footerSize, tail = start + size;
  Put32(f, p, save);
  if (footerSize == 0x14) Put32(f, p + 4, block);
  Put32(f, tail - 12, static_cast<uint32_t>(size));
  Put32(f, tail - 8, 0x20060623);
  Put16(f, tail - 4, number);
  Put16(f, tail - 2, Crc16(f.data() + start, p - start));
}

std::vector<uint8_t> BuildGen5(const BuildOptions& o) {
  std::vector<uint8_t> f(kFileSize, 0);
  const Gen5Layout& lay = kGen5Layouts[o.game == Game::Black2White2 ? 1 : 0];
  Noise(f, 0, lay.tableAt + 0x100, 77);
  PutBoxes(f, kGen5BoxAt, kGen5BoxStride, 24, o.boxes);
  for (size_t i = 0; i < 6; i++) Encrypt(PlainMon{}, f.data() + kGen5PartyCount + 4 + i * kPartyMonSizeGen5, kPartyMonSizeGen5);
  Put32(f, kGen5PartyCount, static_cast<uint32_t>(o.party.size()));
  for (size_t i = 0; i < o.party.size() && i < 6; i++) {
    Encrypt(o.party[i], f.data() + kGen5PartyCount + 4 + i * kPartyMonSizeGen5, kPartyMonSizeGen5);
  }
  WriteText(f.data() + kGen5Trainer, 8, o.trainerName, 5);
  for (size_t b = 0; b < 24; b++) {
    const size_t at = kGen5BoxAt + b * kGen5BoxStride;
    const uint16_t crc = Crc16(f.data() + at, kGen5BoxBytes);
    Put16(f, at + kGen5BoxCrc, crc);
    Put16(f, lay.tableAt + 2 * (b + 1), crc);
  }
  Put16(f, lay.tableCrcAt, Crc16(f.data() + lay.tableAt, lay.tableSize));
  if (!o.oneCopy) std::copy(f.begin(), f.begin() + static_cast<std::ptrdiff_t>(lay.copyAt), f.begin() + static_cast<std::ptrdiff_t>(lay.copyAt));
  if (o.damageNewestCopy || o.damageBothCopies) f[lay.tableAt + 0x20] ^= 0x5A;
  if (o.damageBothCopies) f[lay.copyAt + lay.tableAt + 0x20] ^= 0x5A;
  return f;
}

}

std::vector<uint8_t> BuildSave(const BuildOptions& o) {
  if (GenerationOf(o.game) == 5) return BuildGen5(o);
  std::vector<uint8_t> f(kFileSize, 0xFF);
  const Gen4Layout* lay = &kGen4Layouts[0];
  for (const Gen4Layout& l : kGen4Layouts) {
    if (l.game == o.game) lay = &l;
  }
  const bool apart = lay->footerSize == 0x14 && o.boxesInOtherCopy;
  for (int c = 0; c < 2; c++) {
    if (o.oneCopy && c == 1) break;
    const size_t base = static_cast<size_t>(c) * kSecondCopy;
    Noise(f, base, base + lay->storageAt + lay->storageSize, 5 + static_cast<uint32_t>(c));
    WriteText(f.data() + base + lay->trainerName, 8, o.trainerName, 4);
    Put32(f, base + lay->partyCount, static_cast<uint32_t>(o.party.size()));
    for (size_t i = 0; i < o.party.size() && i < 6; i++) {
      Encrypt(o.party[i], f.data() + base + lay->partyCount + 4 + i * kPartyMonSize, kPartyMonSize);
    }
    const bool newGeneral = c == 0, newBoxes = apart ? c == 1 : c == 0;
    PutBoxes(f, base + lay->storageAt + lay->boxStart, lay->boxStride, 18, newBoxes || !o.olderBoxesDiffer ? o.boxes : o.olderBoxes);
    PutFooter(f, base, lay->generalSize, lay->footerSize, newGeneral || apart ? o.counter : o.counter - 1, newGeneral ? 9 : 8, 0);
    PutFooter(f, base + lay->storageAt, lay->storageSize, lay->footerSize, newBoxes ? o.counter : o.counter - 1, newBoxes ? 7 : 6, 1);
    if ((newGeneral && o.damageNewestCopy) || o.damageBothCopies) f[base + 0x10] ^= 0x5A;
    if (newBoxes && o.damageNewestBoxes) f[base + lay->storageAt + lay->boxStart + 2] ^= 0x5A;
  }
  return f;
}

}
