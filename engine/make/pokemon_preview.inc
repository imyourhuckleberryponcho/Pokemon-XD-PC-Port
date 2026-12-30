#include "gs_formats.h"
#include "hd_textures.h"
#include "disc_textures.h"
#include "pbr_gx_tex.h"
#include "pbr_hsd_read.h"
#include "pbr_hsd_write.h"
#include "pbr_pack.h"
#include "port_disc.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <memory>
#include <sstream>
#include <iomanip>

static void Save(const fs::path& path,const Data& bytes) {
  if (path.has_parent_path()) fs::create_directories(path.parent_path());
  std::ofstream out(path,std::ios::binary);
  out.write(reinterpret_cast<const char*>(bytes.data()),bytes.size());
  out.close();
  if (!out) throw std::runtime_error("Cannot save the model tool output.");
}
static void OpenDisc(const std::string& path) {
  char why[512]={};
  if (!PortDisc_Open(path.c_str(),why,sizeof(why))) throw std::runtime_error(why);
}
static bool Archive(const std::string& name) {
  return name.size()>9 && name.size()<128 && name.substr(0,4)=="pkx_" && name.substr(name.size()-5)==".fsys" &&
      name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-.")==std::string::npos;
}
static Data DiscBase(const std::string& name) {
  if (!Archive(name)) throw std::runtime_error("Choose a Pokemon archive from the disc.");
  size_t size=0;
  std::unique_ptr<uint8_t,decltype(&PortDisc_Free)> data(PortDisc_ReadFile(name.c_str(),&size),PortDisc_Free);
  FsysArchive archive{};
  if (data && Fsys_Open(data.get(),size,&archive)) for (uint32_t i=0;i<archive.count;++i) {
    FsysEntry entry{};
    if (!Fsys_Entry(&archive,i,&entry) || entry.type!=15 || entry.size>64u*1024*1024) continue;
    uint32_t len=0;
    std::unique_ptr<uint8_t,decltype(&std::free)> bytes(Fsys_Extract(&archive,i,&len),std::free);
    if (bytes && len==entry.size) return Data(bytes.get(),bytes.get()+len);
  }
  throw std::runtime_error("No Pokemon model in this archive.");
}
static Data Guide(const pbr::Model& m) {
  using J=pbr::Json;
  auto doc=J::object(),nodes=J::array(),roots=J::array(),joints=J::array(),views=J::array(),acc=J::array();
  auto array=[](std::initializer_list<double> numbers) {
    auto result=J::array();
    for (double x:numbers) {
      std::ostringstream s;
      s<<std::setprecision(16)<<x;
      result.push(J::num(s.str()));
    }
    return result;
  };
  Data bin;
  auto u32=[](Data& dst,uint32_t v){for(int i=0;i<4;++i) dst.push_back(uint8_t(v>>(8*i)));};
  auto f32=[&](float f){uint32_t v;std::memcpy(&v,&f,4);u32(bin,v);};
  size_t offset=0;
  auto add=[&](int type,int n,const char* shape) {
    auto v=J::object(),a=J::object();
    v.set("buffer",0);v.set("byteOffset",offset);v.set("byteLength",bin.size()-offset);
    a.set("bufferView",views.a.size());a.set("componentType",type);a.set("count",n);a.set("type",shape);
    views.push(v);acc.push(a);offset=bin.size();
  };
  auto world=m.world_static();
  for (size_t i=0;i<m.joints.size();++i) {
    const auto& j=m.joints[i];
    auto n=J::object();
    n.set("name","j"+std::to_string(i));
    n.set("translation",array({j.pos[0],j.pos[1],j.pos[2]}));
    n.set("scale",array({j.scale[0],j.scale[1],j.scale[2]}));
    double a=std::cos(j.rot[0]/2),b=std::cos(j.rot[1]/2),c=std::cos(j.rot[2]/2);
    double u=std::sin(j.rot[0]/2),v=std::sin(j.rot[1]/2),w=std::sin(j.rot[2]/2);
    n.set("rotation",array({u*b*c-a*v*w,a*v*c+u*b*w,a*b*w-u*v*c,a*b*c+u*v*w}));
    if (j.parent<0) roots.push(i);
    nodes.push(n); joints.push(i);
    auto inv=pbr::mat_inv(world.at(i));
    for (int col=0;col<4;++col) for (int row=0;row<4;++row) f32(float(row<3?inv[row*4+col]:col==3));
  }
  for (size_t i=0;i<m.joints.size();++i) if (m.joints[i].parent>=0) {
    auto& n=nodes.a.at(m.joints[i].parent);
    if (!n.find("children")) n.set("children",J::array());
    n.find("children")->push(i);
  }
  add(5126,int(m.joints.size()),"MAT4");
  for (float f:{0.f,0.f,0.f,.01f,0.f,0.f,0.f,.01f,0.f}) f32(f);
  add(5126,3,"VEC3"); acc.a.back().set("min",array({0,0,0}));acc.a.back().set("max",array({.01,.01,0}));
  bin.resize(bin.size()+24);add(5123,3,"VEC4");
  for(int i=0;i<12;++i) f32(i%4?0.f:1.f);
  add(5126,3,"VEC4");
  roots.push(nodes.a.size());
  nodes.push(J::parse(R"({"mesh":0,"skin":0,"name":"Delete_this_guide"})"));
  doc=J::parse(R"({"asset":{"version":"2.0"},"scene":0,"scenes":[{}],"skins":[{"inverseBindMatrices":0}],"meshes":[{"primitives":[{"attributes":{"POSITION":1,"JOINTS_0":2,"WEIGHTS_0":3}}]}],"buffers":[{}]})");
  doc.find("scenes")->a[0].set("nodes",roots);doc.find("skins")->a[0].set("joints",joints);
  doc.find("buffers")->a[0].set("byteLength",bin.size());doc.set("nodes",nodes);doc.set("accessors",acc);doc.set("bufferViews",views);
  auto text=doc.dump(-1);
  while (text.size()%4) text+=' ';
  Data out;
  for(uint32_t word:{0x46546c67u,2u,uint32_t(28+text.size()+bin.size()),uint32_t(text.size()),0x4e4f534au}) u32(out,word);
  out.insert(out.end(),text.begin(),text.end());
  u32(out,uint32_t(bin.size()));u32(out,0x004e4942);
  out.insert(out.end(),bin.begin(),bin.end());
  return out;
}
static auto CheckDeformation(const pbr::Model& model,const std::vector<pbr::V3>& poses) {
  std::array<std::array<uint32_t,2>,16> warnings{};
  const auto world=model.world_static();
  const size_t stride=poses.size()/warnings.size();
  const auto lengthSquared=[](const auto& a,const auto& b) {
    const double x=a[0]-b[0],y=a[1]-b[1],z=a[2]-b[2];
    return x*x+y*y+z*z;
  };
  std::vector<pbr::V3> rest;
  rest.reserve(stride);
  pbr::V3 low{1e30,1e30,1e30},high{-1e30,-1e30,-1e30};
  for(const auto& mesh:model.meshes) for(const auto& vertex:mesh.verts) {
    const auto point=vertex.weights && !vertex.weights->empty() ? vertex.pos :
        pbr::mat_point(world.at(mesh.joint),vertex.pos);
    for(int k=0;k<3;++k) {
      low[k]=std::min(low[k],point[k]);
      high[k]=std::max(high[k],point[k]);
    }
    rest.push_back(point);
  }
  const double minLengthSquared=lengthSquared(low,high)*.000025;
  size_t offset=0;
  for(const auto& mesh:model.meshes) {
    for(const auto& face:mesh.tris) {
      const size_t a=offset+face[0],b=offset+face[1],c=offset+face[2];
      const std::array<double,3> edges{lengthSquared(rest[a],rest[b]),lengthSquared(rest[b],rest[c]),
                                       lengthSquared(rest[c],rest[a])};
      for(size_t frame=0;frame<warnings.size();++frame) {
        const auto* points=poses.data()+frame*stride;
        const std::array<double,3> lengths{lengthSquared(points[a],points[b]),lengthSquared(points[b],points[c]),
                                           lengthSquared(points[c],points[a])};
        bool stretched=false,collapsed=false;
        for(size_t k=0;k<edges.size();++k) if(edges[k]>minLengthSquared) {
          stretched|=lengths[k]>4*edges[k];
          collapsed|=lengths[k]<.16*edges[k];
        }
        warnings[frame][0]+=stretched;
        warnings[frame][1]+=collapsed;
      }
    }
    offset+=mesh.verts.size();
  }
  return warnings;
}

