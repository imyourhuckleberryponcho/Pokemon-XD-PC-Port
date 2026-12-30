namespace {
using RoomParts = std::map<std::string,Bytes>;
constexpr auto kRoomBase = "M3_houseA_1F";

bool ReadDesignRoom(const Path& project,const std::string& id,Design::Recipe& recipe,Document& doc) {
  doc.path=project/"rooms"/id/"room.json";
  std::vector<std::string> errors;
  return Identifier(id) && Read(doc.path,doc.original,doc.existed) && doc.existed &&
         engine::rooms::ParseRecipe(doc.original,recipe,errors) &&
         recipe.name==id && recipe.base==kRoomBase && recipe.shape.outline.size()>=3 &&
         engine::rooms::RecipeToJson(recipe)==doc.original;
}

bool ReadDesignParts(const Path& folder,const Design::Recipe& recipe,RoomParts& parts) {
  std::error_code ec;
  for(const auto& key:UsedParts(recipe)) {
    auto path=folder/key;
    if(!LocalPart(key) || fs::canonical(path,ec)!=path || ec || !PartBytes(path,parts[key])) return false;
  }
  return true;
}

std::string DesignFloors(const std::vector<std::string>& names) {
  std::string text="{\"add\":{\"floors\":{";
  bool first=true;
  for(const auto& name:names) {
    if(!first) text+=",";
    text+="\""+name+"\":{\"copy\":\""+kRoomBase+"\"}";
    first=false;
  }
  return text+"}}}\n";
}

std::vector<std::string> ReadDesignFloors(const Path& folder,const std::string& first) {
  bool exists=false;
  std::string text;
  if(!Read(folder/"data/story_rooms.json",text,exists) || !exists) return {};
  try {
    const auto root=Json::parse(text);
    const auto* add=root.find("add");
    const auto* floors=add?add->find("floors"):nullptr;
    if(!floors || floors->kind!=Json::Obj || floors->o.empty() || floors->o.size()>32 ||
       floors->o.front().first!=first) return {};
    std::vector<std::string> names;
    for(const auto& floor:floors->o) {
      if(!Identifier(floor.first)) return {};
      names.push_back(floor.first);
    }
    if(text!=DesignFloors(names)) return {};
    return names;
  } catch(const std::exception&) {
    return {};
  }
}

Path LinkRecord(const Path& project,const std::string& name) {
  return project.parent_path().parent_path()/"room_builder_links"/(project.filename().string()+"."+name+".link");
}

std::string LinkStamp(const std::string& recipe) {
  return engine::rooms::RoomSha1(reinterpret_cast<const uint8_t*>(recipe.data()),recipe.size());
}

std::string LinkText(const std::string& source,int door,int back,const std::string& recipe) {
  return source+" "+std::to_string(door)+" "+std::to_string(back)+" "+LinkStamp(recipe)+"\n";
}

bool ReadLink(Document& doc,std::string& source,int& door,int& back,std::string& stamp) {
  if(!Read(doc.path,doc.original,doc.existed) || !doc.existed) return false;
  std::istringstream input(doc.original);
  return (input>>source>>door>>back>>stamp) && Identifier(source) && door>=0 &&
         (back==-1 || (back>=3 && back<32)) && stamp.size()==40;
}

bool ReadLinkedDesign(const Path& project,const std::vector<std::string>& names,auto& linkedRooms) {
  if(names.empty()) return false;
  for(size_t i=1;i<names.size();++i) {
    const auto& name=names[i];
    Document detail;
    auto& link=linkedRooms[name];
    if(!ReadDesignRoom(project,name,link.recipe,detail) ||
       !ReadDesignParts(detail.path.parent_path(),link.recipe,link.parts)) return false;
    Document record;
    record.path=LinkRecord(project,name);
    std::string source,stamp;
    if(ReadLink(record,source,link.door,link.back,stamp) && LinkStamp(detail.original)==stamp)
      link.source=source;
  }
  return true;
}

bool ClearDoorArrival(const Design::Recipe& recipe,XY p,float floor) {
  if(!InPolygon(recipe.shape.outline,p)) return false;
  const auto blocksHeight=[floor](float bottom,float height) {
    return bottom+height>floor+.25f && bottom<floor+2*Design::WalkRadius;
  };
  for(const auto& piece:recipe.pieces)
    if(piece.collide!="none" && Distance({piece.at[0],piece.at[2]},p)<7) return false;
  for(const auto& box:recipe.boxes) {
    if(!blocksHeight(box.y,box.height)) continue;
    const float dx=std::max(0.f,std::abs(p[0]-box.cx)-box.hx);
    const float dz=std::max(0.f,std::abs(p[1]-box.cz)-box.hz);
    if(std::hypot(dx,dz)<Design::WalkRadius) return false;
  }
  for(const auto& wall:recipe.shape.extraWalls) {
    const float bottom=wall.hasY?wall.y:recipe.shape.floorY;
    if(wall.collide && blocksHeight(bottom,wall.height) &&
       Distance(Nearest(p,{wall.line[0],wall.line[1]},{wall.line[2],wall.line[3]}),p)<Design::WalkRadius) return false;
  }
  for(const auto& wall:recipe.wallsAdd)
    if(blocksHeight(wall.y,wall.height) &&
       Distance(Nearest(p,{wall.x0,wall.z0},{wall.x1,wall.z1}),p)<Design::WalkRadius) return false;
  return true;
}
}

