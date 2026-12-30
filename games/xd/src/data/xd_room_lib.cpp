#include "xd_room_lib.h"

#include <gs_formats.h>

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <memory>
#include <set>

namespace xd::rooms {

RoomBindings& SavedRoomBindings() {
  static RoomBindings bindings;
  return bindings;
}

namespace {
std::vector<std::pair<std::string, std::string>> sRoomHashes;
}
void NoteRoomHash(const std::string& room, const std::string& sha1) {
  for (auto& p : sRoomHashes) if (p.first == room) { p.second = sha1; return; }
  sRoomHashes.emplace_back(room, sha1);
}
const std::vector<std::pair<std::string, std::string>>& RoomHashes() { return sRoomHashes; }

namespace {
std::vector<uint32_t> sEffectsFloors;
}
void ClearEffectsFloors() { sEffectsFloors.clear(); }
void NoteEffectsFloor(uint32_t floor) {
  if (!IsEffectsFloor(floor)) sEffectsFloors.push_back(floor);
}
bool IsEffectsFloor(uint32_t floor) { return std::find(sEffectsFloors.begin(), sEffectsFloors.end(), floor) != sEffectsFloors.end(); }
bool AnyEffectsFloor() { return !sEffectsFloors.empty(); }

namespace {
SizeMeasure sSizeMeasure;
}
void SetSizeMeasure(SizeMeasure measure) { sSizeMeasure = std::move(measure); }

namespace er = engine::rooms;

namespace {
std::string Lower(std::string s) {
  for (char& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
  return s;
}
}

bool ListArchive(const std::vector<uint8_t>& archive, FloorArchive& out) {
  FsysArchive f{};
  if (!Fsys_Open(archive.data(), archive.size(), &f)) return false;
  out.entries.clear();
  out.map = out.collision = -1;
  out.unpackedBytes = 0;
  for (uint32_t i = 0; i < f.count; i++) {
    FsysEntry e;
    if (!Fsys_Entry(&f, i, &e)) return false;
    Entry en;
    en.index = i, en.type = e.type, en.size = e.size, en.name = e.fullName[0] != 0 ? e.fullName : (e.name != nullptr ? e.name : "");
    if (e.type == uint32_t(kTypeMap) && out.map < 0) out.map = int(out.entries.size());
    if (e.type == uint32_t(kTypeCollision) && out.collision < 0) out.collision = int(out.entries.size());
    out.unpackedBytes += e.size;
    out.entries.push_back(std::move(en));
  }
  return true;
}

bool ExtractEntry(const std::vector<uint8_t>& archive, uint32_t index, std::vector<uint8_t>& out) {
  FsysArchive f{};
  if (!Fsys_Open(archive.data(), archive.size(), &f) || index >= f.count) return false;
  uint32_t n = 0;
  uint8_t* p = Fsys_Extract(&f, index, &n);
  if (p == nullptr) return false;
  out.assign(p, p + n);
  std::free(p);
  return true;
}

std::string FindArchiveFile(const std::vector<std::string>& files, const std::string& name) {
  const std::string want = Lower(name) + ".fsys";
  for (const std::string& f : files) {
    const size_t slash = f.find_last_of("/\\");
    if (Lower(slash == std::string::npos ? f : f.substr(slash + 1)) == want) return f;
  }
  return "";
}

namespace {
constexpr uint64_t kMaxFsysBytes = std::numeric_limits<uint32_t>::max();

uint32_t ReadFsysWord(const uint8_t* p) {
  return uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3];
}

struct ParticleEntryIds {
  std::set<uint16_t> used;
  uint32_t preferred = 0x7D00;
  uint32_t fallback = 0x7CFF;

