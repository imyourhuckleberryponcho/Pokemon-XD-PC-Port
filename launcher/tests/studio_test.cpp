#include "launcher_studio.h"
#include "launcher_plan_camera.h"
#include "hd_textures.h"
#include <algorithm>
#include <iostream>
#include <fstream>
#include <chrono>
using namespace launcher::studio;
#define CHECK(x) if(!(x)){std::cerr<<"failed "<<__LINE__<<" "<<#x<<"\n";return 1;}
#include "particle_probe.inc"
#include "recovery_test.inc"
#include "eyedrop_test.inc"
#include "connections_test.inc"
#include "prefabs_test.inc"
int main(int argc,char** argv) {
  if(argc==3 && std::string(argv[1])=="--particle-fixtures") return ParticleFixtures(argv[2]);
  if(argc==3 && std::string(argv[1])=="--particle-probe") return ParticleProbe(argv[2],false);
  if(argc==3 && std::string(argv[1])=="--particle-slow") return ParticleProbe(argv[2],true);
  if(argc>=3 && std::string(argv[1])=="--library") {
    AssetLibrary lib;lib.disc=argv[2];
    auto all=lib.Scan();
    CHECK(!lib.emitters.empty())
    int linked=0,layouts=0,loops=0;
    for(auto& entry:all) if(entry.reference && entry.issue.starts_with("Emitter")) {
      ++layouts;
      CHECK(entry.linkedFx>=0)
      if(entry.source=="D2_crater_colo_bf") CHECK(entry.issue.find("8 9")!=std::string::npos)
      ++linked;
      CHECK(!lib.emitters.at(entry.linkedFx).frames.empty())
    }
    std::set<std::pair<std::string,std::string>> banks;
    for(auto& fx:lib.emitters) {
      auto& e=fx.effect;
      CHECK(!fx.frames.empty())
      if(e.loop) ++loops;
      if(banks.emplace(e.bank,e.file).second) {
        Design sample;sample.Start();CHECK(sample.Choose(fx))
        sample.Click({0,0});
        if(!sample.Build(lib.disc)) {std::cerr<<sample.error;return 1;}
      }
      auto frame=lib.Swatch(fx,.25f);
      bool motion=false;
      for(float t:{.6f,1.f,1.5f,2.1f,3.f}) if(lib.Swatch(fx,t).rgba!=frame.rgba) {motion=true;break;}
      if(!motion) {std::cerr<<"No motion: "<<e.bank<<" "<<e.file<<" "<<e.id;return 1;}
    }
    std::cerr<<lib.emitters.size()<<" effects, "<<loops<<" looping, "<<banks.size()<<" particle files, "<<linked<<"/"<<layouts<<" linked layouts\n";
    Design fx;fx.Start();
    auto find=[&](std::string room,int id)->const Emitter* {
      Effect key;key.bank=room;key.id=id;return lib.FindEffect(key);
    };
    auto steam=find("M2_out",0),lava=find("D2_magma_1",0);
    CHECK(steam && lava && !steam->frames.empty())
    CHECK(lib.Swatch(*steam,.3f).rgba!=lib.Swatch(*steam,.8f).rgba)
    CHECK(fx.Choose(*steam))
    fx.Click({0,0});
    CHECK(fx.room.effects.size()==1 && fx.Choose(*lava))
    fx.Click({12,8});
    CHECK(fx.room.effects.size()==2 && fx.room.effects.back().bank=="D2_magma_1")
    if(!fx.Build(lib.disc)) {std::cerr<<fx.error;return 1;}
    fx.History(true);
    CHECK(fx.room.effects.size()==1)
    fx.Click({0,0});CHECK(fx.kind==Design::Particle)
    fx.Change();fx.Move({3,6});fx.Rotate();
    CHECK(fx.room.effects[0].turn==90 && fx.room.effects[0].at[2]==6)
    fx.Remove();CHECK(fx.room.effects.empty())
    fx.History(true);
    CHECK(fx.room.effects.size()==1)
    if(!fx.Build(lib.disc)) {std::cerr<<fx.error;return 1;}
    std::vector<float> depth;
    fx.preview.view={{0,7,0},-18,52,116};
    auto still=fx.preview.Draw(false,false,&depth);
    auto a=still,b=still;
    lib.Animate(a,fx.preview.view,depth,fx.room.effects,.3f);
    lib.Animate(b,fx.preview.view,depth,fx.room.effects,.8f);
    CHECK(a.rgba!=b.rgba && a.rgba!=still.rgba)
    fx.room.effects.resize(256,steam->effect);
    CHECK(fx.Choose(*lava))
    fx.Click({4,8});
    CHECK(fx.room.effects.size()==257 && fx.index==256)
    CHECK(fx.Build(lib.disc))
    fx.History(true);
    CHECK(fx.room.effects.size()==256)
    fx.History(false);
    CHECK(fx.room.effects.size()==257 && fx.room.effects.back().bank=="D2_magma_1")


    std::map<std::string,std::string> expected={
      {"D4_tower_1F_3 M0 J303","Computer monitor"},
      {"D6_out_all M2 J12","White uniform guard"},
      {"M1_out M6 J127","Palm tree group"},
      {"mailopen_menu M0 J70","P*DA side panel"},
      {"M6_out M11 J2 T0","Animated silhouette"},
      {"D1_garage_B1 M1 J25","Attachment points (2)"},
      {"D2_cloud_1 M1 J1","Particle emitters"}
    };
    int guides=0;
    for(auto& a:all) {
      if(a.reference) {
        CHECK(!a.issue.empty())
        if(!a.Material()) ++guides;
      }
      auto it=expected.find(a.Key());
      if(it==expected.end()) continue;
      CHECK(std::string(a.Info().title).starts_with(it->second))
      CHECK(a.reference==(a.Material() || std::string(a.Info().category)=="Scene guides"))
      Room sample;std::string problem;
      CHECK(a.Preview(lib.disc,sample,problem))
      auto image=sample.Draw(false);
      bool visible=false;
      for(size_t i=4;i<image.rgba.size();i+=4)
        if(image.rgba[i]!=image.rgba[0] || image.rgba[i+1]!=image.rgba[1] || image.rgba[i+2]!=image.rgba[2]) {visible=true;break;}
      CHECK(visible)
      expected.erase(it);
    }
    CHECK(expected.empty() && guides==395)
    std::map<std::string,int> sources;
    int props=0,tiles=0,unsupported=0,images=0;
    RoomAsset prop,texture,picture;
    for(auto& a:all) {
      if(std::string(a.Info().category)=="Unlisted") {std::cerr<<"Unlisted: "<<a.Key()<<"\n";return 1;}
      CHECK(*a.Info().title && *a.Info().category)
      sources[a.source]++;
      if(a.layer>=0) {++images;if(a.source=="M3_houseA_1F" && picture.source.empty()) picture=a;}
      else if(!a.Material() && a.reference) continue;
      else if(!a.issue.empty()) ++unsupported;
      else if(a.Material()) {++tiles;if(a.source=="M3_houseA_1F" && a.model==1 && a.joint==3) texture=a;}
      else {++props;if(a.source=="M3_houseD_1F" && a.model==0 && a.joint==32) prop=a;}
    }
    std::cerr<<sources.size()<<" rooms, "<<props<<" props, "<<guides<<" guides, "<<tiles<<" textured surfaces, "<<images<<" images, "<<unsupported<<" unsupported\n";
    for(auto& [key,n]:sources) std::cout<<key<<" "<<n<<"\n";
    CHECK(props>100 && tiles>100 && sources.size()>50)
    Room preview;std::string why;
    CHECK(prop.Preview(lib.disc,preview,why))
    if(!texture.Preview(lib.disc,preview,why)) {std::cerr<<why;return 1;}
    Design d;d.Start();d.Use(prop,0);d.Click({10,-10});
    CHECK(picture.layer>=0 && picture.Preview(lib.disc,preview,why))
    d.Use(texture,0);d.Use(picture,4);
    if(!d.Build(lib.disc)) {std::cerr<<d.error;return 1;}
    if(argc>3) {
      RoomAsset png;
      CHECK(d.Import(argv[3],png,why) && png.Material())
      d.Use(png,1);
      if(!d.Build(lib.disc)) {std::cerr<<d.error;return 1;}
    }
    lib.entries=std::move(all);
    lib.search="agate chair";lib.category="Seating";lib.Filter(d);
    CHECK(!lib.filtered.empty() && lib.categories.count("Seating"))
    for(auto& a:lib.filtered) CHECK(a.Info().category==lib.category)
    lib.search="couch";lib.Filter(d);
    CHECK(!lib.filtered.empty())
    lib.category="Beds & bedding";lib.search="bed";lib.Filter(d);
    CHECK(!lib.filtered.empty())
    lib.category="Doors & windows";lib.search="door";lib.Filter(d);
    CHECK(!lib.filtered.empty())
    lib.category.clear();lib.search="";lib.tab=1;lib.featured=false;lib.Filter(d);
    CHECK(lib.filtered.size()==size_t(tiles+unsupported) && lib.categories.count("Wood"))
    lib.category="Wood";lib.search="floor";lib.Filter(d);
    CHECK(!lib.filtered.empty())
    lib.images=true;lib.category.clear();lib.search.clear();lib.Filter(d);
    CHECK(lib.filtered.size()==size_t(images))
    std::cerr<<"library OK\n";return 0;
  }
  for(int i=0;i<3;i++){
    auto t=Run(Example(),"visitor_gift",i);
    std::cerr<<t.error<<t.message<<"\n";
    CHECK(t.lines.count(0) && t.lines.at(0)==2)
    CHECK(t.given==(i==0) && t.left==(i==1))
    CHECK(t.status==(i==0?"ok":i==1?"bag_full":""))
    CHECK(t.ok && t.after==(i==0) && t.taken==(i!=1) && !t.message.empty())
  }
  {
    auto bulk=Run(R"(story_function("bulk", function()
  for i = 1, 30 do give_item(ITEM.SUPER_POTION, 999) end
  give_item(ITEM.SUPER_POTION, 1)
  return 1
end))","bulk",0);
    CHECK(bulk.ok && bulk.after==29970 && bulk.left==1 && bulk.status=="bag_full")
  }
  CHECK(!Run("???","visitor_gift",0).ok)
  CHECK(!Run(Example(),"missing",0).ok)
  {
    auto graph=EventGraph::Gift();
    std::map<int,int> lines,loadedLines;
    auto source=graph.Source("visual_gift",lines);
    std::string entry;
    auto loaded=EventGraph::Read(source,entry,loadedLines);
    CHECK(loaded && entry=="visual_gift" && lines==loadedLines && source==loaded->Source(entry,loadedLines))
    CHECK(!EventGraph::Read(source+"notice(\"hand edit\")\n",entry,loadedLines))
    for(int scenario=0;scenario<3;++scenario) {
      auto trial=Run(source,"visual_gift",scenario);
      const auto expected=Run(Example(),"visitor_gift",scenario);
      CHECK(trial.ok && trial.trace==expected.trace)
      CHECK(lines.at(trial.lines.at(0))==1)
      CHECK(lines.at(trial.lines.at(1))==(scenario==2?2:3))
    }
    CHECK(!graph.CanLink(6,1) && graph.CanLink(6,0))
    const auto battle=graph.Add(EventKind::Battle,0);
    const auto result=graph.Add(EventKind::BattleResult,0);
    graph.start=battle;
    graph.Find(battle)->text="round_one";
    graph.Find(battle)->next=3;
    graph.Find(result)->next=3;
    CHECK(!graph.Problem("tournament"))
    auto queued=Run(graph.Source("tournament",lines),"tournament",0);
    CHECK(queued.ok && queued.battle=="round_one" && queued.given==0 && lines.at(queued.lines.at(0))==battle)
    graph.start=result;
    auto won=Run(graph.Source("tournament",lines),"tournament",0,1);
    auto lost=Run(graph.Source("tournament",lines),"tournament",0,2);
    CHECK(won.ok && won.given==1 && lost.ok && !lost.given)
    graph.Remove(3);
    CHECK(graph.Find(result)->next==5 && !graph.Problem("tournament"))
  }
  namespace fs=std::filesystem;
  Path root=fs::current_path()/("trial_"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()))/"local";
  CHECK(fs::create_directories(root))
  CHECK(TestEyedropper()==0)
  CHECK(TestFurniturePrefabs(root)==0)
  for(float yaw:{-35.f,0.f,122.f}) for(float tilt:{10.f,52.f,90.f}) for(float distance:{0.f,175.f}) {
    PlanCamera camera{{{0,7,0},yaw,tilt,116},distance,distance?4.f/3:1.25f};
    for(Point p:{Point{-12,0,22},Point{14,3,-9}}) {
      auto uv=camera.Screen(p);CHECK(uv)
      auto back=camera.Floor((*uv)[0],(*uv)[1],p.y);
      CHECK(back && std::abs((*back)[0]-p.x)<.001f && std::abs((*back)[1]-p.z)<.001f)
    }
  }
  CHECK(DraftRecoveryTest(root.parent_path()/"recovery")==0)
  CHECK(ConnectionsTest(root.parent_path()/"connections")==0)
  std::ofstream(root/"mod.json")<<"{}";
  Studio s;
  Timeline t;
  t.floor=132;t.once=true;
  t.keys={{View{},0},{View{},120}};
  t.keys[1].view.center.x=100;
  CHECK(t.Preview(60).center.x==50 && t.Preview(120).center.x==100)
  auto script=t.Script("arrival_M3_out");
  CHECK(script.find("set_flag")!=std::string::npos && script.find("id == 132")!=std::string::npos)
  CHECK(script.find("scene_on_entry")!=std::string::npos && script.find("return_ticks = 45")!=std::string::npos)
  CHECK(!s.script.Open(root,"scripts","../bad"))
  CHECK(s.script.Open(root,"scripts","gift") && s.script.Save(Example()))
  Document other;
  CHECK(other.Open(root,"scripts","gift") && other.Save("--changed"))
  CHECK(!s.script.Save("--overwritten"))
  s.loaded="M3_out";
  s.Add("people",{1,2,3});s.Add("chests",{4,5,6});
  CHECK(s.history.size()==2 && s.Selection()->find("item"))
  s.Undo();
  CHECK(!s.data.find("chests") && s.dirty && !s.future.empty())
  s.Redo();
  CHECK(s.data.find("chests") && s.dirty && s.future.empty())
  s.Undo();s.Undo();
  CHECK(!s.dirty && s.history.empty())
  s.Redo();s.Add("chests",{4,5,6});
  CHECK(s.future.empty() && s.Selection())
  CHECK(s.objects.Open(root,"objects",s.loaded) && s.objects.Save(s.data.dump(2)))
  Document reopened;
  CHECK(reopened.Open(root,"objects",s.loaded) && reopened.existed)
  auto restored=Json::parse(reopened.original);
  CHECK(restored.find("people")->a.at(0).find("talk_lua")->s==s.entry)
  CHECK(restored.find("chests")->a.at(0).find("x")->i==4)
  CHECK(reopened.Save("{}") && !s.objects.Save("[]"))
  CHECK(s.objects.Open(root,"objects",s.loaded) && s.objects.original=="{}")
  bool backup=false;
  for(const auto& file:fs::directory_iterator(root.parent_path()))
    if(file.path().filename().string().starts_with("M3_out.json.") && file.path().extension()==".bak") {
      std::ifstream in(file.path());
      std::string text((std::istreambuf_iterator<char>(in)),{});
      backup=Json::parse(text).find("people")!=nullptr;
    }
  CHECK(backup)
  CHECK(Starter(root) && !Starter(root))
  CHECK(DeclareFlags(root/"visitor-gift",s.data))
  CHECK(other.Open(root/"visitor-gift","data","story_flags"))
  CHECK(other.original.find("gift_taken")!=std::string::npos && other.original.find("M3_out_chest_1")!=std::string::npos)
  Design furnished;furnished.Start(2);
  CHECK(furnished.room.pieces.size()==9 && furnished.undo.empty())
  {
    Design furniture;
    furniture.Start();
    furniture.Mode(Design::Place);
    for(XY at:std::vector<XY>{{-12,0},{4,0},{12,14}}) furniture.Click(at);
    furniture.Mode(Design::Select);
    furniture.Click({-19,0});
    CHECK(furniture.Selected(0) && furniture.SelectionSize()==1)
    furniture.Click({4,0},true);
    CHECK(furniture.Selected(0) && furniture.Selected(1) && !furniture.Selected(2))
    CHECK(furniture.SelectionSize()==2 && furniture.index==1)
    furniture.Click({-12,0});
    CHECK(furniture.SelectionSize()==2 && furniture.index==0)
    auto& pieces=furniture.room.pieces;
    furniture.Change();furniture.Move({-9,6});
    CHECK(pieces[0].at[0]==-9 && pieces[0].at[2]==6 && pieces[1].at[0]==7 && pieces[1].at[2]==6)
    furniture.Rotate();
    CHECK(pieces[0].turn==90 && pieces[1].turn==90 && pieces[1].at[0]==-9 && pieces[1].at[2]==-10)
    CHECK(furniture.Duplicate() && pieces.size()==5 && furniture.index==3 && furniture.SelectionSize()==2)
    CHECK(!furniture.Selected(0) && furniture.Selected(4) && pieces[3].at[0]-pieces[0].at[0]==pieces[4].at[0]-pieces[1].at[0])
    furniture.SelectPiece(3,true);
    CHECK(furniture.index==4 && furniture.SelectionSize()==1)
    furniture.SelectPiece(3,true);
    furniture.Remove();
    CHECK(pieces.size()==3 && furniture.kind==Design::None && furniture.SelectionSize()==0)
    furniture.History(true);
    CHECK(pieces.size()==5 && furniture.kind==Design::None && !furniture.Selected(4))
    furniture.History(false);
    CHECK(pieces.size()==3 && !furniture.Duplicate())
    furniture.SelectPiece(0);
    furniture.Change();furniture.Move({11,5});
    CHECK(pieces[0].at[0]==12 && pieces[0].at[2]==5)
    furniture.smartSnap=false;
    furniture.Move({11,5});
    CHECK(pieces[0].at[0]==11 && pieces[0].at[2]==5)
  }
  Design sketch;sketch.Start(1);
  CHECK(sketch.tool==Design::Floor && !sketch.Ready())
  {
    using namespace engine::rooms;
    Design walk;
    walk.Start();
    CcdTri ground[2];
    CcdMakeGround(-20,-20,20,20,0,ground);
    walk.walkFloor.assign(ground,ground+2);
    walk.walkBlockers.push_back({{0,-16},{0,16},-2,22});
    walk.walkBoxes.push_back({-10,10,3,3,0,7});
    const auto height=walk.WalkHeight({-5,0});
    CHECK(height && *height==0)
    CHECK(!walk.WalkHeight({25,0}) && !walk.CanStand({-10,10}))
    CHECK(walk.CanStand({-10,0}) && !walk.CanStand({-2,0}))


    const auto slide=walk.WalkTo({-10,0},{12,-8});
    CHECK(slide[0]<=-Design::WalkRadius && slide[0]>-5 && slide[1]<-7.9f)
    const auto towardBox=walk.WalkTo({-10,0},{-10,12});
    CHECK(towardBox[1]>2 && towardBox[1]<=3.5f && walk.CanStand(towardBox))
    const auto stop=walk.WalkTo({-12,0},{12,0});
    CHECK(stop[0]<-Design::WalkRadius && stop[0]>-5 && stop[1]==0)
    walk.asset=2;
    CHECK(!walk.PlacementWarning({0,31}).empty())
    CHECK(!walk.PlacementWarning({39,0}).empty())
    CHECK(walk.PlacementWarning({-22,0}).empty())
    walk.Mode(Design::Place);
    walk.Click({-22,0});
    CHECK(!walk.PlacementWarning({-20,1}).empty())
    CHECK(walk.PlacementWarning({-22,0},0).empty())
  }
  CHECK(RoomTitle("M3_houseD_1F")=="Agate House D 1F")
  RoomAsset bookcase{"M3_houseD_1F",0,32};
  AssetLibrary names;names.LoadNames(root);
  CHECK(names.Name(bookcase)=="Bookcase" && names.Rename(bookcase,"Oak bookcase"))
  AssetLibrary again;again.LoadNames(root);
  CHECK(again.Name(bookcase)=="Oak bookcase" && again.Rename(bookcase,""))
  CHECK(again.Name(bookcase)=="Bookcase")
  Design design;
  design.Start();
  CHECK(design.active && design.room.shape.outline.size()==4)
  design.Mode(Design::Floor);
  for(XY p:std::vector<XY>{{-40,32},{40,32},{40,-8},{20,-8},{20,-32},{-40,-32},{-40,32}}) design.Click(p);
  CHECK(design.room.shape.outline.size()==6 && design.room.shape.doors.front().at[1]==32)
  design.Mode(Design::Wall);design.Click({-16,8});design.Click({-16,30});
  design.Mode(Design::Door);design.Click({-40,0});
  CHECK(design.room.shape.doors.size()==2)
  CHECK(!design.RouteDoor(-1,"world_map",0) && !design.RouteDoor(1,"invalid/path",0))
  CHECK(!design.RouteDoor(1,"M3_out",64) && !design.StartAtDoor(2))
  CHECK(design.RouteDoor(1,"world_map",2) && design.room.shape.doors[1].toEntrance==0)
  CHECK(design.RouteDoor(0,"M3_out",1) && !design.RouteDoor(0,"M3_out",1))
  CHECK(design.StartAtDoor(1) && design.room.shape.doors[0].to=="world_map")
  design.History(true);CHECK(design.room.shape.doors[0].toEntrance==1)
  design.History(false);CHECK(design.room.shape.doors[1].to=="M3_out")
  design.Mode(Design::Place);design.Click({0,-26});design.Rotate();
  CHECK(design.room.pieces.front().turn==90)
  design.History(true);CHECK(design.room.pieces.front().turn==0)
  design.History(false);CHECK(design.room.pieces.front().turn==90)
  if(argc>1 && std::string(argv[1])!="--orbit") {
    Emitter steam;steam.effect.bank="M2_out";steam.effect.file="M2_out";
    CHECK(design.Choose(steam))
    design.elevation=4;design.Rotate();design.Click({4,4});
    design.audition=true;design.elevation=12;
    CHECK(design.LiveRecipe().effects.front().at[1]==12)
    CHECK(design.room.effects.front().at[1]==4)
    Emitter smoke;smoke.effect.bank="D2_cloud_1";smoke.effect.file="battle_yama_ptl";
    CHECK(design.Choose(smoke))
    design.Click({-4,4});
    design.Mode(Design::Select);
    if(!design.Build(argv[1])) std::cerr<<design.error<<"\n";
    CHECK(design.Ready() && !design.preview.textures.empty())
    CHECK(!design.walkFloor.empty() && !design.walkBlockers.empty() && !design.walkExits.empty())
    CHECK(!design.walkBoxes.empty() && !design.CanStand({0,-26}))
    CHECK(design.CanStand({design.room.entrances.front().x,design.room.entrances.front().z}))
    CHECK(design.Save(root))
    Design copy;
    CHECK(copy.Open(root/"new_room"))
    CHECK(copy.room.effects.size()==2 && copy.room.effects.front().bank=="M2_out")
    CHECK(copy.room.effects.back().bank=="D2_cloud_1" && copy.room.effects.back().file=="battle_yama_ptl")
    CHECK(copy.room.effects.back().at[0]==-4 && copy.room.effects.back().at[2]==4)
    CHECK(copy.room.effects.front().at[1]==4 && copy.room.effects.front().turn==90)
    CHECK(copy.room.shape.extraWalls.size()==1 && copy.room.shape.doors.size()==2)
    CHECK(copy.room.shape.doors[0].to=="world_map" && copy.room.shape.doors[1].to=="M3_out")
    CHECK(copy.room.shape.doors[1].toEntrance==1 && copy.room.entrances.front().x<0)
    CHECK(copy.Build(argv[1]) && copy.Save(root))
    CHECK(!design.Save(root,true))
    std::ofstream(copy.file.path,std::ios::app)<<" ";
    CHECK(!copy.Save(root))
    design.Mode(Design::Select);design.Click({0,-26});design.Change();design.Move({100,100});
    CHECK(!design.Build(argv[1]) && !design.Save(root))
  }
  fs::remove_all(root.parent_path());

  if(argc==4 && std::string(argv[1])=="--orbit") {
    Orbit preview;
    CHECK(preview.Load(argv[2],std::stoi(argv[3])))
    CHECK(!preview.scene.mesh.empty() && !preview.parents.empty())
    auto first=preview.Frame(0);
    if(!preview.weights.empty()) {
      int joint=preview.weights.front().front().first;
      auto heatmap=preview.Frame(0,joint);
      CHECK(heatmap.rgba.size()==first.rgba.size() && heatmap.rgba!=first.rgba)
      if(!preview.rest.empty()) {
        const auto visible=std::find_if(preview.visibleFaces.begin(),preview.visibleFaces.end(),[](int face){return face>=0;});
        CHECK(visible!=preview.visibleFaces.end())
        const auto pixel=visible-preview.visibleFaces.begin();
        CHECK(preview.PickRest(pixel%View::width,pixel/View::width).has_value())
        CHECK(!preview.PickRest(-1,-1).has_value())
      }
      CHECK(preview.Frame(0).rgba==first.rgba)
    }
    preview.scene.view.yaw+=37;
    auto rotated=preview.Frame(0);
    CHECK(first.rgba!=rotated.rgba)
    CHECK(preview.pose.size()==preview.parents.size())
    CHECK(preview.Frame(1).rgba.size()==first.rgba.size())
    CHECK(!Orbit{}.Load(argv[2],-1))
    return 0;
  }
  if(argc>1) {
    auto& r=s.room;
    bool loaded=r.Load(argv[1],argc>3?argv[3]:s.loaded);
    std::cerr<<r.mesh.size()<<" triangles "<<r.textures.size()<<" textures "<<r.floor.size()<<" floors\n";
    CHECK(loaded && !r.mesh.empty() && !r.textures.empty() && !r.floor.empty())
    auto img=r.Draw(false);
    bool colors[256]={};
    for(size_t i=0;i<img.rgba.size();i+=4) colors[img.rgba[i]]=true;
    int count=0;
    for(bool b:colors) count+=b;
    CHECK(count>32)
    if(argc>2) CHECK(engine::hdtex::WritePngRgba(argv[2],img.width,img.height,img.rgba.data()))
    Point p;
    bool hit=false;
    for(int i=1;i<20;i++)for(int j=1;j<20;j++) if(r.Pick(i*.05f,j*.05f,p)){
      hit=true;
      auto q=r.view.project(p);
      CHECK(std::abs(q.x-i*.05f*img.width)<2 && std::abs(q.y-j*.05f*img.height)<2)
    }
    CHECK(hit)
    for(float yaw:{-23.f,35.f,110.f}) {
      r.view.yaw=yaw;
      int hits=0;
      constexpr float distance=250,aspect=4.f/3;
      for(int i=1;i<20;++i) for(int j=1;j<20;++j) {
        float u=i*.05f,v=j*.05f;
        if(!r.PickLive(u,v,distance,aspect,p)) continue;
        ++hits;
        auto q=r.view.project(p);
        float f=distance/(distance-q.z);
        CHECK(std::abs(.5f+(q.x-400)*f/800-u)<.001f)
        CHECK(std::abs(.5f+(q.y-320)*f*aspect/800-v)<.001f)
      }
      CHECK(hits>0)
    }
  }
}
