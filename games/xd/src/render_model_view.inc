namespace editor {
room_preview::Mapping link;
room_preview::Motion motion{};
float fitted=0;
struct Joint {
  void* info;
  uint16_t refs,individual;
  Joint *next,*parent,*child;
  uint32_t flags;
  void* data;
  float rotation[4],scale[3],position[3];
};
constexpr uint32_t instance=1<<12,dirty=1<<6,quat=1<<17;
std::vector<Joint*> joints;
std::vector<std::pair<float*,float>> restore;
void Apply(_GSmodel* model) {
  auto* layout=reinterpret_cast<GSmodelLayout*>(model);
  auto* root=static_cast<Joint*>(layout->jobj);
  if(root && (layout->flags&0x20000)) root=root->child;
  joints.clear();
  for(auto* j=root;j && joints.size()<65536;) {
    joints.push_back(j);
    if(j->child && !(j->flags&instance)) j=j->child;
    else {
      while(j && j!=root && !j->next) j=j->parent;
      j=j && j!=root?j->next:nullptr;
    }
  }
  if(joints.size()!=motion.bones || motion.slot>=layout->animCount) return;
  for(unsigned i=0;i<motion.count && i<std::size(motion.changes);++i) {
    auto [id,c,v]=motion.changes[i];
    if(size_t(id)>=joints.size() || !std::isfinite(v) || std::abs(v)>10000) continue;
    Joint& j=*joints[id];
    float* field=nullptr;
    if(c>=1 && c<=3 && !(j.flags&quat)) field=&j.rotation[c-1],v*=0.01745329252f;
    if(c>=5 && c<=7) field=&j.position[c-5];
    if(c>=8 && c<=10) field=&j.scale[c-8];
    if(field) {restore.emplace_back(field,*field);*field+=v;}
  }
  if(!restore.empty()) for(auto* j:joints) j->flags|=dirty;
}
void Restore() {
  if(restore.empty()) return;
  for(auto it=restore.rbegin();it!=restore.rend();++it) *it->first=it->second;
  restore.clear();
  for(auto* j:joints) j->flags|=dirty;
}
void Update(_GSmodel* model) {
  auto& out=*link.data;
  if(!out.writingScene.exchange(1)) {
    motion=out.motion;
    out.writingScene.store(0);
  }
  if(!fitted) {
    PortSpeedups_SetReplayFactor(1.f);
    fitted=sView.dist*1.15f;
  }
  float a=motion.yaw*.01745329252f,b=motion.elevation*.01745329252f;
  sView.dir=Vec{std::sin(a)*std::cos(b),std::sin(b),std::cos(a)*std::cos(b)};
  sView.dist=fitted*std::clamp(motion.zoom,.35f,4.f);
  ApplyView();
  auto* layout=reinterpret_cast<GSmodelLayout*>(model);
  if(motion.slot<layout->animCount && GSmodelCanAnimate(model)) {
    if(layout->animIndex!=int(motion.slot)) GSmodelSetAnimIndex(model,motion.slot);
    GSmodelSetAnimRate(model,0);
    GSmodelSetAnimFrame(model,motion.frame);
  }
  const u32 side=sSize*2;
  if(side>1080 || out.writingImage.exchange(1)) return;
  AuroraReadbackDest dest{Key(),out.pixels,side*side*4,GX_FALSE};
  AuroraReadbackGet(sStreams[0],&dest,1);
  if(dest.found) {
    static int warmup=0;
    if(++warmup==8) {
      int n=int(side),top=n,bottom=-1;
      for(int y=0;y<n;++y) for(int x=0;x<n;++x) {
        auto* pixel=out.pixels+4*(y*n+x);
        if(std::memcmp(pixel,out.pixels,3)) {
          top=std::min(top,y);bottom=std::max(bottom,y);break;
        }
      }
      if(bottom>top && motion.zoom==1.f) {
        float shift=std::clamp((n-top-bottom-1)*.5f/n,-.20f,.20f);
        sView.target.y+=shift*fitted*.5358984f;
      }
    }
    if(warmup<14) {out.writingImage.store(0);return;}
    out.width=out.height=side;
    out.missing=joints.size()!=motion.bones || layout->animIndex!=int(motion.slot);
    if(!out.serial) std::fprintf(stderr,"[editor] %zu joints, expected %u, %u slots (model flags %X, top joint flags %X)\n",joints.size(),motion.bones,layout->animCount,
        unsigned(layout->flags),layout->jobj?static_cast<Joint*>(layout->jobj)->flags:0u);
    ++out.serial;
  }
  out.writingImage.store(0);
}
}
