#include "skin_recipe.h"
#include "../mods/json.h"
#include "pbr_gx_tex.h"
#include "pbr_hsd_read.h"
#include "pbr_hsd_write.h"
#include "room_mesh.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <stdexcept>

namespace engine::make {
namespace {
using J = mods::json::Value;
using Data = std::vector<uint8_t>;
using Numbers = std::vector<double>;
void Require(bool ok, const char* reason) {
  if (!ok) throw std::runtime_error(reason);
}
const J& At(const J& v, const char* k) {
  auto it = v.fields.find(k);
  if (it == v.fields.end()) throw std::runtime_error(std::string("Missing GLB field ") + k);
  return it->second;
}
int Index(double v) {
  Require(v >= 0 && v <= 67108864 && std::floor(v) == v, "Invalid GLB index.");
  return int(v);
}
int Id(const J& v) {
  Require(v.kind == J::Kind::Number, "Expected a GLB index.");
  return Index(v.number);
}
int Field(const J& v, const char* k, int fallback = -1) {
  return v.fields.count(k) ? Id(At(v,k)) : fallback;
}
uint32_t Word(const uint8_t* p) {
  return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
}
struct Glb {
  J doc;
  const uint8_t* data = nullptr;
  size_t size = 0, remaining = 4000000;
  explicit Glb(const Data& file) {
    Require(file.size() >= 28 && file.size() <= 64u*1024*1024, "Choose a GLB up to 64 MiB.");
    auto p = file.data();
    Require(Word(p)==0x46546c67 && Word(p+4)==2 && Word(p+8)==file.size() && Word(p+16)==0x4e4f534a, "Expected a GLB 2.0 file.");
    const size_t len = Word(p+12);
    Require(len <= 4u*1024*1024 && 28+len <= file.size() && Word(p+24+len)==0x004e4942, "Missing GLB binary chunk or oversized JSON.");
    mods::json::Reader reader(std::string_view(reinterpret_cast<const char*>(p+20),len));
    Require(reader.Document(doc), "Invalid GLB JSON.");
    size = Word(p+20+len);
    data = p+28+len;
    Require(size+28+len == file.size() && At(doc,"buffers").items.size()==1 &&
            !Row("buffers",0).fields.count("uri") && Id(At(Row("buffers",0),"byteLength")) <= size,
            "Embed one buffer in the GLB.");
    size = Id(At(Row("buffers",0),"byteLength"));
  }
  const J& Row(const char* k, int i) const { return At(doc,k).items.at(i); }
  const uint8_t* View(int i, size_t& n) const {
    const J& v = Row("bufferViews",i);
    size_t off = Field(v,"byteOffset",0);
    n = Id(At(v,"byteLength"));
    Require(Field(v,"buffer")==0 && off <= size && n <= size-off, "GLB buffer view out of range.");
    return data+off;
  }
  Numbers Read(int i, int width) {
    const J& a = Row("accessors",i);
    const int view = Field(a,"bufferView"), ct = Field(a,"componentType");
    const size_t count = Id(At(a,"count")), start = Field(a,"byteOffset",0);
    const char* type = width==1 ? "SCALAR" : width==2 ? "VEC2" : width==3 ? "VEC3" : width==4 ? "VEC4" : "MAT4";
    Require(!a.fields.count("sparse") && At(a,"type").text == type && count && count <= remaining/width,
            "Check GLB accessor type and size. Sparse accessors are unsupported.");
    remaining -= count*width;
    const size_t bytes = ct==5121 ? 1 : ct==5123 ? 2 : (ct==5125 || ct==5126) ? 4 : 0;
    const bool norm = a.fields.count("normalized") && At(a,"normalized").boolean;
    size_t length;
    const uint8_t* src = View(view,length);
    const size_t stride = Field(Row("bufferViews",view),"byteStride",int(bytes*width));
    Require(bytes && stride>=bytes*width && stride<=252 && start<=length && bytes*width<=length-start &&
            count-1 <= (length-start-bytes*width)/stride, "Invalid GLB component type or buffer range.");
    Numbers values(count*width);
    for (size_t r=0; r<count; ++r) for (int c=0; c<width; ++c) {
      const uint8_t* p = src+start+r*stride+c*bytes;
      double x;
      if (ct==5126) {
        uint32_t bits = Word(p);
        float f;
        std::memcpy(&f,&bits,4);
        x = f;
      } else {
        x = bytes==1 ? p[0] : bytes==2 ? p[0]+256u*p[1] : Word(p);
        if (norm) x /= bytes==1 ? 255. : bytes==2 ? 65535. : 4294967295.;
      }
      Require(std::isfinite(x) && std::abs(x)<1e7, "Invalid GLB numeric value.");
      values[r*width+c] = x;
    }
    return values;
  }
};
pbr::Mat Rotation(double x,double y,double z,double w) {
  const double length = x*x+y*y+z*z+w*w;
  Require(length>1.e-14 && std::isfinite(length),"Invalid bone rotation.");
  const double a=2/length;
  return {1-a*(y*y+z*z),a*(x*y-z*w),a*(x*z+y*w),0,
          a*(x*y+z*w),1-a*(x*x+z*z),a*(y*z-x*w),0,
          a*(x*z-y*w),a*(y*z+x*w),1-a*(x*x+y*y),0};
}
double Component(const J& obj,const char* key,int axis,double fallback) {
  if (!obj.fields.count(key)) return fallback;
  const auto& v=At(obj,key).items.at(axis);
  Require(v.kind==J::Kind::Number && std::isfinite(v.number),"Invalid transform.");
  return v.number;
}
struct SourceRig {
  struct Bone {
    int node;
    int parent;
    std::string name;
    pbr::Mat local, inverse;
  };
  std::vector<Bone> bones;
  SourceRig(Glb& g,size_t count) {
    Require(At(g.doc,"skins").items.size()==1,"Export one complete armature.");
    const auto& skin=g.Row("skins",0);
    const auto& joints=At(skin,"joints").items;
    const auto bind=g.Read(Field(skin,"inverseBindMatrices"),16);
    Require(joints.size()==count && bind.size()==16*joints.size(),"Keep every bone of the guide.");
    std::map<int,int> parents;
    const auto& nodes=At(g.doc,"nodes").items;
    for (size_t i=0;i<nodes.size();++i) if (nodes[i].fields.count("children"))
      for (const auto& child:At(nodes[i],"children").items)
        Require(parents.emplace(Id(child),int(i)).second,"A bone has two parents.");
    std::map<int,int> byNode;
    for (size_t i=0;i<joints.size();++i)
      Require(byNode.emplace(Id(joints[i]),int(i)).second,"Duplicate node in skin joints.");
    for (size_t i=0;i<joints.size();++i) {
      int id=Id(joints[i]);
      const auto& n=nodes.at(id);
      int parent=parents.count(id) ? parents.at(id) : -1;
      auto local=Rotation(Component(n,"rotation",0,0),Component(n,"rotation",1,0),Component(n,"rotation",2,0),Component(n,"rotation",3,1));
      pbr::Mat inverse{};
      for (int r=0;r<3;++r) for (int c=0;c<4;++c) {
        local[r*4+c]=n.fields.count("matrix") ? Component(n,"matrix",4*c+r,0) :
            c==3 ? Component(n,"translation",r,0) : local[r*4+c]*Component(n,"scale",c,1);
        inverse[r*4+c]=bind[i*16+c*4+r];
      }
      bones.push_back({id,byNode.count(parent) ? byNode.at(parent) : -1,
                       n.fields.count("name") ? At(n,"name").text : "",local,inverse});
    }
  }
};

bool SamePose(const pbr::Mat& a,const pbr::Mat& b) {
  for (int i=0;i<12;++i) if (!(std::abs(a[i]-b[i])<=.001)) return false;
  return true;
}

struct Rig {
  std::vector<int> bones;
  std::map<int,int> byNode;
  Rig(Glb& g,const pbr::Model& model,const std::vector<int>& mapping) {
    const SourceRig source(g,model.joints.size());
    const auto world=model.world_static();
    auto count=source.bones.size();
    Require(mapping.empty() || mapping.size()==count,"Map every source bone.");
    std::map<std::string,int> names;
    if (mapping.empty())
      for (size_t i=0;i<count;++i) names.emplace("j"+std::to_string(i),int(i));
    std::vector<bool> used(count);
    for (size_t i=0;i<count;++i) {
      const auto& bone=source.bones[i];
      int target;
      if (mapping.empty()) {
        auto it=names.find(bone.name);
        Require(it!=names.end(),"Missing, renamed or duplicate bone. Review bone mapping or restore the guide.");
        target=it->second;
      } else target=mapping[i];
      Require(target>=0 && size_t(target)<count,"Base bone is out of range.");
      Require(!used[target],"Map each base bone once.");
      used[target]=true;
      bones.push_back(target);
      byNode.emplace(bone.node,target);
    }
    for (size_t i=0;i<count;++i) {
      const auto& in=source.bones[i];
      const auto& bone=model.joints[bones[i]];
      Require((in.parent<0 ? -1 : bones[in.parent])==bone.parent,"Restore the guide's bone hierarchy.");
      Require(SamePose(pbr::mat_srt(bone.scale,bone.rot,bone.pos),in.local),"Restore the guide's rest pose.");
      Require(SamePose(pbr::mat_inv(world[bones[i]]),in.inverse),"Restore the guide's bind pose.");
    }
  }
};
double BindHeight(const pbr::Model& m) {
  const auto world=m.world_static();
  double low=1e30,high=-1e30;
  for(const auto& mesh:m.meshes) for(const auto& v:mesh.verts) {
    const double y=v.weights && !v.weights->empty()?v.pos[1]:pbr::mat_point(world.at(mesh.joint),v.pos)[1];
    low=std::min(low,y);
    high=std::max(high,y);
  }
  Require(high-low>1e-7 && std::isfinite(high-low),"Cannot fit a flat mesh. Choose a manual scale.");
  return high-low;
}

void FitMesh(pbr::Model& m,const SkinRecipe& recipe,double height) {
  if(!recipe.pitch && !recipe.yaw && recipe.scale==1 && !recipe.fitHeight) return;
  constexpr double rad=3.141592653589793/180;
  const double a=std::sin(recipe.pitch*rad),b=std::cos(recipe.pitch*rad);
  const double c=std::sin(recipe.yaw*rad),d=std::cos(recipe.yaw*rad);
  auto rotate=[&](pbr::V3& v) {
    double z=a*v[1]+b*v[2];
    v={d*v[0]+c*z,b*v[1]-a*v[2],d*z-c*v[0]};
  };
  for(auto& mesh:m.meshes) for(auto& v:mesh.verts) {
    rotate(v.pos);
    if(v.nrm) rotate(*v.nrm);
  }
  const double scale=recipe.scale*(recipe.fitHeight?height/BindHeight(m):1.);
  Require(std::isfinite(scale) && scale>0,"Invalid mesh scale.");
  for(auto& mesh:m.meshes) for(auto& v:mesh.verts)
    for(auto& coord:v.pos) coord*=scale;
}

#include "auto_scene.inc"
#include "auto_weights.inc"

void Geometry(Glb& g,pbr::Model& m,const Rig* rig,int size) {
  Require(size==32 || size==64 || size==128 || size==256,"Choose 32, 64, 128 or 256 pixels.");
  const auto world=m.world_static();
  m.meshes.clear(); m.materials.clear(); m.images.clear(); m.tluts.clear();
  for (auto& joint:m.joints) joint.flags.reset();
  m.prune_material_trees=true;
  std::map<int,int> materials;
  size_t vertices=0,triangles=0,pixels=0;
  for (const auto& instance:SceneMeshes(g,!rig)) {
    const auto& node=*instance.node;
    if(rig) Require(Field(node,"skin")==0,"Bind the mesh to the guide.");
    const auto& t=instance.transform;
    const double det=t[0]*(t[5]*t[10]-t[6]*t[9])-t[1]*(t[4]*t[10]-t[6]*t[8])+t[2]*(t[4]*t[9]-t[5]*t[8]);
    const auto inverse=pbr::mat_inv(t);
    for (const auto& part:At(g.Row("meshes",Field(node,"mesh")),"primitives").items) {
      Require(Field(part,"mode",4)==4 && m.meshes.size()<256,"Export at most 256 triangle primitives.");
      const auto& attrs=At(part,"attributes");
      auto pos=g.Read(Field(attrs,"POSITION"),3);
      const size_t n=pos.size()/3;
      vertices+=n;
      Require(vertices<=65535,"Check the mesh size and skin weights.");
      Numbers weights,joints;
      if(rig) {
        Require(!attrs.fields.count("WEIGHTS_1") && !attrs.fields.count("JOINTS_1"),"Use at most four bone influences.");
        joints=g.Read(Field(attrs,"JOINTS_0"),4);
        weights=g.Read(Field(attrs,"WEIGHTS_0"),4);
        Require(joints.size()==4*n && weights.size()==4*n,"Check the mesh size and skin weights.");
      }
      Numbers uv,normal;
      if (attrs.fields.count("TEXCOORD_0")) uv=g.Read(Field(attrs,"TEXCOORD_0"),2);
      if (attrs.fields.count("NORMAL")) normal=g.Read(Field(attrs,"NORMAL"),3);
      Require((uv.empty()||uv.size()==2*n) && (normal.empty()||normal.size()==3*n),"Incomplete UVs or normals.");
      pbr::Mesh mesh;
      mesh.joint=m.skeleton_root;
      const int mat=Field(part,"material");
      if (!materials.count(mat)) {
        materials[mat]=int(m.materials.size());
        pbr::Material material;
        if (mat>=0 && g.Row("materials",mat).fields.count("pbrMetallicRoughness")) {
          const auto& props=At(g.Row("materials",mat),"pbrMetallicRoughness");
          for (int k=0;k<4;++k) material.diffuse[k]=std::round(std::clamp(Component(props,"baseColorFactor",k,1),0.,1.)*255.);
          if (props.fields.count("baseColorTexture")) {
            auto& tex=g.Row("textures",Field(At(props,"baseColorTexture"),"index"));
            const auto& image=g.Row("images",Field(tex,"source"));
            size_t len;
            auto src=g.View(Field(image,"bufferView"),len);
            Require(len>=24 && !uv.empty(),"Embed a PNG and export UVs.");
            auto be=[](const uint8_t* p){return uint32_t(p[0])<<24|uint32_t(p[1])<<16|uint32_t(p[2])<<8|p[3];};
            const uint64_t area=uint64_t(be(src+16))*be(src+20);
            Require(area<=16777216 && (pixels+=size_t(area))<=33554432,"Reduce texture sizes.");
            pbr::Rgba rgba;
            std::string why;
            if (!rooms::PngDecode(src,len,rgba.w,rgba.h,rgba.px,why)) throw std::runtime_error(why);
            pbr::Image img;
            img.width=img.height=size;
            img.format=14;
            img.data=pbr::gx_encode_cmpr(pbr::gx_resize(rgba,size,size));
            pbr::Texture texture;
            texture.image=int(m.images.size());
            m.images.push_back(std::move(img));
            material.textures.push_back(texture);
          }
        }
        m.materials.push_back(std::move(material));
      }
      mesh.material=materials.at(mat);
      for (size_t i=0;i<n;++i) {
        pbr::Vertex v;
        v.pos={pos[3*i],pos[3*i+1],pos[3*i+2]};
        if (!uv.empty()) v.uv=std::array<double,2>{uv[2*i],uv[2*i+1]};
        if (!normal.empty()) v.nrm=pbr::V3{normal[3*i],normal[3*i+1],normal[3*i+2]};
        if(!rig) {
          v.pos=pbr::mat_point(t,v.pos);
          if(v.nrm) {
            const auto src=*v.nrm;
            auto& normalOut=*v.nrm;
            for(int k=0;k<3;++k)
              normalOut[k]=inverse[k]*src[0]+inverse[4+k]*src[1]+inverse[8+k]*src[2];
            double length=std::hypot(normalOut[0],normalOut[1],normalOut[2]);
            if(length>1e-12) for(double& value:normalOut) value/=length;
            else v.nrm.reset();
          }
          mesh.verts.push_back(std::move(v));
          continue;
        }
        double sum=0;
        v.weights.emplace();
        for (int k=0;k<4;++k) {
          double w=weights[4*i+k];
          Require(w>=0,"Negative bone weight.");
          if (!w) continue;
          const int j=rig->bones.at(Index(joints[4*i+k]));
          v.weights->emplace_back(j,w);
          sum+=w;
          if (!m.joints[j].inv_bind) {
            auto inv=pbr::mat_inv(world[j]);
            m.joints[j].inv_bind=Numbers(inv.begin(),inv.end());
          }
        }
        Require(sum>0,"Unweighted vertex.");
        for (auto& w:*v.weights) w.second/=sum;
        mesh.verts.push_back(std::move(v));
      }
      Numbers indices;
      if (part.fields.count("indices")) indices=g.Read(Field(part,"indices"),1);
      else for (size_t i=0;i<n;++i) indices.push_back(double(i));
      triangles+=indices.size()/3;
      Require(indices.size()%3==0 && triangles<=65535,"Check triangle count.");
      for (size_t i=0;i<indices.size();i+=3) {
        std::array<int,3> tri{};
        for (int c=0;c<3;++c) {
          tri[c]=Index(indices[i+c]);
          Require(size_t(tri[c])<n,"Triangle index outside the mesh.");
        }
        if(!(det<0)) std::swap(tri[1],tri[2]);
        mesh.tris.push_back(tri);
      }
      m.meshes.push_back(std::move(mesh));
    }
  }
  Require(triangles>0,"No triangles found.");
}
void Animate(Glb& g,const Rig& rig,pbr::Model& m,const SkinRecipe& recipe) {
  if (recipe.clips.empty()) return;
  std::map<std::string,const J*> clips;
  size_t total=0, budget=250000;
  for (const auto& clip:At(g.doc,"animations").items) {
    total+=At(clip,"channels").items.size();
    Require(total<=2000,"Export at most 2000 animation channels.");
    const auto& name=At(clip,"name").text;
    Require(!name.empty() && clips.emplace(name,&clip).second,"Use unique animation names.");
  }
  for (const auto& [slot,name]:recipe.clips) {
    Require(slot>=0 && size_t(slot)<m.animations.size() && clips.count(name),"Unknown clip or motion slot.");
    auto& anim=m.animations[slot];
    double duration=0;
    for (auto& pair:anim.joints) {
      duration=std::max(duration,pair.second.end);
      pair.second.tracks.clear();
    }
    Require(duration>=0 && duration<=10000,"Invalid base motion length.");
    int frames=std::max(1,int(std::round(duration)));
    struct Channel { int bone,kind,width; bool step; Numbers time,val; };
    std::vector<Channel> channels;
    std::set<std::pair<int,int>> used;
    double first=1e10,last=-1e10;
    const J& clip=*clips.at(name);
    for (const auto& entry:At(clip,"channels").items) {
      const auto& target=At(entry,"target");
      const auto& path=At(target,"path").text;
      int kind=path=="translation"?5:path=="rotation"?1:path=="scale"?8:0;
      int node=Field(target,"node");
      Require(kind && rig.byNode.count(node) && used.emplace(node,kind).second,"Use one channel per bone transform.");
      const auto& s=At(clip,"samplers").items.at(Field(entry,"sampler"));
      std::string mode=s.fields.count("interpolation")?At(s,"interpolation").text:"LINEAR";
      Require(mode=="STEP" || mode=="LINEAR","Bake clips with linear or stepped keys.");
      int width=kind==1?4:3;
      Channel ch{rig.byNode.at(node),kind,width,mode=="STEP",g.Read(Field(s,"input"),1),g.Read(Field(s,"output"),width)};
      Require(ch.time.size()*width==ch.val.size(),"Mismatched keyframes.");
      for (size_t k=1;k<ch.time.size();++k) Require(ch.time[k]>ch.time[k-1],"Key times must increase.");
      first=std::min(first,ch.time.front());
      last=std::max(last,ch.time.back());
      channels.push_back(std::move(ch));
    }
    Require(!channels.empty() && channels.size()<=budget/(frames+1),"Empty or oversized animation.");
    budget-=channels.size()*(frames+1);
    for (const auto& ch:channels) {
      auto it=std::find_if(anim.joints.begin(),anim.joints.end(),[&](auto& p){return p.first==ch.bone;});
      auto& obj=it==anim.joints.end()?anim.set_joint(ch.bone,{}):it->second;
      obj.end=frames;
      pbr::Track tracks[3];
      for (int f=0;f<=frames;++f) {
        double t=first+(last-first)*f/frames;
        size_t b=std::upper_bound(ch.time.begin(),ch.time.end(),t)-ch.time.begin();
        size_t a=b?b-1:0;
        if (b==ch.time.size() || ch.step) b=a;
        double u=a==b?0:(t-ch.time[a])/(ch.time[b]-ch.time[a]);
        const double* x=&ch.val[a*ch.width];
        const double* y=&ch.val[b*ch.width];
        pbr::V3 value{};
        if (ch.kind==1) {
          double nx=0,ny=0,dot=0;
          for (int k=0;k<4;++k) { nx+=x[k]*x[k]; ny+=y[k]*y[k]; dot+=x[k]*y[k]; }
          Require(nx>1e-14 && ny>1e-14,"Invalid rotation.");
          double angle=std::acos(std::min(1.,std::abs(dot)/std::sqrt(nx*ny)));
          double l=angle<1e-6?1-u:std::sin((1-u)*angle)/std::sin(angle);
          double r=angle<1e-6?u:std::sin(u*angle)/std::sin(angle);
          double q[4];
          for (int k=0;k<4;++k) q[k]=x[k]*l/std::sqrt(nx)+(dot<0?-1:1)*y[k]*r/std::sqrt(ny);
          pbr::V3 scale,pos;
          pbr::mat_decompose(Rotation(q[0],q[1],q[2],q[3]),&scale,&value,&pos);
        } else for (int k=0;k<3;++k) value[k]=x[k]+u*(y[k]-x[k]);
        for (int k=0;k<3;++k) {
          auto& track=tracks[k];
          track.kind=ch.kind+k;
          if (ch.kind==1 && f) {
            double prev=track.keys.back().value;
            value[k]=prev+std::remainder(value[k]-prev,6.283185307179586);
          }
          track.keys.push_back({pbr::OP_LIN,value[k],0,f<frames?1:0});
        }
      }
      for (auto& track:tracks) {
        if (std::all_of(track.keys.begin(),track.keys.end(),[&](const auto& key){return std::abs(key.value-track.keys[0].value)<1e-6;})) {
          track.keys.resize(1);
          track.keys[0].wait=0;
        }
        obj.tracks.push_back(std::move(track));
      }
    }
  }
}
void BakeKeys(pbr::Model& m,const std::vector<MotionKey>& keys) {
  std::map<std::tuple<int,int,int>,std::map<int,double>> curves;
  Require(keys.size()<=4096,"Too many motion keys.");
  for(auto k:keys) {
    Require(size_t(k.slot)<m.animations.size() && size_t(k.bone)<m.joints.size() &&
            k.channel>=1 && k.channel<=10 && k.channel!=4 && k.frame>=0 &&
            std::isfinite(k.offset) && std::abs(k.offset)<=10000,"Invalid motion key.");
    Require(curves[{k.slot,k.bone,k.channel}].emplace(k.frame,k.offset).second,"Duplicate motion key.");
  }
  int budget=250000;
  for(auto& [id,curve]:curves) {
    auto [slot,bone,channel]=id;
    auto& a=m.animations[slot];
    double end=a.end();
    Require(end>=1 && end<=10000 && curve.rbegin()->first<=std::round(end),"Key outside motion.");
    int last=int(std::round(end));
    budget-=last+1;
    Require(budget>=0,"Too many edited frames.");
    curve.emplace(0,0);
    curve.emplace(last,0);
    auto& j=m.joints[bone];
    double rest=channel<4?j.rot[channel-1]:channel<8?j.pos[channel-5]:j.scale[channel-8];
    auto it=std::find_if(a.joints.begin(),a.joints.end(),[&](auto& x){return x.first==bone;});
    auto& obj=it==a.joints.end()?a.set_joint(bone,{}):it->second;
    auto& tracks=obj.tracks;
    auto src=std::find_if(tracks.begin(),tracks.end(),[&](auto& t){return t.kind==channel;});
    pbr::Track dst;
    dst.kind=channel;
    std::vector<pbr::Seg> segments;
    if(src!=tracks.end() && !src->keys.empty()) segments=pbr::track_segments(*src);
    for(int f=0;f<=last;++f) {
      auto hi=curve.lower_bound(f);
      double delta=hi->second;
      if(hi->first!=f) {
        auto lo=std::prev(hi);
        delta=lo->second+(delta-lo->second)*(f-lo->first)/(hi->first-lo->first);
      }
      double value=segments.empty()?rest:pbr::track_value_segs(segments,src->start,std::min(obj.end,double(f)));
      value+=channel<4?delta*0.017453292519943295:delta;
      Require(std::isfinite(value) && std::abs(value)<1e7,"Invalid motion value.");
      dst.keys.push_back({pbr::OP_LIN,value,0,f<last?1:0});
    }
    obj.end=end;
    if(src==tracks.end()) tracks.push_back(std::move(dst));
    else *src=std::move(dst);
  }
}

struct SkinStream {
  Data& bytes;
  bool reading;
  size_t offset=0;
  uint32_t Word(uint32_t value=0) {
    if (reading) {
      Require(bytes.size()-offset>=4,"Truncated skin file.");
      offset+=4;
      return ::engine::make::Word(bytes.data()+offset-4);
    }
    for (int i=0;i<4;++i) bytes.push_back(uint8_t(value>>(8*i)));
    return value;
  }
  int Count(size_t v,size_t max) {
    uint32_t n=Word(uint32_t(v));
    Require(n<=max,"Skin count or index out of bounds.");
    return int(n);
  }
  void Scalar(double& value) {
    float f=float(value);
    uint32_t bits;
    std::memcpy(&bits,&f,4);
    bits=Word(bits);
    std::memcpy(&f,&bits,4);
    Require(std::isfinite(f) && std::abs(f)<1.e7f,"Invalid skin number.");
    value=f;
  }
  void Transfer(pbr::Model& m,const SkinRecipe& recipe) {
    Require(Word(0x314e4b53)==0x314e4b53 && Word(uint32_t(m.joints.size()))==m.joints.size(),
            "Choose a skin made for this base model.");
    if (reading) {
      m.materials.clear(); m.images.clear(); m.meshes.clear(); m.tluts.clear();
      for (auto& j:m.joints) j.flags.reset();
      m.prune_material_trees=true;
    }
    const auto world=m.world_static();
    int nm=Count(m.materials.size(),256);
    Require(nm>0,"Missing skin materials.");
    m.materials.resize(nm);
    for (auto& mat:m.materials) {
      for (auto& c:mat.diffuse) {
        Scalar(c);
        Require(c>=0 && c<=255,"Invalid material colour.");
      }
      int size=Count(mat.textures.empty()?0:m.images.at(*mat.textures[0].image).width,256);
      if (!size) continue;
      Require(size==32 || size==64 || size==128 || size==256,"Invalid texture size.");
      size_t n=size*size/2;
      if (reading) {
        Require(n<=bytes.size()-offset,"Truncated skin texture.");
        pbr::Image im;
        im.width=im.height=size;
        im.format=14;
        im.data.assign(bytes.begin()+offset,bytes.begin()+offset+n);
        offset+=n;
        pbr::Texture tex;
        tex.image=int(m.images.size());
        m.images.push_back(std::move(im));
        mat.textures.push_back(tex);
      } else {
        auto& data=m.images.at(*mat.textures[0].image).data;
        Require(data.size()==n,"Unexpected texture format.");
        bytes.insert(bytes.end(),data.begin(),data.end());
      }
    }
    int pieces=Count(m.meshes.size(),256);
    Require(pieces>0,"Missing skin geometry.");
    m.meshes.resize(pieces);
    int leftV=65535,leftT=65535;
    for (auto& mesh:m.meshes) {
      mesh.joint=m.skeleton_root;
      mesh.material=Count(mesh.material.value_or(0),nm-1);
      int nv=Count(mesh.verts.size(),leftV),nt=Count(mesh.tris.size(),leftT);
      Require(nv>0 && nt>0,"Empty mesh piece.");
      leftV-=nv; leftT-=nt;
      mesh.verts.resize(nv);
      mesh.tris.resize(nt);
      for (auto& v:mesh.verts) {
        for (auto& x:v.pos) Scalar(x);
        if (Count(v.nrm.has_value(),1)) {
          if (reading) v.nrm.emplace();
          for (auto& x:*v.nrm) Scalar(x);
        }
        if (Count(v.uv.has_value(),1)) {
          if (reading) v.uv.emplace();
          for (auto& x:*v.uv) Scalar(x);
        }
        if (reading) v.weights.emplace();
        int nw=Count(v.weights->size(),4);
        v.weights->resize(nw);
        double sum=0;
        for (auto& [id,w]:*v.weights) {
          id=Count(id,m.joints.size()-1);
          Scalar(w);
          Require(w>0 && w<=1,"Invalid weight.");
          sum+=w;
          if (!m.joints[id].inv_bind) {
            auto inv=pbr::mat_inv(world[id]);
            m.joints[id].inv_bind=Numbers(inv.begin(),inv.end());
          }
        }
        Require(std::abs(sum-1)<.0001,"Normalize vertex weights.");
      }
      for (auto& t:mesh.tris) for (int& index:t) index=Count(index,nv-1);
    }
    int slots=Count(recipe.clips.size(),m.animations.size());
    std::set<int> assigned;
    auto next=recipe.clips.begin();
    int budget=250000;
    for (int i=0;i<slots;++i) {
      int slot=Count(reading?0:(next++)->first,m.animations.size()-1);
      Require(assigned.insert(slot).second,"Duplicate slot.");
      auto& anim=m.animations[slot];
      double duration=0;
      std::vector<int> keyed;
      for (auto& [joint,obj]:anim.joints) {
        duration=std::max(duration,obj.end);
        if (reading) obj.tracks.clear();
        else if (!obj.tracks.empty()) keyed.push_back(joint);
      }
      Require(duration>=0 && duration<=10000,"Invalid slot duration.");
      int frames=std::max(1,int(std::round(duration)));
      int n=Count(keyed.size(),m.joints.size());
      std::set<int> seen;
      for (int j=0;j<n;++j) {
        int bone=Count(reading?0:keyed[j],m.joints.size()-1);
        Require(seen.insert(bone).second,"Duplicate animated joint.");
        auto it=std::find_if(anim.joints.begin(),anim.joints.end(),[&](const auto& p){return p.first==bone;});
        auto& obj=it==anim.joints.end()?anim.set_joint(bone,{}):it->second;
        obj.end=frames;
        int tracks=Count(obj.tracks.size(),9);
        obj.tracks.resize(tracks);
        std::set<int> kinds;
        for (auto& track:obj.tracks) {
          track.kind=Count(track.kind,10);
          Require(track.kind && track.kind!=4 && kinds.insert(track.kind).second,"Invalid bone channel.");
          int keys=Count(track.keys.size(),budget);
          Require(keys==1 || keys==frames+1,"Clip duration does not match the base.");
          budget-=keys;
          track.keys.resize(keys);
          for (int k=0;k<keys;++k) {
            auto& key=track.keys[k];
            Scalar(key.value);
            key.op=pbr::OP_LIN;
            key.slope=0;
            key.wait=k+1<keys?1:0;
          }
        }
      }
    }
    Motion(m,recipe);
  }
  void Motion(pbr::Model& m,const SkinRecipe& recipe) {
    if(reading?offset<bytes.size():!recipe.keys.empty()) {
      Require(Word(0x3159454b)==0x3159454b,"Invalid motion extension.");
      int count=Count(recipe.keys.size(),4096);
      std::vector<MotionKey> keys;
      for(int i=0;i<count;i++) {
        MotionKey k=reading?MotionKey{}:recipe.keys[i];
        k.slot=Count(k.slot,m.animations.size()-1);
        k.bone=Count(k.bone,m.joints.size()-1);
        k.channel=Count(k.channel,10);
        k.frame=Count(k.frame,10000);
        Scalar(k.offset);
        keys.push_back(k);
      }
      BakeKeys(m,keys);
    }
    Require(!reading || offset==bytes.size(),"Extra data at the end of the skin.");
  }
};

pbr::ReadResult BaseModel(const Data& base,bool meshes=false) {
  Require(!base.empty() && base.size()<=64u*1024*1024,"Invalid base model size.");
  auto src=pbr::hsd_read_pkx(base,meshes);
  Require(!src.model.joints.empty() && !src.model.animations.empty(),"The base needs a skeleton and battle motions.");
  return src;
}
}
SkinBoneReview InspectSkinBones(const Data& base,const Data& file) {
  auto src=BaseModel(base,false);
  const auto& model=src.model;
  Require(model.joints.size()<=1024,"Bone mapping supports up to 1024 base bones.");
  Glb glb(file);
  const SourceRig source(glb,model.joints.size());
  const auto world=model.world_static();
  SkinBoneReview result;
  std::vector<pbr::Mat> locals,inverses;
  for (size_t j=0;j<model.joints.size();++j) {
    const auto& bone=model.joints[j];
    result.baseParents.push_back(bone.parent);
    locals.push_back(pbr::mat_srt(bone.scale,bone.rot,bone.pos));
    inverses.push_back(pbr::mat_inv(world[j]));
  }
  const auto compatible=[&](int from,int to) {
    if (from<0 || to<0) return from==to;
    return SamePose(source.bones[from].local,locals[to]) &&
           SamePose(source.bones[from].inverse,inverses[to]);
  };
  std::vector<int> uses(model.joints.size());
  for (size_t i=0;i<source.bones.size();++i) {
    const auto& bone=source.bones[i];
    int suggestion=-1, matches=0;
    for (size_t j=0;j<model.joints.size();++j) {
      if (!compatible(int(i),int(j)) || !compatible(bone.parent,result.baseParents[j])) continue;
      if (bone.name=="j"+std::to_string(j)) {
        suggestion=int(j);
        matches=1;
        break;
      }
      suggestion=int(j);
      ++matches;
    }
    if (matches!=1) suggestion=-1;
    if (suggestion>=0) ++uses[suggestion];
    result.source.push_back({bone.name.substr(0,256),bone.parent,suggestion});
  }
  for (auto& bone:result.source)
    if (bone.suggested>=0 && uses[bone.suggested]>1) bone.suggested=-1;
  return result;
}

std::vector<std::string> SkinClips(const Data& file) {
  Glb glb(file);
  std::vector<std::string> names;
  if (glb.doc.fields.count("animations")) for (const auto& clip:At(glb.doc,"animations").items) {
    const auto& name=At(clip,"name").text;
    Require(!name.empty() && name.size()<256 && name.find_first_of("\r\n")==std::string::npos && names.size()<2000,"Check animation names and count.");
    names.push_back(name);
  }
  return names;
}

Data ExportSkin(const Data& base,const Data& file,const SkinRecipe& recipe) {
  Require(!recipe.autoRig || (!file.empty() && recipe.clips.empty() && recipe.boneMap.empty()),
          "Automatic rigging uses base motions. Remove source clip and bone assignments.");
  Require(recipe.autoRig || (recipe.weightEdits.empty() && recipe.weightStrokes.empty()),
          "Weight corrections require automatic rigging.");
  auto src=BaseModel(base,recipe.fitHeight || recipe.autoRig);
  Require(!file.empty() || recipe.boneMap.empty(),"Bone mapping requires a source mesh.");
  if(file.empty() && !recipe.keys.empty() && recipe.clips.empty()) {
    Data asset;
    SkinStream stream{asset,false};
    stream.Word(0x31544f4d);
    stream.Word(uint32_t(src.model.joints.size()));
    stream.Motion(src.model,recipe);
    return asset;
  }
  Glb glb(file);
  if(recipe.autoRig) {
    pbr::Model fitted;
    fitted.joints=src.model.joints;
    fitted.skeleton_root=src.model.skeleton_root;
    Geometry(glb,fitted,nullptr,recipe.textureSize);
    AlignToBase(src.model,fitted,recipe);
    constexpr int steps[][2]={{4,40},{3,12},{2,6}};
    for(const auto& [most,parts]:steps) {
      pbr::Model replacement=fitted;
      AutoWeight(src.model,replacement,recipe.weightEdits,recipe.weightStrokes,most,parts);
      replacement.animations=src.model.animations;
      Data asset;
      SkinStream{asset,false}.Transfer(replacement,recipe);
      if(most==2) return asset;
      try {
        ApplySkin(base,asset);
        return asset;
      } catch(const std::runtime_error&) {}
    }
  } else {
    Rig rig(glb,src.model,recipe.boneMap);
    const double height=recipe.fitHeight?BindHeight(src.model):0;
    Geometry(glb,src.model,&rig,recipe.textureSize);
    FitMesh(src.model,recipe,height);
    Animate(glb,rig,src.model,recipe);
  }
  Data asset;
  SkinStream{asset,false}.Transfer(src.model,recipe);
  return asset;
}

Data ApplySkin(const Data& base,Data asset) {
  Require(asset.size()<=16u*1024*1024,"Skin exceeds 16 MiB.");
  bool motion=asset.size()>=12 && Word(asset.data())==0x31544f4d;
  auto src=motion?pbr::hsd_read_pkx(base,true,true):BaseModel(base);
  auto& m=src.model;
  SkinStream stream{asset,true};
  if(motion) {
    stream.Word();
    Require(stream.Word()==m.joints.size() && !m.animations.empty(),"Incorrect motion base.");
    stream.Motion(m,{});
  } else stream.Transfer(m,{});
  src.pkx.archive=pbr::hsd_write_archive(m);
  auto out=src.pkx.build();
  Require(out.size()<=614400,"Reduce the mesh or texture size to fit 614400 bytes.");
  auto check=pbr::hsd_read_pkx(out,true);
  Require(check.model.animations.size()==m.animations.size() && !check.model.meshes.empty(),"Could not verify the converted model.");
  return out;
}
}
