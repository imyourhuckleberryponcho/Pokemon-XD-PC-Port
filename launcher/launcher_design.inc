namespace {
bool ClearDoorArrival(const Design::Recipe& recipe,XY p,float floor);
float Distance(XY a,XY b) {return std::hypot(a[0]-b[0],a[1]-b[1]);}
XY PieceCenter(const engine::rooms::RecipePiece& piece) {return {piece.at[0],piece.at[2]};}
XY Nearest(XY p,XY a,XY b,float margin=0) {
  float x=b[0]-a[0],z=b[1]-a[1],len=Distance(a,b);
  if(len<=2*margin) return {(a[0]+b[0])/2,(a[1]+b[1])/2};
  float t=std::clamp(((p[0]-a[0])*x+(p[1]-a[1])*z)/len,margin,len-margin)/len;
  return {a[0]+x*t,a[1]+z*t};
}
}
XY DoorPoint(const engine::rooms::RecipeShape& shape,XY p,XY* inward) {
  auto& v=shape.outline;
  float best=1e9f,area=0;
  XY result=p;
  for(size_t i=0;i<v.size();i++) {
    auto a=v[i],b=v[(i+1)%v.size()];
    area+=a[0]*b[1]-a[1]*b[0];
    float len=Distance(a,b);
    if(len<18) continue;
    auto q=Nearest(p,a,b,9);
    if(Distance(q,p)>=best) continue;
    result=q;best=Distance(q,p);
    if(inward) *inward={(a[1]-b[1])/len,(b[0]-a[0])/len};
  }
  if(inward && area<0) for(float& f:*inward) f=-f;
  return result;
}
void Design::Start(int layout) {
  *this=Design{};
  std::vector<std::string> issues;
  if(!engine::rooms::ParseRecipe(R"room({
  "format": "xd-room",
  "version": 1,
  "name": "new_room",
  "base": "M3_houseA_1F",
  "shape": {
    "surfaces": {
      "parquet": {"from": "M3_houseA_1F", "model": 1, "joint": 3},
      "plaster": {"from": "M3_houseD_1F", "model": 0, "joint": 8, "uv": [0.0, 0.25, 0.125, 0.375], "size": [12, 20], "color": [104, 102, 94]},
      "trim": {"from": "M3_houseA_1F", "model": 0, "joint": 1, "uv": [0.5, 0.25, 0.562, 0.48], "size": [10, 2], "turn": true, "color": [153, 165, 153]},
      "outside": {"from": "M3_houseA_1F", "model": 0, "joint": 1, "uv": [0.248, 0.25, 0.494, 0.5], "size": [20, 20], "color": [84, 84, 78]},
      "doormat": {"from": "M3_houseA_1F", "model": 1, "joint": 1, "size": [14, 10]}
    },
    "outline": [[-40, 33], [40, 33], [40, -33], [-40, -33]],
    "floor": {"surface": "parquet"},
    "walls": {"height": 20, "front_height": 8, "thickness": 2, "bands": [{"surface": "plaster", "to": 20}], "top": "trim", "outside": "outside"},
    "doors": [{"at": [0, 33], "width": 14, "exit": 0, "step": 10, "step_surface": "doormat"}]
  }
})room",room,issues)) {
    error=issues.empty()?"Room template":issues.front();return;
  }
  active=true;
  if(layout==1) Mode(Floor);
  if(layout==2) {
    room.shape.outline={{-42,33},{42,33},{42,-8},{22,-8},{22,-34},{-22,-34},{-22,-8},{-42,-8}};
    auto place=[&](int id,float x,float z,int rotation=0) {
      Mode(Place);asset=id;turn=rotation;Click({x,z});
    };
    place(0,-10,-28);place(0,10,-28);place(6,0,-6);place(2,0,-6);
    place(1,-11,-6,90);place(1,11,-6,270);place(3,34,9);place(4,29,24);place(5,-23,18);
    Mode(Select);undo.clear();changed=false;turn=0;room.name="reading_room";
  }
}
void Design::Mode(Tool t) {
  if(!stroke.empty()) rebuild=true;
  audition=false;
  pickedBrush.reset();
  prefab={};
  tool=t;stroke.clear();kind=None;index=-1;drag=false;
  selectedPieces.clear();
}
void Design::Change() {
  if(undo.size()>=96) undo.erase(undo.begin());
  undo.push_back(room);redo.clear();changed=rebuild=true;
  ++draftRevision;
}
bool Design::RouteDoor(int door,const std::string& target,int entrance) {
  auto& doors=room.shape.doors;
  if(door<0 || door>=int(doors.size()) || doors[door].exit<0 ||
     (!target.empty() && !SourceName(target)) || entrance<0 || entrance>63) return false;
  auto& selected=doors[door];
  if(target.empty() || target=="world_map") entrance=0;
  if(selected.to==target && selected.toEntrance==entrance) return false;
  Change();
  selected.to=target;selected.toEntrance=entrance;
  return true;
}
bool Design::StartAtDoor(int door) {
  auto& doors=room.shape.doors;
  if(door<=0 || door>=int(doors.size())) return false;
  Change();
  std::rotate(doors.begin(),doors.begin()+door,doors.begin()+door+1);
  kind=Exit;index=0;
  return true;
}
void Design::History(bool back) {
  auto& src=back?undo:redo;
  if(src.empty()) return;
  (back?redo:undo).push_back(room);
  auto name=room.name;
  room=std::move(src.back());src.pop_back();room.name=name;
  changed=rebuild=true;Mode(Select);
  ++draftRevision;
}
static bool InPolygon(const std::vector<XY>& v,XY p) {
  bool in=false;
  for(size_t i=0;i<v.size();++i) {
    auto a=v[i],b=v[(i+1)%v.size()];
    if((a[1]>p[1])!=(b[1]>p[1]) && p[0]<a[0]+(p[1]-a[1])*(b[0]-a[0])/(b[1]-a[1])) in=!in;
  }
  return in;
}
bool Design::Inside(XY p) const {return InPolygon(room.shape.outline,p);}
bool Design::Choose(const Emitter& e) {
  Mode(Emit);emitter=e.effect;turn=0;elevation=0;
  return true;
}
bool Design::Selected(int id) const {
  if(kind!=Item || index<0 || size_t(index)>=room.pieces.size() ||
     id<0 || size_t(id)>=room.pieces.size()) return false;
  if(id==index) return true;
  return std::binary_search(selectedPieces.begin(),selectedPieces.end(),index) &&
         std::binary_search(selectedPieces.begin(),selectedPieces.end(),id);
}
size_t Design::SelectionSize() const {
  if(!Selected(index)) return 0;
  return std::binary_search(selectedPieces.begin(),selectedPieces.end(),index) ? selectedPieces.size() : 1;
}
std::vector<int> Design::PieceSelection() const {
  auto count=SelectionSize();
  if(!count) return {};
  if(count==1) return {index};
  return selectedPieces;
}
void Design::SelectPiece(int id,bool toggle) {
  if(id<0 || size_t(id)>=room.pieces.size()) return;
  if(tool!=Select) Mode(Select);
  audition=false;
  drag=false;
  if(!toggle) {
    if(!Selected(id)) selectedPieces={id};
    kind=Item;index=id;
    return;
  }
  selectedPieces=PieceSelection();
  auto found=std::lower_bound(selectedPieces.begin(),selectedPieces.end(),id);
  if(found!=selectedPieces.end() && *found==id) {
    selectedPieces.erase(found);
    if(index==id) index=selectedPieces.empty()?-1:selectedPieces.back();
    kind=selectedPieces.empty()?None:Item;
  } else {
    selectedPieces.insert(found,id);
    kind=Item;index=id;
  }
}
XY Design::SnapPiece(XY p,const std::vector<int>& selection) const {
  if(!smartSnap || !Inside(p)) return p;
  XY result=p;
  XY tolerance={std::clamp(float(snap),1.f,4.f),std::clamp(float(snap),1.f,4.f)};
  for(int i=0;i<int(room.pieces.size());++i) {
    if(std::binary_search(selection.begin(),selection.end(),i)) continue;
    auto target=PieceCenter(room.pieces[i]);
    if(Distance(p,target)>25.f) continue;
    for(int axis=0;axis<2;++axis) {
      auto difference=std::abs(p[axis]-target[axis]);
      if(difference>=tolerance[axis]) continue;
      result[axis]=target[axis];
      tolerance[axis]=difference;
    }
  }
  const auto anchor=PieceCenter(room.pieces[index]);
  for(int id:selection) {
    auto center=PieceCenter(room.pieces[id]);
    if(!Inside({center[0]+result[0]-anchor[0],center[1]+result[1]-anchor[1]})) return p;
  }
  return result;
}
bool Design::Duplicate() {
  const auto selection=PieceSelection();
  if(selection.empty()) return false;
  const auto first=int(room.pieces.size());
  const auto anchor=first+int(std::lower_bound(selection.begin(),selection.end(),index)-selection.begin());
  const float step=float(std::max(snap,1));
  const XY directions[]={{1,1},{-1,1},{1,-1},{-1,-1},{1,0},{-1,0},{0,1},{0,-1}};
  for(float distance=step*2;distance<=step*8;distance+=step*2) for(auto direction:directions) {
    XY by={direction[0]*distance,direction[1]*distance};
    auto fits=[&](int id) {
      auto center=PieceCenter(room.pieces[id]);
      XY destination={center[0]+by[0],center[1]+by[1]};
      return Inside(destination) && std::none_of(room.pieces.begin(),room.pieces.end(),[&](const auto& piece) {
        return Distance(PieceCenter(piece),destination)<1.f;
      });
    };
    if(!std::all_of(selection.begin(),selection.end(),fits)) continue;
    Change();
    Mode(Select);
    for(auto id:selection) {
      auto copy=room.pieces[id];
      copy.at[0]+=by[0];copy.at[2]+=by[1];
      selectedPieces.push_back(int(room.pieces.size()));
      room.pieces.push_back(std::move(copy));
    }
    kind=Item;index=anchor;
    return true;
  }
  return false;
}
void Design::Click(XY p,bool toggle) {
  if(tool==Stamp) {PlacePrefab(p);return;}
  auto& s=room.shape;
  if(tool==Floor) {
    if(stroke.size()>=3 && Distance(p,stroke.front())<3) {
      Change();s.outline=stroke;
      for(auto& d:s.doors) {
        auto q=DoorPoint(s,{d.at[0],d.at[1]});d.at[0]=q[0];d.at[1]=q[1];
      }
      Mode(Select);
    } else if(stroke.size()<64 && (stroke.empty() || p!=stroke.back())) {
      stroke.push_back(p);if(stroke.size()>=3) rebuild=true;
    }
  } else if(tool==Wall) {
    if(stroke.empty()) stroke.push_back(p);
    else if(Distance(stroke.front(),p)>=2) {
      Change();auto a=stroke.front();stroke.clear();
      s.extraWalls.push_back({{a[0],a[1],p[0],p[1]}});
      kind=Partition;index=int(s.extraWalls.size())-1;
    }
  } else if(tool==Door) {
    auto q=DoorPoint(s,p);
    Change();s.doors.push_back({{q[0],q[1]},14,0,10,"doormat"});
    kind=Exit;index=int(s.doors.size())-1;
  } else if(tool==Emit) {
    if(!Inside(p)) return;
    Change();
    audition=false;
    auto& e=room.effects.emplace_back(emitter);
    e.at[0]=p[0];e.at[1]=elevation;e.at[2]=p[1];e.turn=float(turn);
    kind=Particle;index=int(room.effects.size())-1;
  } else if(tool==Place) {
    if(!Inside(p)) return;
    engine::rooms::RecipePiece piece;
    if(asset<0) {
      if(pickedBrush) piece=*pickedBrush;
      else if(brush.Custom()) piece.gltf=brush.source;
      else {piece.from=brush.source;piece.model=brush.model;piece.joint=brush.joint;}
      piece.scale=size;piece.collide=collisionMode;
    } else {
      auto spec=catalog[asset];
      piece.from=spec.house?"M3_houseC_1F":"M3_houseD_1F";
      piece.model=spec.model;piece.joint=spec.joint;
      if(asset==6) piece.at[1]=.15f;else piece.collide="box";
    }
    piece.turn=PlacementTurn();piece.at[0]=p[0];piece.at[2]=p[1];
    Change();room.pieces.push_back(piece);kind=Item;index=int(room.pieces.size())-1;
    selectedPieces={index};
  } else {
    float best=std::max(3.f,span*.035f);
    Kind hitKind=None;
    int hitIndex=-1;
    auto hit=[&](Kind k,int i,XY q) {
      float d=Distance(p,q);
      if(d<=best) {best=d;hitKind=k;hitIndex=i;}
    };
    int i=0;
    if(!toggle) {
      for(auto& w:s.extraWalls) hit(Partition,i++,Nearest(p,{w.line[0],w.line[1]},{w.line[2],w.line[3]}));
      i=0;for(auto q:s.outline) hit(Corner,i++,q);
      i=0;for(auto& d:s.doors) hit(Exit,i++,{d.at[0],d.at[1]});
    }
    i=0;for(auto& f:room.pieces) hit(Item,i++,PieceCenter(f));
    if(!toggle) {
      i=0;for(auto& e:room.effects) hit(Particle,i++,{e.at[0],e.at[2]});
    }
    if(hitKind==None) {
      for(int id=int(room.pieces.size())-1;id>=0;--id) {
        const auto& piece=room.pieces[id];
        int spec=Asset(piece);
        float width=spec>=0?catalog[spec].width:10.f;
        float depth=spec>=0?catalog[spec].depth:10.f;
        auto center=PieceCenter(piece);
        const float x=p[0]-center[0],z=p[1]-center[1];
        const float radians=piece.turn*.0174532925f;
        const float c=std::cos(radians),s=std::sin(radians);
        if(std::abs(x*c-z*s)>width*piece.scale/2 || std::abs(x*s+z*c)>depth*piece.scale/2) continue;
        hitKind=Item;hitIndex=id;
        break;
      }
    }
    if(hitKind==Item) SelectPiece(hitIndex,toggle);
    else if(!toggle) {
      Mode(Select);
      kind=hitKind;index=hitIndex;
    }
  }
}
void Design::Move(XY p) {
  auto& s=room.shape;
  if(kind==Corner) {
    s.outline[index]=p;
    for(auto& d:s.doors) {
      auto q=DoorPoint(s,{d.at[0],d.at[1]});d.at[0]=q[0];d.at[1]=q[1];
    }
  } else if(kind==Particle) {
    auto& e=room.effects[index];e.at[0]=p[0];e.at[2]=p[1];
  } else if(kind==Item) {
    auto selection=PieceSelection();
    if(selection.empty()) return;
    p=SnapPiece(p,selection);
    auto anchor=PieceCenter(room.pieces[index]);
    for(auto id:selection) {
      auto& piece=room.pieces[id];
      piece.at[0]+=p[0]-anchor[0];piece.at[2]+=p[1]-anchor[1];
    }
  } else if(kind==Exit) {
    auto& d=s.doors[index];auto q=DoorPoint(s,p);d.at[0]=q[0];d.at[1]=q[1];
  } else if(kind==Partition) {
    auto& w=s.extraWalls[index].line;
    for(int i=0;i<2;i++) {
      float delta=p[i]-(w[i]+w[i+2])/2;
      w[i]+=delta;w[i+2]+=delta;
    }
  }
  rebuild=true;
}
void Design::Remove() {
  auto& s=room.shape;
  if(kind==None || (kind==Corner && s.outline.size()<=3)) return;
  Change();
  if(kind==Corner) s.outline.erase(s.outline.begin()+index);
  if(kind==Particle) room.effects.erase(room.effects.begin()+index);
  if(kind==Item) {
    auto selection=PieceSelection();
    for(auto it=selection.rbegin();it!=selection.rend();++it) room.pieces.erase(room.pieces.begin()+*it);
  }
  if(kind==Exit) s.doors.erase(s.doors.begin()+index);
  if(kind==Partition) s.extraWalls.erase(s.extraWalls.begin()+index);
  Mode(Select);
}
void Design::Rotate() {
  if(tool==Emit || tool==Stamp) {turn=(turn+90)%360;return;}
  if(kind==Particle) {Change();auto& e=room.effects[index];e.turn=std::fmod(e.turn+90,360.f);}
  if(tool==Place) {turn=(turn+90)%360;if(pickedBrush) return;}
  if(kind==Item) {
    auto selection=PieceSelection();
    if(selection.empty()) return;
    Change();
    auto center=PieceCenter(room.pieces[index]);
    for(auto id:selection) {
      auto& piece=room.pieces[id];
      auto p=PieceCenter(piece);
      piece.at[0]=center[0]+(p[1]-center[1]);
      piece.at[2]=center[1]-(p[0]-center[0]);
      piece.turn=std::fmod(piece.turn+90,360.f);
    }
  }
}

