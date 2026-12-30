#pragma once
#include <atomic>
#include <cstdint>
#include <string>
#include <vector>
#include <cstring>
#include <algorithm>

namespace room_preview {
constexpr unsigned capacity=96;
struct Object {
  float x,y,z,angle;
  uint32_t visible;
};
constexpr unsigned effectsPerBank=64;
struct Effect {
  int32_t id;
  float x,y,z,turn;
  uint32_t bank;
};

struct PieceTransform {
  float x,y,z,turn,scale;
};

struct Scene {
  uint32_t mapRevision,bankRevision;
  int32_t floor;
  float center[3],yaw,tilt,span;
  Object objects[capacity];
  uint32_t effectCount,replay;
  uint32_t slowMotion;
  uint32_t pieceCount;
};
struct Adjustment {
  int32_t joint,channel;
  float value;
};
struct Motion {
  float yaw,elevation,zoom,frame;
  uint32_t slot,bones,count;
  Adjustment changes[4097];
};
struct Channel {
  Motion motion{};
  std::atomic<uint32_t> writingScene{0},writingImage{0};
  std::atomic<int32_t> resolvedFloor{-1};
  std::atomic<uint32_t> staticGeometry{0};
  uint32_t mapSize=0,bankSize=0,chunkSize=0;
  uint64_t offset=0;
  uint8_t chunk[4*1024*1024];
  bool pending=false;
  Scene scene{};
  uint32_t serial=0,width=0,height=0,missing=0;
  float distance=0,aspect=0;
  uint8_t pixels[1920*1080*4];
};
static_assert(std::atomic<uint32_t>::is_always_lock_free);
#include "room_payload.inc"
struct Mapping {
  void* handle=nullptr;
  Channel* data=nullptr;
  Mapping()=default;
  Mapping(const Mapping&)=delete;
#if !defined(_WIN32) && !defined(__ANDROID__)
  std::string ownedName;
#endif
#ifndef __ANDROID__
  bool open(const std::string& name,bool create);
  void close();
#else
  bool open(const std::string&,bool){return false;}
  void close(){}
#endif
  ~Mapping(){close();}
};
inline Mapping game;
inline Scene current{};
inline bool ready=false;
inline float distance=0,aspect=0;
inline uint32_t missing=0;
}