static int Sheet(const fs::path& file,const pbr::Model& m,int slot,const pbr::Pkx& container,bool reviewWeights) {
  constexpr int side=320,width=4*side;
  Data pixels(width*width*4);
  auto inv=m.world_static();
  for(auto& a:inv) a=pbr::mat_inv(a);
  const auto& anim=m.animations.at(slot);
  double lo[2]={1e30,1e30},hi[2]={-1e30,-1e30};
  int tris=0;
  std::vector<pbr::V3> points;
  std::map<int,pbr::Rgba> images;
  std::map<std::pair<int,int>,int> textureIds;
  size_t budget=200000000;
  std::vector<pbr::V3> pivots;
  for(int frame=0;frame<16;++frame) {
    auto world=pbr::pose_at(m,&anim,anim.end()*frame/15);
    for(auto& joint:world) pivots.push_back(pbr::mat_point(joint,{0,0,0}));
    for(auto& mesh:m.meshes) {
      if(!frame) tris+=int(mesh.tris.size());
      for(auto& v:mesh.verts) {
        pbr::V3 p{};
        if(v.weights && !v.weights->empty()) {
          for(auto [j,w]:*v.weights) {
            auto q=pbr::mat_point(world.at(j),pbr::mat_point(inv.at(j),v.pos));
            for(int i=0;i<3;++i) p[i]+=w*q[i];
          }
        } else p=pbr::mat_point(world.at(mesh.joint),v.pos);
        p={.8*p[0]+.6*p[2],-p[1],.8*p[2]-.6*p[0]};
        if(points.size()>=4000000) throw std::runtime_error("Too many vertices to preview.");
        for(double d:p) if(!(std::abs(d)<1e12)) throw std::runtime_error("Invalid preview pose.");
        for(int i=0;i<2;++i) {lo[i]=std::min(lo[i],p[i]);hi[i]=std::max(hi[i],p[i]);}
        points.push_back(p);
      }
    }
  }
  std::ofstream orbit(file.parent_path()/"orbit.bin",std::ios::binary);
  auto put=[&](auto x){orbit.write(reinterpret_cast<const char*>(&x),sizeof(x));};
  put(uint32_t(0x58444d33));
  put(uint32_t(points.size()/16)); put(uint32_t(tris));
  put(uint32_t(m.animations.size()));
  for(auto& motion:m.animations) put(float(motion.end()));
  std::vector<uint32_t> uses(m.animations.size());
  for(size_t section=0;section<container.sections.size() && section<32;section++)
    for(auto [kind,id]:container.section_motions(section))
      if(kind && id>=0 && size_t(id)<uses.size()) uses[id]|=1u<<section;
  for(auto mask:uses) put(mask);
  uint32_t count=0;
  const double endTime=anim.end();
  for(auto& [joint,obj]:anim.joints) if(!obj.tracks.empty()) ++count;
  put(count);
  for(auto& [joint,obj]:anim.joints) if(!obj.tracks.empty()) {
    put(int32_t(joint));
    std::vector<float> times;
    for(auto& track:obj.tracks) {
      double time=track.start;
      for(auto& key:track.keys) {
        if(time>=0 && time<=endTime && times.size()<65536) times.push_back(float(time));
        time+=key.wait;
      }
    }
    std::sort(times.begin(),times.end());
    times.erase(std::unique(times.begin(),times.end()),times.end());
    put(uint32_t(times.size()));
    for(auto time:times) put(time);
  }
  put(uint32_t(m.joints.size()));
  for(auto& j:m.joints) put(int32_t(j.parent));
  for(auto& p:pivots) for(double v:p) put(float(v));
  for(auto& p:points) {
    put(float(.8*p[0]-.6*p[2])); put(float(-p[1])); put(float(.6*p[0]+.8*p[2]));
  }
  const auto warnings=reviewWeights ? CheckDeformation(m,points) : decltype(CheckDeformation(m,points)){};
  double scale=side*.9/std::max({hi[0]-lo[0],hi[1]-lo[1],1e-8});
  for(auto& p:points) for(int i=0;i<2;++i) p[i]=side/2+(p[i]-(lo[i]+hi[i])/2)*scale;
  size_t start=0;
  for(int frame=0;frame<16;++frame) {
    std::vector<double> depth(side*side,-1e30);
    for(auto& mesh:m.meshes) {
      pbr::Material plain;
      auto& mat=mesh.material ? m.materials.at(*mesh.material):plain;
      const pbr::Rgba* tex=nullptr;
      int textureId=-1;
      if(!mat.textures.empty() && mat.textures.front().image) {
        const auto& layer=mat.textures.front();
        int id=*layer.image;
        auto [entry,fresh]=textureIds.try_emplace(std::make_pair(id,layer.tlut.value_or(-1)),-1);
        if(fresh && images.size()<64) {
          const auto& img=m.images.at(id);
          if(img.width>0 && img.height>0 && img.width<=1024 && img.height<=1024) {
            engine::hdtex::DiscTexture source;
            source.width=img.width;source.height=img.height;source.format=img.format;source.level0=img.data;
            if(layer.tlut) {
              const auto& palette=m.tluts.at(*layer.tlut);
              source.tlut=palette.data;source.tlutFormat=palette.format;
            }
            pbr::Rgba rgba(img.width,img.height);
            if(engine::hdtex::DecodeRgba(source,rgba.px)) {
              entry->second=int(images.size());
              images.emplace(entry->second,std::move(rgba));
            }
          }
        }
        textureId=entry->second;
        if(textureId>=0) tex=&images.at(textureId);
      }
      if(!frame) for(auto face:mesh.tris) {
        put(int32_t(textureId));
        for(int k=0;k<3;k++) put(uint8_t(std::clamp(mat.diffuse.at(k),0.,255.)));
        for(auto index:face) {
          put(uint32_t(start+index));
          auto uv=mesh.verts.at(index).uv;
          put(float(uv?(*uv)[0]:0)); put(float(uv?(*uv)[1]:0));
        }
      }
      for(auto t:mesh.tris) {
        const auto a=points.at(start+t[0]),b=points.at(start+t[1]),c=points.at(start+t[2]);
        double det=(b[0]-a[0])*(c[1]-a[1])-(c[0]-a[0])*(b[1]-a[1]);
        if(std::abs(det)<1e-6) continue;
        for(int y=int(std::min({a[1],b[1],c[1]}));y<=std::max({a[1],b[1],c[1]});++y)
          for(int x=int(std::min({a[0],b[0],c[0]}));x<=std::max({a[0],b[0],c[0]});++x) {
            if(!budget--) throw std::runtime_error("Too much overlap to preview.");
            double u=((x-a[0])*(c[1]-a[1])-(y-a[1])*(c[0]-a[0]))/det;
            double v=((b[0]-a[0])*(y-a[1])-(b[1]-a[1])*(x-a[0]))/det;
            if(u<0 || v<0 || u+v>1) continue;
            double z=a[2]*(1-u-v)+b[2]*u+c[2]*v;
            auto& last=depth.at(y*side+x);
            if(z<=last) continue;
            auto pixel=&pixels.at(4*((frame/4*side+y)*width+frame%4*side+x));
            auto uv=[&](int i,int n) {
              double f=0;
              for(int k=0;k<3;++k) if(auto q=mesh.verts.at(t[k]).uv) f+=(*q)[i]*(k==0?1-u-v:k==1?u:v);
              return std::isfinite(f)?int((f-std::floor(f))*n)%n:0;
            };
            const auto sample=tex?&tex->px.at(4*(uv(1,tex->h)*tex->w+uv(0,tex->w))):nullptr;
            if(sample && sample[3]<128) continue;
            last=z;
            for(int k=0;k<3;++k) pixel[k]=uint8_t(std::clamp(mat.diffuse.at(k),0.,255.)*(sample?sample[k]:255)/255.);
            pixel[3]=255;
          }
      }
      start+=mesh.verts.size();
    }
  }
  if(!engine::hdtex::WritePngRgba(file,width,width,pixels.data())) throw std::runtime_error("Cannot write preview.");
  put(uint32_t(images.size()));
  for(auto& [id,image]:images) {
    put(int32_t(id)); put(int32_t(image.w)); put(int32_t(image.h));
    orbit.write(reinterpret_cast<const char*>(image.px.data()),image.px.size());
  }
  if(reviewWeights) {
    put(uint32_t(0x31544757));
    for(const auto& frame:warnings) for(const auto count:frame) put(count);
    for(const auto& mesh:m.meshes) for(const auto& vertex:mesh.verts) {
      const pbr::Weights rigid{{mesh.joint,1}};
      const auto& weights=vertex.weights && !vertex.weights->empty() ? *vertex.weights : rigid;
      put(uint8_t(weights.size()));
      for(const auto& [joint,influence]:weights) {
        put(uint16_t(joint));
        put(float(influence));
      }
    }
    const auto world=m.world_static();
    for(const auto& mesh:m.meshes) for(const auto& vertex:mesh.verts) {
      const auto point=vertex.weights && !vertex.weights->empty() ? vertex.pos : pbr::mat_point(world.at(mesh.joint),vertex.pos);
      for(double coord:point) put(float(coord));
    }
  }
  orbit.close();
  if(!orbit) throw std::runtime_error("Cannot save the model preview.");
  return tris;
}