bool Design::DoorArrival(Recipe& recipe,int door,int& entrance) {
  using engine::rooms::RecipeEntrance;
  auto& shape=recipe.shape;
  if(door<0 || size_t(door)>=shape.doors.size()) return false;
  const auto& chosen=shape.doors[door];
  if(chosen.exit<0 || chosen.step<=0) return false;
  XY inward{};
  auto at=DoorPoint(shape,{chosen.at[0],chosen.at[1]},&inward);
  if(Distance(at,{chosen.at[0],chosen.at[1]})>1.5f || std::hypot(inward[0],inward[1])<.5f)
    return false;
  XY p={at[0]+7*inward[0],at[1]+7*inward[1]};
  if(!ClearDoorArrival(recipe,p,shape.floorY)) return false;
  RecipeEntrance arrival{p[0],shape.floorY,p[1],std::round(std::atan2(inward[0],inward[1])*57.29578f)};
  for(size_t i=3;i<recipe.entrances.size();++i) {
    const auto& old=recipe.entrances[i];
    if(old.x==arrival.x && old.y==arrival.y && old.z==arrival.z && old.angle==arrival.angle && old.exitOf.empty()) {
      entrance=int(i);
      return true;
    }
  }
  if(recipe.entrances.size()<3 || recipe.entrances.size()>=32) return false;
  entrance=int(recipe.entrances.size());
  recipe.entrances.push_back(arrival);
  return true;
}

std::vector<engine::rooms::ShapeDoor> Design::LinkableDoors(const Path& mods,const std::string& id) {
  if(!Identifier(id)) return {};
  std::error_code ec;
  const auto parent=fs::canonical(mods,ec);
  if(ec) return {};
  const auto folder=parent/id;
  if(fs::canonical(folder,ec)!=folder || ec) return {};
  const auto names=ReadDesignFloors(folder,id);
  if(names.size()!=1) return {};
  std::string manifest;
  bool exists=false;
  Recipe recipe;
  Document doc;
  if(!Read(folder/"mod.json",manifest,exists) || !exists || manifest!=DesignManifest(id) ||
     !ReadDesignRoom(folder,id,recipe,doc)) return {};
  return std::move(recipe.shape.doors);
}

std::vector<std::string> Design::LinkableRooms(const Path& mods) {
  std::vector<std::string> ids;
  std::error_code ec;
  for(fs::directory_iterator i(mods,ec),end;!ec && i!=end;i.increment(ec)) {
    auto utf8=i->path().filename().u8string();
    std::string id(utf8.begin(),utf8.end());
    if(!LinkableDoors(mods,id).empty()) ids.push_back(std::move(id));
  }
  std::sort(ids.begin(),ids.end());
  return ids;
}

