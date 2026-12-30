#include "launcher_studio.h"
#include "script_host.h"
#include "disc_textures.h"
#include "gs_formats.h"
#include "port_disc.h"
#include "pbr_hsd_read.h"
#include "room_hsd.h"
#include "room_mesh.h"
#include "room_shape.h"
#include "room_particles.h"
#include <bit>
#include <set>
#include <sstream>
#include <charconv>
#include <algorithm>
#include <cmath>
#include <chrono>
#include <fstream>
#include <memory>
#include <stdexcept>
#include <limits>

namespace launcher::studio {
namespace fs=std::filesystem;
bool Identifier(const std::string& s) {
  return !s.empty() && s.size()<=40 && s.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_")==std::string::npos;
}
static bool Read(const Path& p,std::string& text,bool& exists) {
  std::error_code ec;
  auto status=fs::symlink_status(p,ec);
  if(status.type()==fs::file_type::not_found) { exists=false; text.clear(); return true; }
  if(ec || !fs::is_regular_file(status) || fs::canonical(p,ec)!=p || ec) return false;
  auto n=fs::file_size(p,ec);
  if(ec || n>262144) return false;
  std::ifstream in(p,std::ios::binary);
  exists=true;
  text.resize(size_t(n));
  return in.read(text.data(),n) && text.find('\0')==std::string::npos;
}
bool Document::Open(const Path& root,const std::string& kind,const std::string& name) {
  const bool manifest=kind=="manifest" && name=="mod";
  if(root.empty() || !Identifier(name) || (!manifest && kind!="objects" && kind!="scripts" && !(kind=="data" && name=="story_flags"))) return false;
  std::error_code ec;
  auto folder=fs::canonical(root,ec);
  if(ec || !fs::is_regular_file(folder/"mod.json",ec) || ec) return false;
  auto dir=manifest?folder:folder/kind;
  if(fs::weakly_canonical(dir,ec)!=dir || ec) return false;
  Document next;
  next.path=dir/(name+(kind=="scripts"?".luau":".json"));
  if(!Read(next.path,next.original,next.existed)) return false;
  *this=std::move(next);
  return true;
}
bool Document::IsCurrent() const {
  bool present=false;
  std::string current;
  return !path.empty() && Read(path,current,present) && present==existed && current==original;
}
bool Document::Save(const std::string& text,bool backupOriginal) {
  if(path.empty() || text.empty() || text.size()>262144) return false;
  const auto dir=path.parent_path();
  std::error_code ec;
  if(fs::weakly_canonical(dir,ec)!=dir || ec) return false;
  fs::create_directory(dir,ec);
  if(ec || fs::canonical(dir,ec)!=dir || ec) return false;
  if(!IsCurrent()) return false;
  auto stamp=std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
  auto tmp=dir/("studio_"+stamp+".tmp");
  if(fs::symlink_status(tmp,ec).type()!=fs::file_type::not_found) return false;
  ec.clear();
  if(existed && backupOriginal) {
    const auto backupDir=path.filename()=="mod.json"?dir.parent_path():dir.parent_path().parent_path();
    const auto backup=backupDir/(path.filename().string()+"."+stamp+".bak");
    if(!fs::copy_file(path,backup,ec)) return false;
  }
  std::ofstream out(tmp,std::ios::binary);
  out<<text;
  out.close();
  if(out) fs::rename(tmp,path,ec);
  if(!out || ec) { fs::remove(tmp,ec); return false; }
  original=text;
  existed=true;
  return true;
}
const char* Example() {
  return R"(story_function("visitor_gift", function()
  if flag("gift_taken") == 1 then
    notice("You already received your Super Potion.")
    return 1
  end

  local result = give_item(ITEM.SUPER_POTION, 1)
  if result.status == "bag_full" then
    notice("Your bag is full. Come back when you have room.")
  elseif result.status == "ok" then
    set_flag("gift_taken", 1)
    notice("You received a Super Potion!")
  end
  return 1
end)
)";
}

