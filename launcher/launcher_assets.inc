namespace {
using DiscPtr=std::unique_ptr<PortDiscReader,decltype(&PortDisc_ReaderClose)>;
bool ReadRoomMap(PortDiscReader* reader,const std::string& path,Bytes& map,Bytes* collision=nullptr,std::vector<engine::rooms::RoomInputs::NamedFile>* banks=nullptr) {
  size_t size=0;
  std::unique_ptr<uint8_t,decltype(&PortDisc_Free)> raw(PortDisc_ReaderReadFile(reader,path.c_str(),&size),PortDisc_Free);
  FsysArchive archive{};
  if(!raw || !Fsys_Open(raw.get(),size,&archive)) return false;
  for(uint32_t i=0;i<archive.count;i++) {
    FsysEntry e{};
    if(!Fsys_Entry(&archive,i,&e) || e.size>32*1024*1024) continue;
    if(banks && e.type==10) {
      uint32_t n=0;
      std::unique_ptr<uint8_t,decltype(&std::free)> data(Fsys_Extract(&archive,i,&n),std::free);
      if(!data || n!=e.size) return false;
      std::string name=e.fullName && *e.fullName?e.fullName:e.name?e.name:"";
      auto dot=name.find('.');
      if(dot!=std::string::npos && dot) name.resize(dot);
      banks->emplace_back(name,Bytes(data.get(),data.get()+n));
    }
    Bytes* target=e.type==1?&map:e.type==3?collision:nullptr;
    if(!target || !target->empty()) continue;
    uint32_t n=0;
    std::unique_ptr<uint8_t,decltype(&std::free)> bytes(Fsys_Extract(&archive,i,&n),std::free);
    if(bytes && n==e.size) target->assign(bytes.get(),bytes.get()+n);
  }
  return !map.empty();
}
bool SourceName(const std::string& s) {
  return !s.empty() && s.size()<=128 && s.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")==std::string::npos;
}
bool LocalPart(const std::string& s) {
  return s.starts_with("parts/") && (s.ends_with(".glb") || s.ends_with(".png")) && SourceName(s.substr(6,s.size()-10));
}
}
std::string EffectSource(const Effect& e) {
  return e.file.empty()?e.bank:e.bank+" / "+e.file;
}
std::string RoomAsset::Label() const {
  if(Custom()) return source.substr(6,source.size()-10);
  if(layer>=0) return "M"+std::to_string(model)+" J"+std::to_string(joint)+" T"+std::to_string(mesh)+" L"+std::to_string(layer);
  return "M"+std::to_string(model)+" J"+std::to_string(joint)+(Material()?" T"+std::to_string(mesh):"");
}
std::string RoomAsset::Key() const {return source+" "+Label();}
std::string RoomTitle(std::string name) {
  static const std::map<std::string,std::string> places={
    {"M1","Phenac"},{"M2","Pyrite"},{"M3","Agate"},{"M5","HQ Lab"},{"M6","Gateon"},
    {"D1","Cipher Lab"},{"D2","Mt. Battle"},{"D3","S.S. Libra"},{"D4","Realgam Tower"},
    {"D5","Shadow Factory"},{"D6","Citadark Isle"},{"D7","Orre Colosseum"},
    {"S1","Outskirt Stand"},{"S2","Desert base"},{"S3","Kaminko's House"},
    {"T1","Ancient Colosseum"},{"B1","Battle stage"},{"esaba","Poke Spot"}
  };
  static const std::map<std::string,std::string> words={
    {"out","Outdoors"},{"bf","Battle"},{"pc","Pokemon Center"},{"labo","Lab"},
    {"colo","Colosseum"},{"rest","Rest stop"},{"rl","Relic"},{"ev","Event"},
    {"cabine","Cabin"},{"ship","Ship"},{"uranai","Fortune teller"}
  };
  if(name=="esaba_A" || name=="esaba_B" || name=="esaba_C")
    return (name.back()=='A'?"Rock":name.back()=='B'?"Oasis":"Cave")+std::string(" Poke Spot");
  std::string title;
  for(size_t at=0;at<name.size();) {
    size_t end=name.find('_',at);
    auto word=name.substr(at,end-at);
    if(!at && places.count(word)) word=places.at(word);
    else if(words.count(word)) word=words.at(word);
    else if(word.size()==6 && word.starts_with("house")) word="House "+word.substr(5);
    else if(!word.empty()) word[0]=char(std::toupper((unsigned char)word[0]));
    if(!title.empty() && (title==word || title.ends_with(" "+word))) {
      if(end==std::string::npos) break;
      at=end+1;continue;
    }
    if(!title.empty()) title+=" ";
    title+=word;
    if(end==std::string::npos) break;
    at=end+1;
  }
  return title;
}
std::string RoomAsset::KnownName() const {
  if(Custom()) {
    auto title=Label();
    auto split=title.rfind('_');
    if(split!=std::string::npos && title.size()-split==13) title.resize(split);
    return title.empty()?(Material()?"Imported image":"Imported model"):RoomTitle(title);
  }
  static const std::map<std::string,std::string> known={
    {"M3_houseD_1F M0 J32","Bookcase"},{"M3_houseD_1F M1 J15","Chair"},
    {"M3_houseD_1F M1 J16","Opposite chair"},{"M3_houseD_1F M0 J25","Reading table"},
    {"M3_houseC_1F M1 J1","Sofa"},{"M3_houseC_1F M0 J45","Side table"},
    {"M3_houseD_1F M0 J12","Counter"},{"M3_houseD_1F M1 J4","Rug"},
    {"M3_houseC_1F M0 J111","Shelves"},{"M3_houseC_1F M0 J54","Flowers"},
    {"M3_houseD_1F M0 J5","Short bookcase"},{"M3_houseD_1F M0 J6","Books"},
    {"M3_houseD_1F M0 J4","Books and shadow"},{"M3_houseD_1F M1 J5","Entry mat"},
    {"M3_houseA_1F M1 J3","Parquet floor"},{"M3_houseA_1F M1 J1","Doormat"},
    {"M3_houseD_1F M0 J8","House walls"},{"M3_houseA_1F M0 J1","House trim"},
    {"esaba_B M2 J2","Fern"},{"D2_out M0 J51","Shrubs"},{"esaba_B M5 J0","Palm saplings"},
    {"esaba_B M2 J28","Leaf cluster"},{"M3_out M6 J92","Mossy trunk"},{"M3_out M6 J143","Tree roots"},
    {"esaba_A M3 J5","Rock ridge"},{"esaba_A M3 J6","Small rocks"},{"esaba_B M4 J12","Palm grove"},
    {"esaba_B M9 J1","Oasis pool"},{"esaba_B M8 J0","Shore"},{"esaba_C M2 J4","Stalagmites"},
    {"esaba_C M2 J2","Cave pool"},{"M1_gym_B1 M1 J24","Sandstone"},
    {"S2_out_1 M1 J138","Rock spires"},{"S2_out_1 M1 J140","Rock spires 2"},
    {"S2_out_1 M1 J41","Boulder"},{"S2_out_1 M1 J131","Boulder 2"},{"S2_out_1 M1 J135","Rock arch"}
  };
  auto it=known.find(source+" M"+std::to_string(model)+" J"+std::to_string(joint));
  if(it==known.end() || layer>=0) return {};
  if(!Material()) return it->second;
  return it->second+" "+std::to_string(mesh+1);
}
namespace {
struct CatalogItem { uint32_t key; uint16_t label; };
struct CatalogRoom { const char* name; unsigned first,last; };
#include "launcher_catalog.inc"
}
const AssetInfo& RoomAsset::Info() const {
  static const AssetInfo imported={"","Imported","local custom"};
  static const AssetInfo other={"","Unlisted",""};
  if(Custom()) return imported;
  if(model<0 || model>=32 || joint<0 || joint>=1024 || mesh< -1 || mesh>=127 || layer< -1 || layer>=7) return other;
  auto room=std::lower_bound(std::begin(catalogRooms),std::end(catalogRooms),source,
    [](const CatalogRoom& r,const auto& name){return name>r.name;});
  if(room==std::end(catalogRooms) || source!=room->name) return other;
  unsigned key=(((model*1024+joint)*128+mesh+1)*8+layer+1);
  auto end=catalogItems+room->last;
  auto item=std::lower_bound(catalogItems+room->first,end,key,
    [](const CatalogItem& item,unsigned value){return item.key<value;});
  return item!=end && item->key==key?catalogLabels[item->label]:other;
}
std::string AssetLibrary::Name(const RoomAsset& a) const {
  auto key=a.Key();
  if(auto it=names.find(key);it!=names.end()) return it->second;
  if(auto it=titles.find(key);it!=titles.end()) return it->second;
  auto known=a.KnownName();
  if(!known.empty()) return known;
  if(*a.Info().title) return a.Info().title;
  return RoomTitle(a.source)+(a.Material()?" surface ":" piece ")+std::to_string(a.joint+1);
}
void AssetLibrary::LoadNames(const Path& folder) {
  if(!labels.path.empty()) return;
  std::error_code ec;
  auto root=fs::canonical(folder,ec);
  if(ec) return;
  labels.path=root/"room_labels.txt";
  if(!Read(labels.path,labels.original,labels.existed)) {labels={};return;}
  std::istringstream in(labels.original);
  for(std::string line;std::getline(in,line);) {
    auto tab=line.find('\t');
    if(tab!=std::string::npos && tab+1<line.size()) names[line.substr(0,tab)]=line.substr(tab+1);
  }
}
bool AssetLibrary::Rename(const RoomAsset& a,const std::string& name) {
  if(name.size()>80 || name.find_first_of("\r\n\t")!=std::string::npos) return false;
  auto next=names;
  if(name.find_first_not_of(' ')==std::string::npos) next.erase(a.Key());
  else next[a.Key()]=name;
  std::string text="\n";
  for(auto& [id,title]:next) text+=id+"\t"+title+"\n";
  if(!labels.Save(text,false)) return false;
  names=std::move(next);refresh=true;return true;
}
AssetLibrary::~AssetLibrary() {stop=true;if(task.valid()) task.wait();}
void AssetLibrary::Begin(const std::string& path,const Path& folder) {
  if(path==disc) return;
  stop=true;if(task.valid()) task.wait();
  emitters.clear();selectedFx=-1;fxFilter.clear();
  stop=false;scanned=0;total=0;disc=path;
  refresh=true;entries.clear();titles.clear();source.clear();category.clear();page=0;
  settings=folder/"room_assets.txt";
  favorites.clear();recent.clear();
  std::ifstream in(settings);
  for(std::string line;std::getline(in,line) && favorites.size()+recent.size()<4096;)
    if(line.size()>2 && line.size()<256) (line[0]=='F'?favorites:recent).push_back(line.substr(2));
  if(!disc.empty()) task=std::async(std::launch::async,[this]{return Scan();});
}
void AssetLibrary::Remember(const std::string& key,bool favorite) {
  refresh=true;
  auto& list=favorite?favorites:recent;
  bool existed=std::erase(list,key)>0;
  if(!favorite || !existed) list.insert(list.begin(),key);
  if(recent.size()>32) recent.resize(32);
  std::ofstream out(settings);
  for(auto& k:favorites) out<<"F "<<k<<"\n";
  for(auto& k:recent) out<<"R "<<k<<"\n";
}
bool AssetLibrary::Poll() {
  if(!task.valid()) return true;
  if(task.wait_for(std::chrono::seconds(0))!=std::future_status::ready) return false;
  entries=task.get();titles.clear();
  std::map<std::pair<std::string,std::string>,int> counts;
  for(auto& a:entries) {
    auto title=a.KnownName();
    if(title.empty()) title=a.Info().title;
    if(title.empty()) {
      auto group=a.Material()?(a.layer>=0?"Image":a.width>a.depth?"Wide texture":a.width<a.depth?"Tall texture":"Texture"):a.description;
      title=group+" "+std::to_string(++counts[{a.source,group}]);
    }
    titles.emplace(a.Key(),title);
  }
  return true;
}
#include "launcher_effects.inc"
std::vector<RoomAsset> AssetLibrary::Scan() {
  emitters.clear();
  using namespace engine::rooms;
  DiscPtr reader(PortDisc_ReaderOpen(disc.c_str()),PortDisc_ReaderClose);
  std::vector<RoomAsset> result;
  using Layout=std::vector<std::array<uint32_t,4>>;
  std::map<Layout,int> owners;
  std::map<size_t,Layout> inherited;
  if(!reader) return result;
  std::vector<std::string> files;
  PortDisc_ReaderListFiles(reader.get(),[](const char* name,uint32_t,void* data){
    std::string path=name;
    if(path.ends_with(".fsys") || path.ends_with(".FSYS")) static_cast<std::vector<std::string>*>(data)->push_back(path);
  },&files);
  std::sort(files.begin(),files.end());total=int(files.size());
  for(auto& path:files) {
    if(stop) break;
    ++scanned;
    Bytes map;
    std::vector<RoomInputs::NamedFile> banks;
    if(!ReadRoomMap(reader.get(),path,map,nullptr,&banks)) continue;
    HsdArchive arc;SceneInfo scene;std::vector<std::string> errors;
    if(!HsdParse(map.data(),map.size(),arc,errors) || !HsdListScene(arc,scene,errors)) continue;
    auto room=path.substr(path.find_last_of("/\\")+1);room.resize(room.size()-5);
    size_t firstEffect=emitters.size();
    for(auto& [name,bytes]:banks) ReadEmitters(room,name,bytes,emitters);
    std::set<std::array<uint32_t,4>> pictures;
    for(int i=0;i<int(scene.models.size());++i) {
      auto& model=scene.models[i];
      std::vector<int> contents(model.joints.size());
      for(auto it=model.joints.rbegin();it!=model.joints.rend();++it) {
        auto& flags=contents[it->number];
        if(it->dobjs || (it->flags&0x1000)) flags|=1;
        if(it->flags&32) flags|=2;
        if(it->parent>=0) contents[it->parent]|=flags;
      }
      for(auto& joint:model.joints) {
        if(!joint.dobjs && !arc.U32(joint.offset+8)) continue;
        RoomAsset a{room,i,joint.number};
        if(joint.box) {
          a.width=std::max(1.f,joint.boxMax[0]-joint.boxMin[0]);
          a.depth=std::max(1.f,joint.boxMax[2]-joint.boxMin[2]);
        }
        float height=joint.boxMax[1]-joint.boxMin[1],span=std::max(a.width,a.depth);
        a.description=!joint.dobjs?"Group":!joint.box?"Part":height<1?"Flat piece":
          span>90?"Large piece":height>span*1.6f?"Tall piece":span>height*3?"Wide piece":
          std::min(a.width,a.depth)<1?"Panel":std::max(span,height)<8?"Small prop":"Prop";
        if(contents[joint.number]==2) {
          Layout layout;
          for(size_t k=joint.number;k<model.joints.size();++k) {
            auto& child=model.joints[k];
            if(int(k)!=joint.number && child.depth<=joint.depth) break;
            if(!(child.flags&32)) continue;
            auto node=arc.U32(child.offset+16);
            if(!node || !arc.InData(node,8)) continue;
            int id=int((arc.U32(node+4)>>6)&0xffffff);
            layout.push_back({uint32_t(id),arc.U32(child.offset+44),arc.U32(child.offset+48),arc.U32(child.offset+52)});
            if(a.linkedFx<0) for(size_t fx=firstEffect;fx<emitters.size();++fx)
              if(emitters[fx].effect.id==id) a.linkedFx=int(fx);
          }
          if(a.linkedFx>=0) {
            auto [it,added]=owners.emplace(layout,a.linkedFx);
            if(!added && it->second!=a.linkedFx) it->second=-1;
          } else if(!layout.empty()) inherited.emplace(result.size(),std::move(layout));
        }
        if(!(contents[joint.number]&1)) {
          a.reference=true;
          a.issue=(contents[joint.number]&2)?"Emitter locations only. No standalone mesh.":"Joint layout only. No standalone mesh.";
        }
        result.push_back(a);
        if(!joint.dobjs || (joint.flags&0x4020)) continue;
        auto obj=arc.U32(joint.offset+0x10);
        for(int k=0;k<joint.dobjs && obj && arc.InData(obj,16);++k,obj=arc.U32(obj+4)) {
          auto mat=arc.U32(obj+8);
          if(!mat || !arc.InData(mat,12)) continue;
          auto tex=arc.U32(mat+8);
          for(int n=0;n<64 && tex && arc.InData(tex,0x54);++n,tex=arc.U32(tex+4)) {
            auto img=arc.U32(tex+0x4C);
            if(!img || !arc.InData(img,12) || !arc.U32(img)) continue;
            auto palette=arc.U32(tex+0x50);
            if(!pictures.insert({arc.U32(img),arc.U32(img+4),arc.U32(img+8),
                palette && arc.InData(palette,4)?arc.U32(palette):0}).second) continue;
            RoomAsset picture{room,i,joint.number,k};
            picture.layer=n;
            picture.width=float((arc.data[img+4]<<8)|arc.data[img+5]);
            picture.depth=float((arc.data[img+6]<<8)|arc.data[img+7]);
            result.push_back(picture);
          }
        }
      }
    }
    std::vector<SurfaceInfo> surfaces;
    ShapeListSurfaces(arc,scene,surfaces);
    for(auto& t:surfaces) {
      if(!t.texture && t.usable) continue;
      RoomAsset a{room,t.model,t.joint,t.mesh};
      if(!t.usable) {
        a.issue=t.why;
        auto& j=scene.models[t.model].joints[t.joint];
        auto obj=arc.U32(j.offset+16);
        if(j.dobjs==1 && obj && arc.InData(obj,16)) {
          auto mat=arc.U32(obj+8);
          if(mat && arc.InData(mat,12) && !arc.U32(mat+8)) {
            a.reference=true;
            a.issue="Showing source geometry. This animated surface has no texture image.";
          }
        }
      }
      a.width=float(t.textureWidth);a.depth=float(t.textureHeight);
      result.push_back(a);
    }
  }
  for(auto& [index,layout]:inherited) {
    auto& a=result[index];
    if(auto it=owners.find(layout);it!=owners.end()) a.linkedFx=it->second;
    if(a.linkedFx>=0) continue;
    auto parent=a.source;
    if(parent.ends_with("_bf")) parent.resize(parent.size()-3);
    else if(parent.ends_with("_field")) parent.resize(parent.size()-6);
    else continue;
    for(size_t i=0;i<emitters.size();++i) {
      auto key=emitters[i].effect;
      if(key.bank!=parent || key.id!=int(layout.front()[0])) continue;
      a.linkedFx=int(i);
      std::set<int> missing;
      for(auto& point:layout) {
        key.id=int(point[0]);
        if(!FindEffect(key)) missing.insert(key.id);
      }
      if(!missing.empty()) {
        a.issue+=" Missing generator IDs in "+parent+":";
        for(auto id:missing) a.issue+=" "+std::to_string(id);
      }
      break;
    }
  }
  return result;
}
static bool FrameAsset(Room& out,bool material) {
  if(out.mesh.empty()) return false;
  Point lo=out.mesh[0].a.p,hi=lo;
  for(auto& t:out.mesh) for(auto p:{t.a.p,t.b.p,t.c.p}) {
    lo={std::min(lo.x,p.x),std::min(lo.y,p.y),std::min(lo.z,p.z)};
    hi={std::max(hi.x,p.x),std::max(hi.y,p.y),std::max(hi.z,p.z)};
  }
  out.view={{(hi.x+lo.x)/2,(hi.y+lo.y)/2,(hi.z+lo.z)/2},material?0.f:-24.f,material?0.f:26.f,
    std::max({hi.x-lo.x,hi.y-lo.y,hi.z-lo.z,.1f})*(material?1.26f:1.8f)};
  return true;
}
static bool JointDiagram(Room& out,const Bytes& archive,std::string& why) {
  try {
    auto m=pbr::hsd_read_archive(archive,false,false,true).model;
    auto world=m.world_static();
    std::vector<Point> points;
    float radius=.01f;
    for(auto& transform:world) {
      auto pos=pbr::mat_point(transform,{0,0,0});
      for(auto v:pos) if(!(std::abs(v)<1e6)) return false;
      Point p{float(pos[0]),float(pos[1]),float(pos[2])};
      radius=std::max({radius,std::abs(p.x),std::abs(p.y),std::abs(p.z)});
      points.push_back(p);
    }
    float r=std::max(radius*.045f,.003f);
    for(size_t i=0;i<points.size();++i) {
      auto p=points[i];
      auto& joint=m.joints[i];
      std::array<int,3> color=(joint.flags.value_or(0)&32)?std::array<int,3>{255,165,60}:
        i?std::array<int,3>{68,216,197}:std::array<int,3>{244,246,255};
      Point ring[]={{p.x-r,p.y,p.z},{p.x,p.y,p.z+r},{p.x+r,p.y,p.z},{p.x,p.y,p.z-r}};
      for(int j=0;j<4;++j) {
        auto a=ring[j],b=ring[(j+1)%4];
        for(float h:{r,-r}) out.mesh.push_back({{a},{b},{{p.x,p.y+h,p.z}},-1,color});
        if(joint.parent>=0) out.mesh.push_back({{a},{b},{points.at(joint.parent)},-1,{75,126,165}});
      }
    }
    return FrameAsset(out,false);
  } catch(const std::exception& e) {why=e.what();return false;}
}
bool RoomAsset::Preview(const std::string& disc,Room& out,std::string& why) const {
  using namespace engine::rooms;
  if(!issue.empty() && !reference) {why=issue;return false;}
  if(!SourceName(source)) return false;
  struct Cache {std::string path,name; HsdArchive arc; SceneInfo scene;};
  static thread_local Cache cache;
  std::vector<std::string> errors;
  if(cache.name!=source || cache.path!=disc) {
    cache={};
    DiscPtr reader(PortDisc_ReaderOpen(disc.c_str()),PortDisc_ReaderClose);
    Bytes map;
    if(!reader || !ReadRoomMap(reader.get(),source+".fsys",map) ||
       !HsdParse(map.data(),map.size(),cache.arc,errors) || !HsdListScene(cache.arc,cache.scene,errors)) return false;
    cache.name=source;cache.path=disc;
  }
  auto& scene=cache.scene;
  if(size_t(model)>=scene.models.size() || size_t(joint)>=scene.models[model].joints.size()) return false;
  HsdArchive sample;
  sample.data.assign(0x40,0);sample.publics.emplace_back("scene_data",0x20u);
  if(!Material() || reference) {
    if(!HsdAddPiece(sample,cache.arc,scene.models[model].joints[joint].offset,0,0,0,0,why)) return false;
  } else {
    RecipeSolids tile;
    ShapeSurface sf;
    sf.name="sample";sf.from=source;sf.model=model;sf.joint=joint;sf.mesh=mesh;sf.layer=layer;
    sf.hasSize=true;sf.size[0]=sf.size[1]=10;
    tile.given=true;tile.surfaces.push_back(sf);
    auto& face=tile.faces.emplace_back();
    face.surface=sf.name;face.points={{0,0,0},{10,0,0},{10,10,0},{0,10,0}};
    HsdPieceCache blobs;std::vector<std::string> report;
    if(!BuildSolids(tile,sample,[&](auto&){return ShapeSource{&cache.arc,&scene};},report,errors,&blobs)) {
      if(!errors.empty()) why=errors.front();
      return false;
    }
  }
  out={};
  auto archive=HsdWrite(sample);
  if(reference && !Material()) return JointDiagram(out,archive,why);
  Geometry(out,archive);
  if(!Material() || reference) {
    if(!out.mesh.empty() && std::all_of(out.mesh.begin(),out.mesh.end(),[&](const Triangle& t) {
      if(t.texture<0 || t.a.u!=t.b.u || t.a.u!=t.c.u || !std::isfinite(t.a.u)) return false;
      auto& im=out.textures[t.texture];
      int x=int((t.a.u-std::floor(t.a.u))*im.w)%im.w;
      float lo=std::min({t.a.v,t.b.v,t.c.v}),hi=std::max({t.a.v,t.b.v,t.c.v});
      if(!(lo>=0 && hi<1)) return false;
      for(int y=int(lo*im.h);y<=int(hi*im.h)+1;++y) for(int i:{x,(x+1)%im.w})
        if(im.px[((y%im.h)*im.w+i)*4+3]>=96) return false;
      return true;
    })) for(auto& t:out.mesh) {
      t.texture=-1;
      auto u=t.b.p,v=t.c.p,w=t.a.p;
      float nz=std::abs((u.x-w.x)*(v.y-w.y)-(v.x-w.x)*(u.y-w.y));
      t.color=nz>.001f?std::array<int,3>{193,204,212}:std::array<int,3>{99,125,145};
    }
    bool invisible=std::none_of(out.mesh.begin(),out.mesh.end(),[](auto& t){return t.opacity>0;});
    for(auto& tri:out.mesh) {
      if(invisible) tri.opacity=1;
      if(tri.texture>=0 && tri.color==std::array<int,3>{}) tri.color={255,255,255};
    }
  }
  return FrameAsset(out,Material() && !reference);
}

