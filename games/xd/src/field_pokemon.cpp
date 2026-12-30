#include "xd_field_pokemon.h"
#include "battle_replay.h"
#include "online_battle.h"
#include "xd_locomotion.h"
#include "xd_pack_motions.h"

#include <aurora/imgui.h>
#include <aurora/time.hpp>
#include <imgui.h>
#include <port_imgui.h>
#include <port_video.h>

#include <dolphin/types.h>
#include <dolphin/mtx.h>
#include <game/gsmodellayout.h>

#include <algorithm>
#include <chrono>
#include <thread>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <iterator>
#include <mutex>
#include <vector>

struct GSparticleBank;
GSparticleBank* wazaSequenceSysGetSleepParticle();
static thread_local bool sSkipFieldSleepParticle = false;
GSparticleBank* PortXD_FieldSleepParticle() {
  return sSkipFieldSleepParticle ? nullptr : wazaSequenceSysGetSleepParticle();
}

extern "C" {
struct _GSmodel;
struct GSbound;
struct GSthread;
struct PortFmVec { f32 x, y, z; };
void (*PortInput_SetFrameHook(void (*hook)(uint32_t frame)))(uint32_t frame);
void GSmodelSetRenderLayer(_GSmodel* model, s32 count, s32* layers);
void GSmodelSetBoundCheck(_GSmodel* model, u8 enable);
void GSmodelSetVisibility(_GSmodel* model, u8 visible);
void GSmodelSetAnimType(_GSmodel* model, s32 type);
void GSmodelSetPosition(_GSmodel* model, PortFmVec* position);
void GSmodelSetRotation(_GSmodel* model, PortFmVec* rotation);
void GSmodelSetScale(_GSmodel* model, PortFmVec* scale);
GSbound* GSmodelGetBound(_GSmodel* model);
void GSboundGetMinMax(GSbound* b, Vec* min, Vec* max, bool scale, bool rot, bool trans, bool ignoreRoot);
GSthread* GSthreadCreate(u8 affinity, u32 group, u32 stackSize, u8 usesFPU, u8 autoStart, void* entry);
s32 GSfloorGetCurrentFloorGroupID(void);
int32_t GSfloorGetCurrent(void);
void* Sequence_LoadPokemon(u16 id, u32 variant, bool rare);
_GSmodel* Sequence_GetGSmodel(void* seq);
void Sequence_DoAnimation(void* seq, int index);
void Sequence_Free(void* seq);
void Sequence_SetStatus(void* seq, u8 flags);
void Sequence_ResetStatus(void* seq, u8 flags);
GSthread* GSthreadGetCurrentThread(void);
bool PortTime_IsDeterministic(void);
bool PortInput_ReplayingInFrameHook(void);
bool PortFreeze_Active(void);
uint8_t fightIsFight(void);
int floorGetFloorState(void);
uint8_t menuFieldIsOpen(void);
int8_t fadeCheck(int32_t wait);
uint8_t GSgfxVideoGetLockFrameActive(void);
int32_t GSgfxVideoGetLockFrameRate(void);
void GSfsysFreeCache(s32 group);
void GSthreadSwitch(void);

extern int32_t pokecoloFrameCounter;
uintptr_t pokemonGetStatus(void* pokemon, u16 id, u16 kind, u16 index);
void* peopleGet(uint32_t group, uint32_t id);
void* peopleBiosGetModelPtr(void* work);
void* GSgfxMatrixGetPtr(int which);
void* GScameraGetActiveCamera(void);
void GScameraGetPerspective(void* camera, f32* fov, f32* aspect, f32* nearZ, f32* farZ);
void PortVideo_SetFrameDrawer(void (*draw)());
void PortMenu_PictureRect(float* x, float* y, float* scale);
int64_t PortTime_Now(void);
struct FieldPkxEntry { u32 a, b; };
extern FieldPkxEntry pokemon_pkx_data[];
extern u32 pokemon_pkx_data_number;
}

extern "C" float PortXD_OrbitCullWide(void);
extern "C" {
void PortXD_OutsideSetAllocator(void* (*alloc)(size_t size));
size_t xd_layers_mod_room(void);
void PortXD_OutsideSetCap(size_t bytes);
void PortXD_OutsideSetThreadId(void* (*id)(void));
void PortXD_OutsideScopesClear(void);
void PortXD_OutsideEnter(void);
void PortXD_OutsideLeave(void);
void PortXD_OutsideGroup(uint32_t group, bool begin);
void PortXD_OutsideGroupsClear(void);
void PortXD_OutsideOrphan(void);
int PortXD_OutsideSweep(int afterPasses);
bool PortXD_OutsideGroupActive(uint32_t group);
void PortXD_OutsideStats(size_t* used, size_t* cap, size_t* peak, size_t* blocks, size_t* fallbacks);
void* PortMem_LowAlloc(size_t size, size_t align);
void* GSresAllocResourceAlign(uint32_t size, uint32_t align, uint32_t grp, uint32_t id, void* freeFunc);
int ModelSequence_Load(uint8_t* data, uint32_t id, uint32_t variant);
}
extern "C" bool PortXD_HeapModelEnabled(void);
extern "C" bool PortXD_HeapModelStats(int heap, int32_t* total, int32_t* largest, int32_t* freeBlocks, int32_t* usedBlocks);