bool EventStep::Branches() const {
  return kind==EventKind::FlagBranch || kind==EventKind::BattleResult || kind==EventKind::Reward;
}
EventStep* EventGraph::Find(int id) {
  for(auto& step:steps) if(step.id==id) return &step;
  return nullptr;
}
const EventStep* EventGraph::Find(int id) const {
  for(const auto& step:steps) if(step.id==id) return &step;
  return nullptr;
}
EventGraph EventGraph::Gift() {
  using K=EventKind;
  return {1,{
    {1,K::FlagBranch,"gift_taken",1,1,2,3},
    {2,K::Dialogue,"You already received your Super Potion."},
    {3,K::Reward,{},22,1,5,4},
    {4,K::Dialogue,"Your bag is full. Come back when you have room."},
    {5,K::SetFlag,"gift_taken",1,1,6},
    {6,K::Dialogue,"You received a Super Potion!"}
  }};
}
bool EventGraph::CanLink(int from,int to) const {
  std::set<int> visited;
  std::vector<int> pending={to};
  while(!pending.empty()) {
    const int id=pending.back();
    pending.pop_back();
    if(id==0 || !visited.insert(id).second) continue;
    auto* step=Find(id);
    if(id==from || !step) return false;
    pending.push_back(step->next);
    if(step->Branches()) pending.push_back(step->alternate);
  }
  return true;
}
int EventGraph::Add(EventKind kind,int after) {
  if(steps.size()>=MaxSteps) return 0;
  int id=1;
  while(Find(id)) ++id;
  EventStep step{id,kind};
  if(kind==EventKind::Dialogue) step.text="Hello!";
  if(kind==EventKind::SetFlag || kind==EventKind::FlagBranch) {step.text="gift_taken";step.value=1;}
  if(kind==EventKind::Battle) step.text="1";
  if(kind==EventKind::Reward) step.value=22;
  if(auto* preceding=Find(after)) {
    step.next=preceding->next;
    preceding->next=id;
  }
  if(!start) start=id;
  steps.push_back(std::move(step));
  return id;
}
void EventGraph::Remove(int id) {
  auto* step=Find(id);
  if(!step) return;
  const int successor=step->next;
  for(auto& other:steps) {
    if(other.next==id) other.next=successor;
    if(other.alternate==id) other.alternate=successor;
  }
  std::erase_if(steps,[&](const auto& other){return other.id==id;});
  if(start==id) start=successor?successor:steps.empty()?0:steps.front().id;
}
std::vector<std::string> EventGraph::Flags() const {
  std::vector<std::string> flags;
  for(const auto& step:steps) if(step.kind==EventKind::SetFlag || step.kind==EventKind::FlagBranch)
    flags.push_back(step.text);
  return flags;
}
static bool BattleNumber(const std::string& text,int& number) {
  const auto end=text.data()+text.size();
  auto [at,error]=std::from_chars(text.data(),end,number);
  return error==std::errc() && at==end && number>0 && number<=65535;
}
const char* EventGraph::Problem(const std::string& entry) const {
  if(!Identifier(entry)) return "Enter a valid story function name.";
  if((start&&!Find(start)) || (!start&&!steps.empty())) return "Choose a starting step.";
  std::set<int> ids;
  for(const auto& step:steps) {
    if(step.id<=0 || !ids.insert(step.id).second || !CanLink(step.id,step.next) ||
       (step.Branches() && !CanLink(step.id,step.alternate))) return "Check the event connections for a loop or missing step.";
    if(step.kind==EventKind::Dialogue && (step.text.empty() || step.text.size()>400))
      return "Enter dialogue of up to 400 bytes.";
    if((step.kind==EventKind::SetFlag || step.kind==EventKind::FlagBranch) &&
       (!Identifier(step.text) || step.value<0 || step.value>1)) return "Enter a mod flag name and a value of 0 or 1.";
    if(step.kind==EventKind::Battle) {
      int number=0;
      if(!BattleNumber(step.text,number) && (!Identifier(step.text) ||
         step.text.find_first_not_of("0123456789")==std::string::npos)) return "Enter a battle number or the name of a mod battle.";
    }
    if(step.kind==EventKind::Reward && (step.value<1 || step.value>65535 || step.count<1 || step.count>999))
      return "Enter an item ID and a quantity from 1 to 999.";
  }
  return nullptr;
}
static std::string EventQuote(const std::string& value) {
  std::string result="\"";
  for(unsigned char ch:value) {
    if(ch=='\\' || ch=='\"') result+='\\';
    if(ch<32 || ch==127) {
      result+='\\';
      result+=char('0'+ch/100);
      result+=char('0'+ch/10%10);
      result+=char('0'+ch%10);
    } else result+=char(ch);
  }
  return result+'\"';
}
static constexpr std::string_view kEventHeader="-- Script Lab event graph v1: ";
std::string EventGraph::Source(const std::string& entry,std::map<int,int>& lines) const {
  Json data=Json::object(),rows=Json::array();
  for(const auto& step:steps) {
    Json row=Json::array();
    row.push(step.id);row.push(int(step.kind));row.push(step.text);row.push(step.value);
    row.push(step.count);row.push(step.next);row.push(step.alternate);
    rows.push(std::move(row));
  }
  data.set("entry",entry);data.set("start",start);data.set("steps",std::move(rows));
  std::string code=std::string(kEventHeader)+data.dump(-1,false)+"\n";
  int line=1;
  lines.clear();
  auto write=[&](const std::string& source,int step=0) {
    ++line;
    if(step) lines[line]=step;
    code+=source+'\n';
  };
  write("story_function("+EventQuote(entry)+", function()");
  if(!steps.empty()) {
    write("  local step = "+std::to_string(start));
    write("  while step ~= 0 do");
    bool first=true;
    for(const auto& step:steps) {
      write(std::string(first?"    if step == ":"    elseif step == ")+std::to_string(step.id)+" then",step.id);
      first=false;
      const auto next=std::to_string(step.next),alt=std::to_string(step.alternate);
      const auto quoted=EventQuote(step.text),value=std::to_string(step.value);
      switch(step.kind) {
        case EventKind::Dialogue: write("      notice("+quoted+")",step.id);break;
        case EventKind::SetFlag: write("      set_flag("+quoted+", "+value+")",step.id);break;
        case EventKind::FlagBranch:
          write("      step = if flag("+quoted+") == "+value+" then "+next+" else "+alt,step.id);
          break;
        case EventKind::Battle: {
          int number=0;
          const auto battle=BattleNumber(step.text,number)?std::to_string(number):quoted;
          write("      if start_battle("+battle+") then return 1 end",step.id);
          break;
        }
        case EventKind::BattleResult:
          write("      local result = battle_result()",step.id);
          write("      step = if result and result.won == 1 then "+next+" else "+alt,step.id);
          break;
        case EventKind::Reward:
          write("      local result = give_item("+value+", "+std::to_string(step.count)+")",step.id);
          write("      step = if result.status == \"ok\" then "+next+" else "+alt,step.id);
          break;
      }
      if(!step.Branches()) write("      step = "+next,step.id);
    }
    write("    else break end");
    write("  end");
  }
  write("  return 1");
  write("end)");
  return code;
}
std::optional<EventGraph> EventGraph::Read(const std::string& source,std::string& entry,std::map<int,int>& lines) {
  std::string normalized=source;
  for(size_t at=0;(at=normalized.find("\r\n",at))!=std::string::npos;) normalized.erase(at,1);
  lines.clear();
  if(normalized==Example()) {
    entry="visitor_gift";
    lines={{2,1},{3,2},{7,3},{9,4},{11,5},{12,6}};
    return Gift();
  }
  if(!normalized.starts_with(kEventHeader) || normalized.size()>65536) return {};
  try {
    const auto end=normalized.find('\n');
    if(end==std::string::npos) return {};
    const auto data=Json::parse(normalized.substr(kEventHeader.size(),end-kEventHeader.size()));
    const auto* name=data.find("entry");
    const auto* start=data.find("start");
    const auto* steps=data.find("steps");
    if(!name || name->kind!=Json::Str || !start || start->kind!=Json::Int || start->i<0 || start->i>100000 ||
       !steps || steps->kind!=Json::Arr || steps->a.size()>MaxSteps) return {};
    EventGraph graph;
    graph.start=int(start->i);
    for(const auto& row:steps->a) {
      if(row.kind!=Json::Arr || row.a.size()!=7 || row.a[2].kind!=Json::Str) return {};
      for(int j:{0,1,3,4,5,6}) if(row.a[j].kind!=Json::Int || row.a[j].i<0 || row.a[j].i>100000) return {};
      if(row.a[1].i>int(EventKind::Reward)) return {};
      graph.steps.push_back({int(row.a[0].i),EventKind(row.a[1].i),row.a[2].s,int(row.a[3].i),
                             int(row.a[4].i),int(row.a[5].i),int(row.a[6].i)});
    }
    std::map<int,int> mapping;
    if(graph.Problem(name->s) || graph.Source(name->s,mapping)!=normalized) return {};
    entry=name->s;
    lines=std::move(mapping);
    return graph;
  } catch(const std::exception&) {return {};}
}

