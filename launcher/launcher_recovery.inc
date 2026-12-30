namespace {
constexpr char kDraftMagic[]="XD ROOM DRAFT\1";
constexpr size_t kDraftLimit=256u*1024*1024;
constexpr size_t kPartLimit=16u*1024*1024;
constexpr size_t kRecipeLimit=262144;

Path DraftFile(const Path& settings) {
  if(settings.empty()) return {};
  std::error_code ec;
  auto dir=fs::canonical(settings,ec);
  if(ec) return {};
  return dir/"room_builder_draft.bin";
}

bool DraftRegular(const Path& path) {
  if(path.empty()) return false;
  std::error_code ec;
  auto status=fs::symlink_status(path,ec);
  return !ec && fs::is_regular_file(status) && fs::canonical(path,ec)==path && !ec;
}

void DraftWriteWord(std::ostream& out,uint32_t n) {
  for(unsigned i=0;i<32;i+=8) out.put(static_cast<char>((n>>i)&255));
}

bool DraftReadWord(std::istream& in,uint32_t& n) {
  n=0;
  for(unsigned i=0;i<32;i+=8) {
    const auto byte=in.get();
    if(byte==std::char_traits<char>::eof()) return false;
    n|=uint32_t(byte)<<i;
  }
  return true;
}

template<class Block>
void DraftWriteBlock(std::ostream& out,const Block& b) {
  DraftWriteWord(out,uint32_t(b.size()));
  out.write(reinterpret_cast<const char*>(b.data()),std::streamsize(b.size()));
}

template<class Block>
bool DraftReadBlock(std::istream& in,Block& b,size_t limit) {
  uint32_t n;
  if(!DraftReadWord(in,n) || n>limit) return false;
  b.resize(n);
  return bool(in.read(reinterpret_cast<char*>(b.data()),n));
}

bool DraftReadFloat(std::istream& in,float& f) {
  uint32_t bits;
  if(!DraftReadWord(in,bits)) return false;
  f=std::bit_cast<float>(bits);
  return std::isfinite(f);
}

std::string LinkedDraftFingerprint(const auto& rooms) {
  std::string list;
  for(const auto& [name,room]:rooms) {
    const auto recipe=engine::rooms::RecipeToJson(room.recipe);
    list+=name+"="+engine::rooms::RoomSha1(reinterpret_cast<const uint8_t*>(recipe.data()),recipe.size())+"\n";
    for(const auto& [key,data]:room.parts)
      list+=key+"="+engine::rooms::RoomSha1(data.data(),data.size())+"\n";
  }
  return engine::rooms::RoomSha1(reinterpret_cast<const uint8_t*>(list.data()),list.size());
}
}

bool Design::HasDraft(const Path& settings) {
  return DraftRegular(DraftFile(settings));
}

void Design::DiscardDraft(const Path& settings) {
  auto path=DraftFile(settings);
  if(!DraftRegular(path)) return;
  std::error_code ec;
  fs::remove(path,ec);
}

bool Design::BackupDraft(const Path& settings) const {
  if(!active || settings.empty() || room.name.size()>1024 || stroke.size()>64 || parts.size()>256)
    return false;
  if(room.name.find('\0')!=std::string::npos || snap<1 || snap>5 ||
     !std::isfinite(span) || span<1 || span>400 || !std::isfinite(yaw) || !std::isfinite(pitch))
    return false;
  auto snapshot=room;
  snapshot.name="recovered_room";
  const auto recipe=engine::rooms::RecipeToJson(snapshot);
  const auto& original=file.original;
  if(recipe.size()>kRecipeLimit || original.size()>kRecipeLimit || (file.existed && original.empty()))
    return false;
  Recipe parsed;
  std::vector<std::string> issues;
  if(!engine::rooms::ParseRecipe(recipe,parsed,issues) || parsed.base!="M3_houseA_1F" || !parsed.shape.given)
    return false;
  size_t bytes=recipe.size()+original.size()+room.name.size()+stroke.size()*8+256;
  for(const auto& [key,data]:parts) {
    if(!LocalPart(key) || data.empty() || data.size()>kPartLimit) return false;
    bytes+=data.size()+key.size()+8;
    if(bytes>kDraftLimit) return false;
  }
  for(const auto& key:UsedParts(room)) if(!parts.count(key)) return false;

  std::error_code ec;
  fs::create_directories(settings,ec);
  if(ec) return false;
  const auto path=DraftFile(settings);
  if(path.empty()) return false;
  if(fs::symlink_status(path,ec).type()!=fs::file_type::not_found && !DraftRegular(path))
    return false;
  const auto stamp=std::chrono::steady_clock::now().time_since_epoch().count();
  const auto staging=path.parent_path()/("room_builder_draft_"+std::to_string(stamp)+".tmp");
  if(!fs::create_directory(staging,ec) || ec) return false;
  const auto pending=staging/"draft.bin";
  std::ofstream out(pending,std::ios::binary);
  out.write(kDraftMagic,sizeof(kDraftMagic)-1);
  DraftWriteBlock(out,recipe);
  DraftWriteBlock(out,room.name);
  DraftWriteBlock(out,file.existed?original:std::string{});
  const unsigned drawing=tool==Floor?1:tool==Wall?2:0;
  DraftWriteWord(out,drawing|(cover?4:0)|(smartSnap?8:0)|(linkedRooms.empty()?0:16));
  DraftWriteWord(out,uint32_t(snap));
  for(float f:{span,yaw,pitch}) DraftWriteWord(out,std::bit_cast<uint32_t>(f));
  DraftWriteWord(out,uint32_t(stroke.size()));
  for(auto p:stroke) for(float f:p) DraftWriteWord(out,std::bit_cast<uint32_t>(f));
  DraftWriteWord(out,uint32_t(parts.size()));
  for(const auto& [key,data]:parts) {
    DraftWriteBlock(out,key);
    DraftWriteBlock(out,data);
  }
  if(!linkedRooms.empty()) DraftWriteBlock(out,LinkedDraftFingerprint(linkedRooms));
  out.close();
  if(out) fs::rename(pending,path,ec);
  const bool success=bool(out) && !ec;
  if(!success) fs::remove(pending,ec);
  fs::remove(staging,ec);
  return success;
}