bool Design::Build(const std::string& path,bool nativeOnly) {
  if(tool==Floor && stroke.size()>=3) {
    Recipe draft=room;
    draft.shape.outline=stroke;
    for(auto& door:draft.shape.doors) {
      auto q=DoorPoint(draft.shape,{door.at[0],door.at[1]});
      door.at[0]=q[0];door.at[1]=q[1];
    }
    return Compile(path,draft,false);
  }
  return Compile(path,room,true,nativeOnly);
}
const std::vector<engine::rooms::RoomInputs::NamedFile>* Design::LoadBankFiles(const std::string& bank) {
  if(!SourceName(bank) || disc.empty()) return nullptr;
  auto cached=bankFiles.find(bank);
  if(cached!=bankFiles.end()) return &cached->second;
  DiscPtr reader(PortDisc_ReaderOpen(disc.c_str()),PortDisc_ReaderClose);
  Bytes map;
  std::vector<engine::rooms::RoomInputs::NamedFile> files;
  if(!reader || !ReadRoomMap(reader.get(),bank+".fsys",map,nullptr,&files)) return nullptr;
  if(bankFiles.size()>=4) bankFiles.clear();
  return &bankFiles.emplace(bank,std::move(files)).first->second;
}

const std::vector<uint8_t>* Design::LiveBank(const Effect& e) {
  const auto* files=LoadBankFiles(e.bank);
  if(!files || files->empty()) return nullptr;
  if(e.file.empty()) {
    const auto& bytes=files->front().second;
    for(const auto& f:*files) if(f.second!=bytes) return nullptr;
    return &bytes;
  }
  auto lower=[](std::string name) {
    for(char& c:name) c=char(std::tolower(static_cast<unsigned char>(c)));
    return name;
  };
  const auto name=lower(e.file);
  for(auto f=files->rbegin();f!=files->rend();++f)
    if(lower(f->first)==name) return &f->second;
  return nullptr;
}

