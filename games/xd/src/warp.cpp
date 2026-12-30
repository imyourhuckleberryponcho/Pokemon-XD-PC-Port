#include <game/pxdvs/app/floor/floorData.h>

#include <port_speedups.h>
#include "preview_objects.h"
#include <game/gcdata.h>
#include <room_hsd.h>
#include <room_particles.h>
#include "../../../platform/video/room_preview.h"
#if !defined(_WIN32) && !defined(__ANDROID__)
extern "C" void PortXD_BackgroundGuardStart(void);
#endif
#include <cmath>
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#ifdef _WIN32
#include <excpt.h>
#include <port_seh.h>
#else
#include <port_win_compat.h>
#endif

struct PortHeroVec {
  float x, y, z;
};

extern "C" {
int32_t HSD_ArchiveParse(void*,void*,uint32_t);
void* HSD_ArchiveGetPublicAddress(void*,const char*);
void* GSmodelLoad(void*,void*);
void GSmodelFree(void*);
void* GSthreadCreate(uint8_t,uint32_t,uint32_t,uint8_t,uint8_t,void*);
void GSmodelSetRenderLayer(void*,int32_t,int32_t*);
void GSmodelSetBoundCheck(void*,bool);
void GSmodelSetVisibility(void*,uint8_t);
uint8_t GSmodelCanAnimate(void*);
uint8_t GSmodelCanTexAnimate(void*);
void GSmodelSetAnimIndex(void*,int32_t);
void GSmodelSetAnimRate(void*,float);
void GSmodelStartAnimation(void*);
void GSmodelSetTexAnimIndex(void*,int32_t);
void GSmodelSetTexAnimRate(void*,float);
void GSmodelStartTexAnimation(void*);
uint32_t floorGetCurrentGroupID();
uint32_t floorReadMakeModelResID(uint32_t);
void GSmodelGetPosition(void*,PortHeroVec*);
void GSmodelGetRotation(void*,PortHeroVec*);
void GSmodelGetScale(void*,PortHeroVec*);
void GSmodelSetPosition(void*,PortHeroVec*);
void GSmodelSetRotation(void*,PortHeroVec*);
void GSmodelSetScale(void*,PortHeroVec*);
void* GSresGetResource(uint32_t group,uint32_t id);
void* PortMem_PreviewArchive(unsigned,size_t);
uint8_t* GSparticleLoad(void*);
void GSparticleFree(void*);
void* GSmemAllocAlign(uint32_t,uint16_t);
void GSmemFree(void*);
void GSparticleDestroyAllGenerators(void*,bool);
void* GSparticleCreateGenerator(void*,int,int);
int GSparticleIsGeneratorAlive(void*);
void GSparticleSetGeneratorPosition(void*,PortHeroVec*);
void GSparticleSetGeneratorRotation(void*,float*);
void GSparticleSetParticleTextureScaling(void*,uint8_t);
void GSparticleSetRandomVelocityScaling(void*,uint8_t);
void* peopleBiosGetTresureIDToPeopleWork(uint32_t id);
void peopleSetDisp(uint32_t group,uint32_t id,uint8_t show);
void peopleSetRot(uint32_t group,uint32_t id,PortHeroVec* rot);
void* peopleGet(uint32_t group, uint32_t id);
void peopleSetPosXYZ(int32_t group,int32_t id,float x,float y,float z);
void heroMoveGetHeroPos(PortHeroVec* pos);
void heroMoveGetHeroRot(PortHeroVec* rot);
void (*PortInput_SetFrameHook(void (*hook)(uint32_t frame)))(uint32_t frame);

void floorLink(u32 floorID, u32 posIndex);
s32 GSfloorGetCurrent(void);
s32 floorGetNextChangeID(void);
int floorGetFloorState(void);
FloorData* floorDataBiosGetPtr(u32 key);
u32 floorDataBiosGetFileGroupID(FloorData* floor);
u16* GSmsgGetGSchar(u32 key);
extern u32* floordata_number;
extern FloorData* floordata;
}