bool EnableEventScripts(const Path& root) {
  Document mod;
  if(!mod.Open(root,"manifest","mod") || !mod.existed) return false;
  try {
    auto data=Json::parse(mod.original);
    if(data.kind!=Json::Obj) return false;
    if(const auto* enabled=data.find("scripts");enabled && enabled->kind==Json::Bool && enabled->b) return true;
    data.set("scripts",true);
    return mod.Save(data.dump(2,false)+"\n");
  } catch(const std::exception&) {return false;}
}

bool DeclareFlags(const Path& root,const Json& objects,const std::string& extra,const std::vector<std::string>& additional) {
  Document doc;
  if(!doc.Open(root,"data","story_flags")) return false;
  try {
    Json data=doc.existed?Json::parse(doc.original):Json::object();
    auto get=[](Json& obj,const char* key)->Json& {
      if(obj.kind!=Json::Obj) throw std::runtime_error(key);
      if(auto p=obj.find(key)) return *p;
      return obj.set(key,Json::object());
    };
    auto& flags=get(get(data,"add"),"flags");
    if(flags.kind!=Json::Obj) return false;
    bool changed=false;
    auto declare=[&](const std::string& name) {
      if(!Identifier(name)) throw std::runtime_error("flag");
      if(!flags.find(name)) {flags.set(name,Json::object());changed=true;}
    };
    if(!extra.empty()) declare(extra);
    for(const auto& name:additional) declare(name);
    if(auto rows=objects.find("chests")) for(auto& row:rows->a)
      if(auto flag=row.find("flag")) declare(flag->s);
    if(auto rows=objects.find("people")) for(auto& row:rows->a)
      if(auto talk=row.find("talk_lua");talk && talk->s=="visitor_gift") declare("gift_taken");
    return !changed || doc.Save(data.dump(2)+"\n");
  } catch(const std::exception&) {return false;}
}
bool Starter(const Path& mods) {
  std::error_code ec;
  fs::create_directories(mods,ec);
  auto path=mods/"visitor-gift";
  if(ec || !fs::create_directory(path,ec)) return false;
  std::ofstream manifest(path/"mod.json");
  manifest<<R"({
  "id": "visitor-gift", "name": "Visitor gift", "version": "1.0",
  "game": "GXXE01", "scripts": true, "script_api": 1, "applies": "place"
})";
  manifest.close();
  Document code,flags;
  return manifest && flags.Open(path,"data","story_flags") &&
    flags.Save(R"({"add":{"flags":{"gift_taken":{}}}})") &&
    code.Open(path,"scripts","gift") && code.Save(Example());
}