static int Author(const std::string& cmd,int argc,char** argv) {
  auto work=fs::u8path(argv[3]);
  std::ostringstream text;
  if(cmd=="catalog") {
    OpenDisc(argv[2]);
    PortDisc_ListFiles([](const char* path,uint32_t,void* p){
      if(Archive(path)) *static_cast<std::ostringstream*>(p)<<path<<'\n';
    },&text);
  } else if(cmd=="skeleton") {
    Save(work,Guide(pbr::hsd_read_pkx(Read(fs::u8path(argv[2])),false).model));
    return 0;
  } else {
    engine::make::SkinRecipe recipe;
    int slot=0;
    std::string disc,mesh;
    struct Borrow {int to,from;std::string path;};
    std::vector<Borrow> donors;
    std::vector<std::pair<int,int>> swaps;
    for(int i=4;i<argc;) {
      auto next=[&]()->std::string {
        if(i>=argc) throw std::runtime_error("Missing option value.");
        return argv[i++];
      };
      auto key=next(),val=next();
      if(MeshOption(recipe,key,val)) continue;
      if(key=="--keys") {
        std::ifstream in(fs::u8path(val));
        engine::make::MotionKey k{};
        if(!in) throw std::runtime_error("Cannot read motion keys.");
        while(!(in>>std::ws).eof()) {
          if(!(in>>k.slot>>k.bone>>k.channel>>k.frame>>k.offset) || recipe.keys.size()>=4096)
            throw std::runtime_error("Invalid motion keys.");
          recipe.keys.push_back(k);
        }
      } else if(key=="--disc") disc=val;
      else if(key=="--mesh") mesh=val;
      else if(key=="--slot") slot=Number(val);
      else if(key=="--texture-size") recipe.textureSize=Number(val);
      else if(key=="--borrow") donors.push_back({Number(val),Number(next()),next()});
      else if(key=="--clip" || key=="--swap") {
        auto pos=val.find(key=="--clip"?'=':':');
        if(pos==std::string::npos) throw std::runtime_error("Invalid slot assignment.");
        int n=Number(val.substr(0,pos));
        if(key=="--clip") recipe.clips[n]=val.substr(pos+1);
        else swaps.emplace_back(n,Number(val.substr(pos+1)));
      } else throw std::runtime_error("Invalid preview option.");
    }
    if((recipe.autoRig || !recipe.weightEdits.empty() || !recipe.weightStrokes.empty()) && mesh.empty())
      throw std::runtime_error("Automatic rigging needs a mesh.");
    fs::create_directories(work);
    if(!disc.empty()) OpenDisc(disc);
    auto base=disc.empty()?Read(fs::u8path(argv[2])):DiscBase(argv[2]);
    if(!disc.empty()) Save(work/"disc.pkx",base);
    std::vector<std::string> names;
    if(!mesh.empty()) {
      auto glb=Read(fs::u8path(mesh));
      try {
        if(!recipe.autoRig) names=engine::make::SkinClips(glb);
        if(!recipe.keys.empty()) {
          auto original=recipe;
          original.keys.clear();
          Save(work/"source.pkx",engine::make::ApplySkin(base,engine::make::ExportSkin(base,glb,original)));
        }
        auto skin=engine::make::ExportSkin(base,glb,recipe);
        base=engine::make::ApplySkin(base,skin);
        if(swaps.empty() && donors.empty()) Save(work/"preview.skin",skin);
      } catch(const std::out_of_range&) {
        throw std::runtime_error("Cannot read the GLB. Check its mesh and export it with the complete guide skeleton.");
      }
    }
    if(mesh.empty() || recipe.keys.empty()) Save(work/"source.pkx",base);
    if(mesh.empty() && !recipe.keys.empty()) {
      auto skin=engine::make::ExportSkin(base,{},recipe);
      base=engine::make::ApplySkin(base,skin);
      Save(work/"preview.skin",skin);
    }
    Save(work/"preview.pkx",base);
    auto parsed=pbr::hsd_read_pkx(base,true,true);
    auto& m=parsed.model;
    std::erase_if(m.meshes,[&](const pbr::Mesh& mesh){return m.joints.at(mesh.joint).hidden;});
    for(auto& b:donors) {
      auto src=pbr::hsd_read_pkx(Read(fs::u8path(b.path)),false).model;
      if(src.joints.size()!=m.joints.size()) throw std::runtime_error("Motion requires a matching skeleton.");
      for(size_t i=0;i<m.joints.size();++i) if(m.joints[i].parent!=src.joints[i].parent) throw std::runtime_error("Different skeleton hierarchy.");
      auto& dst=m.animations.at(b.to);
      dst.joints=src.animations.at(b.from).joints;
      dst.joint_flags=src.animations.at(b.from).joint_flags;
    }
    for(auto [a,b]:swaps) std::swap(m.animations.at(a),m.animations.at(b));
    int count=Sheet(work/"sheet.png",m,slot,parsed.pkx,recipe.autoRig);
    text<<m.joints.size()<<' '<<m.animations.size()<<' '<<base.size()<<' '<<m.animations.at(slot).end()<<' '<<count<<'\n';
    for(auto& name:names) text<<name<<'\n';
    work/="info.txt";
  }
  auto s=text.str();
  Save(work,Data(s.begin(),s.end()));
  return 0;
}