std::vector<Design::RoomConnection> Design::RoomConnections() const {
  std::vector<RoomConnection> result;
  for(const auto& [id,link]:linkedRooms) {
    const auto& doors=link.recipe.shape.doors;
    const bool returns=std::any_of(doors.begin(),doors.end(),[&](const auto& door) {
      return door.to==room.name && door.exit>=0 && door.step>0;
    });
    result.push_back({id,link.source,returns});
  }
  return result;
}

void Design::RetitleLinks(const std::string& previous) {
  std::map<std::string,std::string> renamed{{previous,room.name}};
  unsigned ordinal=2;
  for(const auto& pair:linkedRooms)
    renamed.emplace(pair.first,room.name+"_room_"+std::to_string(ordinal++));
  auto replaceRoutes=[&](Recipe& recipe) {
    for(auto& door:recipe.shape.doors)
      if(auto found=renamed.find(door.to);found!=renamed.end()) door.to=found->second;
  };
  replaceRoutes(room);
  auto earlier=std::move(linkedRooms);
  for(auto& [id,copy]:earlier) {
    replaceRoutes(copy.recipe);
    copy.recipe.name=renamed.at(id);
    auto key=copy.recipe.name;
    linkedRooms.emplace(std::move(key),std::move(copy));
  }
}

bool Design::RegisterLinks(const Path& mods) const {
  for(const auto& [name,link]:linkedRooms) {
    if(link.source.empty()) continue;
    Document record;
    record.path=LinkRecord(mods/room.name,name);
    if(!Read(record.path,record.original,record.existed) ||
       !record.Save(LinkText(link.source,link.door,link.back,engine::rooms::RecipeToJson(link.recipe)),false))
      return false;
  }
  return true;
}

void Design::UpdateDependents(const Path& mods) {
  std::error_code ec;
  const auto records=mods.parent_path()/"room_builder_links";
  if(!fs::exists(records,ec)) return;
  int updated=0;
  std::string failed;
  for(fs::directory_iterator it(records,ec),end;!ec && it!=end;it.increment(ec)) {
    if(it->path().extension()!=".link") continue;
    Document record;
    record.path=it->path();
    int door,back;
    std::string source,stamp;
    if(!ReadLink(record,source,door,back,stamp) || source!=room.name) continue;
    const auto key=record.path.stem().string();
    auto sep=key.find('.');
    if(sep==std::string::npos) continue;
    const auto hub=key.substr(0,sep),id=key.substr(sep+1);
    if(!Identifier(hub) || !Identifier(id) || hub==id || hub==room.name) continue;
    const auto project=mods/hub;
    std::error_code missing;
    if(!fs::exists(project,missing) && !missing) continue;
    auto update=[&]() {
      const auto names=ReadDesignFloors(project,hub);
      if(std::find(names.begin(),names.end(),id)==names.end()) return false;
      Recipe primary,old;
      Document mainDoc,dest;
      if(!ReadDesignRoom(project,hub,primary,mainDoc) || !ReadDesignRoom(project,id,old,dest) ||
         LinkStamp(dest.original)!=stamp || size_t(door)>=old.shape.doors.size()) return false;
      const auto& before=old.shape.doors;
      const auto& after=room.shape.doors;
      auto match=[&](size_t index)->int {
        if(index>=before.size()) return -1;
        for(size_t i=0;i<after.size();++i)
          if(after[i].at[0]==before[index].at[0] && after[i].at[1]==before[index].at[1]) return int(i);
        if(before.size()!=after.size()) return -1;
        for(size_t i=0;i<after.size();++i)
          if(i!=index && (before[i].at[0]!=after[i].at[0] || before[i].at[1]!=after[i].at[1])) return -1;
        return int(index);
      };
      int chosen=match(door);
      if(chosen<0) return false;
      Design next;
      next.room=room;
      next.room.name=id;
      auto local=[&](const std::string& to){return std::find(names.begin(),names.end(),to)!=names.end();};
      for(size_t i=0;i<before.size();++i) if(local(before[i].to)) {
        int mapped=match(i);
        if(mapped<0 || after[mapped].exit<0 || after[mapped].step<=0) return false;
        auto& exit=next.room.shape.doors[mapped];
        exit.to=before[i].to;
        exit.toEntrance=before[i].toEntrance;
      }
      next.room.entrances.resize(3);
      const size_t initialSlots=old.entrances.size();
      for(size_t slot=3;slot<initialSlots;++slot) {
        int previous=-1;
        for(size_t i=0;i<before.size();++i) {
          int found;
          if(DoorArrival(old,int(i),found) && found==int(slot)) {previous=int(i);break;}
          if(old.entrances.size()>initialSlots) old.entrances.resize(initialSlots);
        }
        int arrival;
        if(previous<0 || !DoorArrival(next.room,match(previous),arrival) || arrival!=int(slot)) return false;
      }
      auto text=engine::rooms::RecipeToJson(next.room);
      if(!ReadDesignParts(file.path.parent_path(),next.room,next.parts) ||
         !next.WriteParts(dest.path.parent_path())) return false;
      if(text==dest.original) return true;
      const auto previous=dest.original;
      if(!dest.Save(text,false)) return false;
      if(!record.Save(LinkText(source,chosen,back,text),false)) {
        dest.Save(previous,false);
        return false;
      }
      ++updated;
      return true;
    };
    if(!update() && failed.empty()) failed=hub;
  }
  if(!failed.empty()) linkStatus="Saved. Could not update "+failed+". Check its door, clear space and outside edits.";
  else if(ec) linkStatus="Saved. Could not check linked projects.";
  else if(updated) linkStatus="Saved. Updated linked rooms: "+std::to_string(updated);
}