bool Design::Compile(const std::string& path,Recipe& draft,bool publishLive,bool nativeOnly) {
  using namespace engine::rooms;
  error.clear();rebuild=false;
  walkFloor.clear();
  walkBlockers.clear();
  walkExits.clear();
  walkBoxes.clear();
  if(!Identifier(draft.name)) {error="Invalid name";return false;}
  auto fail=[&](std::string msg){error=std::move(msg);return false;};
  auto& s=draft.shape;
  if(s.doors.empty()) return fail("Place a door on the outline.");
  for(size_t i=0;i<s.doors.size();i++) {
    auto& d=s.doors[i];
    for(size_t j=0;j<i;j++) if(Distance({d.at[0],d.at[1]},{s.doors[j].at[0],s.doors[j].at[1]})<16)
      return fail("Separate the doors.");
  }
  XY n{};
  auto& d=s.doors.front();
  auto at=DoorPoint(s,{d.at[0],d.at[1]},&n);
  XY spawn={at[0]+7*n[0],at[1]+7*n[1]};
  if(!InPolygon(s.outline,spawn)) return fail("Leave space inside the first door.");
  if(!ClearDoorArrival(draft,spawn,s.floorY)) return fail("Clear the entrance inside the first door.");
  draft.entrancesGiven=true;
  draft.entrances.resize(std::max<size_t>(3,draft.entrances.size()));
  std::fill_n(draft.entrances.begin(),3,engine::rooms::RecipeEntrance{
    spawn[0],s.floorY,spawn[1],std::round(std::atan2(n[0],n[1])*57.29578f)});
  for(size_t i=0;i<s.doors.size();++i) {
    auto link=linkedRooms.find(s.doors[i].to);
    if(link==linkedRooms.end() || link->second.back<3 || link->second.source.empty()) continue;
    const auto slot=size_t(link->second.back);
    auto probe=draft;
    probe.entrances.resize(3);
    int arrival;
    if(slot>=draft.entrances.size() || !DoorArrival(probe,int(i),arrival))
      return fail("Clear the return path inside the linked door.");
    draft.entrances[slot]=probe.entrances[arrival];
  }
  for(size_t i=3;i<draft.entrances.size();++i)
    if(!ClearDoorArrival(draft,{draft.entrances[i].x,draft.entrances[i].z},draft.entrances[i].y))
      return fail("Clear the floor at the linked room's arrival point.");
  for(auto& f:draft.pieces) {
    XY p={f.at[0],f.at[2]};
    if(!InPolygon(s.outline,p)) return fail("Move furniture inside the outline.");
  }
  for(auto& w:s.extraWalls) {
    XY a={w.line[0],w.line[1]},b={w.line[2],w.line[3]};
    for(int i=1;i<16;i++) if(!InPolygon(s.outline,{a[0]+(b[0]-a[0])*i/16,a[1]+(b[1]-a[1])*i/16}))
      return fail("Keep partitions inside the outline.");
  }
  for(auto& e:draft.effects) if(!InPolygon(s.outline,{e.at[0],e.at[2]})) return fail("Move effects inside the outline.");
  if(path!=disc) {disc=path;maps.clear();collision.clear();bankFiles.clear();}
  auto fetch=[&](const std::string& name,Bytes& map) {
    if(!maps.count(name)) {
      if(!SourceName(name)) return false;
      DiscPtr reader(PortDisc_ReaderOpen(path.c_str()),PortDisc_ReaderClose);
      Bytes bytes;
      if(!reader || !ReadRoomMap(reader.get(),name+".fsys",bytes,name==draft.base?&collision:nullptr)) return false;
      if(maps.size()>=24) maps.clear();
      maps.emplace(name,std::move(bytes));
    }
    if(!maps.count(name)) return false;
    map=maps.at(name);return true;
  };
  RoomInputs inputs;inputs.sourceMap=fetch;
  if(!fetch(draft.base,inputs.map) || collision.empty()) return fail("Select the game disc.");
  inputs.collision=collision;
  if(!draft.effects.empty()) {
    inputs.particleFiles=[&](const std::string& bank,std::vector<RoomInputs::NamedFile>& files) {
      const auto* found=LoadBankFiles(bank);
      if(!found) return false;
      files=*found;
      return true;
    };
    if(!inputs.particleFiles(draft.base,inputs.baseParticleFiles)) return fail("Cannot read base room effects.");
  }
  inputs.readPart=[&](const std::string& key,Bytes& data) {
    if(!parts.count(key)) return false;
    data=parts.at(key);return true;
  };
  RoomOutputs out;std::vector<std::string> problems;
  Recipe check;
  if(!ParseRecipe(RecipeToJson(draft),check,problems) || !ApplyRecipe(check,inputs,out,problems))
    return fail(problems.empty()?"Invalid design":problems.front());
  if(!cover && !check.shape.ceilingSurface.empty()) {
    check.shape.ceilingSurface.clear();
    std::erase_if(check.shape.surfaces,[](auto& sf){return sf.name=="ceiling";});
    out={};
    if(!ApplyRecipe(check,inputs,out,problems)) return fail("Ceiling preview");
  }
  localStale=nativeOnly;
  if(!nativeOnly) {
    preview={};Geometry(preview,out.map);paint=true;
    if(preview.mesh.empty()) return fail("No preview geometry");
  }
  ReadCollision(out);
  if(publishLive) liveMap=std::move(out.map);
  return true;
}
static std::string DesignManifest(const std::string& name) {
  return "{\"id\":\""+name+"\",\"name\":\""+name+"\",\"game\":\"GXXE01\",\"version\":\"1.0\",\"applies\":\"new_playthrough\"}\n";
}
#include "launcher_connections.inc"
bool Design::Open(const Path& root) {
  auto id=root.filename().string();
  if(!Identifier(id)) return false;
  std::error_code ec;
  auto dir=fs::canonical(root,ec);
  Document next;
  bool exists=false;std::string text;
  if(ec || !Read(dir/"mod.json",text,exists) || text!=DesignManifest(id)) return false;
  const auto names=ReadDesignFloors(dir,id);
  if(names.empty()) return false;
  Design opened;
  if(!ReadDesignRoom(dir,id,opened.room,next) || !ReadDesignParts(next.path.parent_path(),opened.room,opened.parts) ||
     !ReadLinkedDesign(dir,names,opened.linkedRooms))
    return false;
  opened.active=true;opened.file=std::move(next);*this=std::move(opened);return true;
}
Design::Recipe Design::LiveRecipe() const {
  auto snapshot=room;
  if(!cover) {
    snapshot.shape.ceilingSurface.clear();
    std::erase_if(snapshot.shape.surfaces,[](auto& sf){return sf.name=="ceiling";});
  }
  if(audition) {
    auto e=emitter;
    e.at[1]=elevation;e.turn=float(turn);
    if(!Inside({0,0}) && !snapshot.entrances.empty()) {
      e.at[0]=snapshot.entrances.front().x;e.at[2]=snapshot.entrances.front().z;
    }
    snapshot.effects={e};
  }
  return snapshot;
}
bool Design::Save(const Path& mods,bool trial,bool live) {
  if(!Ready()) return false;
  std::error_code ec;
  fs::create_directories(mods,ec);
  auto parent=fs::canonical(mods,ec);
  if(ec) return false;
  auto id=room.name;
  auto folder=parent/id;
  auto relative=Path("rooms")/id/"room.json";
  auto text=engine::rooms::RecipeToJson(trial && live?LiveRecipe():room);
  if(!trial) linkStatus.clear();
  if(!trial && file.existed) {
    if(file.path!=folder/relative || !WriteParts(file.path.parent_path()) || !file.Save(text)) return false;
    if(linkedRooms.empty()) UpdateDependents(parent);
  } else {
    if(fs::symlink_status(folder,ec).type()!=fs::file_type::not_found) return false;
    auto stage=parent/(".draft_"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    if(!fs::create_directory(stage,ec)) return false;
    auto write=[&](const Path& p,const std::string& content) {
      Document doc;doc.path=stage/p;return doc.Save(content);
    };
    auto emptyObjects=[&](const std::string& name) {
      return write(Path("objects")/(name+".json"),"{\"replace_people\":true,\"people\":[]}\n");
    };
    if(!fs::create_directory(stage/"rooms",ec) || !write(relative,text) || !WriteParts((stage/relative).parent_path()) ||
       !emptyObjects(id)) return false;
    std::vector<std::string> floorNames{id};
    for(const auto& [name,copy]:linkedRooms) {
      if(!Identifier(name) || name==id || copy.recipe.name!=name) return false;
      auto dir=Path("rooms")/name;
      Design linked;
      linked.room=copy.recipe;linked.parts=copy.parts;
      if(!write(dir/"room.json",engine::rooms::RecipeToJson(linked.room)) ||
         !linked.WriteParts(stage/dir) || !emptyObjects(name)) return false;
      floorNames.push_back(name);
    }
    if(!write("data/story_rooms.json",DesignFloors(floorNames)) || !write("mod.json",DesignManifest(id))) return false;
    if(!trial && !RegisterLinks(parent)) return false;
    fs::rename(stage,folder,ec);
    if(ec) return false;
    if(!trial) file={folder/relative,text,true};
  }
  if(!trial) changed=false;
  return true;
}
#include "launcher_recovery.inc"
#include "launcher_collision.inc"
