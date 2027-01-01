pbr::V3 WeightDelta(const pbr::V3& a, const pbr::V3& b) {
  return {a[0]-b[0], a[1]-b[1], a[2]-b[2]};
}

double WeightDot(const pbr::V3& a, const pbr::V3& b) {
  return a[0]*b[0] + a[1]*b[1] + a[2]*b[2];
}

bool WeightFinite(const pbr::V3& p) {
  return std::all_of(p.begin(), p.end(), [](double x) { return std::isfinite(x); });
}

double SegmentParameter(const pbr::V3& p, const pbr::V3& a, const pbr::V3& b) {
  const auto ab = WeightDelta(b, a);
  const double length = WeightDot(ab, ab);
  return length > 0 ? std::clamp(WeightDot(WeightDelta(p, a), ab)/length, 0., 1.) : 0.;
}

struct WeightBounds {
  pbr::V3 low{}, high{};

  void Add(const pbr::V3& p) {
    for (int k=0; k<3; ++k) {
      low[k] = std::min(low[k], p[k]);
      high[k] = std::max(high[k], p[k]);
    }
  }

  double Distance(const pbr::V3& p) const {
    const auto d = WeightDelta(p, {std::clamp(p[0], low[0], high[0]),
                                  std::clamp(p[1], low[1], high[1]),
                                  std::clamp(p[2], low[2], high[2])});
    return WeightDot(d, d);
  }
};

struct WeightVertex {
  pbr::V3 pos;
  pbr::Weights weights;
};

struct WeightTriangle {
  std::array<size_t, 3> indices;
  WeightBounds bounds;
  pbr::V3 center;
};

struct WeightHit {
  double distance;
  size_t index;
  pbr::V3 bary;
};

class WeightSurface {
 public:
  std::vector<WeightVertex> vertices;
  std::vector<WeightTriangle> triangles;

  void Add(const std::array<size_t, 3>& indices) {
    const auto& a = vertices[indices[0]].pos;
    WeightTriangle tri{indices, {a, a}, {}};
    for (size_t i : indices) {
      const auto& p = vertices[i].pos;
      if (!WeightFinite(p) || vertices[i].weights.empty()) return;
      tri.bounds.Add(p);
      for (int k=0; k<3; ++k) tri.center[k] += p[k]/3;
    }
    triangles.push_back(tri);
  }

  double Build() {
    if (triangles.empty()) return 0;
    BuildNode(0, triangles.size());
    const auto span = WeightDelta(nodes[0].bounds.high, nodes[0].bounds.low);
    return std::sqrt(WeightDot(span, span));
  }

  struct Hits {
    std::array<WeightHit, 8> items{};
    size_t count = 0;
    double limit = 0;
    double radius = 0;

    void Add(const WeightHit& hit) {
      const auto before = [](const WeightHit& a, const WeightHit& b) {
        return a.distance < b.distance || (a.distance == b.distance && a.index < b.index);
      };
      auto end = items.begin()+count;
      auto where = std::lower_bound(items.begin(), end, hit, before);
      if (where == items.end()) return;
      if (count < items.size()) ++count;
      std::move_backward(where, items.begin()+count-1, items.begin()+count);
      *where = hit;
      const double range = std::sqrt(items[0].distance)+radius;
      limit = std::min(limit, range*range);
      if (count == items.size()) limit = std::min(limit, items.back().distance);
    }
  };

  Hits Nearest(const pbr::V3& p, double radius, double limit) const {
    Hits hits;
    hits.limit = limit*limit;
    hits.radius = radius;
    if (!nodes.empty()) Search(0, p, hits);
    return hits;
  }

 private:
  struct Node {
    WeightBounds bounds;
    size_t begin, end;
    size_t left = 0, right = 0;
  };
  std::vector<Node> nodes;

