constexpr pbr::Mat IdentityScene{1,0,0,0, 0,1,0,0, 0,0,1,0};
struct MeshNode {
  const J* node;
  pbr::Mat transform;
};

std::vector<MeshNode> SceneMeshes(const Glb& g,bool automatic) {
  const auto& nodes=At(g.doc,"nodes").items;
  std::vector<MeshNode> result;
  if(!automatic) {
    for(const auto& node:nodes)
      if(node.fields.count("mesh")) result.push_back({&node,IdentityScene});
    return result;
  }
  Require(nodes.size()<=65536,"Too many scene nodes.");
  std::vector<unsigned char> visited(nodes.size());
  auto visit=[&](auto& self,int id,const pbr::Mat& parent,int depth)->void {
    Require(depth<=256 && size_t(id)<nodes.size() && !visited[id],"Check for cyclic or repeated nodes in the GLB scene.");
    visited[id]=1;
    const auto& node=nodes[id];
    auto local=IdentityScene;
    if(node.fields.count("matrix")) {
      Require(At(node,"matrix").items.size()==16,"Expected a 4 by 4 transform.");
      for(int r=0;r<3;++r) for(int c=0;c<4;++c)
        local[r*4+c]=Component(node,"matrix",4*c+r,0);
    } else {
      local=Rotation(Component(node,"rotation",0,0),Component(node,"rotation",1,0),
                     Component(node,"rotation",2,0),Component(node,"rotation",3,1));
      for(int r=0;r<3;++r) {
        for(int c=0;c<3;++c) local[r*4+c]*=Component(node,"scale",c,1);
        local[r*4+3]=Component(node,"translation",r,0);
      }
    }
    auto world=pbr::mat_mul(parent,local);
    for(double v:world) Require(std::isfinite(v) && std::abs(v)<1e12,"Invalid scene transform.");
    if(node.fields.count("mesh"))
      result.push_back({&node,node.fields.count("skin")?IdentityScene:world});
    if(node.fields.count("children"))
      for(const auto& child:At(node,"children").items) self(self,Id(child),world,depth+1);
  };
  if(g.doc.fields.count("scenes")) {
    const auto& scene=g.Row("scenes",Field(g.doc,"scene",0));
    for(const auto& root:At(scene,"nodes").items) visit(visit,Id(root),IdentityScene,0);
  } else {
    std::vector<bool> child(nodes.size());
    for(const auto& n:nodes) if(n.fields.count("children"))
      for(const auto& c:At(n,"children").items) child.at(Id(c))=true;
    for(size_t i=0;i<nodes.size();++i) if(!child[i]) visit(visit,int(i),IdentityScene,0);
    Require(std::find(visited.begin(),visited.end(),0)==visited.end(),"Cyclic scene hierarchy.");
  }
  return result;
}

struct RigBounds {
  pbr::V3 lo{1e30,1e30,1e30},hi{-1e30,-1e30,-1e30};
  explicit RigBounds(const pbr::Model& model,bool donor) {
    const auto world=model.world_static();
    for(const auto& mesh:model.meshes) {
      if(donor && model.joints.at(mesh.joint).hidden) continue;
      for(const auto& v:mesh.verts) {
        auto p=donor && (!v.weights || v.weights->empty())?pbr::mat_point(world.at(mesh.joint),v.pos):v.pos;
        for(int i=0;i<3;++i) {
          Require(std::isfinite(p[i]) && std::abs(p[i])<1e14,"Invalid mesh bounds.");
          lo[i]=std::min(lo[i],p[i]); hi[i]=std::max(hi[i],p[i]);
        }
      }
    }
    Require(hi[1]-lo[1]>1e-7,"Automatic rigging needs a model with height. Rotate the mesh upright or choose another base.");
  }
  double anchor(int axis) const {return axis==1?lo[1]:(lo[axis]+hi[axis])*.5;}
};

double BodyMiddle(const pbr::Model& model,bool donor,int axis) {
  const auto world=model.world_static();
  struct Part { double low,mid,high,area; };
  std::vector<Part> parts;
  double total=0,lo=INFINITY,hi=-INFINITY;
  for(const auto& mesh:model.meshes) {
    if(donor && model.joints.at(mesh.joint).hidden) continue;
    const auto point=[&](int i) {
      const auto& v=mesh.verts.at(i);
      return donor && (!v.weights || v.weights->empty())?pbr::mat_point(world.at(mesh.joint),v.pos):v.pos;
    };
    for(const auto& t:mesh.tris) {
      const auto a=point(t[0]),b=point(t[1]),c=point(t[2]);
      const pbr::V3 u{b[0]-a[0],b[1]-a[1],b[2]-a[2]},v{c[0]-a[0],c[1]-a[1],c[2]-a[2]};
      const double x=u[1]*v[2]-u[2]*v[1],y=u[2]*v[0]-u[0]*v[2],z=u[0]*v[1]-u[1]*v[0];
      const double area=std::sqrt(x*x+y*y+z*z);
      if(!(area>0) || !std::isfinite(area)) continue;
      double p[3]={a[axis],b[axis],c[axis]};
      std::sort(p,p+3);
      parts.push_back({p[0],p[1],p[2],area});
      lo=std::min(lo,p[0]);hi=std::max(hi,p[2]);
      total+=area;
    }
  }
  if(parts.empty()) return RigBounds(model,donor).anchor(axis);
  for(int step=0;step<48;++step) {
    const double x=(lo+hi)*.5;
    double below=0;
    for(const auto& t:parts) {
      if(x>=t.high) below+=t.area;
      else if(x>t.low) below+=t.area*(x<t.mid?(x-t.low)*(x-t.low)/((t.mid-t.low)*(t.high-t.low)):
                                      1-(t.high-x)*(t.high-x)/((t.high-t.low)*(t.high-t.mid)));
    }
    (below<total*.5?lo:hi)=x;
  }
  return (lo+hi)*.5;
}

void AlignToBase(const pbr::Model& donor,pbr::Model& model,const SkinRecipe& recipe) {
  auto rotate=recipe;
  rotate.scale=1;
  rotate.fitHeight=false;
  FitMesh(model,rotate,0);
  RigBounds base(donor,true),source(model,false);
  const double scale=recipe.scale*(base.hi[1]-base.lo[1])/(source.hi[1]-source.lo[1]);
  pbr::V3 from,to;
  for(int i=0;i<3;++i) {
    from[i]=i==1?source.anchor(1):BodyMiddle(model,false,i);
    to[i]=i==1?base.anchor(1):BodyMiddle(donor,true,i);
  }
  for(auto& mesh:model.meshes) for(auto& v:mesh.verts) for(int i=0;i<3;++i)
    v.pos[i]=(v.pos[i]-from[i])*scale+to[i];
}