namespace {

void (*sPrevious)(uint32_t) = nullptr;
bool sList = false;
uint32_t sTarget = 0, sEntrance = 0, sFrom = 600, sExitAfter = 0;
enum class Phase { Waiting, Changing, Arrived } sPhase = Phase::Waiting;
const char* sEditorStart = nullptr;
uint32_t sArrivedFrame = 0, sTries = 0;

void finish(int code) {
  std::fflush(stdout);
  std::fflush(stderr);
  std::_Exit(code);
}

void list_floors() {
  const uint32_t n = *floordata_number;
  std::printf("[warp] %u floors\n", n);
  for (uint32_t i = 0; i < n; i++) {
    FloorData* f = &floordata[i];
    std::printf("[warp] floor 0x%03X area %u kind %u group 0x%08X place 0x%08X\n", f->floorID, f->area, f->kind,
                floorDataBiosGetFileGroupID(f), f->placeName);
  }
}

#include "preview_bank.inc"
static room_preview::Payload incoming,designData;

static void update_design_effects() {
  using namespace room_preview;
  static Scene last{};
  static void* previousBank=nullptr;
  static std::vector<void*> handles;
  static std::vector<Effect> lastEffects;
  static unsigned failed=0;
  if(current.effectCount!=designData.effects.size()) {missing=current.effectCount;return;}
  auto* base=xd::preview::particleResource?
      GSresGetResource(floorGetCurrentGroupID(),xd::preview::particleResource):nullptr;
  bool custom=current.bankRevision!=0;
  if(custom && base && previousBank==base) {
    GSparticleDestroyAllGenerators(base,true);
    previousBank=nullptr;
  }
  if(custom && !prepare_preview_banks(current.bankRevision,designData.bank)) {
    missing=previewBankRetiring?0:current.effectCount;
    return;
  }
  auto bankAt=[&](unsigned index)->void* {
    if(!custom) return index==0?base:nullptr;
    return index<previewBanks.size()?previewBanks[index].handle:nullptr;
  };
  void* bank=bankAt(0);
  if(!bank) {missing=current.effectCount;return;}
  bool changed=current.bankRevision!=last.bankRevision;
  if(changed) std::fprintf(stderr,"[live bank] revision %u bytes %zu\n",current.bankRevision,designData.bank.size());
  bool reset=changed || !ready || bank!=previousBank || current.replay!=last.replay || current.effectCount!=last.effectCount;
  for(unsigned i=0;i<current.effectCount;++i) {
    auto& fx=designData.effects[i];
    auto& valid=xd::preview::generators;
    if(!bankAt(fx.bank) || (custom?!previewBanks[fx.bank].info.Find(fx.id):
       std::find(valid.begin(),valid.end(),fx.id)==valid.end()) ||
       !std::isfinite(fx.x) || !std::isfinite(fx.y) || !std::isfinite(fx.z) || !std::isfinite(fx.turn)) {
      missing=current.effectCount;return;
    }
    if(!reset && (fx.id!=lastEffects[i].id || fx.bank!=lastEffects[i].bank)) reset=true;
  }
  if(reset) {
    if(custom) for(auto& b:previewBanks) GSparticleDestroyAllGenerators(b.handle,true);
    else GSparticleDestroyAllGenerators(bank,true);
    previousBank=bank;failed=0;
    handles.resize(current.effectCount);
    std::fprintf(stderr,"[live effects] %u generators, replay %u\n",current.effectCount,current.replay);
    for(unsigned i=0;i<current.effectCount;++i) {
      auto* g=handles[i]=GSparticleCreateGenerator(bankAt(designData.effects[i].bank),designData.effects[i].id,0);
      if(!g) {++failed;continue;}
      GSparticleSetParticleTextureScaling(g,1);
      GSparticleSetRandomVelocityScaling(g,1);
    }
  }
  if(reset) std::fprintf(stderr,"[live effects] %u active in %u banks\n",current.effectCount-failed,custom?unsigned(previewBanks.size()):1);
  missing=failed;
  for(unsigned i=0;i<current.effectCount;++i) {
    auto& fx=designData.effects[i];
    if(!reset && !std::memcmp(&fx,&lastEffects[i],sizeof(fx))) continue;
    auto* g=handles[i];
    if(!g || !GSparticleIsGeneratorAlive(g)) continue;
    PortHeroVec p{fx.x,fx.y,fx.z};
    float r[3]={0,fx.turn*.01745329252f,0};
    GSparticleSetGeneratorPosition(g,&p);
    GSparticleSetGeneratorRotation(g,r);
    std::fprintf(stderr,"[live effect] %u id %d at %.2f %.2f %.2f turn %.1f\n",i,fx.id,fx.x,fx.y,fx.z,fx.turn);
  }
  last=current;
  lastEffects=designData.effects;
}

#include "preview_map.inc"
#include "preview_furniture.inc"

void update_editor() {
  using namespace room_preview;
  auto& link=*game.data;
  if(!link.writingScene.exchange(1)) {
    if(xd::preview::designFloor==sTarget) incoming.receive(link,current,designData);
    else current=link.scene;
    link.writingScene.store(0);
  }
  if(current.floor==-1) current.floor=int(sTarget);
  if(current.floor!=int(sTarget) || !(current.span>=20 && current.span<=20000) ||
     !std::isfinite(current.yaw) || !std::isfinite(current.tilt)) return;
  for(float n:current.center) if(!std::isfinite(n)) return;
  static uint32_t ids[capacity]{};
  static int visible[capacity]{};
  unsigned count=0;
  missing=0;
  if(xd::preview::designFloor==sTarget) {
    PortSpeedups_SetReplayFactor(current.slowMotion ? 0.25f : 1.f);
    update_design_effects();
    if(update_design_map()) update_design_furniture();
    ready=true;
    return;
  }
  for(auto& row:xd::preview::bindings) {
    if(row.floor!=sTarget) continue;
    const auto& obj=current.objects[row.index];
    auto& id=ids[row.index];
    if(!row.chest) id=row.id;
    else if(!id) {
      auto* work=peopleBiosGetTresureIDToPeopleWork(row.id);
      if(work) for(unsigned i=0;i<256;++i) {
        if(peopleGet(row.group,0x7fff0000u+i)==work) {id=0x7fff0000u+i;break;}
      }
    }
    if(!id || !peopleGet(row.group,id)) continue;
    auto& shown=visible[row.index];
    int desired=obj.visible?1:-1;
    if(shown!=desired) {
      peopleSetDisp(row.group,id,obj.visible!=0);
      shown=desired;
    }
    if(!obj.visible || !std::isfinite(obj.x) || !std::isfinite(obj.y) ||
       !std::isfinite(obj.z) || !std::isfinite(obj.angle)) continue;
    ++count;
    peopleSetPosXYZ(row.group,id,obj.x,obj.y,obj.z);
    PortHeroVec rot{0,obj.angle*.01745329252f,0};
    peopleSetRot(row.group,id,&rot);
  }
  for(auto& obj:current.objects) if(obj.visible) ++missing;
  missing=missing>count?missing-count:0;
  static Scene previous{};
  if(!ready || std::memcmp(&previous,&current,sizeof(Scene))) {
    std::fprintf(stderr,"[live room] %u visible, %u missing, chest 0 at %.2f %.2f %.2f, yaw %.1f\n",
      count,missing,current.objects[0].x,current.objects[0].y,current.objects[0].z,current.yaw);
    previous=current;
  }
  ready=true;
}

void on_frame(uint32_t frame) {
  if (sPrevious != nullptr) {
    sPrevious(frame);
  }
  if (sList) {
    if (floordata_number != nullptr && floordata != nullptr && frame >= 2) {
      list_floors();
      finish(0);
    }
    return;
  }
  if (frame < sFrom) {
    return;
  }
  const s32 current = GSfloorGetCurrent();
  switch (sPhase) {
  case Phase::Waiting:
    if (sTries == 0) {
      if(auto* preview=room_preview::game.data) {
        bool design=xd::preview::designFloor!=UINT32_MAX;
        if(!design && xd::preview::bindings.empty()) {
          std::fprintf(stderr,"[live room] no visual rows loaded\n");
          finish(4);
        }
        auto floor=design?xd::preview::designFloor:xd::preview::bindings.front().floor;
        if(sTarget==UINT32_MAX) sTarget=floor;
        if(sTarget!=floor) {
          std::fprintf(stderr,"[live room] floor mismatch, expected %u\n",floor);
          finish(4);
        }
        preview->resolvedFloor.store(int32_t(floor));
      }
      if (floorDataBiosGetPtr(sTarget) == nullptr) {
        std::fprintf(stderr, "[warp] floor 0x%X is not in the floor table\n", sTarget);
        finish(4);
      }
      std::fprintf(stderr, "[warp] game frame %u: from floor 0x%X to floor 0x%X (entrance %u)\n", frame,
                   (unsigned)current, sTarget, sEntrance);
    }
    sTries++;
    floorLink(sTarget, sEntrance);
    if (floorGetNextChangeID() == (s32)sTarget) {
      std::fprintf(stderr, "[warp] game frame %u: change started (after %u tries)\n", frame, sTries);
      sPhase = Phase::Changing;
    } else if (sTries % 600 == 0) {
      std::fprintf(stderr, "[warp] game frame %u: still refused after %u tries (floor 0x%X)\n", frame, sTries,
                   (unsigned)current);
    }
    break;
  case Phase::Changing:
    if (current == (s32)sTarget && floorGetFloorState() != 0) {
      std::fprintf(stderr, "[warp] game frame %u: arrived on floor 0x%X (loaded, running)\n", frame, sTarget);
      sPhase = Phase::Arrived;
      sArrivedFrame = frame;
    }
    break;
  case Phase::Arrived:
    if (sEditorStart && frame >= sArrivedFrame + 45) {
      if(!room_preview::game.data) PortSpeedups_SetReplayFactor(1.f);
      float x,y,z;
      if (std::sscanf(sEditorStart,"%f,%f,%f",&x,&y,&z)==3 &&
          std::isfinite(x) && std::isfinite(y) && std::isfinite(z) && peopleGet(0,0x64)) {
        peopleSetPosXYZ(0,0x64,x,y,z);
        std::fprintf(stderr,"[editor] placed hero at %.2f %.2f %.2f\n",x,y,z);
      }
      sEditorStart=nullptr;
    }
    if(room_preview::game.data && frame>=sArrivedFrame+480) {
      if(!room_preview::ready) {
        PortSpeedups_SetReplayFactor(1.f);
        if(peopleGet(0,0x64)) peopleSetDisp(0,0x64,0);
      }
      if(current==(s32)sTarget && floorGetFloorState()!=0) update_editor();
      else room_preview::ready=false;
    }
    if (sExitAfter != 0 && frame >= sArrivedFrame + sExitAfter) {
      std::fprintf(stderr, "[warp] game frame %u: %u frames on floor 0x%X, exiting\n", frame, sExitAfter, sTarget);
      finish(0);
    }
    break;
  }
  if (frame % 60 == 0) {
    std::fprintf(stderr, "[warp] game frame %u: floor 0x%X\n", frame, (unsigned)current);
  }
}

}