  size_t BuildNode(size_t begin, size_t end) {
    Node node{triangles[begin].bounds, begin, end};
    WeightBounds centers{triangles[begin].center, triangles[begin].center};
    for (size_t i=begin+1; i<end; ++i) {
      node.bounds.Add(triangles[i].bounds.low);
      node.bounds.Add(triangles[i].bounds.high);
      centers.Add(triangles[i].center);
    }
    const size_t index = nodes.size();
    nodes.push_back(node);
    if (end-begin <= 8) return index;
    const auto width = WeightDelta(centers.high, centers.low);
    const size_t axis = std::max_element(width.begin(), width.end())-width.begin();
    const size_t middle = begin+(end-begin)/2;
    std::nth_element(triangles.begin()+begin, triangles.begin()+middle, triangles.begin()+end,
                     [axis](const auto& a, const auto& b) {
                       if (a.center[axis] != b.center[axis]) return a.center[axis] < b.center[axis];
                       return a.indices < b.indices;
                     });
    const size_t left = BuildNode(begin, middle);
    const size_t right = BuildNode(middle, end);
    nodes[index].left = left;
    nodes[index].right = right;
    return index;
  }

  WeightHit Project(size_t index, const pbr::V3& p) const {
    const auto& tri = triangles[index];
    const auto& a = vertices[tri.indices[0]].pos;
    const auto& b = vertices[tri.indices[1]].pos;
    const auto& c = vertices[tri.indices[2]].pos;
    const auto ab = WeightDelta(b, a), ac = WeightDelta(c, a), ap = WeightDelta(p, a);
    const double aa=WeightDot(ab, ab), bb=WeightDot(ac, ac), cross=WeightDot(ab, ac);
    const double determinant=aa*bb-cross*cross;
    if (determinant > 1e-12*aa*bb) {
      const double alongAB=WeightDot(ap, ab), alongAC=WeightDot(ap, ac);
      const double u=(bb*alongAB-cross*alongAC)/determinant;
      const double v=(aa*alongAC-cross*alongAB)/determinant;
      if (u >= 0 && v >= 0 && u+v <= 1) {
        const pbr::V3 d{ap[0]-u*ab[0]-v*ac[0], ap[1]-u*ab[1]-v*ac[1], ap[2]-u*ab[2]-v*ac[2]};
        return {WeightDot(d, d), index, {1-u-v, u, v}};
      }
    }
    WeightHit best{HUGE_VAL, index, {}};
    for (int i=0; i<3; ++i) {
      const int j = (i+1)%3;
      const auto& start = vertices[tri.indices[i]].pos;
      const auto& end = vertices[tri.indices[j]].pos;
      const double t = SegmentParameter(p, start, end);
      pbr::V3 d;
      for (int k=0; k<3; ++k) d[k]=p[k]-start[k]-t*(end[k]-start[k]);
      const double distance = WeightDot(d, d);
      if (distance < best.distance) {
        best = {distance, index, {}};
        best.bary[i] = 1-t;
        best.bary[j] = t;
      }
    }
    return best;
  }

  void Search(size_t index, const pbr::V3& p, Hits& hits) const {
    const auto& node = nodes[index];
    if (node.bounds.Distance(p) > hits.limit) return;
    if (node.left) {
      size_t near = node.left, far = node.right;
      if (nodes[far].bounds.Distance(p) < nodes[near].bounds.Distance(p)) std::swap(near, far);
      Search(near, p, hits);
      Search(far, p, hits);
      return;
    }
    for (size_t i=node.begin; i<node.end; ++i) {
      if (triangles[i].bounds.Distance(p) > hits.limit) continue;
      const auto hit = Project(i, p);
      if (hit.distance <= hits.limit) hits.Add(hit);
    }
  }
};

struct WeightBone {
  pbr::V3 start, end;
  int joint, tip;
};

pbr::Weights BoneWeights(const std::vector<WeightBone>& bones, int root, const pbr::V3& p) {
  const WeightBone* best = nullptr;
  double bestDistance = HUGE_VAL, bestParameter = 0;
  for (const auto& bone : bones) {
    const double t = SegmentParameter(p, bone.start, bone.end);
    pbr::V3 d;
    for (int k=0; k<3; ++k) d[k]=p[k]-bone.start[k]-t*(bone.end[k]-bone.start[k]);
    const double distance = WeightDot(d, d);
    if (distance < bestDistance) {
      best = &bone;
      bestDistance = distance;
      bestParameter = t;
    }
  }
  if (!best) return {{root, 1}};
  if (best->joint == best->tip) return {{best->joint, 1}};
  const double t = std::clamp((bestParameter-.55)/.45, 0., 1.);
  const double blend = t*t*(3-2*t);
  return {{best->joint, 1-blend}, {best->tip, blend}};
}

