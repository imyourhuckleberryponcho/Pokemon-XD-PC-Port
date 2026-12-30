namespace {
using engine::rooms::CcdTri;

XY FlatVertex(const CcdTri& tri,int vertex) {
  return {tri.v[vertex*3],tri.v[vertex*3+2]};
}

bool BlocksHeight(float floor,float bottom,float top,float radius) {
  return top>floor+.25f && bottom<floor+2*radius;
}

struct Footprint {
  XY center;
  float halfWidth,halfDepth,cosine,sine;

  XY Local(XY p) const {
    const float x=p[0]-center[0],z=p[1]-center[1];
    return {x*cosine-z*sine,x*sine+z*cosine};
  }
  XY World(XY p) const {
    return {center[0]+p[0]*cosine+p[1]*sine,center[1]-p[0]*sine+p[1]*cosine};
  }
  bool Contains(XY p,float pad=0) const {
    const auto local=Local(p);
    return std::abs(local[0])<=halfWidth+pad && std::abs(local[1])<=halfDepth+pad;
  }
  bool Crosses(XY a,XY b) const {
    a=Local(a);
    b=Local(b);
    float entry=0,exit=1;
    const XY extent={halfWidth,halfDepth};
    for(int axis=0;axis<2;++axis) {
      const float change=b[axis]-a[axis];
      if(std::abs(change)<1e-5f) {
        if(std::abs(a[axis])>=extent[axis]) return false;
        continue;
      }
      float near=(-extent[axis]-a[axis])/change,far=(extent[axis]-a[axis])/change;
      if(near>far) std::swap(near,far);
      entry=std::max(entry,near);
      exit=std::min(exit,far);
      if(entry>=exit) return false;
    }
    return true;
  }
  std::array<XY,4> Corners() const {
    return {World({-halfWidth,-halfDepth}),World({halfWidth,-halfDepth}),
            World({halfWidth,halfDepth}),World({-halfWidth,halfDepth})};
  }
  bool Overlaps(const Footprint& other) const {
    const auto own=Corners(),theirs=other.Corners();
    if(Contains(other.center) || other.Contains(center)) return true;
    for(int i=0;i<4;++i) {
      const int next=(i+1)%4;
      if(Crosses(theirs[i],theirs[next]) || other.Crosses(own[i],own[next])) return true;
    }
    return false;
  }
};

Footprint PieceFootprint(XY p,int asset,float scale,float turn,float width=10,float depth=10) {
  if(asset>=0 && asset<int(std::size(Design::catalog))) {
    width=Design::catalog[asset].width;
    depth=Design::catalog[asset].depth;
  }
  const float radians=turn*.01745329252f;
  return {p,std::max(.1f,width*scale*.5f),std::max(.1f,depth*scale*.5f),
          std::cos(radians),std::sin(radians)};
}
}

void Design::ReadCollision(const engine::rooms::RoomOutputs& output) {
  using namespace engine::rooms;
  Ccd generated;
  std::string problem;
  if(!CcdRead(output.collision.data(),output.collision.size(),generated,problem)) return;
  walkBoxes=output.collisionBoxes;
  for(const auto& record:generated.records) {
    const auto& ground=record.block[kCcdWalk].tris;
    walkFloor.insert(walkFloor.end(),ground.begin(),ground.end());
    for(auto kind:{kCcdHit,kCcdThru}) {
      auto& edges=kind==kCcdHit?walkBlockers:walkExits;
      for(const auto& triangle:record.block[kind].tris) {
        const XY a=FlatVertex(triangle,0),b=FlatVertex(triangle,1),c=FlatVertex(triangle,2);
        const float bottom=std::min({triangle.v[1],triangle.v[4],triangle.v[7]});
        const float top=std::max({triangle.v[1],triangle.v[4],triangle.v[7]});
        if(top<=bottom) continue;
        CollisionEdge edge{a,b,bottom,top};
        const float area=(b[0]-a[0])*(c[1]-a[1])-(b[1]-a[1])*(c[0]-a[0]);
        if(std::abs(area)>.001f) {
          edges.insert(edges.end(),{edge,{b,c,bottom,top},{c,a,bottom,top}});
          continue;
        }
        if(Distance(b,c)>Distance(edge.start,edge.end)) {edge.start=b;edge.end=c;}
        if(Distance(c,a)>Distance(edge.start,edge.end)) {edge.start=c;edge.end=a;}
        if(Distance(edge.start,edge.end)>.001f) edges.push_back(edge);
      }
    }
  }
}

