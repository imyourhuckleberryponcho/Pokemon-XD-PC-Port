#include <ds_write.h>

#include "ds_layout.h"

#include <algorithm>
#include <cstring>

namespace engine::ds {

using namespace detail;

namespace {

constexpr const char* kChecks = "The save's own checks don't all fit, so nothing is put into it. Start the DS game with this save, save there once, and choose the file again.";
constexpr const char* kDamaged = "A Pokemon in this save's PC boxes is damaged, so nothing is put into it.";
constexpr const char* kFull = "There is no free place in the PC boxes the DS game has opened. Make room in the DS game first.";
constexpr const char* kWrong = "the changed copy of the DS save did not pass the program's own check";

struct BoxCopy {
  size_t at = 0, stride = 0;
  int copy = 0;
};

struct Boxes {
  int count = 0;
  bool opensOneByOne = false;
  std::vector<BoxCopy> copies;
  Gen4Map g4;
  Gen5Map g5;
  int generation = 0;
};

size_t At(const BoxCopy& c, const Place& p) { return c.at + static_cast<size_t>(p.box) * c.stride + static_cast<size_t>(p.index) * kBoxMonSize; }

bool Map(const std::vector<uint8_t>& f, Boxes& out, std::string& error) {
  if (f.size() < kFileSize) {
    error = kChecks;
    return false;
  }
  if (MapGen4(f, out.g4)) {
    if (!out.g4.loads) {
      error = kChecks;
      return false;
    }
    const Gen4Layout& lay = *out.g4.lay;
    out.generation = 4;
    out.count = 18;
    for (int i = 0; i < 2; i++) {
      const int c = i == 0 ? out.g4.useStorage : 1 - out.g4.useStorage;
      if (out.g4.storage[c].ok) out.copies.push_back({static_cast<size_t>(c) * kSecondCopy + lay.storageAt + lay.boxStart, lay.boxStride, c});
    }
  } else if (MapGen5(f, out.g5)) {
    out.generation = 5;
    out.count = 24;
    out.opensOneByOne = true;
    for (int c = 0; c < 2; c++) {
      bool good = out.g5.table[c];
      for (int b = 0; b < 24 && good; b++) good = Gen5BoxOk(f, out.g5, c, b);
      if (good) out.copies.push_back({static_cast<size_t>(c) * out.g5.lay->copyAt + kGen5BoxAt, kGen5BoxStride, c});
      if (c == 0 && !good) {
        error = kChecks;
        return false;
      }
    }
  } else {
    error = kChecks;
    return false;
  }
  for (const BoxCopy& c : out.copies) {
    bool seen = false;
    for (int b = 0; b < out.count; b++) {
      for (int i = 0; i < 30; i++) {
        const uint8_t* rec = f.data() + At(c, {b, i});
        seen = seen || std::any_of(rec, rec + kBoxMonSize, [](uint8_t v) { return v != 0; });
        if (IsBlank(rec)) continue;
        const PlainMon m = Decrypt(rec, kBoxMonSize);
        if (!m.checksumOk || m.Species() == 0) {
          error = kDamaged;
          return false;
        }
      }
    }
    if (!seen) {
      error = kChecks;
      return false;
    }
  }
  return true;
}

bool Free(const std::vector<uint8_t>& f, const Boxes& m, Place& out) {
  for (int b = 0; b < m.count; b++) {
    if (m.opensOneByOne && b >= 8) {
      bool used = false;
      for (int i = 0; i < 30 && !used; i++) used = !IsBlank(f.data() + At(m.copies[0], {b - 1, i}));
      if (!used) return false;
    }
    for (int i = 0; i < 30; i++) {
      if (std::all_of(m.copies.begin(), m.copies.end(), [&](const BoxCopy& c) { return IsBlank(f.data() + At(c, {b, i})); })) {
        out = {b, i};
        return true;
      }
    }
  }
  return false;
}

}

bool FindPlace(const std::vector<uint8_t>& file, Place& place, std::string& error) {
  Boxes m;
  if (!Map(file, m, error)) return false;
  if (!Free(file, m, place)) {
    error = kFull;
    return false;
  }
  return true;
}

bool AddToBoxes(const std::vector<uint8_t>& file, const PlainMon& mon, std::vector<uint8_t>& out, Place& place, std::string& error) {
  Boxes m;
  if (!Map(file, m, error)) return false;
  if (!Free(file, m, place)) {
    error = kFull;
    return false;
  }
  std::vector<uint8_t> f = file;
  for (const BoxCopy& c : m.copies) {
    Encrypt(mon, f.data() + At(c, place), kBoxMonSize);
    if (m.generation == 4) {
      const Block& b = m.g4.storage[c.copy];
      Put16(f, b.crcAt, Crc16(f.data() + b.start, b.footer - b.start));
    } else {
      const Gen5Layout& lay = *m.g5.lay;
      const size_t base = static_cast<size_t>(c.copy) * lay.copyAt, box = c.at + static_cast<size_t>(place.box) * c.stride;
      const uint16_t crc = Crc16(f.data() + box, kGen5BoxBytes);
      Put16(f, box + kGen5BoxCrc, crc);
      Put16(f, base + lay.tableAt + 2 * (static_cast<size_t>(place.box) + 1), crc);
      Put16(f, base + lay.tableCrcAt, Crc16(f.data() + base + lay.tableAt, lay.tableSize));
    }
  }
  if (!CheckAdded(file, f, mon, place, error)) return false;
  out = std::move(f);
  return true;
}

bool CheckAdded(const std::vector<uint8_t>& before, const std::vector<uint8_t>& after, const PlainMon& mon, const Place& place, std::string& error) {
  error = kWrong;
  Boxes a, b;
  std::string why;
  if (before.size() != after.size() || !Map(before, a, why) || !Map(after, b, why)) return false;
  if (a.generation != b.generation || a.copies.size() != b.copies.size() || place.box < 0 || place.box >= a.count || place.index < 0 || place.index >= 30) {
    return false;
  }
  uint8_t stored[kBoxMonSize];
  Encrypt(mon, stored, kBoxMonSize);
  std::vector<std::pair<size_t, size_t>> may;
  for (size_t i = 0; i < a.copies.size(); i++) {
    const BoxCopy& c = a.copies[i];
    const size_t at = At(c, place);
    if (b.copies[i].at != c.at || !IsBlank(before.data() + at) || std::memcmp(after.data() + at, stored, kBoxMonSize) != 0) return false;
    may.push_back({at, at + kBoxMonSize});
    if (a.generation == 4) {
      const size_t crc = a.g4.storage[c.copy].crcAt;
      may.push_back({crc, crc + 2});
    } else {
      const Gen5Layout& lay = *a.g5.lay;
      const size_t base = static_cast<size_t>(c.copy) * lay.copyAt, box = static_cast<size_t>(place.box);
      const size_t own = base + kGen5BoxAt + box * kGen5BoxStride + kGen5BoxCrc, list = base + lay.tableAt + 2 * (box + 1), sum = base + lay.tableCrcAt;
      for (const size_t p : {own, list, sum}) may.push_back({p, p + 2});
    }
  }
  std::sort(may.begin(), may.end());
  size_t pos = 0;
  for (const auto& [from, to] : may) {
    if (from < pos || !std::equal(before.begin() + static_cast<std::ptrdiff_t>(pos), before.begin() + static_cast<std::ptrdiff_t>(from),
                                  after.begin() + static_cast<std::ptrdiff_t>(pos))) {
      return false;
    }
    pos = to;
  }
  if (!std::equal(before.begin() + static_cast<std::ptrdiff_t>(pos), before.end(), after.begin() + static_cast<std::ptrdiff_t>(pos))) return false;
  Save was, is;
  if (!ReadSave(before, was, why) || !ReadSave(after, is, why)) return false;
  if (is.game != was.game || is.trainerName != was.trainerName || !is.blocksChecked || is.mons.size() != was.mons.size() + 1) return false;
  size_t k = 0;
  bool found = false;
  for (const SaveMon& sm : is.mons) {
    if (sm.box == place.box && sm.index == place.index) {
      found = sm.mon.checksumOk && std::memcmp(sm.mon.b.data() + 8, mon.b.data() + 8, kBoxMonSize - 8) == 0 && sm.mon.Pid() == mon.Pid();
      continue;
    }
    if (k >= was.mons.size() || sm.where != was.mons[k].where || sm.mon.b != was.mons[k].mon.b) return false;
    k++;
  }
  if (!found) return false;
  error.clear();
  return true;
}

}