std::vector<int> KeptJoints(const pbr::Model& donor, const WeightSurface& base, const pbr::Model& mesh, double reach) {
  const size_t count = donor.joints.size();
  std::vector<int> kept(count);
  for (size_t i=0; i<count; ++i) kept[i] = int(i);
  WeightSurface target;
  for (const auto& part : mesh.meshes) {
    const size_t offset = target.vertices.size();
    for (const auto& v : part.verts) target.vertices.push_back({v.pos, {{0, 1}}});
    for (const auto& tri : part.tris) target.Add({offset+size_t(tri[0]), offset+size_t(tri[1]), offset+size_t(tri[2])});
  }
  if (target.triangles.empty()) return kept;
  target.Build();
  double volume = 0;
  const auto cross = [](const pbr::V3& a, const pbr::V3& b) {
    return pbr::V3{a[1]*b[2]-a[2]*b[1], a[2]*b[0]-a[0]*b[2], a[0]*b[1]-a[1]*b[0]};
  };
  const auto middle = target.triangles[target.triangles.size()/2].center;
  const auto corner = [&](const WeightTriangle& tri, int k) { return target.vertices[tri.indices[k]].pos; };
  for (const auto& tri : target.triangles)
    volume += WeightDot(WeightDelta(corner(tri, 0), middle), cross(WeightDelta(corner(tri, 1), middle), WeightDelta(corner(tri, 2), middle)));
  const auto world = donor.world_static();
  std::vector<bool> outside(count);
  for (size_t i=0; i<count; ++i) {
    const auto p = pbr::mat_point(world[i], {0, 0, 0});
    if (!WeightFinite(p)) continue;
    const auto hits = target.Nearest(p, 0, reach*40);
    if (!hits.count) { outside[i] = true; continue; }
    if (hits.items[0].distance < reach*reach*.16) continue;
    double side = 0;
    for (size_t h=0; h<hits.count; ++h) {
      const auto& tri = target.triangles[hits.items[h].index];
      const auto n = cross(WeightDelta(corner(tri, 1), corner(tri, 0)), WeightDelta(corner(tri, 2), corner(tri, 0)));
      const double length = std::sqrt(WeightDot(n, n));
      if (length > 0) side += WeightDot(WeightDelta(p, corner(tri, 0)), n)/length;
    }
    outside[i] = side*volume > 0;
  }
  std::vector<double> area(count), covered(count);
  double total = 0;
  for (const auto& tri : base.triangles) {
    const auto& a = base.vertices[tri.indices[0]].pos;
    const auto u = WeightDelta(base.vertices[tri.indices[1]].pos, a), v = WeightDelta(base.vertices[tri.indices[2]].pos, a);
    const double uv = WeightDot(u, v), size = std::sqrt(std::max(0., WeightDot(u, u)*WeightDot(v, v)-uv*uv));
    if (!(size > 0)) continue;
    const bool near = target.Nearest(tri.center, 0, reach).count > 0;
    total += size;
    for (size_t i : tri.indices) for (const auto& [j, w] : base.vertices[i].weights) {
      area[j] += size*w/3;
      if (near && !outside[j]) covered[j] += size*w/3;
    }
  }
  std::vector<double> branchArea = area, branchCovered = covered;
  for (size_t i=0; i<count; ++i) {
    int p = donor.joints[i].parent;
    for (size_t guard=0; p >= 0 && size_t(p) < count && guard < count; p = donor.joints[p].parent, ++guard) {
      branchArea[p] += area[i];
      branchCovered[p] += covered[i];
    }
  }
  for (const double least : {.4, .1, 0.}) {
    std::vector<bool> dropped(count);
    for (size_t i=0; i<count; ++i)
      dropped[i] = donor.joints[i].parent >= 0 && branchArea[i] > 0 && branchArea[i] < .3*total && branchCovered[i] < least*branchArea[i];
    double gone = 0;
    for (size_t i=0; i<count; ++i) {
      int p = int(i), top = -1;
      for (size_t guard=0; p >= 0 && size_t(p) < count && guard < count; p = donor.joints[p].parent, ++guard)
        if (dropped[p]) top = p;
      kept[i] = top >= 0 ? donor.joints[top].parent : int(i);
      if (top >= 0) gone += area[i];
    }
    if (gone <= .45*total) break;
  }
  return kept;
}