namespace {
std::set<std::string> UsedParts(const Design::Recipe& r) {
  std::set<std::string> names;
  for(auto& p:r.pieces) if(!p.gltf.empty()) names.insert(p.gltf);
  for(auto& s:r.shape.surfaces) if(s.from.starts_with("parts/")) names.insert(s.from);
  return names;
}
bool PartBytes(const Path& path,Bytes& b) {
  std::error_code ec;
  if(!fs::is_regular_file(path,ec) || ec) return false;
  auto size=fs::file_size(path,ec);
  if(ec || !size || size>16*1024*1024) return false;
  std::ifstream in(path,std::ios::binary);
  b.resize(size_t(size));return bool(in.read(reinterpret_cast<char*>(b.data()),size));
}
}
bool Design::Import(const Path& path,RoomAsset& entry,std::string& why) {
  using namespace engine::rooms;
  Bytes bytes;
  if(!PartBytes(path,bytes)) return false;
  bool png=bytes.front()==0x89;
  int w=0,h=0;
  if(png) {
    Bytes rgba;
    if(!PngDecode(bytes.data(),bytes.size(),w,h,rgba,why)) return false;
    if(w>1024 || h>1024) {why="Maximum 1024 x 1024";return false;}
  } else {
    MeshModel model;Bytes map;
    if(!GltfRead(bytes.data(),bytes.size(),model,why) || !HsdMakeModelArchive(model,1,map,why)) return false;
  }
  auto name=path.stem().u8string();
  std::string safe;
  for(auto c:name) if(c<128 && (std::isalnum(int(c)) || c=='_') && safe.size()<24) safe+=char(c);
  auto key="parts/"+safe+"_"+RoomSha1(bytes.data(),bytes.size()).substr(0,12)+(png?".png":".glb");
  entry={key,0,0,png?0:-1};
  if(png) {entry.width=float(w);entry.depth=float(h);}
  if(!parts.count(key)) {changed=true;++draftRevision;}
  parts[key]=std::move(bytes);
  return true;
}
bool Design::WriteParts(const Path& dir) const {
  std::error_code ec;
  for(auto& key:UsedParts(room)) {
    if(!LocalPart(key) || !parts.count(key)) return false;
    auto path=dir/key;
    auto& bytes=parts.at(key);
    fs::create_directory(dir/"parts",ec);
    if(ec || fs::canonical(dir/"parts",ec)!=dir/"parts" || ec) return false;
    if(fs::symlink_status(path,ec).type()!=fs::file_type::not_found) {
      Bytes current;
      if(fs::canonical(path,ec)!=path || ec || !PartBytes(path,current) || current!=bytes) return false;
    } else {
      std::ofstream out(path,std::ios::binary);
      out.write(reinterpret_cast<const char*>(bytes.data()),bytes.size());out.close();
      if(!out) return false;
    }
  }
  return true;
}
bool Design::PickBrush(int pieceIndex) {
  if(pieceIndex<0 || size_t(pieceIndex)>=room.pieces.size()) return false;
  const auto& piece=room.pieces[pieceIndex];
  if(piece.gltf.empty()) {
    if(!SourceName(piece.from)) return false;
  } else if(!LocalPart(piece.gltf) || !piece.gltf.ends_with(".glb") || !parts.count(piece.gltf)) return false;
  Mode(Place);
  pickedBrush=piece;
  asset=-1;
  brush={piece.gltf.empty()?piece.from:piece.gltf,piece.model,piece.joint};
  if(int starter=Asset(piece);starter>=0) {
    brush.width=catalog[starter].width;
    brush.depth=catalog[starter].depth;
  }
  size=piece.scale;
  collisionMode=piece.collide;
  turn=0;
  return true;
}
float Design::PlacementTurn() const {
  if(asset>=0 || !pickedBrush) return float(turn);
  if(turn==0) return pickedBrush->turn;
  return std::fmod(pickedBrush->turn+float(turn),360.f);
}

