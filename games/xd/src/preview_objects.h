#pragma once
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <vector>
namespace xd::rooms {
struct FloorEmitter { int id; float x,y,z,turn; };
struct FloorBank { uint32_t floor,resource; std::vector<FloorEmitter> effects; };
inline std::vector<FloorBank> floorBanks;
}
namespace xd::preview {
inline uint32_t designFloor=UINT32_MAX,particleResource=0;
inline std::vector<int> generators;
struct Furniture {
  uint32_t model;
  float x,y,z,turn,scale;
};
inline std::vector<Furniture> furniture;
struct Binding {
  uint32_t floor,group,id,index;
  bool chest;
};
inline std::vector<Binding> bindings;
inline void Bind(const char* name,uint32_t floor,uint32_t group,uint32_t id,bool chest) {
  if(!std::getenv("XD_EDITOR_VIEW")) return;
  unsigned i;
  if(std::sscanf(name,chest?"preview_chest_%u":"preview_person_%u",&i)==1 && i<48)
    bindings.push_back({floor,group,id,i+(chest?0u:48u),chest});
}
}