Trial Run(const std::string& code,const std::string& entry,int scenario,int battleResult) {
  using namespace engine::script;
  Trial t;
  if(code.size()>65536 || !Identifier(entry)) { t.error="Invalid function name or script size"; return t; }
  std::map<std::string,int64_t> flags;
  flags["gift_taken"]=scenario==2;
  Host host({}, {}, [&](const std::string& line){ if(t.trace.size()<100) t.trace.push_back(line); });
  host.SetApiLineObserver([&](int line){ if(line>0 && t.trace.size()<100) t.lines[t.trace.size()]=line; });
  Value items=Value::Table();
  items.Set("SUPER_POTION",22);
  host.SetConstants("ITEM",items);
  for(std::string op:{"flag","set_flag","give_item","notice","have_item","start_battle","battle_result"}) {
    host.SetApi(op,[&,op](const std::string&,const std::vector<Value>& a,std::string& error)->Value {
      if(t.trace.size()>=100) {error="Too many calls";return {};}
      auto bad=[&](){error="Check arguments for "+op;return Value{};};
      if(op=="battle_result") {
        if(!a.empty()) return bad();
        t.trace.push_back(battleResult==1?"battle_result → won":battleResult==2?"battle_result → lost":"battle_result → no battle");
        if(!battleResult) return {};
        return Value::Table().Set("battle",1).Set("result",battleResult).Set("won",int(battleResult==1)).Set("lost",int(battleResult==2));
      }
      if(a.empty()) return bad();
      if(op=="start_battle") {
        if(a.size()!=1) return bad();
        if(a[0].kind==Value::Kind::Int && a[0].integer>0 && a[0].integer<=65535) t.battle=std::to_string(a[0].integer);
        else if(a[0].kind==Value::Kind::String && Identifier(a[0].text)) t.battle=a[0].text;
        else return bad();
        t.trace.push_back("start_battle → "+t.battle);
        return Value::Bool(true);
      }
      if(op=="flag" || op=="set_flag") {
        if(a[0].kind!=Value::Kind::String || !Identifier(a[0].text)) return bad();
        auto& n=flags[a[0].text];
        if(op=="set_flag") {
          if(a.size()!=2 || a[1].kind!=Value::Kind::Int) return bad();
          n=a[1].integer;
        }
        t.trace.push_back(op+"("+a[0].text+") = "+std::to_string(n));
        return Value::Int(n);
      }
      if(op=="notice") {
        if(a[0].kind!=Value::Kind::String) return bad();
        t.message=a[0].text.substr(0,1024);
        t.trace.push_back("notice("+t.message+")");
        return {};
      }
      if(a[0].kind!=Value::Kind::Int || a[0].integer<1 || a[0].integer>65535) return bad();
      const int item=int(a[0].integer);
      auto& amount=t.items[item];
      if(op=="have_item") {t.trace.push_back("have_item = "+std::to_string(amount));return Value::Int(amount!=0);}
      if(a.size()!=2 || a[1].kind!=Value::Kind::Int || a[1].integer<1 || a[1].integer>999) return bad();
      constexpr int capacity=30*999;
      int count=int(a[1].integer),given=scenario==1?0:std::min(count,capacity-amount);
      amount+=given;
      if(item==22) t.after=amount;
      std::string status=given<count?"bag_full":"ok";
      t.given=given;t.left=count-given;t.status=status;
      t.trace.push_back("give_item → "+status+"   +"+std::to_string(given));
      return Value::Table().Set("status",Value::Text(status)).Set("given",given).Set("left",count-given);
    });
  }
  int64_t result=0;
  t.ok=host.AddMod("lab",{{"scripts/test.luau",code}},t.error) &&
       host.CallFunction("lab:"+entry,{Value::Int(0),Value::Int(0),Value::Int(0)},result,t.error);
  t.taken=flags["gift_taken"]!=0;
  if(t.ok) t.trace.push_back("return "+std::to_string(result));
  return t;
}
void Studio::Undo() {
  if(history.empty()) return;
  future.push_back(std::move(data));
  data=std::move(history.back());history.pop_back();
  selected=-1;dirty=!history.empty();drag=false;axis=-1;
}
void Studio::Redo() {
  if(future.empty()) return;
  history.push_back(std::move(data));
  data=std::move(future.back());future.pop_back();
  selected=-1;dirty=true;drag=false;axis=-1;
}
void Studio::Change() {
  future.clear();
  if(history.size()>=24) history.erase(history.begin()+1);
  history.push_back(data);
  dirty=true;
}
Json* Studio::Selection() {
  auto* list=data.find(group);
  return list && selected>=0 && size_t(selected)<list->a.size()?&list->a[selected]:nullptr;
}
void Studio::Add(const std::string& kind,Point at) {
  auto* list=data.find(kind);
  if(list && (list->kind!=Json::Arr || list->a.size()>=48)) return;
  Change();
  if(!list) list=&data.set(kind,Json::array());
  group=kind;
  selected=int(list->a.size());
  std::string id;
  for(int n=1;;n++) {
    id=(kind=="people"?"visitor_":"chest_")+std::to_string(n);
    if(std::none_of(list->a.begin(),list->a.end(),[&](auto& row){auto* key=row.find("name");auto* flag=row.find("flag");return (key && key->s==id) || (flag && flag->s==loaded+"_"+id);})) break;
  }
  auto& row=list->push(Json::object());
  row.set("name",id);
  row.set("x",int(std::round(at.x)));row.set("y",int(std::round(at.y)));row.set("z",int(std::round(at.z)));
  row.set("angle",0);
  if(kind=="people") {row.set("model",205);row.set("behavior","stand");row.set("talk_lua",entry);}
  else {row.set("item","SUPER POTION");row.set("count",1);row.set("flag",loaded+"_"+id);}
}

