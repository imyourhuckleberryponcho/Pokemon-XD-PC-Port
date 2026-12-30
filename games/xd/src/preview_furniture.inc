static void update_design_furniture() {
  using namespace room_preview;
  auto& bindings=xd::preview::furniture;
  if(!current.pieceCount || game.data->staticGeometry.load()) return;
  auto fallback=[] {
    game.data->staticGeometry.store(1);
    std::fprintf(stderr,"[live furniture] static geometry fallback\n");
  };
  if(designData.pieces.size()!=current.pieceCount || bindings.size()!=current.pieceCount) return fallback();
  auto* floor=floorDataBiosGetPtr(sTarget);
  if(!floor || !floor->mapResID) return fallback();
  const auto group=floorGetCurrentGroupID(),base=floorReadMakeModelResID(floor->mapResID);
  struct Original {
    void* identity=nullptr;
    PortHeroVec position{},angles{},scale{};
    PieceTransform last{};
  };
  static std::vector<Original> originals;
  static uint32_t captured=0;
  if(captured!=mapRevision) {originals.clear();captured=mapRevision;}
  originals.resize(current.pieceCount);
  for(unsigned i=0;i<current.pieceCount;++i) {
    const auto& source=bindings[i];
    const auto& t=designData.pieces[i];
    if(!(std::abs(t.x)<100000 && std::abs(t.y)<100000 && std::abs(t.z)<100000 &&
         std::abs(t.turn)<100000 && t.scale>0 && t.scale<=10000 && source.scale>0)) return fallback();
    auto* model=previewModels.empty()?GSresGetResource(group,base|source.model):
                (source.model<previewModels.size()?previewModels[source.model]:nullptr);
    if(!model) return fallback();
    auto& initial=originals[i];
    if(initial.identity!=model) {
      initial.identity=model;
      GSmodelGetPosition(model,&initial.position);
      GSmodelGetRotation(model,&initial.angles);
      GSmodelGetScale(model,&initial.scale);
      initial.last={source.x,source.y,source.z,source.turn,source.scale};
    }
    const auto& last=initial.last;
    if(t.x==last.x && t.y==last.y && t.z==last.z && t.turn==last.turn && t.scale==last.scale) continue;
    float angle=(t.turn-source.turn)*.01745329252f;
    float k=t.scale/source.scale,c=std::cos(angle)*k,s=std::sin(angle)*k;
    float x=initial.position.x-source.x,z=initial.position.z-source.z;
    PortHeroVec pos{t.x+x*c+z*s,t.y+(initial.position.y-source.y)*k,t.z+z*c-x*s};
    PortHeroVec rot=initial.angles;
    rot.y+=angle;
    PortHeroVec scale{initial.scale.x*k,initial.scale.y*k,initial.scale.z*k};
    if(t.turn!=last.turn) GSmodelSetRotation(model,&rot);
    if(t.scale!=last.scale) GSmodelSetScale(model,&scale);
    GSmodelSetPosition(model,&pos);
    if(std::getenv("XD_EDITOR_TRACE"))
      std::fprintf(stderr,"[live furniture] piece %u model %u at %.2f %.2f %.2f turn %.2f scale %.2f\n",
                   i,source.model,t.x,t.y,t.z,t.turn,t.scale);
    initial.last=t;
  }
}