namespace GSscript { class Tiga; }
GSscript::Tiga* floorGetCurentScriptIfReady();
extern "C" void PortXD_RoomEffectsFrame(void) {
  using namespace xd::rooms;
  static uint32_t active=UINT32_MAX,group=0;
  if(floorBanks.empty()) return;
  if(!floorGetCurentScriptIfReady()) {active=UINT32_MAX;return;}
  auto floor=uint32_t(GSfloorGetCurrent());
  if(!floorGetFloorState() || floor==UINT32_MAX) {active=UINT32_MAX;return;}
  auto currentGroup=floorGetCurrentGroupID();
  if(active==floor && group==currentGroup) return;
  active=floor;group=currentGroup;
  unsigned count=0,banks=0,expected=0;
  for(const auto& row:floorBanks) {
    if(row.floor!=floor) continue;
    expected+=unsigned(row.effects.size());
    auto* bank=GSresGetResource(group,row.resource);
    if(!bank) continue;
    ++banks;
    GSparticleDestroyAllGenerators(bank,true);
    for(const auto& fx:row.effects) {
      auto* g=GSparticleCreateGenerator(bank,fx.id,0);
      if(!g) continue;
      GSparticleSetParticleTextureScaling(g,1);
      GSparticleSetRandomVelocityScaling(g,1);
      PortHeroVec pos{fx.x,fx.y,fx.z};
      float rot[3]={0,fx.turn*.01745329252f,0};
      GSparticleSetGeneratorPosition(g,&pos);
      GSparticleSetGeneratorRotation(g,rot);
      ++count;
    }
  }
  if(expected) std::fprintf(stderr,"[room effects] floor %u: %u active in %u banks (%u requested)\n",floor,count,banks,expected);
}