void SmoothWeights(std::vector<std::vector<pbr::Weights>>& all, const pbr::Model& mesh, double distance) {
  std::map<pbr::V3, int> places;
  std::vector<std::vector<int>> place(mesh.meshes.size());
  std::vector<pbr::Weights> weights;
  for (size_t m=0; m<mesh.meshes.size(); ++m) for (size_t v=0; v<mesh.meshes[m].verts.size(); ++v) {
    const auto [it, fresh] = places.try_emplace(mesh.meshes[m].verts[v].pos, int(weights.size()));
    if (fresh) weights.push_back(all[m][v]);
    place[m].push_back(it->second);
  }
  std::set<std::pair<int, int>> edges;
  double length = 0;
  for (size_t m=0; m<mesh.meshes.size(); ++m) for (const auto& t : mesh.meshes[m].tris) for (int k=0; k<3; ++k) {
    const int a = place[m][t[k]], b = place[m][t[(k+1)%3]];
    if (a == b || !edges.emplace(std::min(a, b), std::max(a, b)).second) continue;
    const auto d = WeightDelta(mesh.meshes[m].verts[t[k]].pos, mesh.meshes[m].verts[t[(k+1)%3]].pos);
    length += std::sqrt(WeightDot(d, d));
  }
  if (edges.empty()) return;
  const double steps = distance/(length/double(edges.size()));
  const int rounds = std::clamp(int(std::lround(2*steps*steps)), 1, 40);
  std::vector<std::vector<int>> next(weights.size());
  for (auto [a, b] : edges) { next[a].push_back(b); next[b].push_back(a); }
  for (int round=0; round<rounds; ++round) {
    auto old = weights;
    for (size_t i=0; i<weights.size(); ++i) {
      if (next[i].empty()) continue;
      std::map<int, double> sum;
      for (auto [j, w] : old[i]) sum[j] += .5*w;
      for (int n : next[i]) for (auto [j, w] : old[n]) sum[j] += .5*w/double(next[i].size());
      weights[i].assign(sum.begin(), sum.end());
      std::erase_if(weights[i], [](const auto& w) { return w.second < 1e-4; });
    }
  }
  for (size_t m=0; m<all.size(); ++m) for (size_t v=0; v<all[m].size(); ++v) all[m][v] = weights[place[m][v]];
}