namespace {
using Bytes=std::vector<uint8_t>;
void Geometry(Room& room,const Bytes& map) {
  using namespace engine::rooms;
  HsdArchive arc;
  std::vector<std::string> errors;
  if(!HsdParse(map.data(),map.size(),arc,errors)) return;
  int scene=arc.FindPublic("scene_data");
  if(scene<0) return;
  auto sets=arc.U32(arc.publics.at(scene).second);
  for(uint64_t at=sets;at+4<=arc.data.size();at+=4) {
    uint32_t set=arc.U32(uint32_t(at));
    if(!set || !arc.InData(set,16)) break;
    auto copy=map;
    std::copy_n(map.data()+32+at,4,copy.data()+32+sets);
    std::fill_n(copy.data()+32+set+4,12,0);
    try {
      auto m=pbr::hsd_read_archive(copy,true,false,true).model;
      auto world=m.world_static();
      std::map<int,int> tex;
      for(auto& piece:m.meshes) {
        Triangle t;
        t.color={169,175,179};
        if(piece.material && size_t(*piece.material)<m.materials.size()) {
          auto& mat=m.materials[*piece.material];
          if(std::isfinite(mat.alpha)) t.opacity=float(std::clamp(mat.alpha,0.,1.));
          for(int k=0;k<3;++k) t.color[k]=int(std::clamp(mat.diffuse.at(k),0.,255.));
          if(!mat.textures.empty() && mat.textures.front().image) {
            int id=*mat.textures.front().image;
            if(!tex.count(id)) {
              tex[id]=-1;
              auto& im=m.images.at(id);
              if(im.width>0 && im.height>0 && im.width<=1024 && im.height<=1024 && room.textures.size()<256) {
                engine::hdtex::DiscTexture source;
                source.width=im.width; source.height=im.height; source.format=im.format; source.level0=im.data;
                if(auto tid=mat.textures.front().tlut) {
                  auto& table=m.tluts.at(*tid);
                  source.tlut=table.data; source.tlutFormat=table.format;
                }
                pbr::Rgba rgba(im.width,im.height);
                if(engine::hdtex::DecodeRgba(source,rgba.px)){
                  if(im.width>512 || im.height>512)
                    rgba=pbr::gx_resize(rgba,std::max(1,im.width/4),std::max(1,im.height/4));
                  tex[id]=int(room.textures.size());
                  room.textures.push_back(std::move(rgba));
                }
              }
            }
            t.texture=tex[id];
          }
        }
        auto vertex=[&](int index) {
          auto& v=piece.verts.at(index);
          auto q=piece.rigid || !v.weights ? pbr::mat_point(world.at(piece.joint),v.pos):v.pos;
          for(auto c:q) if(!(std::abs(c)<1e6)) throw std::runtime_error("Invalid point");
          Vertex r{{float(q[0]),float(q[1]),float(q[2])}};
          if(v.uv){r.u=float((*v.uv)[0]);r.v=float((*v.uv)[1]);}
          return r;
        };
        for(auto face:piece.tris) {
          if(room.mesh.size()>=250000) return;
          t.a=vertex(face[0]);t.b=vertex(face[1]);t.c=vertex(face[2]);
          room.mesh.push_back(t);
        }
      }
    } catch(const std::exception&) { continue; }
  }
}
Point Corner(const engine::rooms::CcdTri& t,int i) { return {t.v[i*3],t.v[i*3+1],t.v[i*3+2]}; }
bool Bary(float x,float y,Point a,Point b,Point c,float& u,float& v) {
  float d=(b.x-a.x)*(c.y-a.y)-(c.x-a.x)*(b.y-a.y);
  if(std::abs(d)<1e-6f) return false;
  u=((x-a.x)*(c.y-a.y)-(y-a.y)*(c.x-a.x))/d;
  v=((b.x-a.x)*(y-a.y)-(b.y-a.y)*(x-a.x))/d;
  return u>=0 && v>=0 && u+v<=1.00001f;
}
}
bool Room::Load(const std::string& disc,const std::string& room) {
  if(!Identifier(room)) return false;
  std::unique_ptr<PortDiscReader,decltype(&PortDisc_ReaderClose)> reader(PortDisc_ReaderOpen(disc.c_str()),PortDisc_ReaderClose);
  if(!reader) return false;
  size_t size=0;
  std::unique_ptr<uint8_t,decltype(&PortDisc_Free)> raw(PortDisc_ReaderReadFile(reader.get(),(room+".fsys").c_str(),&size),PortDisc_Free);
  FsysArchive fsys{};
  if(!raw || !Fsys_Open(raw.get(),size,&fsys)) return false;
  Room next;
  for(uint32_t i=0;i<fsys.count;i++) {
    FsysEntry e{};
    if(!Fsys_Entry(&fsys,i,&e) || e.size>32*1024*1024 || (e.type!=1 && e.type!=3)) continue;
    uint32_t n=0;
    std::unique_ptr<uint8_t,decltype(&std::free)> content(Fsys_Extract(&fsys,i,&n),std::free);
    if(!content || n!=e.size) continue;
    if(e.type==1 && next.mesh.empty()) Geometry(next,Bytes(content.get(),content.get()+n));
    if(e.type==3 && next.floor.empty()) {
      engine::rooms::Ccd ccd;
      std::string why;
      if(engine::rooms::CcdRead(content.get(),n,ccd,why))
        for(auto& rec:ccd.records) for(auto& tri:rec.block[engine::rooms::kCcdWalk].tris)
          next.floor.push_back(tri);
    }
  }
  if(next.floor.empty()) return false;
  Point lo=Corner(next.floor.front(),0),hi=lo;
  for(auto& t:next.floor) for(int i=0;i<3;i++) {
    auto p=Corner(t,i);
    if(!(std::abs(p.x)<1e6 && std::abs(p.y)<1e6 && std::abs(p.z)<1e6)) return false;
    lo={std::min(lo.x,p.x),std::min(lo.y,p.y),std::min(lo.z,p.z)};
    hi={std::max(hi.x,p.x),std::max(hi.y,p.y),std::max(hi.z,p.z)};
  }
  next.view.center={(hi.x+lo.x)/2,(hi.y+lo.y)/2,(hi.z+lo.z)/2};
  next.view.span=std::clamp(std::max(hi.x-lo.x,hi.z-lo.z)*1.15f,50.f,20000.f);
  const float radius=next.view.span*1.35f;
  auto outside=[&](Point p){return std::abs(p.x-next.view.center.x)>radius ||
    std::abs(p.z-next.view.center.z)>radius || p.y>hi.y+radius*.35f || p.y<lo.y-radius*.5f;};
  std::erase_if(next.mesh,[&](const Triangle& t){return outside(t.a.p)&&outside(t.b.p)&&outside(t.c.p);});
  if(room=="M3_out") {
    Point bridge{-17,next.view.center.y,40};
    if(next.Ground(bridge)) next.view={bridge,-8,12,85};
  }
  *this=std::move(next);
  return true;
}
Point View::project(Point p) const {
  constexpr float rad=0.01745329252f;
  float c=std::cos(yaw*rad),s=std::sin(yaw*rad),a=std::cos(elevation*rad),b=std::sin(elevation*rad);
  float x=p.x-center.x,y=p.y-center.y,z=p.z-center.z,d=s*x+c*z;
  return {width/2+(c*x-s*z)*width/span,height/2+(b*d-a*y)*width/span,a*d+b*y};
}
Point View::unproject(float x,float y,float depth) const {
  constexpr float rad=0.01745329252f;
  float c=std::cos(yaw*rad),s=std::sin(yaw*rad),a=std::cos(elevation*rad),b=std::sin(elevation*rad);
  x=(x-width/2)*span/width;y=(y-height/2)*span/width;
  float d=b*y+a*depth;
  return {center.x+c*x+s*d,center.y-a*y+b*depth,center.z-s*x+c*d};
}
bool Room::Ground(Point& p) const {
  float best=1e20f,y=p.y;
  for(auto& t:floor) {
    Point q[3];
    for(int i=0;i<3;i++){auto a=Corner(t,i);q[i]={a.x,a.z,a.y};}
    float u,v;
    if(Bary(p.x,p.z,q[0],q[1],q[2],u,v)) {
      float h=(1-u-v)*q[0].z+u*q[1].z+v*q[2].z;
      if(std::abs(h-p.y)<best){best=std::abs(h-p.y);y=h;}
    }
  }
  p.y=y;
  return best<1e20f;
}
bool Room::PickLive(float u,float v,float distance,float aspect,Point& p) const {
  float x=(u-.5f)*View::width,y=(v-.5f)*View::width/aspect;
  float best=-1e20f;
  for(auto& tri:floor) {
    Point q[3];
    for(int i=0;i<3;++i) {
      auto a=view.project(Corner(tri,i));
      q[i]={a.x-View::width*.5f-x*(1-a.z/distance),a.y-View::height*.5f-y*(1-a.z/distance),a.z};
    }
    float b,c;
    if(!Bary(0,0,q[0],q[1],q[2],b,c)) continue;
    float z=q[0].z*(1-b-c)+b*q[1].z+c*q[2].z;
    if(z<distance && z>best) best=z;
  }
  if(best<-1e15f) return false;
  float f=1-best/distance;
  p=view.unproject(View::width*.5f+x*f,View::height*.5f+y*f,best);
  return true;
}
bool Room::Pick(float u,float v,Point& p) const {
  if(u<0 || v<0 || u>=1 || v>=1 || pick.empty()) return false;
  int x=int(u*View::width),y=int(v*View::height);
  float depth=pick.at(y*View::width+x);
  if(depth<-1e15f) return false;
  p=view.unproject(float(x),float(y),depth);
  return true;
}
icon::Image Room::Draw(bool collision,bool transparent,std::vector<float>* depthOut,std::vector<int>* faces) {
  constexpr int w=View::width,h=View::height;
  icon::Image picture{w,h,Bytes(w*h*4,255)};
  for(int i=0;i<w*h;i++){picture.rgba[4*i]=24;picture.rgba[4*i+1]=29;picture.rgba[4*i+2]=37;}
  if(transparent) std::fill(picture.rgba.begin(),picture.rgba.end(),0);
  pick.assign(w*h,-1e20f);
  auto depth=pick;
  if(faces) faces->assign(w*h,-1);
  int64_t budget=48000000;
  auto paint=[&](const Triangle& t,bool ground) {
    if(transparent && budget<=0) return;
    auto a=view.project(t.a.p),b=view.project(t.b.p),c=view.project(t.c.p);
    float light=1;
    if(transparent) {
      float ux=b.x-a.x,uy=b.y-a.y,uz=(b.z-a.z)*w/view.span;
      float vx=c.x-a.x,vy=c.y-a.y,vz=(c.z-a.z)*w/view.span;
      float nx=uy*vz-uz*vy,ny=uz*vx-ux*vz,nz=ux*vy-uy*vx;
      float norm=std::max(.00001f,std::sqrt(nx*nx+ny*ny+nz*nz));
      light=.71f+.38f*std::max(0.f,(nz<0?-1.f:1.f)*(-.45f*nx-.72f*ny+.53f*nz)/norm);
    }
    int x0=std::max(0,int(std::min({a.x,b.x,c.x}))),x1=std::min(w-1,int(std::max({a.x,b.x,c.x})));
    int y0=std::max(0,int(std::min({a.y,b.y,c.y}))),y1=std::min(h-1,int(std::max({a.y,b.y,c.y})));
    if(transparent) {
      budget-=int64_t(std::max(0,x1-x0+1))*std::max(0,y1-y0+1);
      if(budget<0) return;
    }
    for(int y=y0;y<=y1;y++) for(int x=x0;x<=x1;x++) {
      float u,v;
      if(!Bary(float(x),float(y),a,b,c,u,v)) continue;
      float k=1-u-v,z=k*a.z+u*b.z+v*c.z;
      int pos=y*w+x;
      auto& old=ground?pick[pos]:depth[pos];
      if(z<=old) continue;
      auto* dst=picture.rgba.data()+pos*4;
      if(ground) {
        old=z;
        if(collision || mesh.empty()) {
          bool edge=std::min({u,v,k})<.013f;
          dst[0]=uint8_t(dst[0]/2+20);dst[1]=uint8_t(dst[1]/2+(edge?124:87));dst[2]=uint8_t(dst[2]/2+75);
        }
        continue;
      }
      uint8_t sample[4];
      const uint8_t* src=nullptr;
      if(t.texture>=0) {
        auto& img=textures[t.texture];
        auto uv=[](float f,int n){return std::isfinite(f)?(f-std::floor(f))*n:0.f;};
        auto xTex=uv(k*t.a.u+u*t.b.u+v*t.c.u,img.w);
        auto yTex=uv(k*t.a.v+u*t.b.v+v*t.c.v,img.h);
        int tx=int(xTex)%img.w,ty=int(yTex)%img.h;
        src=img.px.data()+4*(ty*img.w+tx);
        if(!transparent) {
          auto pixel=[&](int i,int j){return img.px.data()+4*((j%img.h)*img.w+i%img.w);};
          float fx=xTex-int(xTex),fy=yTex-int(yTex);
          auto right=pixel(tx+1,ty),below=pixel(tx,ty+1),corner=pixel(tx+1,ty+1);
          for(int c=0;c<4;c++) {
            float upper=src[c]+fx*(right[c]-src[c]),lower=below[c]+fx*(corner[c]-below[c]);
            sample[c]=uint8_t(std::clamp(upper+fy*(lower-upper),0.f,255.f));
          }
          src=sample;
        }
        if(src[3]<96) continue;
      }
      old=z;
      if(faces) (*faces)[pos]=int(&t-mesh.data());
      dst[3]=255;
      const bool heat=t.a.influence>=0;
      const float weight=heat?std::clamp(k*t.a.influence+u*t.b.influence+v*t.c.influence,0.f,1.f):0;
      constexpr std::array<int,3> cold{43,78,120},middle{55,205,194},hot{255,129,55};
      for(int i=0;i<3;i++) {
        const float lit=heat ? light*(weight<.5f ? cold[i]+2*weight*(middle[i]-cold[i]) :
                                       middle[i]+(2*weight-1)*(hot[i]-middle[i])) :
                               (src?src[i]:255)*t.color[i]*light/255.f;
        float rgb=std::min(255.f,lit);
        dst[i]=uint8_t(dst[i]+(rgb-dst[i])*t.opacity);
      }
    }
  };
  for(auto& t:mesh) if(t.opacity>=.999f) paint(t,false);
  for(auto& t:mesh) if(t.opacity>0 && t.opacity<.999f) paint(t,false);
  for(auto& t:floor) paint({{Corner(t,0)},{Corner(t,1)},{Corner(t,2)}},true);
  if(depthOut) *depthOut=std::move(depth);
  return picture;
}
#include "launcher_assets.inc"
#include "launcher_design.inc"
#include "launcher_prefabs.inc"
}