std::optional<float> Design::WalkHeight(XY p) const {
  std::optional<float> result;
  const float reference=room.shape.floorY;
  for(const auto& tri:walkFloor) {
    const auto a=FlatVertex(tri,0),b=FlatVertex(tri,1),c=FlatVertex(tri,2);
    const Point flat[3]={{a[0],a[1],0},{b[0],b[1],0},{c[0],c[1],0}};
    float u,v;
    if(!Bary(p[0],p[1],flat[0],flat[1],flat[2],u,v)) continue;
    const float height=(1-u-v)*tri.v[1]+u*tri.v[4]+v*tri.v[7];
    if(!result || std::abs(height-reference)<std::abs(*result-reference)) result=height;
  }
  return result;
}

bool Design::CanStand(XY p,float radius) const {
  if(!std::isfinite(p[0]) || !std::isfinite(p[1]) || !std::isfinite(radius) || radius<=0) return false;
  const auto floor=WalkHeight(p);
  if(!floor) return false;
  for(const auto& box:walkBoxes) {
    if(!BlocksHeight(*floor,box.y,box.y+box.height,radius)) continue;
    const float dx=std::max(0.f,std::abs(p[0]-box.cx)-box.hx);
    const float dz=std::max(0.f,std::abs(p[1]-box.cz)-box.hz);
    if(dx*dx+dz*dz<radius*radius) return false;
  }
  for(const auto& edge:walkBlockers) {
    if(BlocksHeight(*floor,edge.bottom,edge.top,radius) &&
       Distance(p,Nearest(p,edge.start,edge.end))<radius) return false;
  }
  return true;
}

XY Design::WalkTo(XY from,XY target,float radius) const {
  const float distance=Distance(from,target);
  if(!std::isfinite(distance) || !std::isfinite(radius) || radius<=0 || distance<.001f) return from;
  const float step=std::clamp(radius*.35f,.25f,2.f);
  const float length=std::min(distance,step*256);
  const int count=std::max(1,int(std::ceil(length/step)));
  const XY delta={(target[0]-from[0])/distance*length/count,(target[1]-from[1])/distance*length/count};
  for(int i=0;i<count;++i) {
    XY next={from[0]+delta[0],from[1]+delta[1]};
    if(CanStand(next,radius)) {from=next;continue;}
    bool moved=false;
    for(int axis=0;axis<2;++axis) {
      if(delta[axis]==0) continue;
      auto slide=from;
      slide[axis]+=delta[axis];
      if(CanStand(slide,radius)) {from=slide;moved=true;}
    }
    if(!moved) break;
  }
  return from;
}

std::string Design::PlacementWarning(XY p,int piece) const {
  const auto& shape=room.shape;
  if(!Inside(p)) return "Place furniture inside the floor outline.";
  bool blocking=true;
  Footprint proposed;
  if(piece>=0 && piece<int(room.pieces.size())) {
    const auto& prop=room.pieces[piece];
    blocking=prop.collide!="none";
    proposed=PieceFootprint(p,Asset(prop),prop.scale,prop.turn);
  } else {
    blocking=asset<0?collisionMode!="none":asset!=6;
    proposed=PieceFootprint(p,asset,asset<0?size:1.f,PlacementTurn(),brush.width,brush.depth);
  }
  const auto corners=proposed.Corners();
  for(size_t i=0;i<shape.outline.size();++i) {
    if(proposed.Crosses(shape.outline[i],shape.outline[(i+1)%shape.outline.size()]))
      return "This footprint crosses a wall. Move it farther inside.";
  }
  if(!blocking) return "";
  for(const auto& door:shape.doors) {
    XY inward{};
    const auto center=DoorPoint(shape,{door.at[0],door.at[1]},&inward);
    const XY landing={center[0]+inward[0]*7,center[1]+inward[1]*7};
    if(proposed.Contains(landing,WalkRadius) || proposed.Crosses(center,landing))
      return "This piece may block a doorway. Leave room to walk through.";
  }
  for(const auto& wall:shape.extraWalls) {
    if(wall.collide && proposed.Crosses({wall.line[0],wall.line[1]},{wall.line[2],wall.line[3]}))
      return "This footprint crosses a partition. Move it clear of the wall.";
  }
  for(int i=0;i<int(room.pieces.size());++i) {
    const auto& prop=room.pieces[i];
    if(i==piece || prop.collide=="none") continue;
    if(proposed.Overlaps(PieceFootprint(PieceCenter(prop),Asset(prop),prop.scale,prop.turn)))
      return "This footprint overlaps another piece. Leave room to walk around both.";
  }
  return "";
}