void AutoWeight(const pbr::Model& donor, pbr::Model& mesh,
                const std::map<int, std::pair<int, int>>& edits,const std::vector<SkinWeightStroke>& strokes,
                int most, int parts) {
  Require(!mesh.joints.empty() && mesh.joints.size() == donor.joints.size(), "Missing donor skeleton.");
  Require(mesh.skeleton_root >= 0 && size_t(mesh.skeleton_root) < mesh.joints.size(), "Invalid donor skeleton root.");
  const auto world = donor.world_static();
  const auto validJoint = [&](int i) { return i >= 0 && size_t(i) < world.size(); };
  const auto checkEdit = [&](int source,int target,int percent) {
    Require(validJoint(source) && validJoint(target) && source != target && percent > 0 && percent <= 100,
            "Weight correction needs two different base joints and a percentage from 1 to 100.");
  };
  for (const auto& [source, edit] : edits) {
    const auto [target, percent] = edit;
    checkEdit(source,target,percent);
  }
  std::vector<WeightBounds> brushBounds;
  for (const auto& stroke:strokes) {
    checkEdit(stroke.source,stroke.target,stroke.percent);
    Require(stroke.radius>1e-10 && stroke.radius<1e12 && !stroke.points.empty(),"Invalid brush radius.");
    WeightBounds bounds{stroke.points.front(),stroke.points.front()};
    for(const auto& p:stroke.points) {
      Require(WeightFinite(p),"Invalid brush point.");
      bounds.Add(p);
    }
    brushBounds.push_back(bounds);
  }
  WeightSurface surface;
  for (const auto& part : donor.meshes) {
    if (!validJoint(part.joint) || donor.joints[part.joint].hidden) continue;
    const size_t offset = surface.vertices.size();
    for (const auto& v : part.verts) {
      WeightVertex point{v.pos, {}};
      if (v.weights && !v.weights->empty()) {
        double sum = 0;
        for (auto [j, w] : *v.weights) {
          if (!validJoint(j) || !(w > 0) || !std::isfinite(w)) continue;
          point.weights.emplace_back(j, w);
          sum += w;
        }
        if (sum > 0 && std::isfinite(sum)) {
          for (auto& pair : point.weights) pair.second /= sum;
        } else {
          point.weights.clear();
        }
      } else {
        point.pos = pbr::mat_point(world[part.joint], point.pos);
        point.weights.emplace_back(part.joint, 1);
      }
      surface.vertices.push_back(std::move(point));
    }
    for (const auto& tri : part.tris) {
      if (std::any_of(tri.begin(), tri.end(), [&](int i) { return i < 0 || size_t(i) >= part.verts.size(); })) continue;
      surface.Add({offset+size_t(tri[0]), offset+size_t(tri[1]), offset+size_t(tri[2])});
    }
  }

  const double extent = std::max(surface.Build(), 1e-6);
  const double radius = .025*extent;
  const double fullSurface = .08*extent, maxSurface = .16*extent;
  const auto kept = KeptJoints(donor, surface, mesh, .05*extent);
  std::vector<WeightBone> bones;
  std::vector<bool> hasSegment(world.size());
  const auto origin = [&](int j) { return pbr::mat_point(world[j], {0, 0, 0}); };
  for (size_t i=0; i<world.size(); ++i) {
    const int parent = donor.joints[i].parent;
    if (kept[i] != int(i)) continue;
    if (!validJoint(parent) || donor.joints[i].hidden || donor.joints[parent].hidden) continue;
    const auto a = origin(parent), b = origin(int(i));
    const auto d = WeightDelta(a, b);
    if (WeightFinite(a) && WeightFinite(b) && WeightDot(d, d) > 1e-16*extent*extent) {
      bones.push_back({a, b, parent, int(i)});
      hasSegment[parent] = hasSegment[i] = true;
    }
  }
  for (size_t i=0; i<world.size(); ++i) {
    if (hasSegment[i] || kept[i] != int(i) || donor.joints[i].hidden) continue;
    const auto pos = origin(int(i));
    const int parent = donor.joints[i].parent;
    if (WeightFinite(pos) && (!validJoint(parent) || pos != origin(parent))) {
      bones.push_back({pos, pos, int(i), int(i)});
    }
  }

  std::vector<bool> bound(world.size());
  std::vector<double> totals(world.size());
  pbr::Weights weights, generated;
  const auto collect = [&] {
    for (auto& [j, w] : weights) {
      w = totals[j];
      totals[j] = 0;
    }
    std::sort(weights.begin(), weights.end(), [](const auto& a, const auto& b) {
      return a.second != b.second ? a.second > b.second : a.first < b.first;
    });
    if (weights.size() > 4) weights.resize(4);
    while (!weights.empty() && weights.back().second < 1e-5) weights.pop_back();
  };
  std::vector<std::vector<pbr::Weights>> assigned(mesh.meshes.size());
  for (size_t m=0; m<mesh.meshes.size(); ++m) for (const auto& v : mesh.meshes[m].verts) {
    Require(WeightFinite(v.pos), "Invalid position for auto-rigging.");
    const auto hits = surface.Nearest(v.pos, radius, maxSurface);
    weights.clear();
    const auto accumulate = [&](int j, double w) {
      if (w <= 0) return;
      if (totals[j] == 0) weights.emplace_back(j, 0);
      totals[j] += w;
    };
    double surfaceMix = 0;
    if (hits.count && hits.items[0].distance < maxSurface*maxSurface) {
      const auto& nearest = hits.items[0];
      const double distance = std::sqrt(nearest.distance);
      const double t = std::clamp((maxSurface-distance)/(maxSurface-fullSurface), 0., 1.);
      surfaceMix = t*t*(3-2*t);
      const auto& anchor = surface.triangles[nearest.index];
      const auto related = [&](const WeightHit& hit) {
        const auto& tri = surface.triangles[hit.index];
        for (size_t a : anchor.indices) for (size_t b : tri.indices) {
          for (const auto& aw : surface.vertices[a].weights) for (const auto& bw : surface.vertices[b].weights) {
            if (aw.first == bw.first || donor.joints[aw.first].parent == bw.first ||
                donor.joints[bw.first].parent == aw.first) return true;
          }
        }
        return false;
      };
      double totalMix = 0;
      for (size_t h=0; h<hits.count; ++h) {
        const auto& hit = hits.items[h];
        if (h && !related(hit)) continue;
        const double relative = (std::sqrt(hit.distance)-distance)/radius;
        const double kernel = std::max(0., 1-relative);
        const double influence = kernel*kernel*kernel*kernel;
        const auto& tri = surface.triangles[hit.index];
        for (int k=0; k<3; ++k) {
          for (auto [j, w] : surface.vertices[tri.indices[k]].weights)
            accumulate(kept[j], w*hit.bary[k]*influence);
        }
        totalMix += influence;
      }
      for (const auto& pair : weights) totals[pair.first] *= surfaceMix/totalMix;
    }
    if (surfaceMix < 1) {
      for (auto [j, w] : BoneWeights(bones, mesh.skeleton_root, v.pos))
        accumulate(j, w*(1-surfaceMix));
    }
    collect();
    assigned[m].push_back(weights);
  }
  SmoothWeights(assigned, mesh, .03*extent);
  for (size_t m=0; m<mesh.meshes.size(); ++m) for (size_t n=0; n<mesh.meshes[m].verts.size(); ++n) {
    auto& v = mesh.meshes[m].verts[n];
    weights.clear();
    const auto accumulate = [&](int j, double w) {
      if (w <= 0) return;
      if (totals[j] == 0) weights.emplace_back(j, 0);
      totals[j] += w;
    };
    for (auto [j, w] : assigned[m][n]) accumulate(j, w);
    collect();
    if (weights.size() > size_t(most)) weights.resize(size_t(most));
    double whole = 0;
    for (const auto& pair : weights) whole += pair.second;
    int left = parts;
    for (size_t i=weights.size(); i-- > 1;) {
      const int part = int(std::lround(weights[i].second/whole*parts));
      weights[i].second = part;
      left -= part;
    }
    weights[0].second = left;
    std::erase_if(weights, [](const auto& pair) { return pair.second < .5; });
    for (auto& pair : weights) pair.second /= parts;
    if (!edits.empty()) {
      generated.swap(weights);
      weights.clear();
      for (auto [j, w] : generated) {
        const auto edit = edits.find(j);
        if (edit != edits.end()) {
          const auto [target, percent] = edit->second;
          const double move = w * percent / 100;
          accumulate(target, move);
          w -= move;
        }
        accumulate(j, w);
      }
      collect();
    }
    for(size_t i=0;i<strokes.size();++i) {
      const auto& stroke=strokes[i];
      const double radiusSquared=stroke.radius*stroke.radius;
      if(brushBounds[i].Distance(v.pos)>=radiusSquared) continue;
      const auto source=std::find_if(weights.begin(),weights.end(),[&](const auto& w){return w.first==stroke.source;});
      if(source==weights.end()) continue;
      double distanceSquared=radiusSquared;
      for(const auto& point:stroke.points) {
        const auto delta=WeightDelta(point,v.pos);
        distanceSquared=std::min(distanceSquared,WeightDot(delta,delta));
      }
      if(distanceSquared>=radiusSquared) continue;
      const double falloff=1-std::sqrt(distanceSquared)/stroke.radius;
      const double moved=source->second*stroke.percent*.01*falloff*falloff*(3-2*falloff);
      generated.swap(weights);
      weights.clear();
      for(auto [joint,w]:generated) accumulate(joint,w-(joint==stroke.source?moved:0));
      accumulate(stroke.target,moved);
      collect();
    }
    Require(!weights.empty(), "Could not assign skin weights.");
    double sum = 0;
    for (auto [j, w] : weights) sum += w;
    for (auto& [j, w] : weights) {
      w /= sum;
      if (bound[j]) continue;
      const auto inv = pbr::mat_inv(world[j]);
      Require(std::all_of(inv.begin(), inv.end(), [](double x) { return std::isfinite(x); }),
              "Invalid donor inverse bind transform.");
      mesh.joints[j].inv_bind = std::vector<double>(inv.begin(), inv.end());
      bound[j] = true;
    }
    v.weights = weights;
  }
}