extern "C" void PortXD_WarpStart(void) {
  const char* warp = std::getenv("XD_WARP");
  if (warp == nullptr || warp[0] == '\0') {
    return;
  }
  if (std::strcmp(warp, "list") == 0) {
    sList = true;
  } else {
    char* end = nullptr;
    sTarget = (uint32_t)std::strtoul(warp, &end, 0);
    if (end != nullptr && *end == ':') {
      sEntrance = (uint32_t)std::strtoul(end + 1, &end, 0);
    }
    if (end != nullptr && *end == '@') {
      sFrom = (uint32_t)std::strtoul(end + 1, &end, 10);
    }
    const char* exitAfter = std::getenv("XD_WARP_EXIT");
    if (exitAfter != nullptr && exitAfter[0] != '\0') {
      sExitAfter = (uint32_t)std::strtoul(exitAfter, nullptr, 10);
    }
    std::fprintf(stderr, "[warp] XD_WARP: floor 0x%X entrance %u from game frame %u\n", sTarget, sEntrance, sFrom);
  }
  sEditorStart=std::getenv("XD_EDITOR_START");
  if(sEditorStart) {
    if(auto name=std::getenv("XD_EDITOR_VIEW")) {
      room_preview::game.open(name,false);
#if !defined(_WIN32) && !defined(__ANDROID__)
      PortXD_BackgroundGuardStart();
#endif
    }
    PortSpeedups_SetReplayFactor(16.f);
  }
  sPrevious = PortInput_SetFrameHook(on_frame);
}