namespace {
constexpr const char* surfaceSlots[]={"parquet","plaster","trim","outside","ceiling","doormat"};
const engine::rooms::ShapeSurface* CurrentSurface(const engine::rooms::RecipeShape& shape,int slot) {
  std::string_view name;
  switch(slot) {
    case 0: name=shape.floorSurface;break;
    case 1: if(!shape.bands.empty()) name=shape.bands.front().surface;break;
    case 2: name=shape.topSurface;break;
    case 3: name=shape.outsideSurface;break;
    case 4: name=shape.ceilingSurface;break;
    case 5: if(!shape.doors.empty()) name=shape.doors.front().stepSurface;break;
    default: return nullptr;
  }
  if(name.empty()) return nullptr;
  for(const auto& surface:shape.surfaces) if(surface.name==name) return &surface;
  return nullptr;
}
void ApplySurface(Design& design,engine::rooms::ShapeSurface material,int slot,bool attach) {
  design.Mode(Design::Select);design.Change();
  auto& shape=design.room.shape;
  material.name=surfaceSlots[slot];
  if(slot==4) shape.ceilingSurface=material.name;
  if(attach) switch(slot) {
    case 0: shape.floorSurface=material.name;break;
    case 1:
      if(shape.bands.empty()) shape.bands.push_back({material.name,shape.wallHeight});
      else shape.bands.front().surface=material.name;
      break;
    case 2: shape.topSurface=material.name;break;
    case 3: shape.outsideSurface=material.name;break;
    case 5: for(auto& door:shape.doors) door.stepSurface=material.name;break;
  }
  for(auto& surface:shape.surfaces) if(surface.name==material.name) {surface=std::move(material);return;}
  shape.surfaces.push_back(std::move(material));
}
}
std::optional<RoomAsset> Design::SurfaceAsset(int target) const {
  const auto* surface=CurrentSurface(room.shape,target);
  if(!surface) return {};
  RoomAsset asset{surface->from,surface->model,surface->joint,surface->mesh};
  asset.layer=surface->layer;
  if(surface->hasUv) std::copy_n(surface->uv,4,asset.crop.begin());
  return asset;
}
bool Design::CopySurface(int from,int to) {
  if(from==to || to<0 || to>=int(std::size(surfaceSlots))) return false;
  const auto* surface=CurrentSurface(room.shape,from);
  if(!surface) return false;
  ApplySurface(*this,*surface,to,true);
  return true;
}
void Design::Use(const RoomAsset& entry,int target) {
  if(!entry.issue.empty()) return;
  if(!entry.Material()) {
    Mode(Place);asset=-1;brush=entry;turn=0;return;
  }
  if(target<0 || target>=int(std::size(surfaceSlots))) return;
  engine::rooms::ShapeSurface material;
  material.from=entry.source;
  material.model=entry.model;material.joint=entry.joint;material.mesh=entry.mesh;material.layer=entry.layer;
  if(entry.layer>=0 || entry.Custom()) {
    material.hasUv=true;std::copy(entry.crop.begin(),entry.crop.end(),material.uv);
  }
  material.hasSize=true;material.size[0]=12;material.size[1]=target==2?2:12;
  ApplySurface(*this,std::move(material),target,false);
}

