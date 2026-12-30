static int ConnectionsTest(const Path& root) {
  const auto mods=root/"mods";
  const auto trial=root/"trial";
  const auto settings=root/"settings";
  auto read=[](const Path& path) {
    std::ifstream file(path,std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(file),{});
  };
  auto make=[&](const char* id) {
    Design d;
    d.Start();
    d.room.name=id;
    d.rebuild=false;
    d.room.entrancesGiven=true;
    d.room.entrances.assign(3,{0,0,25,180});
    return d;
  };
  auto source=make("source");
  source.Mode(Design::Door);
  source.Click({40,0});
  source.Mode(Design::Select);
  source.rebuild=false;
  auto destination=make("destination");
  destination.Mode(Design::Door);
  destination.Click({-40,0});
  destination.Mode(Design::Select);
  destination.rebuild=false;
  destination.room.boxes.push_back({-33,0,4,4,12,5});
  engine::rooms::ShapeExtraWall decoration;
  decoration.line[0]=-33;decoration.line[1]=-5;
  decoration.line[2]=-33;decoration.line[3]=5;
  decoration.collide=false;
  destination.room.shape.extraWalls.push_back(decoration);
  CHECK(source.Save(mods) && destination.Save(mods))
  const auto originalSource=read(source.file.path),originalDestination=read(destination.file.path);
  CHECK(Design::LinkableRooms(mods).size()==2)
  CHECK(Design::LinkableDoors(mods,"destination").size()==2)
  std::string why;
  CHECK(!source.LinkRoom(mods,"destination",0,3,true,why) && !why.empty())
  auto blocked=destination.room;
  blocked.boxes.front().y=0;
  std::ofstream(destination.file.path,std::ios::binary)<<engine::rooms::RecipeToJson(blocked);
  CHECK(!source.LinkRoom(mods,"destination",0,1,true,why) && !why.empty())
  std::ofstream(destination.file.path,std::ios::binary)<<originalDestination;
  CHECK(source.LinkRoom(mods,"destination",0,1,true,why))
  CHECK(source.room.name=="source_linked" && source.room.shape.doors[0].toEntrance==3)
  CHECK(Design::LinkableRooms(mods).size()==2)
  CHECK(read(mods/"source"/"rooms/source/room.json")==originalSource)
  CHECK(read(mods/"destination"/"rooms/destination/room.json")==originalDestination)
  const auto target=source.room.shape.doors[0].to;
  const auto project=mods/source.room.name;
  const auto links=read(project/"data/story_rooms.json");
  CHECK(!target.empty() && links.find("\"source_linked\"")<links.find("\""+target+"\""))
  Design::Recipe second;
  std::vector<std::string> errors;
  CHECK(engine::rooms::ParseRecipe(read(project/"rooms"/target/"room.json"),second,errors))
  CHECK(second.shape.doors[0].to.empty() && second.shape.doors[1].to=="source_linked")
  CHECK(second.shape.doors[1].toEntrance==3 && second.entrances.at(3).x==-33 && second.entrances.at(3).z==0)
  CHECK(source.room.entrances.at(3).z==26)
  Design reopened;
  CHECK(reopened.Open(project) && reopened.room.entrances.size()==4)
  reopened.rebuild=false;
  auto other=make("other");
  other.Mode(Design::Door);
  other.Click({0,-33});
  other.Mode(Design::Select);
  other.rebuild=false;
  CHECK(other.Save(mods))
  const auto originalOther=read(other.file.path);
  auto both=reopened;
  CHECK(both.LinkRoom(mods,"other",1,1,true,why))
  CHECK(both.room.entrances.size()==5)
  CHECK(both.room.entrances.at(3).z==26 && both.room.entrances.at(4).x==33 &&
        both.room.entrances.at(4).z==0)
  const auto bothProject=mods/both.room.name;
  const auto firstTarget=both.room.shape.doors[0].to;
  const auto secondTarget=both.room.shape.doors[1].to;
  CHECK(!firstTarget.empty() && !secondTarget.empty() && firstTarget!=secondTarget && firstTarget!=target)
  CHECK(both.room.shape.doors[0].toEntrance==3 && both.room.shape.doors[1].toEntrance==3)
  CHECK(engine::rooms::ParseRecipe(read(bothProject/"rooms"/firstTarget/"room.json"),second,errors))
  CHECK(second.shape.doors[1].to==both.room.name && second.shape.doors[1].toEntrance==3 &&
        second.entrances.at(3).x==-33 && second.entrances.at(3).z==0)
  CHECK(engine::rooms::ParseRecipe(read(bothProject/"rooms"/secondTarget/"room.json"),second,errors))
  CHECK(second.shape.doors[1].to==both.room.name && second.shape.doors[1].toEntrance==4 &&
        second.entrances.at(3).x==0 && second.entrances.at(3).z==-26)
  CHECK(read(other.file.path)==originalOther && read(project/"data/story_rooms.json")==links)
  Design reopenedBoth;
  CHECK(reopenedBoth.Open(bothProject) && reopenedBoth.room.shape.doors[0].to==firstTarget &&
        reopenedBoth.room.shape.doors[1].to==secondTarget)
  reopenedBoth.rebuild=false;
  CHECK(reopenedBoth.Save(trial,true))
  for(const auto& name:{firstTarget,secondTarget}) {
    const auto relative=Path("rooms")/name/"room.json";
    CHECK(read(trial/both.room.name/relative)==read(bothProject/relative))
  }
  CHECK(reopened.Save(trial,true))
  CHECK(read(trial/"source_linked"/"rooms"/target/"room.json")==read(project/"rooms"/target/"room.json"))
  CHECK(reopened.BackupDraft(settings))
  Design recovered;
  CHECK(recovered.Recover(settings,mods))
  recovered.rebuild=false;
  CHECK(recovered.Save(root/"recovered",true))
  CHECK(read(root/"recovered/source_linked/rooms"/target/"room.json")==read(project/"rooms"/target/"room.json"))
  std::ofstream(source.file.path,std::ios::app)<<" ";
  CHECK(recovered.Recover(settings,mods))
  CHECK(recovered.room.name=="source_linked_recovered" && !recovered.file.existed)
  const auto recoveredTarget=recovered.room.shape.doors[0].to;
  recovered.rebuild=false;
  CHECK(recovered.Save(root/"recovered",true))
  CHECK(engine::rooms::ParseRecipe(read(root/"recovered/source_linked_recovered/rooms"/recoveredTarget/"room.json"),second,errors))
  CHECK(second.shape.doors[1].to==recovered.room.name && second.shape.doors[1].toEntrance==3)
  std::ofstream(project/"rooms"/target/"room.json",std::ios::app)<<" ";
  CHECK(!recovered.Recover(settings,mods))
  Design single;
  CHECK(single.Open(mods/"source"))
  single.rebuild=false;
  CHECK(single.LinkRoom(mods,"destination",0,0,false,why))
  CHECK(single.room.name=="source_linked_2")
  const auto oneWay=single.room.shape.doors[0].to;
  CHECK(engine::rooms::ParseRecipe(read(mods/single.room.name/"rooms"/oneWay/"room.json"),second,errors))
  CHECK(second.shape.doors[0].to.empty() && second.shape.doors[1].to.empty())
  auto rebound=single;
  rebound.rebuild=false;
  CHECK(rebound.LinkRoom(mods,"other",0,1,true,why))
  CHECK(read(mods/rebound.room.name/"data/story_rooms.json").find("_room_3")==std::string::npos)
  CHECK(engine::rooms::ParseRecipe(read(mods/rebound.room.name/"rooms"/rebound.room.shape.doors[0].to/"room.json"),second,errors))
  CHECK(second.shape.doors[1].to==rebound.room.name)
  destination.room.shape.doors[1].at[1]=10;
  CHECK(destination.Save(mods))
  const auto edited=bothProject/"rooms"/firstTarget/"room.json";
  CHECK(engine::rooms::ParseRecipe(read(edited),second,errors))
  CHECK(second.entrances.at(3).z==10 && second.shape.doors[1].to==both.room.name)
  CHECK(read(bothProject/"rooms"/secondTarget/"room.json")==read(trial/both.room.name/"rooms"/secondTarget/"room.json"))
  CHECK(engine::rooms::ParseRecipe(read(mods/single.room.name/"rooms"/oneWay/"room.json"),second,errors))
  CHECK(second.shape.doors[1].at[1]==10 && second.shape.doors[0].to.empty())
  CHECK(destination.StartAtDoor(1))
  destination.rebuild=false;
  CHECK(destination.Save(mods))
  CHECK(engine::rooms::ParseRecipe(read(edited),second,errors))
  CHECK(second.shape.doors[0].to==both.room.name && second.shape.doors[1].to.empty())
  const auto safe=read(edited);
  destination.room.shape.doors.erase(destination.room.shape.doors.begin());
  CHECK(destination.Save(mods) && read(edited)==safe && !destination.linkStatus.empty())
  return 0;
}
