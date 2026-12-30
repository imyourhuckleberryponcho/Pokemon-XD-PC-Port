#include "skin_recipe.h"
#include <filesystem>
#include <charconv>
#if defined(__APPLE__) || defined(__ANDROID__) || defined(PORT_TEST_MAC_HALVES)
#include <port_mac_from_chars.h>
#endif
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>

namespace fs = std::filesystem;
using Data = std::vector<uint8_t>;

static Data Read(const fs::path& p) {
  auto size = fs::file_size(p);
  if (!size || size > 64u*1024*1024) throw std::runtime_error("Expected a file of at most 64 MiB.");
  Data data(size);
  std::ifstream in(p, std::ios::binary);
  if (!in.read(reinterpret_cast<char*>(data.data()), data.size())) throw std::runtime_error("Could not read input.");
  return data;
}

static int Number(const std::string& s) {
  if (s.empty() || s.find_first_not_of("0123456789") != std::string::npos) throw std::runtime_error("Expected a whole number.");
  return std::stoi(s);
}

static std::from_chars_result ReadNumber(const char* begin,const char* end,int& out) { return std::from_chars(begin,end,out); }
static std::from_chars_result ReadNumber(const char* begin,const char* end,double& out) {
#if defined(__APPLE__) || defined(__ANDROID__) || defined(PORT_TEST_MAC_HALVES)
  return port_mac::from_chars(begin,end,out);
#else
  return std::from_chars(begin,end,out);
#endif
}

static bool MeshOption(engine::make::SkinRecipe& recipe,const std::string& key,const std::string& value) {
  auto read=[&](auto& field,auto lo,auto hi) {
    const auto end=value.data()+value.size();
    const auto result=ReadNumber(value.data(),end,field);
    if(result.ec!=std::errc{} || result.ptr!=end || !(field>=lo && field<=hi))
      throw std::runtime_error("Invalid mesh adjustment: "+key);
  };
  if(key=="--scale") read(recipe.scale,0.01,100.);
  else if(key=="--yaw") read(recipe.yaw,-360,360);
  else if(key=="--pitch") read(recipe.pitch,-360,360);
  else if(key=="--fit-height") recipe.fitHeight=Number(value)==1 && value=="1";
  else if(key=="--auto-rig") {
    if(value!="0" && value!="1") throw std::runtime_error("Use 0 or 1 for --auto-rig.");
    recipe.autoRig=value=="1";
  }
  else if(key=="--bone-map") {
    std::ifstream in(fs::u8path(value));
    if (!in || !recipe.boneMap.empty()) throw std::runtime_error("Cannot read bone mapping.");
    std::string target;
    while (in >> target) {
      if (recipe.boneMap.size()>=1024) throw std::runtime_error("Too many mapped bones.");
      recipe.boneMap.push_back(Number(target));
    }
    if (!in.eof() || recipe.boneMap.empty()) throw std::runtime_error("Invalid bone mapping.");
  }
  else if(key=="--weight-edits") {
    std::ifstream in(fs::u8path(value));
    if(!in || !recipe.weightEdits.empty()) throw std::runtime_error("Cannot read weight corrections.");
    int source,target,percent;
    while(!(in>>std::ws).eof()) {
      if(!(in>>source>>target>>percent) || recipe.weightEdits.size()>=4096 ||
         !recipe.weightEdits.emplace(source,std::make_pair(target,percent)).second)
        throw std::runtime_error("Invalid weight corrections.");
    }
    if(recipe.weightEdits.empty()) throw std::runtime_error("No weight corrections in the file.");
  }
  else if(key=="--weight-strokes") {
    std::ifstream in(fs::u8path(value));
    if(!in || !recipe.weightStrokes.empty()) throw std::runtime_error("Cannot read weight strokes.");
    size_t remaining=512;
    while(!(in>>std::ws).eof()) {
      engine::make::SkinWeightStroke stroke{};
      size_t count;
      if(!(in>>stroke.source>>stroke.target>>stroke.percent>>stroke.radius>>count) || !count || count>remaining)
        throw std::runtime_error("Invalid weight stroke.");
      remaining-=count;
      stroke.points.resize(count);
      for(auto& p:stroke.points) if(!(in>>p[0]>>p[1]>>p[2])) throw std::runtime_error("Invalid brush point.");
      recipe.weightStrokes.push_back(std::move(stroke));
    }
    if(recipe.weightStrokes.empty()) throw std::runtime_error("No weight strokes in the file.");
  }
  else return false;
  if(key=="--fit-height" && value!="1" && value!="0") throw std::runtime_error("Use 0 or 1 for --fit-height.");
  return true;
}