void AssetLibrary::Filter(const Design& d) {
  cacheCategory=category;cacheSource=source;cacheSearch=search;cacheTab=tab;refresh=false;
  count=entries.size()+d.parts.size();filtered.clear();
  auto lower=[](std::string s){for(char& c:s) c=char(std::tolower((unsigned char)c));return s;};
  auto query=lower(search);
  auto& list=tab==2?favorites:recent;
  std::map<std::string,size_t> rank;
  if(tab>=2) for(size_t i=0;i<list.size();++i) rank[list[i]]=i;
  std::vector<std::string> words;
  std::istringstream in(query);
  for(std::string word;in>>word;) words.push_back(word);
  categories.clear();
  std::vector<RoomAsset> picks,reviewed,related,more,unavailable;
  std::string lastSource,place;
  std::set<std::string> shown;
  auto take=[&](const RoomAsset& a) {
    if(!source.empty() && !(source=="parts/"?a.Custom():source==a.source)) return;
    if(tab<2 && int(a.Material())!=tab) return;
    if(tab==1 && !a.Custom() && images!=(a.layer>=0)) return;
    if(tab>=2 && !rank.count(a.Key())) return;
    auto& info=a.Info();
    bool direct=true;
    if(!words.empty()) {
      if(lastSource!=a.source) {lastSource=a.source;place=RoomTitle(lastSource);}
      auto title=lower(Name(a));
      auto text=lower(a.Key()+" "+place+" "+title+" "+info.title+" "+info.category+" "+info.tags);
      for(auto& word:words) {
        if(text.find(word)==std::string::npos) return;
        if(title.find(word)==std::string::npos) direct=false;
      }
    }
    ++categories[info.category];
    if(!category.empty() && category!=info.category) return;
    if(tab>=2 || (!source.empty() && words.empty() && category.empty())) {filtered.push_back(a);return;}
    bool pick=a.Custom() || !a.KnownName().empty() || names.count(a.Key());
    if(featured && (tab==0 || !images) && source.empty() && words.empty() && category.empty() && !pick) return;
    if(!a.issue.empty()) unavailable.push_back(a);
    else if(pick) picks.push_back(a);
    else if(!shown.insert(Name(a)).second) more.push_back(a);
    else if(info.reviewed && direct) reviewed.push_back(a);
    else if(!direct) related.push_back(a);
    else filtered.push_back(a);
  };
  for(auto& [key,data]:d.parts) {
    RoomAsset asset{key,0,0,key.ends_with(".png")?0:-1};
    if(asset.Material() && data.size()>=24) {
      asset.width=float(data[18]*256+data[19]);asset.depth=float(data[22]*256+data[23]);
    }
    take(asset);
  }
  for(auto& entry:entries) take(entry);
  filtered.insert(filtered.begin(),reviewed.begin(),reviewed.end());
  filtered.insert(filtered.begin(),picks.begin(),picks.end());
  filtered.insert(filtered.end(),related.begin(),related.end());
  filtered.insert(filtered.end(),more.begin(),more.end());
  filtered.insert(filtered.end(),unavailable.begin(),unavailable.end());
  if(featured && tab==0 && source.empty() && query.empty() && category.empty()) {
    auto priority=[](const RoomAsset& a) {
      engine::rooms::RecipePiece p;p.from=a.source;p.model=a.model;p.joint=a.joint;
      int slot=Design::Asset(p);return slot>=0?slot:8;
    };
    std::stable_sort(filtered.begin(),filtered.end(),[&](auto& a,auto& b){return priority(a)<priority(b);});
  }
  if(tab>=2) std::sort(filtered.begin(),filtered.end(),[&](auto& a,auto& b){return rank.at(a.Key())<rank.at(b.Key());});
}
bool Design::Sample(const RoomAsset& a,Room& out,std::string& why) const {
  using namespace engine::rooms;
  if(!a.Custom()) return a.Preview(disc,out,why);
  if(!parts.count(a.source)) return false;
  auto& bytes=parts.at(a.source);
  MeshModel model;Bytes map;
  if(a.Material()) {
    auto& image=model.images.emplace_back();
    if(!PngDecode(bytes.data(),bytes.size(),image.width,image.height,image.rgba,why)) return false;
    model.materials.emplace_back().image=0;
    auto& quad=model.prims.emplace_back();
    quad.pos={0,0,0,10,0,0,10,10,0,0,10,0};
    quad.uv={0,1,1,1,1,0,0,0};quad.idx={0,1,2,0,2,3};
  } else if(!GltfRead(bytes.data(),bytes.size(),model,why)) return false;
  if(!HsdMakeModelArchive(model,1,map,why)) return false;
  out={};Geometry(out,map);
  return FrameAsset(out,a.Material());
}