const Design::Recipe* Design::GraphRoom(const std::string& id) const {
  if(id.empty() || id==room.name) return &room;
  auto it=linkedRooms.find(id);
  return it==linkedRooms.end()?nullptr:&it->second.recipe;
}

bool Design::ConnectFloors(const Path& mods,const std::string& from,const std::string& target,
                           int fromDoor,int targetDoor,bool returnDoor,std::string& why) {
  auto fail=[&](const char* message){why=message;return false;};
  const auto* src=GraphRoom(from);
  if(!Ready() || !src || target.empty() || src->name==target)
    return fail("Select two different rooms and finish the current layout.");
  if(!GraphRoom(target) && src==&room) return LinkRoom(mods,target,fromDoor,targetDoor,returnDoor,why);
  if(fromDoor<0 || size_t(fromDoor)>=src->shape.doors.size() ||
     src->shape.doors[fromDoor].exit<0 || src->shape.doors[fromDoor].step<=0)
    return fail("Select a walkable departure door.");

  Design result;
  result.room=room;
  result.parts=parts;
  result.linkedRooms=linkedRooms;
  result.active=true;
  result.snap=snap;result.span=span;result.yaw=yaw;result.pitch=pitch;
  result.cover=cover;result.smartSnap=smartSnap;
  auto& source=src==&room?result.room:result.linkedRooms.at(from).recipe;
  std::string destId=target;
  if(!GraphRoom(target)) {
    Design destination;
    if(result.linkedRooms.size()>=31 || LinkableDoors(mods,target).empty() || !destination.Open(mods/target))
      return fail("Choose a valid destination in a project with fewer than 32 rooms.");
    destId=result.room.name+"_room_"+std::to_string(result.linkedRooms.size()+2);
    if(result.linkedRooms.contains(destId)) return fail("That room ID is already used.");
    destination.room.name=destId;
    result.linkedRooms.emplace(destId,LinkedRoom{std::move(destination.room),std::move(destination.parts),target,targetDoor,-1});
  }
  auto& dest=destId==room.name?result.room:result.linkedRooms.at(destId).recipe;
  int arrival,back;
  if(!DoorArrival(dest,targetDoor,arrival) || (returnDoor && !DoorArrival(source,fromDoor,back)))
    return fail("Leave clear space inside both doors and check their entrance slots.");
  auto& out=source.shape.doors[fromDoor];
  auto& in=dest.shape.doors[targetDoor];
  out.to=dest.name;
  out.toEntrance=arrival;
  if(returnDoor) {
    in.to=source.name;
    in.toEntrance=back;
    if(src==&room) result.linkedRooms.at(destId).back=back;
    if(destId==room.name) result.linkedRooms.at(from).back=arrival;
  }
  std::error_code ec;
  auto stem=room.name.substr(0,19)+"_linked";
  result.room.name=stem;
  for(int n=2;fs::symlink_status(mods/result.room.name,ec).type()!=fs::file_type::not_found;++n) {
    if(n>1000) return fail("Could not reserve a linked project name.");
    result.room.name=stem+"_"+std::to_string(n);
  }
  result.RetitleLinks(room.name);
  result.rebuild=false;
  if(!result.Save(mods)) return fail("Could not save the connected project.");
  result.rebuild=result.paint=true;
  *this=std::move(result);
  why.clear();
  return true;
}

