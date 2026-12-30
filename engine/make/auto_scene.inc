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

void AlignToBase(const pbr::Model& donor,pbr::Model& model,const SkinRecipe& recipe) {
  auto rotate=recipe;
  rotate.scale=1;
  rotate.fitHeight=false;
  FitMesh(model,rotate,0);
  RigBounds base(donor,true),source(model,false);
  const double scale=recipe.scale*(base.hi[1]-base.lo[1])/(source.hi[1]-source.lo[1]);
  for(auto& mesh:model.meshes) for(auto& v:mesh.verts) for(int i=0;i<3;++i)
    v.pos[i]=(v.pos[i]-source.anchor(i))*scale+base.anchor(i);
}
