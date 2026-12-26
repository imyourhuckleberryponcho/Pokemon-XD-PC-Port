#include <cstdint>
#include <cstdio>
#include <string>

extern "C" {
int32_t GScolsys2GetObjEnable(int32_t index, bool* enable);
int32_t GScolsys2SetObjEnable(int32_t index, bool enable);
struct FloorModuleInterface;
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

void Make(int mode, void* data, uint32_t size) {
  sMake(mode, data, size);
  if (mode != kSaveMode || data == nullptr || size < 4 + kWalls * 2) return;
  uint16_t* marks = static_cast<uint16_t*>(data) + 2;
  for (int i = 0; i < kWalls; i++) {
    bool on = true;
    if (GScolsys2GetObjEnable(i, &on) == 0) marks[i] = static_cast<uint16_t>((marks[i] & ~1u) | (on ? 0u : 1u));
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