bool Design::Recover(const Path& settings,const Path& mods) {
  const auto path=DraftFile(settings);
  if(!DraftRegular(path) || mods.empty()) return false;
  std::error_code ec;
  const auto bytes=fs::file_size(path,ec);
  if(ec || bytes>kDraftLimit) return false;
  std::ifstream in(path,std::ios::binary);
  std::string header(sizeof(kDraftMagic)-1,'\0');
  if(!in.read(header.data(),std::streamsize(header.size())) || header!=kDraftMagic) return false;
  Design next;
  std::string recipe,name,original;
  std::vector<std::string> issues;
  if(!DraftReadBlock(in,recipe,kRecipeLimit) || !DraftReadBlock(in,name,1024) ||
     !DraftReadBlock(in,original,kRecipeLimit) || name.find('\0')!=std::string::npos ||
     !engine::rooms::ParseRecipe(recipe,next.room,issues) || next.room.base!="M3_houseA_1F" ||
     !next.room.shape.given) return false;
  uint32_t flags=0,grid=0,points=0,count=0;
  if(!DraftReadWord(in,flags) || flags>30 || (flags&3)==3 ||
     !DraftReadWord(in,grid) || grid<1 || grid>5 ||
     !DraftReadFloat(in,next.span) || !DraftReadFloat(in,next.yaw) || !DraftReadFloat(in,next.pitch) ||
     next.span<1 || next.span>400 || !DraftReadWord(in,points) || points>64 ||
     ((flags&3)==2 && points>1) || ((flags&3)==0 && points)) return false;
  next.tool=(flags&3)==1?Floor:(flags&3)==2?Wall:Select;
  next.cover=(flags&4)!=0;
  next.smartSnap=(flags&8)!=0;
  next.snap=int(grid);
  next.stroke.resize(points);
  for(auto& p:next.stroke) for(auto& f:p)
    if(!DraftReadFloat(in,f) || std::abs(f)>100000) return false;
  if(!DraftReadWord(in,count) || count>256) return false;
  size_t totalParts=0;
  for(uint32_t i=0;i<count;i++) {
    std::string key;
    Bytes data;
    if(!DraftReadBlock(in,key,140) || !LocalPart(key) ||
       !DraftReadBlock(in,data,kPartLimit) || data.empty()) return false;
    totalParts+=data.size();
    if(totalParts>bytes || !next.parts.emplace(std::move(key),std::move(data)).second) return false;
  }
  std::string linkedStamp;
  if((flags&16) && (!DraftReadBlock(in,linkedStamp,40) || linkedStamp.size()!=40)) return false;
  if(in.peek()!=std::char_traits<char>::eof() || in.bad()) return false;
  for(const auto& key:UsedParts(next.room)) if(!next.parts.count(key)) return false;

  next.room.name=name;
  if(!linkedStamp.empty() && !Identifier(name)) return false;
  if(Identifier(name)) {
    const auto parent=fs::weakly_canonical(mods,ec);
    if(ec) return false;
    if(!linkedStamp.empty()) {
      const auto project=parent/name;
      const auto names=ReadDesignFloors(project,name);
      if(names.size()<2 || !ReadLinkedDesign(project,names,next.linkedRooms) ||
         LinkedDraftFingerprint(next.linkedRooms)!=linkedStamp) return false;
    }
    auto occupied=[&](const std::string& candidate) {
      const auto status=fs::symlink_status(parent/candidate,ec);
      return status.type()!=fs::file_type::not_found;
    };
    if(occupied(name)) {
      const auto dir=parent/name;
      const auto saved=dir/"rooms"/name/"room.json";
      std::string manifest,current;
      bool exists=false;
      if(!original.empty() && Read(dir/"mod.json",manifest,exists) && exists &&
         manifest==DesignManifest(name) && Read(saved,current,exists) && exists && current==original) {
        next.file={saved,original,true};
      } else {
        const auto stem=name.substr(0,next.linkedRooms.empty()?25:16)+"_recovered";
        next.room.name=stem;
        for(int n=2;occupied(next.room.name);++n) {
          if(n>1000) return false;
          next.room.name=stem+"_"+std::to_string(n);
        }
        if(!next.linkedRooms.empty()) next.RetitleLinks(name);
      }
    }
  }
  next.active=next.changed=true;
  *this=std::move(next);
  return true;
}