namespace launcher::studio {
View Timeline::Preview(int tick) const {
  if(keys.empty()) return home;
  for(size_t i=1;i<keys.size();i++) if(tick<=keys[i].tick) {
    auto a=keys[i-1],b=keys[i];
    float t=std::clamp(float(tick-a.tick)/(b.tick-a.tick),0.f,1.f);
    t=t*t*(3-2*t);
    auto lerp=[&](float x,float y){return x+(y-x)*t;};
    View r;
    r.center={lerp(a.view.center.x,b.view.center.x),lerp(a.view.center.y,b.view.center.y),lerp(a.view.center.z,b.view.center.z)};
    r.yaw=a.view.yaw+std::remainder(b.view.yaw-a.view.yaw,360.f)*t;
    r.elevation=lerp(a.view.elevation,b.view.elevation);
    r.span=lerp(a.view.span,b.view.span);
    return r;
  }
  return keys.back().view;
}
std::string Timeline::Script(const std::string& name) const {
  auto n=[](float f){return std::to_string(int(std::round(f)));};
  auto xyz=[&](Point p){return n(p.x)+", "+n(p.y)+", "+n(p.z);};
  std::string q="\""+name+"\"";
  std::string out="on_room_ready(function(id, mode)\n  if mode == 0 and id == "+std::to_string(floor);
  if(once) out+=" and flag("+q+") == 0";
  out+=" then scene_on_entry("+q+") end\nend)\n\nstory_function("+q+", function(id)\n  local ok = story_scene{floor = id, return_ticks = 45, camera = {\n";
  for(auto& k:keys) {
    auto v=k.view;
    v.elevation=std::min(80.f,v.elevation);
    auto eye=v.unproject(View::width/2,View::height/2,v.span*1.2f);
    out+="    {"+std::to_string(k.tick)+", "+xyz(eye)+", 1, "+xyz(v.center)+"},\n";
  }
  out+="  }}\n";
  if(once) out+="  if ok then set_flag("+q+", 1) end\n";
  return out+"  return ok and 1 or 0\nend)\n";
}
}

