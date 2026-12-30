#ifndef XD_ROOM_LIB_H
#define XD_ROOM_LIB_H

#include <room_recipe.h>

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace xd::rooms {

using RoomIds = std::map<std::pair<std::string, std::string>, uint32_t>;
struct RoomBindings { RoomIds floors, groups; };
RoomBindings& SavedRoomBindings();

using ReadFile = std::function<bool(const std::string& file, std::vector<uint8_t>& out)>;
using ReadPart = std::function<bool(const std::string& path, std::vector<uint8_t>& out)>;

constexpr int kTypeMap = 1, kTypeCollision = 3, kTypeScript = 7, kTypeParticles = 10;
constexpr int kTypeUnlinkedParticles = 18;
constexpr uint32_t kFirstRoomTextEntryId = 0x7E00;

struct Entry { uint32_t index = 0, type = 0, size = 0; std::string name; };
struct FloorArchive {
  std::string file;
  std::vector<Entry> entries;
  int map = -1, collision = -1;
  uint32_t unpackedBytes = 0;
};
bool ListArchive(const std::vector<uint8_t>& archive, FloorArchive& out);
bool ExtractEntry(const std::vector<uint8_t>& archive, uint32_t index, std::vector<uint8_t>& out);
std::string FindArchiveFile(const std::vector<std::string>& discFiles, const std::string& archiveName);

struct BuiltRoom {
  bool ok = false;
  std::vector<std::string> problems, report;
  engine::rooms::RoomRecipe recipe;
  FloorArchive base;
  engine::rooms::RoomOutputs out;
  std::vector<uint32_t> particleResources;
  std::vector<uint8_t> baseArchive;
  std::vector<uint8_t> archive;
  uint32_t sizeBaseBytes = 0;
  uint64_t sizeTotalBytes = 0;
  bool sizeMeasuredElsewhere = false;
};
constexpr uint32_t kLargestFloorArchiveBytes = 5059483;

using SizeMeasure = std::function<bool(const std::string& file, const std::vector<uint8_t>& archiveRead, std::vector<uint8_t>& measure)>;
void SetSizeMeasure(SizeMeasure measure);

void NoteRoomHash(const std::string& room, const std::string& sha1);
void ClearEffectsFloors();
void NoteEffectsFloor(uint32_t floor);
bool IsEffectsFloor(uint32_t floor);
bool AnyEffectsFloor();
const std::vector<std::pair<std::string, std::string>>& RoomHashes();

bool AddParticleEntry(std::vector<uint8_t>& archive, BuiltRoom& room, std::string& problem);

bool BuildRoom(const std::string& recipeJson, const std::string& baseOverride, const ReadFile& read, const std::vector<std::string>& discFiles, BuiltRoom& out,
               const ReadPart& readPart = ReadPart());

}

#endif