bool Design::LinkRoom(const Path& mods,const std::string& target,int fromDoor,int targetDoor,
                      bool returnDoor,std::string& why) {
  auto fail=[&](const char* message){why=message;return false;};
  if(!Ready() || fromDoor<0 || size_t(fromDoor)>=room.shape.doors.size() ||
     room.shape.doors[fromDoor].exit<0 || room.shape.doors[fromDoor].step<=0)
    return fail("Choose a walkable exit in the current room.");
  if(target==room.name || LinkableDoors(mods,target).empty())
    return fail("Choose a different saved room made in Room Builder.");
  Design destination;
  if(!destination.Open(mods/target)) return fail("Could not open the saved destination room.");
  const auto& previous=room.shape.doors[fromDoor].to;
  bool rebind=linkedRooms.contains(previous) &&
      std::count_if(room.shape.doors.begin(),room.shape.doors.end(),[&](const auto& d){return d.to==previous;})==1;
  for(const auto& [name,link]:linkedRooms)
    for(const auto& route:link.recipe.shape.doors)
      if(route.to==previous) rebind=false;
  if(!rebind && linkedRooms.size()>=31) return fail("A linked project can hold up to 32 rooms.");

  Design result;
  result.room=room;
  result.parts=parts;
  result.linkedRooms=linkedRooms;
  result.active=true;
  result.snap=snap;result.span=span;result.yaw=yaw;result.pitch=pitch;
  result.cover=cover;result.smartSnap=smartSnap;
  std::error_code ec;
  auto stem=room.name.substr(0,19)+"_linked";
  result.room.name=stem;
  for(unsigned tryNumber=2;fs::symlink_status(mods/result.room.name,ec).type()!=fs::file_type::not_found;++tryNumber) {
    if(tryNumber>1000) return fail("Could not reserve a name for the linked copy.");
    result.room.name=stem+"_"+std::to_string(tryNumber);
  }

  int arrival=0,back=0;
  if(!DoorArrival(destination.room,targetDoor,arrival))
    return fail("That destination door needs clear floor inside the opening.");
  if(returnDoor && !DoorArrival(result.room,fromDoor,back))
    return fail("Clear the floor inside the source door to make a return route.");

  result.RetitleLinks(room.name);
  auto& outbound=result.room.shape.doors[fromDoor];
  destination.room.name=rebind?outbound.to:result.room.name+"_room_"+std::to_string(result.linkedRooms.size()+2);
  outbound.to=destination.room.name;
  outbound.toEntrance=arrival;
  if(returnDoor) {
    auto& inbound=destination.room.shape.doors[targetDoor];
    inbound.to=result.room.name;
    inbound.toEntrance=back;
  }
  auto targetCopy=destination.room.name;
  result.linkedRooms.insert_or_assign(std::move(targetCopy),LinkedRoom{std::move(destination.room),std::move(destination.parts),target,targetDoor,returnDoor?back:-1});
  result.rebuild=false;
  if(!result.Save(mods)) return fail("Could not create the linked copy.");
  result.rebuild=result.paint=true;
  result.kind=Exit;result.index=fromDoor;
  *this=std::move(result);
  why.clear();
  return true;
}
