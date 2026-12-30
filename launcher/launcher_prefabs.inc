namespace {
constexpr size_t MaxPrefabBytes=256*1024*1024;
constexpr auto PrefabPrefix="group_";

Path PrefabFolder(const Path& settings,bool create=false) {
  if(settings.empty()) return {};
  std::error_code ec;
  const auto root=fs::canonical(settings,ec);
  if(ec) return {};
  const auto folder=root/"room_prefabs";
  if(create) fs::create_directory(folder,ec);
  if(ec || !fs::is_directory(folder,ec) || ec || fs::is_symlink(folder,ec) ||
     ec || fs::canonical(folder,ec)!=folder || ec) return {};
  return folder;
}

bool SafePrefabDir(const Path& dir) {
  std::error_code ec;
  return fs::is_directory(dir,ec) && !ec && !fs::is_symlink(dir,ec) && !ec &&
         fs::canonical(dir,ec)==dir && !ec;
}

bool ValidPrefabPiece(const engine::rooms::RecipePiece& piece) {
  if(piece.gltf.empty()) return SourceName(piece.from);
  return LocalPart(piece.gltf) && piece.gltf.ends_with(".glb");
}
}

bool FurniturePrefab::ValidName(const std::string& name) {
  return !name.empty() && name.size()<=40 && name.front()!=' ' && name.back()!=' ' &&
         name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 _-")==std::string::npos;
}

std::vector<std::string> FurniturePrefab::List(const Path& settings) {
  std::vector<std::string> names;
  const auto folder=PrefabFolder(settings);
  if(folder.empty()) return names;
  std::error_code ec;
  for(fs::directory_iterator it(folder,ec),end;!ec && it!=end;it.increment(ec)) {
    const auto filename=it->path().filename().u8string();
    const std::string key(filename.begin(),filename.end());
    if(!key.starts_with(PrefabPrefix)) continue;
    const auto title=key.substr(6);
    if(ValidName(title) && SafePrefabDir(it->path())) names.push_back(title);
  }
  std::sort(names.begin(),names.end());
  return names;
}

bool FurniturePrefab::Load(const Path& settings,const std::string& title) {
  if(!ValidName(title)) return false;
  const auto folder=PrefabFolder(settings);
  if(folder.empty()) return false;
  const auto dir=folder/(PrefabPrefix+title);
  if(!SafePrefabDir(dir)) return false;
  std::string json;
  bool exists=false;
  Design::Recipe recipe;
  std::vector<std::string> problems;
  if(!Read(dir/"group.json",json,exists) || !exists || !engine::rooms::ParseRecipe(json,recipe,problems) ||
     recipe.name!="furniture_group" || recipe.pieces.empty()) return false;
  FurniturePrefab next;
  next.name=title;
  size_t bytes=0;
  for(const auto& piece:recipe.pieces) {
    if(!ValidPrefabPiece(piece)) return false;
    if(piece.gltf.empty() || next.parts.count(piece.gltf)) continue;
    if(!SafePrefabDir(dir/"parts")) return false;
    const auto file=dir/piece.gltf;
    std::error_code ec;
    if(fs::is_symlink(file,ec) || ec || fs::canonical(file,ec)!=file || ec) return false;
    auto& contents=next.parts[piece.gltf];
    if(!PartBytes(file,contents) || contents.size()>MaxPrefabBytes-bytes) return false;
    bytes+=contents.size();
  }
  next.pieces=std::move(recipe.pieces);
  *this=std::move(next);
  return true;
}