#include "pokemon_preview.inc"
#include "rig_compare.inc"

int main(int argc, char** argv) {
  try {
    const std::string cmd=argc>1 ? argv[1] : "";
    if (argc==4 && cmd=="recommend") return RankBases(argv[2],fs::u8path(argv[3]));
    if (argc==3 && cmd=="compare") return CompareMotions(fs::u8path(argv[2]));
    if (argc>=4 && (cmd=="catalog" || cmd=="skeleton" || cmd=="preview"))
      return Author(cmd,argc,argv);
    if (argc==5 && cmd=="bone-map") {
      const auto review=engine::make::InspectSkinBones(Read(fs::u8path(argv[2])),Read(fs::u8path(argv[3])));
      std::ofstream out(fs::u8path(argv[4]));
      out << review.source.size() << '\n';
      for (int parent:review.baseParents) out << parent << '\n';
      for (const auto& bone:review.source) {
        auto name=bone.name;
        for (auto& c:name) if (static_cast<unsigned char>(c)<32) c=' ';
        out << bone.parent << ' ' << bone.suggested << ' ' << std::quoted(name) << '\n';
      }
      out.close();
      if (!out) throw std::runtime_error("Could not write bone mapping suggestions.");
      return 0;
    }
    if (argc < 5 || (cmd!="convert" && cmd!="export" && cmd!="apply"))
      throw std::runtime_error("Usage: pokemon_model convert|export|apply base.pkx mesh.glb|mesh.skin output.pkx|output.skin [--clip 0=Bounce] [--texture-size 128]");
    engine::make::SkinRecipe recipe;
    for (int i=5; i<argc; i+=2) {
      if (i+1==argc) throw std::runtime_error("Missing option value.");
      std::string key=argv[i], val=argv[i+1];
      if (cmd!="apply" && MeshOption(recipe,key,val)) continue;
      if (key=="--texture-size") recipe.textureSize=Number(val);
      else if (key=="--clip") {
        auto eq=val.find('=');
        if (eq==std::string::npos || !recipe.clips.emplace(Number(val.substr(0,eq)),val.substr(eq+1)).second)
          throw std::runtime_error("Assign each clip once as slot=name.");
      } else throw std::runtime_error("Unknown option: "+key);
    }
    const auto dest=fs::u8path(argv[4]);
    if (dest.extension()!=(cmd=="export"?".skin":".pkx") || fs::exists(fs::symlink_status(dest))) throw std::runtime_error("Choose an unused output with the correct extension.");
    auto base=Read(fs::u8path(argv[2]));
    auto input=Read(fs::u8path(argv[3]));
    auto skin=cmd=="apply"?std::move(input):engine::make::ExportSkin(base,input,recipe);
    auto model=engine::make::ApplySkin(base,skin);
    const auto& data=cmd=="export"?skin:model;
    if (dest.has_parent_path()) fs::create_directories(dest.parent_path());
    std::ofstream out(dest,std::ios::binary);
    out.write(reinterpret_cast<const char*>(data.data()),data.size());
    out.close();
    if (!out) throw std::runtime_error("Could not write the converted model.");
    std::cout << "Verified model: " << data.size() << " bytes\n";
    return 0;
  } catch (const std::exception& e) {
    std::cerr << "Model import: " << e.what() << "\n";
    return 1;
  }
}
