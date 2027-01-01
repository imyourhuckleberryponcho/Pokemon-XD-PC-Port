#include "data/xd_room_lib.h"
#include <cstdint>
#include <cstdio>
#include <cstdlib>

typedef uint32_t u32;
typedef int32_t s32;

struct _GSgfxLayerData {
  s32 id;
  const char* name;
  u32 unk8;
  bool clearColor;
  bool clearAlpha;
  bool clearDepth;
  bool visible;
  u32 width;
  u32 height;
  u32 format;
};

class GSgfxLayerConfig {
public:
  static void Setup(_GSgfxLayerData* data);
};
class PortXD_FloorLayerConfig {
public:
  static void Setup(_GSgfxLayerData* data);
};

namespace {
bool sBigModels = false;
bool sFieldPokemon = false;
bool sModModels = false;
constexpr u32 kFieldOpaque = 0x400000;
constexpr u32 kRoomEffectXlu = 0x400000;
constexpr u32 kFieldXlu = 0x100000;
constexpr u32 kModBig = 0x400000;
constexpr u32 kModSmall = 0x200000;
constexpr u32 kBigOpaque = 0x100000;
constexpr u32 kBigXlu = 0x80000;
}

void xd_layers_set_big_models(bool on) { sBigModels = on; }
extern "C" u32 (*PortXD_LayerFifoSize)(s32 layerId, s32 pass, u32 gcSize);
extern "C" void PortXD_OutsideModeledNext(u32 pcSize);
extern "C" void PortXD_OutsideSetAllocator(void* (*alloc)(size_t size));
extern "C" void* PortMem_LowAlloc(size_t size, size_t align);
extern "C" u32 gc_size_note(u32 pc, u32 gc);
namespace {
u32 FieldLayerFifoSize(s32 layerId, s32 pass, u32 gcSize) {
  static const bool pictures = std::getenv("XD_RENDER_ICON") != nullptr || std::getenv("XD_EDITOR_MODEL") != nullptr;
  if (sModModels && gcSize >= 0xE000 && (layerId != 0 || pictures) && layerId != 1 && layerId != 3 && layerId != 5 && layerId != 6 && layerId != 7) {
    const u32 size = gcSize >= 0x40000 ? kModBig : kModSmall;
    if (gcSize >= size) return gcSize;
    PortXD_OutsideModeledNext(size);
    gc_size_note(size, gcSize);
    static bool toldMod = false;
    if (!toldMod) {
      toldMod = true;
      std::fprintf(stderr, "[layers] a mod's Pokemon models in use: the command buffers they are drawn into are bigger (2 or 4 MB), in the port's own memory\n");
    }
    return size;
  }
  if (layerId != 2 || gcSize == 0) return gcSize;
  const bool fx = pass == 1 && xd::rooms::AnyEffectsFloor();
  if (!fx && !sFieldPokemon) return gcSize;
  const u32 want = fx ? kRoomEffectXlu : (pass == 0 ? kFieldOpaque : kFieldXlu);
  if (gcSize >= want) return gcSize;
  PortXD_OutsideModeledNext(want);
  gc_size_note(want, gcSize);
  static bool told = false;
  static bool toldFx = false;
  if (fx && !toldFx) {
    toldFx = true;
    std::fprintf(stderr, "[layers] custom room particles: %u KB translucent buffer\n", want / 1024);
  } else if (!fx && !told) {
    told = true;
    std::fprintf(stderr, "[layers] field Pokemon in use: the main layer's command buffers are bigger (%u KB opaque, %u KB translucent), in the port's own memory\n", kFieldOpaque / 1024, kFieldXlu / 1024);
  }
  return want;
}
}
void xd_layers_set_mod_models(bool on) { sModModels = on; }
extern "C" size_t xd_layers_mod_room(void) { return sModModels ? size_t{20} << 20 : 0; }
void xd_layers_set_field_pokemon(bool on) {
  sFieldPokemon = on;
  on = on || sModModels || xd::rooms::AnyEffectsFloor();
  if (on) PortXD_OutsideSetAllocator([](size_t size) { return PortMem_LowAlloc(size, 32); });
  PortXD_LayerFifoSize = on ? &FieldLayerFifoSize : nullptr;
}

void PortXD_FloorLayerConfig::Setup(_GSgfxLayerData* data) {
  if (sBigModels) {
    for (_GSgfxLayerData* row = data; row->id != -1; row++) {
      if (row->id != 2) continue;
      if (row->width < kBigOpaque) row->width = kBigOpaque;
      if (row->height < kBigXlu) row->height = kBigXlu;
      static bool told = false;
      if (!told) {
        told = true;
        std::fprintf(stderr, "[layers] bigger models in use: the main layer's command buffers are %u / %u bytes (the game's: 0x50000 each)\n", row->width, row->height);
      }
    }
  }
  GSgfxLayerConfig::Setup(data);
}
