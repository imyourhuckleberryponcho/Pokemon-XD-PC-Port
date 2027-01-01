#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>

struct FloorDoor {
  int8_t anims[10];
  int16_t collisionId;
  uint16_t floorID, openFlag, closeFlag;
  uint8_t pad12[2];
  uint32_t resourceId;
};
static_assert(sizeof(FloorDoor) == 0x18);

extern "C" {
int32_t GScolsys2GetObjEnable(int32_t index, bool* enable);
int32_t GScolsys2SetObjEnable(int32_t index, bool enable);
struct FloorModuleInterface;
int32_t GSfloorGetCurrent(void);
uint32_t GSflagGet(uint32_t id);
extern uint32_t* floor_door_list_number;
extern FloorDoor* floor_door_list;
int32_t floorRegisterModule(uint8_t kind, uint32_t id, FloorModuleInterface* module);
}

struct FloorModuleInterface {
  void* slots[7];
  void (*makeStateData)(int mode, void* data, uint32_t size);
  void (*restoreStateData)(int mode, void* data, uint32_t size);
  void* more[2];
};

namespace {
constexpr int kSaveMode = 3;
constexpr int kWalls = 64;
void (*sMake)(int, void*, uint32_t) = nullptr;
void (*sRestore)(int, void*, uint32_t) = nullptr;

bool TestOldSave() {
  static const bool on = [] { const char* v = std::getenv("XD_TEST_OLD_WALL_SAVE"); return v != nullptr && v[0] == '1'; }();
  return on;
}

constexpr int32_t kLabFloor = 0x8C;
void OldLab() {
  const bool late = GSflagGet(1277) >= 1 || (GSflagGet(964) >= 870 && GSflagGet(2228) != 0);
  GScolsys2SetObjEnable(46, !late);
  for (const int i : {24, 12, 3, 13}) GScolsys2SetObjEnable(i, late);
  std::fprintf(stderr, "[walls] CONTINUE: a save from before 0.9.22 in the HQ Lab: its walls set as on entering (open: %s)\n", late ? "46" : "24 12 3 13");
}

void OpenDoors() {
  if (floor_door_list == nullptr || floor_door_list_number == nullptr) return;
  const int32_t floor = GSfloorGetCurrent();
  std::string opened;
  for (uint32_t i = 0; i < *floor_door_list_number; i++) {
    const FloorDoor& d = floor_door_list[i];
    if (d.floorID != floor || d.openFlag == 0 || d.collisionId < 0 || d.collisionId >= kWalls || GSflagGet(d.openFlag) == 0) continue;
    bool on = false;
    if (GScolsys2GetObjEnable(d.collisionId, &on) == 0 && on && GScolsys2SetObjEnable(d.collisionId, false) == 0) opened += " " + std::to_string(d.collisionId);
  }
  if (!opened.empty()) std::fprintf(stderr, "[walls] CONTINUE: the wall of an open door was shut in the save, off now:%s\n", opened.c_str());
}

void Make(int mode, void* data, uint32_t size) {
  sMake(mode, data, size);
  if (mode != kSaveMode || data == nullptr || size < 4 + kWalls * 2) return;
  uint16_t* marks = static_cast<uint16_t*>(data) + 2;
  for (int i = 0; i < kWalls; i++) {
    bool on = true;
    if (TestOldSave()) marks[i] &= static_cast<uint16_t>(~1u);
    else if (GScolsys2GetObjEnable(i, &on) == 0) marks[i] = static_cast<uint16_t>((marks[i] & ~1u) | (on ? 0u : 1u));
  }
}

void Restore(int mode, void* data, uint32_t size) {
  sRestore(mode, data, size);
  if (mode != kSaveMode || data == nullptr || size < 4 + kWalls * 2) return;
  const uint16_t* marks = static_cast<const uint16_t*>(data) + 2;
  std::string off;
  for (int i = 0; i < kWalls; i++) {
    const bool on = (marks[i] & 1) == 0;
    if (GScolsys2SetObjEnable(i, on) == 0 && !on) off += " " + std::to_string(i);
  }
  if (!off.empty()) std::fprintf(stderr, "[walls] CONTINUE: open as saved:%s\n", off.c_str());
  else if (GSfloorGetCurrent() == kLabFloor) OldLab();
  OpenDoors();
}
}

extern "C" int32_t PortXD_ColsysRegister(uint8_t kind, uint32_t id, FloorModuleInterface* module) {
  if (module->makeStateData != &Make) {
    sMake = module->makeStateData;
    sRestore = module->restoreStateData;
    module->makeStateData = &Make;
    module->restoreStateData = &Restore;
  }
  return floorRegisterModule(kind, id, module);
}