  uint16_t Next() {
    while (preferred < kFirstRoomTextEntryId && used.count(uint16_t(preferred))) ++preferred;
    if (preferred < kFirstRoomTextEntryId) return uint16_t(preferred++);
    while (fallback != 0 && used.count(uint16_t(fallback))) --fallback;
    return fallback != 0 ? uint16_t(fallback--) : 0;
  }
};

bool ReadParticleArchive(const std::vector<uint8_t>& archive, FsysArchive& f,
                         ParticleEntryIds& ids, int& lastLinked, std::string& problem) {
  if (archive.size() < 0x60 || archive.size() > kMaxFsysBytes ||
      uint64_t(ReadFsysWord(archive.data() + 0x18)) + 4 > archive.size() ||
      !Fsys_Open(archive.data(), archive.size(), &f)) {
    problem = "the room's archive could not be read to add its particle banks";
    return false;
  }
  const uint64_t headerBytes = ReadFsysWord(archive.data() + 0x1C);
  if (headerBytes < 0x60 || headerBytes > archive.size() ||
      uint64_t(f.entryTable) + 4ull * f.count > headerBytes || f.count == 0) {
    problem = "the room's archive has an invalid entry table";
    return false;
  }
  for (uint32_t i = 0; i < f.count; ++i) {
    FsysEntry e;
    const uint64_t offset = ReadFsysWord(archive.data() + f.entryTable + 4ull * i);
    if (offset + 0x28 > headerBytes || !Fsys_Entry(&f, i, &e) ||
        e.offset < headerBytes || uint64_t(e.offset) + (e.packed ? e.packedSize : e.size) > archive.size()) {
      problem = "the room's archive contains an unreadable entry";
      return false;
    }
    ids.used.insert(e.id);
    if (e.type == uint32_t(kTypeParticles)) lastLinked = int(i);
  }
  return true;
}

bool CheckParticleEntrySize(uint64_t& archiveBytes, uint64_t bankBytes, uint64_t entryCount,
                            std::string& problem) {
  if (bankBytes == 0 || bankBytes > std::numeric_limits<int32_t>::max() ||
      bankBytes > std::numeric_limits<size_t>::max() / sizeof(int32_t)) {
    problem = "the room's particle bank has an invalid size";
    return false;
  }
  const uint64_t packedBytes = 17 + bankBytes + bankBytes / 8;
  const uint64_t headerGrowth = entryCount * 4 + 0x70 + sizeof("modptcl65535") + 3 + 3 + 31;
  archiveBytes += headerGrowth + packedBytes + 2 * 31;
  if (archiveBytes > kMaxFsysBytes) {
    problem = "the room's particle banks would exceed the FSYS archive's 32-bit size";
    return false;
  }
  return true;
}
}

bool AddParticleEntry(std::vector<uint8_t>& archive, BuiltRoom& room, std::string& problem) {
  room.particleResources.clear();
  if (room.out.particleGroups.empty() && room.out.particleBank.empty()) return true;
  FsysArchive f{};
  ParticleEntryIds ids;
  int lastLinked = -1;
  if (!ReadParticleArchive(archive, f, ids, lastLinked, problem)) return false;
  uint64_t projectedBytes = archive.size();

  if (room.out.particleGroups.empty()) {
    const auto& bank = room.out.particleBank;
    if (!CheckParticleEntrySize(projectedBytes, bank.size(), uint64_t(f.count) + 1, problem)) return false;
    size_t size = 0;
    uint8_t* result = nullptr;
    if (lastLinked >= 0) {
      const FsysReplacement replacement{uint32_t(lastLinked), bank.data(), uint32_t(bank.size())};
      result = Fsys_Rebuild(archive.data(), archive.size(), &replacement, 1, &size);
    } else {
      const uint16_t id = ids.Next();
      if (id == 0) {
        problem = "the room's archive has no free entry ID for its particle file";
        return false;
      }
      result = Fsys_AddEntry(archive.data(), archive.size(), id, kTypeParticles, "modptcl",
                             bank.data(), uint32_t(bank.size()), true, &size);
    }
    const std::unique_ptr<uint8_t, decltype(&std::free)> built(result, &std::free);
    if (!built) {
      problem = "the room's archive could not be given its particle file";
      return false;
    }
    archive.assign(built.get(), built.get() + size);
    return true;
  }

  std::vector<uint32_t> resources;
  for (const er::RoomParticleGroup& group : room.out.particleGroups) {
    const uint16_t id = ids.Next();
    if (id == 0) {
      problem = "the room's archive has no free entry ID for a particle bank";
      return false;
    }
    if (!CheckParticleEntrySize(projectedBytes, group.bytes.size(),
                                uint64_t(f.count) + resources.size() + 1, problem)) return false;
    resources.push_back((uint32_t(id) << 16) | (uint32_t(kTypeUnlinkedParticles) << 9));
  }

  size_t size = archive.size();
  std::unique_ptr<uint8_t, decltype(&std::free)> built(nullptr, &std::free);
  for (size_t i = 0; i < resources.size(); ++i) {
    const uint16_t id = uint16_t(resources[i] >> 16);
    const std::string name = "modptcl" + std::to_string(id);
    const auto& bytes = room.out.particleGroups[i].bytes;
    size_t nextSize = 0;
    uint8_t* next = Fsys_AddEntry(built ? built.get() : archive.data(), size, id, kTypeUnlinkedParticles,
                                  name.c_str(), bytes.data(), uint32_t(bytes.size()), true, &nextSize);
    if (next == nullptr) {
      problem = "the room's archive could not be given its particle banks";
      return false;
    }
    built.reset(next);
    size = nextSize;
  }
  archive.assign(built.get(), built.get() + size);
  room.particleResources = std::move(resources);
  return true;
}

bool BuildRoom(const std::string& json, const std::string& baseOverride, const ReadFile& read, const std::vector<std::string>& discFiles, BuiltRoom& out, const ReadPart& readPart) {
  out = BuiltRoom{};
  if (!er::ParseRecipe(json, out.recipe, out.problems)) return false;
  const std::string baseName = baseOverride.empty() ? out.recipe.base : baseOverride;
  const auto archiveOf = [&](const std::string& name, std::vector<uint8_t>& bytes, FloorArchive& fa) {
    const std::string file = FindArchiveFile(discFiles, name);
    return !file.empty() && read(file, bytes) && ListArchive(bytes, fa) && (fa.file = file, true);
  };
  if (!archiveOf(baseName, out.baseArchive, out.base)) {
    out.problems.push_back("room \"" + out.recipe.name + "\": the base room \"" + baseName + "\" is not an archive of the disc");
    return false;
  }
  if (out.base.map < 0) {
    out.problems.push_back("room \"" + out.recipe.name + "\": the base room " + baseName + " has no map entry (it is not a floor)");
    return false;
  }
  const bool hasCollision = out.base.collision >= 0;
  er::RoomInputs in;
  in.previewAllEffects = std::getenv("XD_EDITOR_VIEW") && std::getenv("XD_EDITOR_DESIGN");
  if (!ExtractEntry(out.baseArchive, out.base.entries[size_t(out.base.map)].index, in.map) ||
      (hasCollision && !ExtractEntry(out.baseArchive, out.base.entries[size_t(out.base.collision)].index, in.collision))) {
    out.problems.push_back("room \"" + out.recipe.name + "\": the base room's map or collision could not be unpacked");
    return false;
  }
  in.sourceMap = [&](const std::string& name, std::vector<uint8_t>& map) {
    std::vector<uint8_t> bytes;
    FloorArchive fa;
    return archiveOf(name, bytes, fa) && fa.map >= 0 && ExtractEntry(bytes, fa.entries[size_t(fa.map)].index, map);
  };
  const auto particleFilesOf = [](const std::vector<uint8_t>& bytes, const FloorArchive& fa, std::vector<er::RoomInputs::NamedFile>& files) {
    for (const Entry& e : fa.entries) {
      if (e.type != uint32_t(kTypeParticles)) continue;
      std::vector<uint8_t> b;
      if (!ExtractEntry(bytes, e.index, b)) return false;
      std::string name = e.name;
      const size_t dot = name.find('.');
      if (dot != std::string::npos && dot > 0) name.resize(dot);
      files.emplace_back(name, std::move(b));
    }
    return true;
  };
  in.particleFiles = [&](const std::string& name, std::vector<er::RoomInputs::NamedFile>& files) {
    std::vector<uint8_t> bytes;
    FloorArchive fa;
    return archiveOf(name, bytes, fa) && particleFilesOf(bytes, fa, files);
  };
  if (!out.recipe.effects.empty()) particleFilesOf(out.baseArchive, out.base, in.baseParticleFiles);
  in.readPart = readPart;
  in.hashOf = [](const std::vector<uint8_t>& b) { return er::RoomSha1(b.data(), b.size()); };
  std::string measuredNote;
  if (kLargestFloorArchiveBytes != 0) {
    in.maxArchiveBytes = kLargestFloorArchiveBytes;
    in.baseArchiveBytes = out.base.unpackedBytes - out.base.entries[size_t(out.base.map)].size - (hasCollision ? out.base.entries[size_t(out.base.collision)].size : 0);
    std::vector<uint8_t> other;
    FloorArchive ofa;
    if (sSizeMeasure && sSizeMeasure(out.base.file, out.baseArchive, other) && ListArchive(other, ofa) && ofa.map >= 0) {
      const uint32_t rest = ofa.unpackedBytes - ofa.entries[size_t(ofa.map)].size - (ofa.collision >= 0 ? ofa.entries[size_t(ofa.collision)].size : 0);
      measuredNote = "the room's size is measured on the USA disc's " + out.base.file + " (" + std::to_string(rest) + " bytes besides map and collision; the copy read has " +
                     std::to_string(in.baseArchiveBytes) + ")";
      in.baseArchiveBytes = rest;
      out.sizeMeasuredElsewhere = true;
    }
    out.sizeBaseBytes = in.baseArchiveBytes;
  }
  if (!er::ApplyRecipe(out.recipe, in, out.out, out.problems)) {
    if (!measuredNote.empty()) out.problems.push_back("(" + measuredNote + ")");
    return false;
  }
  if (in.maxArchiveBytes != 0) {
    out.sizeTotalBytes = uint64_t(in.baseArchiveBytes) + out.out.map.size() + out.out.collision.size() + out.out.particleBank.size();
    for (const er::RoomParticleGroup& group : out.out.particleGroups) out.sizeTotalBytes += group.bytes.size();
  }
  if (!measuredNote.empty()) out.out.report.push_back(measuredNote);
  out.report = out.out.report;
  const FsysReplacement list[2] = {{out.base.entries[size_t(out.base.map)].index, out.out.map.data(), uint32_t(out.out.map.size())},
                                   {hasCollision ? out.base.entries[size_t(out.base.collision)].index : 0u, out.out.collision.data(), uint32_t(out.out.collision.size())}};
  size_t size = 0;
  uint8_t* built = Fsys_Rebuild(out.baseArchive.data(), out.baseArchive.size(), list, hasCollision ? 2 : 1, &size);
  if (built == nullptr) {
    out.problems.push_back("room \"" + out.recipe.name + "\": the archive could not be made");
    return false;
  }
  out.archive.assign(built, built + size);
  std::free(built);
  std::string problem;
  if (!AddParticleEntry(out.archive, out, problem)) {
    out.problems.push_back("room \"" + out.recipe.name + "\": " + problem);
    return false;
  }
  out.ok = true;
  return true;
}

}
