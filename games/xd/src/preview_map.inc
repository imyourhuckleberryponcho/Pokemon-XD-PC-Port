static std::vector<void*> previewModels;
static uint32_t mapRevision=0;
static std::vector<void*> retiredModels;
static bool retiring=false;
static void release_preview_models() {
  for(auto* model:retiredModels) GSmodelFree(model);
  retiredModels.clear();
  retiring=false;
}
static bool retire_preview_models(std::vector<void*>& models,uint32_t group) {
  if(models.empty()) return true;
  for(auto* model:models) GSmodelSetRenderLayer(model,0,nullptr);
  retiredModels.swap(models);
  retiring=true;
  return GSthreadCreate(1,group,0x10000,1,1,reinterpret_cast<void*>(&release_preview_models))!=nullptr;
}

static bool update_design_map() {
  using namespace room_preview;
  if(current.mapRevision==mapRevision) return true;
  auto& channel=*game.data;
  if(retiring || channel.staticGeometry.load()) return false;
  auto fail=[&] {
    std::fprintf(stderr,"[live map] cannot install revision %u, using trial archive\n",current.mapRevision);
    channel.staticGeometry.store(1);
    return false;
  };
  constexpr size_t record=0x80;
  static unsigned next=0;
  auto& anchors=designData.anchors;
  auto size=designData.map.size();
  if(size<32 || size>UINT32_MAX || anchors.size()!=current.pieceCount) return fail();
  auto* buf=static_cast<uint8_t*>(PortMem_PreviewArchive(next,record+size));
  if(!buf) return fail();
  std::memset(buf,0,record);
  std::memcpy(buf+record,designData.map.data(),size);
  if(std::getenv("XD_EDITOR_TRACE"))
    std::fprintf(stderr,"[live archive] %zu bytes\n",size);
  engine::rooms::SceneInfo info;
  std::vector<std::string> problems;
  if(!engine::rooms::HsdValidateMap(buf+record,size,problems,&info) ||
     info.models.empty() || info.models.size()<current.pieceCount ||
     HSD_ArchiveParse(buf,buf+record,uint32_t(size))!=0) return fail();
  auto sets=[](void* archive)->uint8_t* {
    auto* scene=static_cast<uint8_t*>(HSD_ArchiveGetPublicAddress(archive,"scene_data"));
    return scene && gc_rd32(scene)?static_cast<uint8_t*>(pc_ptr32(gc_rd32(scene))):nullptr;
  };
  auto* models=sets(buf);
  auto* floor=floorDataBiosGetPtr(sTarget);
  if(!models || !floor || !floor->mapResID) return fail();
  auto group=floorGetCurrentGroupID();
  auto* archive=GSresGetResource(group,floor->mapResID);
  auto* original=archive?sets(archive):nullptr;
  if(!original) return fail();
  std::vector<void*> staged;
  int32_t layer=0;
  for(size_t i=0;i<info.models.size();++i) {
    auto addr=gc_rd32(models+4*i);
    auto* m=addr?GSmodelLoad(pc_ptr32(addr),nullptr):nullptr;
    if(!m) {
      retire_preview_models(staged,group);
      return fail();
    }
    staged.push_back(m);
    GSmodelSetRenderLayer(m,1,&layer);
    if(GSmodelCanAnimate(m)) {
      GSmodelSetAnimIndex(m,0);
      GSmodelSetAnimRate(m,.5f);
      GSmodelStartAnimation(m);
    } else GSmodelSetBoundCheck(m,true);
    if(GSmodelCanTexAnimate(m)) {
      GSmodelSetTexAnimIndex(m,0);
      GSmodelSetTexAnimRate(m,.5f);
      GSmodelStartTexAnimation(m);
    }
    GSmodelSetVisibility(m,1);
  }
  if(previewModels.empty()) {
    auto base=floorReadMakeModelResID(floor->mapResID);
    for(unsigned i=0;gc_rd32(original+4*i);++i)
      if(auto* old=GSresGetResource(group,base|i)) GSmodelSetRenderLayer(old,0,nullptr);
  }
  previewModels.swap(staged);
  if(!retire_preview_models(staged,group)) return fail();
  next^=1;
  auto& bindings=xd::preview::furniture;
  bindings.clear();
  uint32_t index=uint32_t(previewModels.size())-current.pieceCount;
  for(unsigned i=0;i<current.pieceCount;++i) {
    const auto& p=anchors[i];
    bindings.push_back({index++,p.x,p.y,p.z,p.turn,p.scale});
  }
  mapRevision=current.mapRevision;
  if(std::getenv("XD_EDITOR_TRACE"))
    std::fprintf(stderr,"[live map] revision %u models %u pieces %u\n",mapRevision,unsigned(previewModels.size()),current.pieceCount);
  return true;
}