bool FurniturePrefab::Save(const Path& settings) const {
  if(!ValidName(name) || pieces.empty()) return false;
  Design document;
  document.room.name="furniture_group";
  document.room.base="M3_houseA_1F";
  document.room.pieces=pieces;
  size_t bytes=0;
  for(const auto& piece:pieces) {
    if(!ValidPrefabPiece(piece)) return false;
    if(piece.gltf.empty() || document.parts.count(piece.gltf)) continue;
    auto found=parts.find(piece.gltf);
    if(found==parts.end() || found->second.empty() || found->second.size()>16*1024*1024 ||
       found->second.size()>MaxPrefabBytes-bytes) return false;
    bytes+=found->second.size();
    document.parts.emplace(found->first,found->second);
  }
  const auto json=engine::rooms::RecipeToJson(document.room);
  Design::Recipe check;
  std::vector<std::string> problems;
  if(json.size()>262144 || !engine::rooms::ParseRecipe(json,check,problems)) return false;
  const auto folder=PrefabFolder(settings,true);
  if(folder.empty()) return false;
  const auto dest=folder/(PrefabPrefix+name);
  std::error_code ec;
  if(fs::symlink_status(dest,ec).type()!=fs::file_type::not_found) return false;
  ec.clear();
  const auto stamp=std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
  const auto stage=folder/("pending_"+stamp);
  if(!fs::create_directory(stage,ec) || ec) return false;
  Document manifest;
  manifest.path=stage/"group.json";
  if(document.WriteParts(stage) && manifest.Save(json,false)) {
    fs::rename(stage,dest,ec);
    if(!ec) return true;
  }
  for(const auto& [key,contents]:document.parts) fs::remove(stage/key,ec);
  fs::remove(stage/"parts",ec);
  fs::remove(stage/"group.json",ec);
  fs::remove(stage,ec);
  return false;
}

bool Design::SavePrefab(const Path& settings,const std::string& title) const {
  const auto selection=PieceSelection();
  if(selection.empty()) return false;
  FurniturePrefab saved;
  saved.name=title;
  size_t bytes=0;
  const auto anchor=PieceCenter(room.pieces[index]);
  for(int id:selection) {
    auto piece=room.pieces[id];
    piece.at[0]-=anchor[0];
    piece.at[2]-=anchor[1];
    if(!piece.gltf.empty() && !saved.parts.count(piece.gltf)) {
      auto found=parts.find(piece.gltf);
      if(found==parts.end() || found->second.size()>MaxPrefabBytes-bytes) return false;
      bytes+=found->second.size();
      saved.parts.emplace(found->first,found->second);
    }
    saved.pieces.push_back(std::move(piece));
  }
  return saved.Save(settings);
}

bool Design::ChoosePrefab(const Path& settings,const std::string& title) {
  if(!stroke.empty()) return false;
  FurniturePrefab next;
  if(!next.Load(settings,title)) return false;
  for(const auto& [key,contents]:next.parts) {
    auto found=parts.find(key);
    if(found!=parts.end() && found->second!=contents) return false;
  }
  Mode(Stamp);
  prefab=std::move(next);
  turn=0;
  return true;
}

XY Design::PrefabCenter(const engine::rooms::RecipePiece& piece,XY anchor) const {
  auto [x,z]=PieceCenter(piece);
  switch(turn) {
    case 90: return {anchor[0]+z,anchor[1]-x};
    case 180: return {anchor[0]-x,anchor[1]-z};
    case 270: return {anchor[0]-z,anchor[1]+x};
    default: return {anchor[0]+x,anchor[1]+z};
  }
}

bool Design::PrefabFits(XY p) const {
  return tool==Stamp && !prefab.pieces.empty() &&
         std::all_of(prefab.pieces.begin(),prefab.pieces.end(),[&](const auto& piece) {
           return Inside(PrefabCenter(piece,p));
         });
}

bool Design::PlacePrefab(XY p) {
  if(!PrefabFits(p)) return false;
  for(const auto& [key,contents]:prefab.parts) {
    auto found=parts.find(key);
    if(found!=parts.end() && found->second!=contents) return false;
  }
  Change();
  for(const auto& [key,contents]:prefab.parts) parts.try_emplace(key,contents);
  for(auto piece:prefab.pieces) {
    const auto center=PrefabCenter(piece,p);
    piece.at[0]=center[0];piece.at[2]=center[1];
    if(turn) piece.turn=std::fmod(piece.turn+float(turn),360.f);
    room.pieces.push_back(std::move(piece));
  }
  return true;
}