extern "C" int PortXD_ReportHero(char* out, int size) {
  if (out == nullptr || size < 96) {
    return 0;
  }
  out[0] = '\0';
  PORT_SEH_TRY {
    const s32 current = GSfloorGetCurrent();
    if (current <= 0) {
      return 0;
    }
    PortHeroVec pos = {0.0f, 0.0f, 0.0f}, rot = {0.0f, 0.0f, 0.0f};
    heroMoveGetHeroPos(&pos);
    if (pos.x == 0.0f && pos.y == 0.0f && pos.z == 0.0f) {
      return 0;
    }
    heroMoveGetHeroRot(&rot);
    std::snprintf(out, static_cast<size_t>(size), "hero position %.2f %.2f %.2f, facing %.1f degrees, floor 0x%03X", pos.x,
                  pos.y, pos.z, rot.y * 57.29578f, static_cast<unsigned>(current));
    return 1;
  } PORT_SEH_EXCEPT {
    out[0] = '\0';
    return 0;
  }
}

extern "C" int PortXD_ReportMap(char* out, int size) {
  if (out == nullptr || size < 32) {
    return 0;
  }
  out[0] = '\0';
  PORT_SEH_TRY {
    const s32 current = GSfloorGetCurrent();
    if (current <= 0) {
      return 0;
    }
    int n = 0;
    FloorData* floor = floorDataBiosGetPtr(static_cast<u32>(current));
    const u16* name = floor != nullptr && floor->placeName != 0 ? GSmsgGetGSchar(floor->placeName) : nullptr;
    for (int i = 0; name != nullptr && i < 80 && n + 4 < size - 16; i++) {
      const u16 c = name[i];
      if (c == 0 || c == 0xFFFF) {
        break;
      }
      if (c < 0x80) {
        out[n++] = static_cast<char>(c);
      } else if (c < 0x800) {
        out[n++] = static_cast<char>(0xC0 | c >> 6);
        out[n++] = static_cast<char>(0x80 | (c & 0x3F));
      } else {
        out[n++] = static_cast<char>(0xE0 | c >> 12);
        out[n++] = static_cast<char>(0x80 | (c >> 6 & 0x3F));
        out[n++] = static_cast<char>(0x80 | (c & 0x3F));
      }
    }
    std::snprintf(out + n, static_cast<size_t>(size - n), n > 0 ? " (0x%03X)" : "0x%03X", static_cast<unsigned>(current));
    return 1;
  } PORT_SEH_EXCEPT {
    out[0] = '\0';
    return 0;
  }
}