extern "C" void* PortXD_FloorResAlloc(uint32_t size, uint32_t align, uint32_t grp, uint32_t id, void* freeFunc) {
  if (!PortXD_OutsideGroupActive(grp)) return GSresAllocResourceAlign(size, align, grp, id, freeFunc);
  PortXD_OutsideEnter();
  void* r = GSresAllocResourceAlign(size, align, grp, id, freeFunc);
  PortXD_OutsideLeave();
  return r;
}
extern "C" int PortXD_FloorPkxLoad(uint8_t* data, uint32_t group, uint32_t id) {
  if (!PortXD_OutsideGroupActive(group)) return ModelSequence_Load(data, group, id);
  PortXD_OutsideEnter();
  const int r = ModelSequence_Load(data, group, id);
  PortXD_OutsideLeave();
  return r;
}

namespace xd::fieldmon {
namespace {

constexpr size_t kBudget = 32u << 20;
constexpr int64_t kReserve = 3 * 1024 * 1024;

struct InRoom {
  InRoom() { PortXD_OutsideEnter(); }
  ~InRoom() { PortXD_OutsideLeave(); }
  InRoom(const InRoom&) = delete;
  InRoom& operator=(const InRoom&) = delete;
};

struct Slot {
  int species = 0;
  int loaded = 0;
  void* seq = nullptr;
  _GSmodel* model = nullptr;
  s32 fileGroup = 0;
  int32_t floor = -1;
  float x = 0, y = 0, z = 0, angle = 0, scale = 1, askedHeight = 0;
  bool shown = false, moving = false, running = false;
  float speed = 0.6f;
  bool shiny = false;
  bool loadedShiny = false;
  float height = 0;
  bool upright = false, hover = false;
  xd::locomotion::Walker walker;
  float drawX = 0, drawZ = 0, drawAngle = 0;
  bool haveDrawn = false;
  bool hasSleepFace = false;
  bool asleep = false, sleepParticle = false;
  int32_t askedPass = 0;
  bool noRoom = false;
};

struct Spark {
  bool on = false;
  float x = 0, y = 0, z = 0, h = 0;
  bool inView = false;
  double seenAt = -1e9, lastInView = -1e9;
};
std::mutex sDrawLock;
Spark sSparks[kSlots];

Slot sSlots[kSlots];
GSthread* sLoader = nullptr;
int sLoadingSlot = -1;
int32_t sLoaderFloor = -1;
void (*sPrevious)(uint32_t) = nullptr;
bool sInstalled = false;

_GSmodel* HeroModel() {
  void* w = peopleGet(0, 0x64);
  return w != nullptr ? static_cast<_GSmodel*>(peopleBiosGetModelPtr(w)) : nullptr;
}

void ForgetFace(Slot& s) {
  s.hasSleepFace = false;
  s.asleep = s.sleepParticle = false;
}

void FreeSlot(Slot& s, const char* why) {
  ForgetFace(s);
  if (s.seq != nullptr) {
    if (s.model != nullptr) GSmodelSetVisibility(s.model, 0);
    Sequence_Free(s.seq);
    bool shared = false;
    for (const Slot& o : sSlots) shared = shared || (&o != &s && o.seq != nullptr && o.fileGroup == s.fileGroup);
    if (s.fileGroup != 0 && !shared) GSfsysFreeCache(s.fileGroup);
    std::fprintf(stderr, "[field pokemon] slot %d: species %d given back (%s)\n", int(&s - sSlots) + 1, s.loaded, why);
  }
  s.walker.Detach();
  s.seq = nullptr, s.model = nullptr, s.fileGroup = 0, s.loaded = 0, s.shown = false, s.haveDrawn = false;
}

double GameNow() { return static_cast<double>(PortTime_Now()) / 40500000.0; }

bool Camera(float view[3][4], float* p11, float* p00) {
  void* cam = GScameraGetActiveCamera();
  if (cam == nullptr) return false;
  const float* m = static_cast<const float*>(GSgfxMatrixGetPtr(2));
  if (m == nullptr) return false;
  for (int i = 0; i < 3; i++)
    for (int j = 0; j < 4; j++) view[i][j] = m[i * 4 + j];
  f32 fov = 0, aspect = 0, n = 0, f = 0;
  GScameraGetPerspective(cam, &fov, &aspect, &n, &f);
  if (!(fov > 1.f && fov < 170.f)) fov = 45.f;
  *p11 = 1.f / std::tan(fov * 0.5f * 3.14159265f / 180.f);
  *p00 = *p11 / (aspect > 0.5f && aspect < 3.f ? aspect : 4.f / 3.f);
  return true;
}

bool ToPicture(const float view[3][4], float p11, float p00, float x, float y, float z, float* nx, float* ny, float* depth) {
  const float vx = view[0][0] * x + view[0][1] * y + view[0][2] * z + view[0][3];
  const float vy = view[1][0] * x + view[1][1] * y + view[1][2] * z + view[1][3];
  const float vz = view[2][0] * x + view[2][1] * y + view[2][2] * z + view[2][3];
  if (vz > -1e-3f) return false;
  *nx = vx * p00 / -vz;
  *ny = vy * p11 / -vz;
  if (depth != nullptr) *depth = -vz;
  return true;
}

ImTextureID sStar{};
bool sStarMade = false;
void MakeStar() {
  if (sStarMade) return;
  sStarMade = true;
  const int n = 64;
  std::vector<uint32_t> p(n * n);
  for (int yy = 0; yy < n; yy++)
    for (int xx = 0; xx < n; xx++) {
      const float dx = (xx + 0.5f) / n * 2.f - 1.f, dy = (yy + 0.5f) / n * 2.f - 1.f, r = std::sqrt(dx * dx + dy * dy);
      float a = std::exp(-std::fabs(dx) * 13.f) * std::max(0.f, 1.f - std::fabs(dy)) + std::exp(-std::fabs(dy) * 13.f) * std::max(0.f, 1.f - std::fabs(dx));
      a += 1.2f * std::exp(-r * r * 22.f) + 0.45f * std::exp(-r * r * 6.f);
      a = r >= 1.f ? 0.f : std::min(1.f, a * (1.f - r));
      p[yy * n + xx] = 0x00FFFFFFu | static_cast<uint32_t>(std::lround(a * 255.f)) << 24;
    }
  sStar = aurora_imgui_add_texture(n, n, p.data());
}

constexpr double kSparkSeconds = 1.1;
constexpr double kAgainAfter = 3.0;

void DrawSparkles() {
  Spark sp[kSlots];
  {
    std::lock_guard<std::mutex> l(sDrawLock);
    std::copy(std::begin(sSparks), std::end(sSparks), sp);
  }
  bool any = false;
  for (const Spark& k : sp) any = any || k.on;
  if (!any) return;
  float view[3][4], p11 = 0, p00 = 0;
  if (!Camera(view, &p11, &p00)) return;
  const double now = GameNow();
  static bool told = false;
  if (!told) {
    told = true;
    std::fprintf(stderr, "[field pokemon] sparkle camera: y scale %.3f, x scale %.3f\n", p11, p00);
  }
  float x0 = 0, y0 = 0, sc = 1;
  PortMenu_PictureRect(&x0, &y0, &sc);
  for (int i = 0; i < kSlots; i++) {
    Spark& k = sp[i];
    if (!k.on) continue;
    float nx = 0, ny = 0, depth = 0;
    const bool vis = ToPicture(view, p11, p00, k.x, k.y + k.h * 0.55f, k.z, &nx, &ny, &depth) && std::fabs(nx) < 1.05f && std::fabs(ny) < 1.05f;
    if (vis && !k.inView && now - k.lastInView > kAgainAfter) k.seenAt = now;
    if (vis) k.lastInView = now;
    k.inView = vis;
    {
      std::lock_guard<std::mutex> l(sDrawLock);
      if (sSparks[i].on) sSparks[i].inView = k.inView, sSparks[i].seenAt = k.seenAt, sSparks[i].lastInView = k.lastInView;
    }
    const double t = now - k.seenAt;
    if (!vis || t < 0 || t > kSparkSeconds) continue;
    MakeStar();
    ImDrawList* dl = port_imgui::Background();
    const ImVec2 c(x0 + (320.f + 320.f * nx) * sc, y0 + (240.f - 240.f * ny) * sc);
    const float R = std::clamp(k.h * 0.75f * p11 * 240.f / std::max(depth, 1.f), 20.f, 60.f) * sc;
    uint32_t seed = 0x5A17u + static_cast<uint32_t>(i) * 977u;
    auto rnd = [&]() {
      seed ^= seed << 13;
      seed ^= seed >> 17;
      seed ^= seed << 5;
      return static_cast<float>(seed & 0xFFFF) / 65536.f;
    };
    for (int j = 0; j < 8; j++) {
      const float start = j * 0.09f, life = 0.42f, u = static_cast<float>((t - start) / life);
      const float ang = (j * 0.375f + 0.2f * rnd()) * 6.2832f, rr = 0.55f + 0.45f * rnd(), size = 0.7f + 0.3f * rnd();
      if (u <= 0.f || u >= 1.f) continue;
      const float tw = std::sin(u * 3.14159265f);
      const ImVec2 q(c.x + std::cos(ang) * R * rr, c.y + std::sin(ang) * R * rr * 0.9f - u * R * 0.15f);
      const float hw = std::clamp(R * 0.6f, 14.f * sc, 26.f * sc) * size * (0.4f + 0.6f * tw);
      const int a = static_cast<int>(std::lround(255.f * tw));
      const float rot = u * 0.6f, cs = std::cos(rot), sn = std::sin(rot);
      auto P = [&](float px, float py) { return ImVec2(q.x + px * cs - py * sn, q.y + px * sn + py * cs); };
      dl->AddImageQuad(sStar, P(-hw, -hw), P(hw, -hw), P(hw, hw), P(-hw, hw), ImVec2(0, 0), ImVec2(1, 0), ImVec2(1, 1), ImVec2(0, 1),
                       IM_COL32(255, 250, 215, a));
    }
  }
}

void PublishSpark(int i) {
  const Slot& s = sSlots[i];
  std::lock_guard<std::mutex> l(sDrawLock);
  Spark& k = sSparks[i];
  const bool on = s.shiny && s.loadedShiny && s.model != nullptr && s.shown;
  if (!on) {
    k = Spark{};
    return;
  }
  k.on = true, k.x = s.x, k.y = s.y, k.z = s.z, k.h = s.height * s.scale;
}

float ScaleFor(const Slot& s) {
  const float h = s.height > 0.1f ? s.height : 1.f;
  return s.askedHeight > 0 ? s.askedHeight / h : std::clamp(h, 7.f, 40.f) / h;
}

void Apply(Slot& s, bool step) {
  if (s.model == nullptr) return;
  InRoom inRoom;
  float d = 0.f;
  if (!s.haveDrawn || std::hypot(s.x - s.drawX, s.z - s.drawZ) > 12.f) {
    s.drawX = s.x, s.drawZ = s.z, s.drawAngle = s.angle, s.haveDrawn = true;
  } else if (step) {
    const float dx = s.x - s.drawX, dz = s.z - s.drawZ, dist = std::hypot(dx, dz);
    float go = s.moving ? s.speed * std::clamp(1.f + 0.1f * (dist - 1.f), 0.7f, 1.3f) : dist * 0.3f;
    go = std::min(go, dist);
    if (dist > 1e-4f) s.drawX += dx / dist * go, s.drawZ += dz / dist * go;
    d = go;
    s.drawAngle += std::remainder(s.angle - s.drawAngle, 360.f) * 0.33f;
  }
  xd::locomotion::Vec3 p{s.drawX, s.y, s.drawZ}, r{0.f, s.drawAngle * 3.14159265f / 180.f, 0.f}, k{s.scale, s.scale, s.scale};
  s.walker.SetSize(s.scale, s.height * s.scale);
  if (step) s.walker.Step(d, p, r, k);
  PortFmVec pp{p.x, p.y, p.z}, rr{r.x, r.y, r.z}, kk{k.x, k.y, k.z};
  GSmodelSetPosition(s.model, &pp);
  GSmodelSetRotation(s.model, &rr);
  GSmodelSetScale(s.model, &kk);
  GSmodelSetVisibility(s.model, s.shown ? 1 : 0);
  PublishSpark(static_cast<int>(&s - sSlots));
}

int64_t GameHeapFree();

s32 LoadThread() {
  const int i = sLoadingSlot;
  InRoom inRoom;
  if (i >= 0 && i < kSlots) {
    Slot& s = sSlots[i];
    const int species = s.species;
    const bool shiny = s.shiny;
    const u16 id = species > 0 ? static_cast<u16>(pokemonGetStatus(nullptr, static_cast<u16>(species), 0x66, 0)) : u16{0};
    ForgetFace(s);
    void* seq = id != 0 ? Sequence_LoadPokemon(id, 0, shiny) : nullptr;
    _GSmodel* m = seq != nullptr ? Sequence_GetGSmodel(seq) : nullptr;
    if (m == nullptr) {
      ForgetFace(s);
      if (seq != nullptr) Sequence_Free(seq);
      std::fprintf(stderr, "[field pokemon] slot %d: species %d has no model (model number %u)\n", i + 1, species, id);
      s.loaded = species, s.loadedShiny = shiny;
    } else {
      s.seq = seq, s.model = m, s.loaded = species, s.loadedShiny = shiny;
      s.fileGroup = id < pokemon_pkx_data_number ? static_cast<s32>(pokemon_pkx_data[id].a) : 0;
      Sequence_DoAnimation(seq, 0);
      {
        bool shared = false;
        for (const Slot& o : sSlots) shared = shared || (&o != &s && o.seq != nullptr && o.fileGroup == s.fileGroup);
        if (s.fileGroup != 0 && !shared) GSfsysFreeCache(s.fileGroup);
      }
      GSmodelSetVisibility(m, 0);
      GSmodelSetAnimType(m, 1);
      GSmodelSetBoundCheck(m, 0);
      s32 layers[8];
      int n = 0;
      if (const _GSmodel* hero = HeroModel()) {
        const GSmodelLayout* lay = reinterpret_cast<const GSmodelLayout*>(hero);
        for (int k = 0; k < 8 && lay->layers[k] != 0xFF; k++) layers[n++] = lay->layers[k];
      }
      if (n == 0) layers[n++] = 2;
      GSmodelSetRenderLayer(m, n, layers);
      reinterpret_cast<GSmodelLayout*>(m)->camera = nullptr;
      Vec mn{}, mx{};
      GSboundGetMinMax(GSmodelGetBound(m), &mn, &mx, false, false, false, false);
      s.height = mx.y - mn.y;
      s.hover = s.height > 0.001f && mn.y > 0.15f * s.height;
      s.upright = s.height > 1.15f * (mx.z - mn.z);
      s.scale = ScaleFor(s);
      s.haveDrawn = false;
      static const char* const kWho[22] = {"field pokemon 1", "field pokemon 2", "field pokemon 3", "field pokemon 4", "field pokemon 5", "field pokemon 6", "field pokemon 7", "field pokemon 8", "field pokemon 9", "field pokemon 10", "field pokemon 11", "field pokemon 12", "field pokemon 13", "field pokemon 14", "field pokemon 15", "field pokemon 16", "field pokemon 17", "field pokemon 18", "field pokemon 19", "field pokemon 20", "field pokemon 21", "field pokemon 22"};
      s.walker.Attach(m, species, 0, s.scale, s.height * s.scale, 17.f, s.upright, s.hover, kWho[i % 22]);
      std::fprintf(stderr, "[field pokemon] slot %d: species %d loaded (model %u, height %.1f%s%s%s)\n", i + 1, species, id, s.height, shiny ? ", shiny" : "",
                   s.walker.HasWalk() ? ", walks" : "", s.walker.HasRun() ? ", runs" : "");
      {
        size_t used = 0, peak = 0, blocks = 0, fallbacks = 0;
        PortXD_OutsideStats(&used, nullptr, &peak, &blocks, &fallbacks);
        std::fprintf(stderr, "[field pokemon] models' memory: %zu KB in %zu blocks (peak %zu KB, %zu asks fell back to the game's heap); the game's heap 3 has %lld KB free\n",
                     used / 1024, blocks, peak / 1024, fallbacks, static_cast<long long>(GameHeapFree() / 1024));
      }
      if (s.species != species || s.shiny != shiny) FreeSlot(s, "asked for another meanwhile");
      else Apply(s, false);
    }
  }
  sLoadingSlot = -1;
  sLoader = nullptr;
  return 1;
}

int64_t RoomMemoryFree() {
  size_t used = 0, cap = 0;
  PortXD_OutsideStats(&used, &cap, nullptr, nullptr, nullptr);
  return static_cast<int64_t>(cap > used ? cap - used : 0);
}

int64_t GameHeapFree() {
  int32_t total = 0, largest = 0, freeBlocks = 0, used = 0;
  if (!PortXD_HeapModelEnabled() || !PortXD_HeapModelStats(3, &total, &largest, &freeBlocks, &used)) return -1;
  return total;
}

void StartLoads() {
  if (sLoader != nullptr) return;
  const int64_t room = RoomMemoryFree();
  const bool full = room < kReserve;
  for (int i = 0; i < kSlots; i++) {
    Slot& s = sSlots[i];
    if (s.species > 0 && (s.loaded != s.species || s.loadedShiny != s.shiny) && s.seq == nullptr && s.floor == GSfloorGetCurrent()) {
      if (full) {
        if (!s.noRoom) std::fprintf(stderr, "[field pokemon] slot %d: species %d not loaded: the models' memory is nearly full (%lld KB free)\n", i + 1, s.species,
                                    static_cast<long long>(room / 1024));
        s.noRoom = true;
        continue;
      }
      s.noRoom = false;
      sLoadingSlot = i;
      sLoaderFloor = GSfloorGetCurrent();
      sLoader = GSthreadCreate(1, static_cast<u32>(GSfloorGetCurrentFloorGroupID()), 0x4000, 1, 1, reinterpret_cast<void*>(&LoadThread));
      if (sLoader == nullptr) sLoadingSlot = -1;
      return;
    }
  }
}

constexpr int32_t kAlonePasses = 8;
GSthread* sKeeper = nullptr;
u32 sKeeperGroup = 0;
int32_t sKeeperFloor = -1;
void KeeperThread() {
  int32_t seen = pokecoloFrameCounter;
  for (;;) {
    if (pokecoloFrameCounter != seen) {
      seen = pokecoloFrameCounter;
      if (sKeeper != nullptr && GSthreadGetCurrentThread() != sKeeper) return;
      if (fightIsFight() == 0 && HeroModel() != nullptr) {
        const int32_t floor = GSfloorGetCurrent();
        for (int i = 0; i < kSlots; i++) {
          Slot& s = sSlots[i];
          if (i == sLoadingSlot || s.model == nullptr || !s.shown || s.moving || s.floor != floor || s.loaded != s.species || s.loadedShiny != s.shiny) continue;
          if (seen - s.askedPass >= kAlonePasses) Apply(s, true);
        }
      }
    }
    GSthreadSwitch();
  }
}
void EnsureKeeper() {
  const u32 group = static_cast<u32>(GSfloorGetCurrentFloorGroupID());
  if (sKeeper != nullptr && sKeeperGroup == group && sKeeperFloor == GSfloorGetCurrent()) return;
  sKeeperGroup = group, sKeeperFloor = GSfloorGetCurrent();
  sKeeper = GSthreadCreate(1, group, 0x4000, 1, 1, reinterpret_cast<void*>(&KeeperThread));
}

constexpr double kWindowSeconds = 2.0, kHealthySeconds = 8.0, kGapSeconds = 0.25, kLateShare = 0.2, kLateBy = 1.25;
constexpr int kBudgets[3] = {100, 75, 50};
int sBudgetStep = 0;
int64_t sBudgetLast = 0;
int32_t sBudgetFloor = -1;
int64_t sBudgetT0 = 0;
double sWindowSeconds = 0.0, sHealthySeconds = 0.0;
int sWindowFrames = 0, sWindowLate = 0;

int ForcedBudget() {
  static const int forced = [] {
    const char* v = std::getenv("XD_TEST_FIELD_BUDGET");
    const int n = v != nullptr ? std::atoi(v) : 0;
    return n == 75 || n == 50 || n == 100 ? n : 0;
  }();
  return forced;
}

void BudgetBreak() { sBudgetLast = 0, sWindowSeconds = 0.0, sWindowFrames = sWindowLate = 0; }

void BudgetFrame(int32_t floor, bool hero) {
  const bool fixed = PortTime_IsDeterministic() || xd::online::Active() || xd::replay::Watching() || PortInput_ReplayingInFrameHook();
  if (fixed) { sBudgetStep = 0, sHealthySeconds = 0.0, sBudgetFloor = floor; BudgetBreak(); return; }
  if (floor != sBudgetFloor) {
    if (sBudgetStep != 0) std::fprintf(stderr, "[field pokemon] budget back to 100 (another room)\n");
    sBudgetStep = 0, sHealthySeconds = 0.0, sBudgetFloor = floor;
    BudgetBreak();
    return;
  }
  const int32_t rate = GSgfxVideoGetLockFrameRate();
  const int state = floorGetFloorState();
  const bool ordinary = hero && (state == 4 || state == 5) && GSgfxVideoGetLockFrameActive() == 1 && rate >= 0 && rate < 60 &&
                        fightIsFight() == 0 && menuFieldIsOpen() == 0 && fadeCheck(0) == 0 && !PortFreeze_Active() &&
                        aurora::time::scale() == 1.0f;
  static const bool log = std::getenv("XD_FIELD_BUDGET_LOG") != nullptr;
  if (!ordinary) {
    static int skipped = 0;
    if (log && ++skipped % 90 == 1) std::fprintf(stderr, "[field pokemon] budget: frame not counted (hero %d, floor state %d, lock %d/%d, fight %d, menu %d, fade %d, frozen %d, speed %.2f)\n", hero, state, GSgfxVideoGetLockFrameActive(), rate, fightIsFight(), menuFieldIsOpen(), fadeCheck(0), PortFreeze_Active(), aurora::time::scale());
    BudgetBreak();
    return;
  }
  const int64_t now = std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
  const int64_t last = sBudgetLast;
  sBudgetLast = now;
  if (sBudgetT0 == 0) sBudgetT0 = now;
  if (last == 0) return;
  const double dt = static_cast<double>(now - last) * 1e-9;
  if (dt >= kGapSeconds) { BudgetBreak(); sBudgetLast = now; return; }
  {
    static double slow[3] = {0, 0, 0};
    static const bool have = [] {
      const char* v = std::getenv("XD_TEST_FIELD_BUDGET_SLOW");
      return v != nullptr && std::sscanf(v, "%lf,%lf,%lf", &slow[0], &slow[1], &slow[2]) == 3;
    }();
    const double at = static_cast<double>(now - sBudgetT0) * 1e-9;
    if (have && at >= slow[1] && at < slow[2]) std::this_thread::sleep_for(std::chrono::microseconds(static_cast<int64_t>(slow[0] * 1000.0)));
  }
  const double target = (rate + 1) * (1.0 / 59.94);
  sWindowSeconds += dt, sWindowFrames++, sWindowLate += dt > target * kLateBy ? 1 : 0;
  if (sWindowSeconds < kWindowSeconds) return;
  const bool bad = sWindowLate > kLateShare * sWindowFrames;
  if (log) std::fprintf(stderr, "[field pokemon] budget window: %d of %d frames late in %.2f s (target %.1f ms), step %d\n", sWindowLate, sWindowFrames, sWindowSeconds, target * 1000.0, sBudgetStep);
  if (bad) {
    sHealthySeconds = 0.0;
    if (sBudgetStep < 2) {
      sBudgetStep++;
      std::fprintf(stderr, "[field pokemon] budget down to %d (%d of %d frames late in %.1f s; real time %.1f s)\n", kBudgets[sBudgetStep], sWindowLate, sWindowFrames, sWindowSeconds, static_cast<double>(now - sBudgetT0) * 1e-9);
    }
  } else if (sBudgetStep > 0) {
    sHealthySeconds += sWindowSeconds;
    if (sHealthySeconds >= kHealthySeconds) {
      sBudgetStep--, sHealthySeconds = 0.0;
      std::fprintf(stderr, "[field pokemon] budget up to %d (8 s without slow frames; real time %.1f s)\n", kBudgets[sBudgetStep], static_cast<double>(now - sBudgetT0) * 1e-9);
    }
  }
  sWindowSeconds = 0.0, sWindowFrames = sWindowLate = 0;
}

void OnFrame(uint32_t frame) {
  if (sPrevious != nullptr) sPrevious(frame);
  const int32_t floor = GSfloorGetCurrent();
  const bool hero = HeroModel() != nullptr;
  if (!hero || sKeeperFloor != floor) sKeeper = nullptr;
  BudgetFrame(floor, hero);
  if (sLoader != nullptr && sLoaderFloor != floor) sLoader = nullptr, sLoadingSlot = -1, PortXD_OutsideGroupsClear(), PortXD_OutsideScopesClear();
  bool left = false;
  for (Slot& s : sSlots) {
    if (s.species == 0 && s.seq == nullptr) continue;
    if (!hero || s.floor != floor) {
      if (s.seq != nullptr) left = true;
      if (s.seq != nullptr) std::fprintf(stderr, "[field pokemon] slot %d: species %d left with its room\n", int(&s - sSlots) + 1, s.loaded);
      ForgetFace(s);
      s.walker.Detach();
      s.seq = nullptr, s.model = nullptr, s.fileGroup = 0, s.loaded = 0, s.shown = false, s.haveDrawn = false;
      s.species = 0, s.noRoom = false;
      PublishSpark(static_cast<int>(&s - sSlots));
    }
  }
  if (left) PortXD_OutsideOrphan();
  if (const int n = PortXD_OutsideSweep(600); n > 0) {
    size_t used = 0;
    PortXD_OutsideStats(&used, nullptr, nullptr, nullptr, nullptr);
    std::fprintf(stderr, "[field pokemon] %d block(s) of a room that ended given back (%zu KB of the models' memory in use)\n", n, used / 1024);
  }
}

void Install() {
  if (sInstalled) return;
  sInstalled = true;
  PortXD_OutsideSetAllocator([](size_t size) { return PortMem_LowAlloc(size, 32); });
  PortXD_OutsideSetCap(kBudget + xd_layers_mod_room());
  PortXD_OutsideSetThreadId([]() -> void* { return GSthreadGetCurrentThread(); });
  sPrevious = PortInput_SetFrameHook(OnFrame);
  PortVideo_SetFrameDrawer(&DrawSparkles);
}

}

int Show(int slot, int species, float x, float y, float z, float angle, bool moving, float height, bool shiny, bool running, float speed) {
  if (slot < 1 || slot > kSlots || species <= 0) return -1;
  Install();
  Slot& s = sSlots[slot - 1];
  s.floor = GSfloorGetCurrent();
  s.species = species;
  s.x = x, s.y = y, s.z = z, s.angle = angle, s.moving = moving, s.running = running, s.speed = speed, s.shown = true;
  s.shiny = shiny;
  s.askedHeight = height;
  s.askedPass = pokecoloFrameCounter;
  if (!moving) EnsureKeeper();
  if (s.loaded != species || s.model == nullptr || s.loadedShiny != shiny) {
    if (s.loaded == species && s.loadedShiny == shiny && s.seq == nullptr) return -1;
    if (s.seq != nullptr && sLoadingSlot != slot - 1) FreeSlot(s, s.loaded != species ? "another species asked" : "asked with other colours");
    StartLoads();
    return s.noRoom && s.seq == nullptr ? -2 : 0;
  }
  s.scale = ScaleFor(s);
  Apply(s, true);
  return 1;
}

void ObserveFieldResource(unsigned char* data) {
  if (sLoadingSlot < 0 || !sLoader || !data || GSthreadGetCurrentThread() != sLoader) return;
  if (data[0x1a] != 0 || data[0x1b] != 12) return;
  auto usable = [](const u8* p) { return p[0] == 1 || (p[0] == 2 && p[1] > 0 && p[1] <= 8); };
  u8* face = data + 0x1c;
  sSlots[sLoadingSlot].hasSleepFace = usable(face) && usable(face + 19);
}

bool BeginResource(uint32_t group) {
  if (sLoadingSlot < 0 || sLoader == nullptr || GSthreadGetCurrentThread() != sLoader) return false;
  PortXD_OutsideGroup(group, true);
  return true;
}

void EndResource(uint32_t group) { PortXD_OutsideGroup(group, false); }

bool Sleep(int slot, bool on, bool zzz) {
  if (slot < 1 || slot > kSlots) return false;
  Slot& s = sSlots[slot - 1];
  if (!s.model || !s.shown || !s.hasSleepFace || s.loaded != s.species || s.loadedShiny != s.shiny ||
      s.floor != GSfloorGetCurrent()) return false;
  InRoom inRoom;
  if (s.asleep == on && (!on || s.sleepParticle == zzz)) return true;
  if (s.asleep) Sequence_ResetStatus(s.seq, 1);
  if (on) {
    const bool previous = sSkipFieldSleepParticle;
    sSkipFieldSleepParticle = !zzz;
    Sequence_SetStatus(s.seq, 1);
    sSkipFieldSleepParticle = previous;
  }
  s.asleep = on;
  s.sleepParticle = on && zzz;
  return true;
}

void Hide(int slot) {
  if (slot < 1 || slot > kSlots) return;
  Slot& s = sSlots[slot - 1];
  if (s.asleep) Sleep(slot, false, false);
  s.shown = false;
  if (s.model != nullptr) GSmodelSetVisibility(s.model, 0);
  PublishSpark(slot - 1);
}

void Release(int slot) {
  if (slot < 1 || slot > kSlots) return;
  Slot& s = sSlots[slot - 1];
  s.noRoom = false;
  if (sLoadingSlot == slot - 1 && s.seq == nullptr) {
    s.species = 0, s.shown = false;
    PublishSpark(slot - 1);
    return;
  }
  FreeSlot(s, "released by the script");
  s.species = 0;
  PublishSpark(slot - 1);
}

void Clear() {
  for (Slot& s : sSlots) {
    FreeSlot(s, "cleared by the script");
    s.species = 0, s.noRoom = false;
    PublishSpark(static_cast<int>(&s - sSlots));
  }
}

long long MemoryFree() { return RoomMemoryFree(); }

int Limit() {
  constexpr int64_t kWorstModel = 700 * 1024;
  int inUse = 0;
  for (const Slot& s : sSlots) inUse += s.species != 0 ? 1 : 0;
  const int64_t spare = RoomMemoryFree() - kReserve;
  const int more = spare > 0 ? static_cast<int>(std::min<int64_t>(spare / kWorstModel, kSlots)) : 0;
  return std::min(kSlots, inUse + more);
}

int Budget() {
  Install();
  if (const int forced = ForcedBudget(); forced != 0) return forced;
  return kBudgets[sBudgetStep];
}

bool InView(float x, float y, float z, float marginDegrees) {
  float view[3][4], p11 = 0, p00 = 0;
  if (HeroModel() == nullptr || !Camera(view, &p11, &p00)) return false;
  float nx = 0, ny = 0, depth = 0;
  if (!ToPicture(view, p11, p00, x, y, z, &nx, &ny, &depth)) return false;
  const float half = std::atan(1.f / p11) * 180.f / 3.14159265f;
  const float k = 1.f + marginDegrees / std::max(half, 1.f);
  const float wide = std::max({1.f, PortVideo_WideScale(), PortXD_OrbitCullWide()});
  return std::fabs(nx) <= k * wide && std::fabs(ny) <= k;
}

}
