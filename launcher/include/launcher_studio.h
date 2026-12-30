#pragma once
#include "launcher_icon.h"
#include "pbr_pack.h"
#include "room_recipe.h"
#include "pbr_gx_tex.h"
#include <array>
#include <future>
#include <atomic>
#include <map>
#include <optional>

namespace launcher::studio {
using Json = pbr::Json;
using Path = std::filesystem::path;
struct Point { float x{},y{},z{}; };
struct Vertex { Point p; float u{},v{},influence=-1; };
struct Triangle { Vertex a,b,c; int texture=-1; std::array<int,3> color{}; float opacity=1; };
struct View {
  Point center;
  float yaw=0, elevation=55, span=400;
  static constexpr int width=800,height=640;
  Point project(Point p) const;
  Point unproject(float x,float y,float depth) const;
};
struct Room {
  std::vector<Triangle> mesh;
  std::vector<pbr::Rgba> textures;
  std::vector<engine::rooms::CcdTri> floor;
  View view;
  std::vector<float> pick;
  bool Load(const std::string& disc,const std::string& room);
  icon::Image Draw(bool collision,bool transparent=false,std::vector<float>* depthOut=nullptr,
                   std::vector<int>* faces=nullptr);
  bool Ground(Point& p) const;
  bool PickLive(float u,float v,float distance,float aspect,Point& p) const;
  bool Pick(float u,float v,Point& p) const;
};
struct Orbit {
  Room scene;
  View home;
  std::vector<Point> samples,pivots,pose;
  std::vector<int> parents;
  std::vector<unsigned> indices;
  std::vector<float> durations;
  std::vector<uint32_t> uses;
  std::vector<std::pair<int,std::vector<float>>> keys;
  std::vector<std::array<std::pair<uint16_t,float>,4>> weights;
  std::vector<Point> rest;
  std::vector<int> visibleFaces;
  float restSpan=0,modelScale=1;
  std::array<std::array<uint32_t,2>,16> deformation{};
  int heatJoint=-1;
  bool Load(const Path& path,int slots);
  icon::Image Frame(float position,int joint=-1);
  std::optional<Point> PickRest(int x,int y) const;
};
struct WeightStroke {
  int source{},target{},percent{};
  float radius{};
  std::vector<Point> points;
};
struct Trial {
  bool ok=false;
  int before=0,after=0;
  bool taken=false;
  std::string error,message;
  std::vector<std::string> trace;
  std::map<size_t,int> lines;
  std::map<int,int> items;
  std::string battle;
  int given=0,left=0;
  std::string status;
};
Trial Run(const std::string& code,const std::string& entry,int scenario,int battleResult=0);
bool Identifier(const std::string& name);
enum class EventKind { Dialogue, SetFlag, FlagBranch, Battle, BattleResult, Reward };
struct EventStep {
  int id=0;
  EventKind kind=EventKind::Dialogue;
  std::string text;
  int value=0,count=1,next=0,alternate=0;
  bool Branches() const;
};
struct EventGraph {
  static constexpr size_t MaxSteps=40;
  int start=0;
  std::vector<EventStep> steps;
  EventStep* Find(int id);
  const EventStep* Find(int id) const;
  static EventGraph Gift();
  static std::optional<EventGraph> Read(const std::string& source,std::string& entry,std::map<int,int>& lines);
  std::string Source(const std::string& entry,std::map<int,int>& lines) const;
  const char* Problem(const std::string& entry) const;
  bool CanLink(int from,int to) const;
  int Add(EventKind kind,int after);
  void Remove(int id);
  std::vector<std::string> Flags() const;
};
struct Document {
  Path path;
  std::string original;
  bool existed=false;
  bool Open(const Path& root,const std::string& kind,const std::string& name);
  bool IsCurrent() const;
  bool Save(const std::string& text,bool backup=true);
};
using XY=std::array<float,2>;
XY DoorPoint(const engine::rooms::RecipeShape& shape,XY p,XY* inward=nullptr);
std::string RoomTitle(std::string name);
struct AssetInfo { const char *title,*category,*tags; bool reviewed=false; };
struct RoomAsset {
  const AssetInfo& Info() const;
  std::string source;
  int model=0,joint=0,mesh=-1;
  float width=10,depth=10;
  std::string issue;
  int layer=-1;
  std::array<float,4> crop={0,0,1,1};
  bool Material() const {return mesh>=0;}
  bool Custom() const {return source.starts_with("parts/");}
  std::string Key() const;
  std::string Label() const;
  std::string KnownName() const;
  std::string description;
  int linkedFx=-1;
  bool reference=false;
  bool Preview(const std::string& disc,Room& out,std::string& why) const;
};
struct Design;
using Effect=engine::rooms::RecipeEffect;
std::string EffectSource(const Effect& e);
struct Emitter {
  Effect effect;
  std::string title;
  int life=0,duration=0,first=0,ramp=0;
  float target=0,alpha=1;
  std::array<float,3> offset{},scatter{};
  std::vector<int> children;
  std::array<int,3> tint={255,255,255};
  float gravity=0,friction=1,vx=0,vy=0,vz=0,radius=0,angle=0,rate=0,size=0;
  std::vector<pbr::Rgba> frames;
  bool Matches(const Effect& e) const {
    return e.bank==effect.bank && (e.file.empty() || e.file==effect.file) && e.id==effect.id;
  }
};
struct AssetLibrary {
  std::vector<Emitter> emitters;
  int selectedFx=-1;
  std::string fxFilter;
  bool showFx=false;
  double fxStart=0,fxFrame=0;
  icon::Image Swatch(const Emitter& fx,float seconds) const;
  const Emitter* FindEffect(const Effect& e) const;
  void Animate(icon::Image& frame,const View& view,const std::vector<float>& depth,
               const std::vector<Effect>& placed,float seconds) const;
  Document labels;
  std::map<std::string,std::string> names,titles;
  void LoadNames(const Path& folder);
  std::string Name(const RoomAsset& entry) const;
  bool Rename(const RoomAsset& entry,const std::string& name);
  bool featured=true;
  std::vector<RoomAsset> filtered;
  std::string cacheSource,cacheSearch,category,cacheCategory;
  std::map<std::string,int> categories;
  int cacheTab=-1;
  size_t count=0;
  bool refresh=true,images=false;
  void Filter(const Design& d);
  std::string disc,search,source;
  std::vector<RoomAsset> entries;
  std::vector<std::string> recent,favorites;
  Path settings;
  int tab=0,page=0,target=0;
  bool open=false;
  std::atomic<bool> stop=false;
  std::atomic<int> scanned=0,total=0;
  std::future<std::vector<RoomAsset>> task;
  ~AssetLibrary();
  void Begin(const std::string& path,const Path& folder);
  void Remember(const std::string& key,bool favorite);
  bool Poll();
  std::vector<RoomAsset> Scan();
};
struct FurniturePrefab {
  std::string name;
  std::vector<engine::rooms::RecipePiece> pieces;
  std::map<std::string,std::vector<uint8_t>> parts;
  static bool ValidName(const std::string& name);
  static std::vector<std::string> List(const Path& settings);
  bool Load(const Path& settings,const std::string& title);
  bool Save(const Path& settings) const;
};
struct Design {
  struct AssetSpec {int house,model,joint;float width,depth;};
  static constexpr AssetSpec catalog[]={
    {0,0,32,18,9},{0,1,15,6,6},{0,0,25,12,12},{1,1,1,11,24},
    {1,0,45,11,11},{0,0,12,31,12},{0,1,4,22,28},{1,0,111,9,17}
  };
  static int Asset(const engine::rooms::RecipePiece& piece) {
    for(int i=0;i<8;i++) if(piece.from==(catalog[i].house?"M3_houseC_1F":"M3_houseD_1F") && catalog[i].joint==piece.joint && catalog[i].model==piece.model) return i;
    return -1;
  }
  enum Tool { Select, Floor, Wall, Door, Place, Emit, Stamp };
  enum Kind { None, Corner, Partition, Exit, Item, Particle };
  using Recipe=engine::rooms::RoomRecipe;
  Recipe room;
  RoomAsset brush;
  std::optional<engine::rooms::RecipePiece> pickedBrush;
  FurniturePrefab prefab;
  bool SavePrefab(const Path& settings,const std::string& title) const;
  bool ChoosePrefab(const Path& settings,const std::string& title);
  XY PrefabCenter(const engine::rooms::RecipePiece& piece,XY anchor) const;
  bool PrefabFits(XY p) const;
  bool PlacePrefab(XY p);
  bool PickBrush(int pieceIndex);
  float PlacementTurn() const;
  std::optional<RoomAsset> SurfaceAsset(int target) const;
  bool CopySurface(int from,int to);
  std::string destinationSearch;
  bool RouteDoor(int door,const std::string& target,int entrance);
  bool StartAtDoor(int door);
  static std::vector<std::string> LinkableRooms(const Path& mods);
  static std::vector<engine::rooms::ShapeDoor> LinkableDoors(const Path& mods,const std::string& id);
  struct RoomConnection {
    std::string id,source;
    bool returns=false;
  };
  std::vector<RoomConnection> RoomConnections() const;
  const Recipe* GraphRoom(const std::string& id) const;
  bool ConnectFloors(const Path& mods,const std::string& from,const std::string& target,
                     int fromDoor,int targetDoor,bool returnDoor,std::string& why);
  bool LinkRoom(const Path& mods,const std::string& target,int fromDoor,int targetDoor,bool returnDoor,std::string& why);
  std::map<std::string,std::vector<uint8_t>> parts;
  bool cover=false;
  float size=1;
  std::string collisionMode="box";
  bool Import(const Path& path,RoomAsset& asset,std::string& why);
  bool Sample(const RoomAsset&,Room&,std::string&) const;
  void Use(const RoomAsset& entry,int target);
  bool WriteParts(const Path& dir) const;
  Document file;
  std::vector<Recipe> undo,redo;
  std::vector<XY> stroke;
  uint64_t draftRevision=0;
  bool Recover(const Path& settings,const Path& mods);
  bool BackupDraft(const Path& settings) const;
  static bool HasDraft(const Path& settings);
  static void DiscardDraft(const Path& settings);
  Tool tool=Select;
  Kind kind=None;
  int index=-1,asset=0,turn=0,snap=2;
  float span=116,yaw=-18,pitch=52;
  bool active=false,changed=false,rebuild=true,paint=true,drag=false;
  bool smartSnap=true;
  bool showCollision=false;
  struct CollisionEdge {
    XY start,end;
    float bottom,top;
  };
  std::vector<engine::rooms::CcdTri> walkFloor;
  std::vector<CollisionEdge> walkBlockers,walkExits;
  std::vector<engine::rooms::RecipeBox> walkBoxes;
  static constexpr float WalkRadius=3.5f;
  std::optional<float> WalkHeight(XY p) const;
  bool CanStand(XY p,float radius=WalkRadius) const;
  XY WalkTo(XY from,XY target,float radius=WalkRadius) const;
  std::string PlacementWarning(XY p,int piece=-1) const;
  icon::Image baseFrame;
  std::vector<float> depth;
  double lastFrame=0,animationStart=0;
  bool native=true,audition=false,nativeStarted=false,slowMotion=false;
  uint32_t replay=0;
  Effect emitter;
  Recipe LiveRecipe() const;
  const std::vector<uint8_t>* LiveBank(const Effect& e);
  float elevation=0;
  bool Choose(const Emitter& e);
  Room preview;
  std::vector<uint8_t> liveMap;
  std::map<std::string,std::vector<uint8_t>> maps;
  std::map<std::string,std::vector<engine::rooms::RoomInputs::NamedFile>> bankFiles;
  std::vector<uint8_t> collision;
  std::string disc,error;
  void Start(int layout=0);
  bool Open(const Path& root);
  std::string linkStatus;
  bool Save(const Path& mods,bool trial=false,bool live=false);
  void Change();
  void History(bool back);
  void Mode(Tool t);
  void Click(XY p,bool toggle=false);
  void SelectPiece(int id,bool toggle=false);
  bool Selected(int id) const;
  size_t SelectionSize() const;
  bool Duplicate();
  void Move(XY p);
  void Remove();
  void Rotate();
  bool localStale=false;
  bool Build(const std::string& path,bool nativeOnly=false);
  bool Inside(XY p) const;
  bool Ready() const { return tool!=Floor && !rebuild && error.empty() && stroke.empty() && Identifier(room.name); }
private:
  const std::vector<engine::rooms::RoomInputs::NamedFile>* LoadBankFiles(const std::string& bank);
  bool Compile(const std::string& path,Recipe& draft,bool publishLive,bool nativeOnly=false);
  void ReadCollision(const engine::rooms::RoomOutputs& output);
  struct LinkedRoom {
    Recipe recipe;
    std::map<std::string,std::vector<uint8_t>> parts;
    std::string source;
    int door=-1,back=-1;
  };
  void UpdateDependents(const Path& mods);
  bool RegisterLinks(const Path& mods) const;
  std::map<std::string,LinkedRoom> linkedRooms;
  static bool DoorArrival(Recipe& recipe,int fromDoor,int& entrance);
  void RetitleLinks(const std::string& previous);
  std::vector<int> selectedPieces;
  std::vector<int> PieceSelection() const;
  XY SnapPiece(XY p,const std::vector<int>& selection) const;
};
const char* Example();
bool Starter(const Path& mods);
bool DeclareFlags(const Path& root,const Json& objects,const std::string& extra={},const std::vector<std::string>& flags={});
bool EnableEventScripts(const Path& root);
struct CameraKey {View view;int tick=0;};
struct Timeline {
  View home;
  int floor=-1, cursor=0;
  bool once=false;
  std::vector<CameraKey> keys;
  View Preview(int tick) const;
  std::string Script(const std::string& name) const;
};
struct Studio {
  Timeline timeline;
  std::string filter;
  bool showPeople=true,showChests=true,showPaths=true;
  int axis=-1,tool=1;
  Point start;
  float deltaX=0,deltaY=0;
  int traceLine=0;
  std::optional<EventGraph> eventGraph;
  std::map<int,int> eventLines;
  std::string eventSource,eventCommand;
  int eventSelection=0,eventBattleResult=0,eventCanvasActive=-1;
  bool eventVisual=false,eventInspector=false;
  Room room;
  bool firstRoom=true,firstLab=true;
  Document objects,script;
  Json data=Json::object();
  std::string archive="M3_out",loaded,entry="visitor_gift",filename="gift",code=Example(),status;
  Path mod;
  std::string group="chests";
  int selected=-1, scenario=0;
  std::array<Trial,3> trials;
  bool dirty=false,changed=false,render=true,collision=false,drag=false,ran=false;
  std::vector<Json> history,future;
  void Undo();
  void Redo();
  void Change();
  Json* Selection();
  void Add(const std::string& kind,Point at);
};
}