namespace launcher::studio {
bool Orbit::Load(const Path& path,int slots) {
  std::ifstream in(path,std::ios::binary);
  if(!in) return false;
  try {
    in.exceptions(std::ios::failbit|std::ios::badbit);
    auto read=[&](auto& x){in.read(reinterpret_cast<char*>(&x),sizeof x);};
    uint32_t magic,n,faces,count;
    read(magic);read(n);read(faces);read(count);
    if(magic!=0x58444d33 || !n || n>250000 || !faces || faces>160000 ||
       count!=unsigned(slots) || count>4096) return false;
    durations.resize(count);
    for(auto& v:durations){read(v);if(!(v>=0 && v<=1e7)) return false;}
    uses.resize(count);
    for(auto& mask:uses) read(mask);
    read(count);
    if(count>4096) return false;
    keys.resize(count);
    unsigned remaining=1000000;
    for(auto& [id,times]:keys) {
      read(id);uint32_t length;read(length);
      if(length>remaining) return false;
      remaining-=length;
      times.resize(length);
      for(auto& t:times) {read(t);if(!(t>=0 && t<=1e7)) return false;}
    }
    read(count);
    if(count>4096) return false;
    parents.resize(count);pose.resize(count);pivots.resize(16*count);
    for(auto& id:parents) {read(id);if(id < -1 || id>=int(count)) return false;}
    for(auto& p:pivots) {read(p.x);read(p.y);read(p.z);}
    samples.resize(16*n);
    Point lo{1e12f,1e12f,1e12f},hi{-1e12f,-1e12f,-1e12f};
    for(auto& p:samples) {
      read(p.x);read(p.y);read(p.z);
      if(!(std::abs(p.x)<1e12f && std::abs(p.y)<1e12f && std::abs(p.z)<1e12f)) return false;
      lo={std::min(lo.x,p.x),std::min(lo.y,p.y),std::min(lo.z,p.z)};
      hi={std::max(hi.x,p.x),std::max(hi.y,p.y),std::max(hi.z,p.z)};
    }
    float scale=440.f/std::max({hi.x-lo.x,hi.y-lo.y,hi.z-lo.z,1e-7f});
    modelScale=scale;
    for(auto& p:pivots) {
      p={(p.x-(lo.x+hi.x)/2)*scale,(p.y-(lo.y+hi.y)/2)*scale,(p.z-(lo.z+hi.z)/2)*scale};
      if(!(std::abs(p.x)<1e6f && std::abs(p.y)<1e6f && std::abs(p.z)<1e6f)) return false;
    }
    for(auto& p:samples) p={(p.x-(lo.x+hi.x)/2)*scale,(p.y-(lo.y+hi.y)/2)*scale,(p.z-(lo.z+hi.z)/2)*scale};
    scene.mesh.resize(faces);
    indices.resize(faces*3);
    size_t i=0;
    for(auto& t:scene.mesh) {
      read(t.texture);
      for(int& c:t.color){uint8_t b;read(b);c=b;}
      for(auto* v:{&t.a,&t.b,&t.c}) {
        read(indices[i]);if(indices[i++]>=n) return false;
        read(v->u);read(v->v);
      }
    }
    read(count);
    if(count>64) return false;
    std::map<int,int> lookup;
    int budget=16*1024*1024;
    for(unsigned k=0;k<count;k++){
      int id,w,h;read(id);read(w);read(h);
      if(w<1 || h<1 || w>1024 || h>1024 || (budget-=w*h)<0) return false;
      lookup[id]=int(k);
      scene.textures.emplace_back(w,h);
      in.read(reinterpret_cast<char*>(scene.textures.back().px.data()),w*h*4);
    }
    for(auto& t:scene.mesh) if(t.texture!=-1) t.texture=lookup.at(t.texture);
    if(in.peek()!=std::char_traits<char>::eof()) {
      read(magic);
      if(magic!=0x31544757) return false;
      for(auto& frame:deformation) for(auto& value:frame) {
        read(value);
        if(value>faces) return false;
      }
      weights.resize(n);
      for(auto& vertex:weights) {
        uint8_t influences;
        read(influences);
        if(!influences || influences>vertex.size()) return false;
        for(size_t j=0;j<influences;++j) {
          auto& [joint,weight]=vertex[j];
          read(joint);read(weight);
          if(joint>=parents.size() || !(weight>=0 && weight<=1.00001f)) return false;
        }
      }
      if(in.peek()!=std::char_traits<char>::eof()) {
        rest.resize(n);
        Point low{1e12f,1e12f,1e12f},high{-1e12f,-1e12f,-1e12f};
        for(auto& p:rest) {
          read(p.x);read(p.y);read(p.z);
          if(!(std::abs(p.x)<1e12f && std::abs(p.y)<1e12f && std::abs(p.z)<1e12f)) return false;
          low={std::min(low.x,p.x),std::min(low.y,p.y),std::min(low.z,p.z)};
          high={std::max(high.x,p.x),std::max(high.y,p.y),std::max(high.z,p.z)};
        }
        restSpan=std::max({high.x-low.x,high.y-low.y,high.z-low.z});
      }
    }
    home=scene.view={{},28,9,612};
    return true;
  } catch(const std::exception&) {return false;}
}
icon::Image Orbit::Frame(float position,int joint) {
  heatJoint=joint;
  const float frame=std::clamp(position,0.f,1.f)*15;
  const size_t stride=samples.size()/16, base=size_t(frame)*stride, next=std::min(15*stride,base+stride);
  const float f=frame-int(frame);
  for(size_t j=0;j<pose.size();++j) {
    auto a=pivots[size_t(frame)*pose.size()+j],b=pivots[std::min<size_t>(15,size_t(frame)+1)*pose.size()+j];
    pose[j]={a.x+(b.x-a.x)*f,a.y+(b.y-a.y)*f,a.z+(b.z-a.z)*f};
  }
  size_t i=0;
  for(auto& t:scene.mesh) for(auto* v:{&t.a,&t.b,&t.c}){
    auto index=indices[i++];
    auto a=samples[base+index],b=samples[next+index];
    v->p={a.x+(b.x-a.x)*f,a.y+(b.y-a.y)*f,a.z+(b.z-a.z)*f};
    v->influence=-1;
    if(joint>=0 && !weights.empty()) {
      v->influence=0;
      for(const auto& [id,weight]:weights[index]) if(id==joint) v->influence+=weight;
    }
  }
  if(joint>=0 && !rest.empty()) return scene.Draw(false,true,nullptr,&visibleFaces);
  visibleFaces.clear();
  return scene.Draw(false,true);
}

std::optional<Point> Orbit::PickRest(int x,int y) const {
  if(visibleFaces.empty() || x<0 || y<0 || x>=View::width || y>=View::height) return {};
  const int index=visibleFaces[y*View::width+x];
  if(index<0) return {};
  const auto& tri=scene.mesh[index];
  float u,v;
  if(!Bary(float(x),float(y),scene.view.project(tri.a.p),scene.view.project(tri.b.p),scene.view.project(tri.c.p),u,v)) return {};
  const auto a=rest[indices[3*index]],b=rest[indices[3*index+1]],c=rest[indices[3*index+2]];
  return Point{a.x+u*(b.x-a.x)+v*(c.x-a.x),a.y+u*(b.y-a.y)+v*(c.y-a.y),a.z+u*(b.z-a.z)+v*(c.z-a.z)};
}
}
