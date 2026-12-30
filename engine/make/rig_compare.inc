static std::array<double,18> RigProfile(const pbr::Model& model) {
  auto world=model.world_static();
  std::vector<pbr::V3> points;
  double bottom=1e30,top=-1e30;
  for(const auto& mesh:model.meshes) {
    if(model.joints.at(mesh.joint).hidden) continue;
    for(const auto& v:mesh.verts) {
      auto point=v.weights && !v.weights->empty()?v.pos:pbr::mat_point(world.at(mesh.joint),v.pos);
      for(auto x:point) if(!(std::abs(x)<1e12)) throw std::runtime_error("Invalid body dimensions.");
      bottom=std::min(bottom,point[1]);
      top=std::max(top,point[1]);
      points.push_back(point);
    }
  }
  if(top-bottom<1e-7) throw std::runtime_error("Cannot measure model height.");
  std::array<double,18> profile{};
  for(int band=0;band<9;++band) {
    double left=1e30,right=-1e30,front=1e30,back=-1e30;
    for(const auto& p:points) {
      if(band && std::abs((p[1]-bottom)/(top-bottom)-(band-.5)/8.)>.12) continue;
      left=std::min(left,p[0]); right=std::max(right,p[0]);
      front=std::min(front,p[2]); back=std::max(back,p[2]);
    }
    if(right>=left) {
      profile[band*2]=(right-left)/(top-bottom);
      profile[band*2+1]=(back-front)/(top-bottom);
    }
  }
  return profile;
}

static int RankBases(const std::string& disc,const fs::path& work) {
  auto shape=RigProfile(pbr::hsd_read_pkx(Read(work/"preview.pkx")).model);
  OpenDisc(disc);
  std::vector<std::string> files;
  PortDisc_ListFiles([](const char* path,uint32_t,void* data){
    if(Archive(path)) static_cast<std::vector<std::string>*>(data)->emplace_back(path);
  },&files);
  std::vector<std::pair<double,std::string>> ranked;
  for(auto& name:files) {
    try {
      if(name.find('_',4)!=std::string::npos) continue;
      auto donor=pbr::hsd_read_pkx(DiscBase(name));
      unsigned roles=0;
      for(size_t s=0;s<donor.pkx.sections.size() && s<32;++s)
        for(auto [kind,id]:donor.pkx.section_motions(s))
          if(kind && id>=0 && size_t(id)<donor.model.animations.size()) roles|=1u<<s;
      if(!(roles&1) || !(roles&0xbc) || !(roles&(1u<<10))) continue;
      auto other=RigProfile(donor.model);
      double distance=0;
      for(size_t i=0;i<shape.size();++i) {
        auto delta=std::log((.15+shape[i])/(.15+other[i]));
        distance+=delta*delta*(i<2?5.:1.);
      }
      ranked.emplace_back(distance,name);
    } catch(const std::exception&) { }
  }
  if(ranked.empty()) throw std::runtime_error("No animated bases found on this disc.");
  std::sort(ranked.begin(),ranked.end());
  std::ofstream out(work/"matches.txt");
  for(size_t i=0;i<std::min<size_t>(6,ranked.size());++i) out<<ranked[i].second<<'\n';
  out.close();
  if(!out) throw std::runtime_error("Cannot write base suggestions.");
  return 0;
}

static int CompareMotions(const fs::path& work) {
  auto parsed=pbr::hsd_read_pkx(Read(work/"preview.pkx"),true,true);
  auto& model=parsed.model;
  std::erase_if(model.meshes,[&](const pbr::Mesh& m){return model.joints.at(m.joint).hidden;});
  std::ofstream index(work/"comparison.txt");
  const unsigned masks[]={1,0xbc,0x7002,1<<10};
  for(int i=0;i<4;++i) {
    int slot=-1;
    for(size_t section=0;section<parsed.pkx.sections.size() && section<32 && slot<0;++section)
      if(masks[i]&(1u<<section)) for(auto [kind,id]:parsed.pkx.section_motions(section))
        if(kind && id>=0 && size_t(id)<model.animations.size()) {slot=id;break;}
    index<<slot<<'\n';
    if(slot<0) continue;
    auto folder=work/("compare"+std::to_string(i));
    fs::create_directories(folder);
    Sheet(folder/"sheet.png",model,slot,parsed.pkx,false);
  }
  index.close();
  if(!index) throw std::runtime_error("Cannot save motion comparison.");
  return 0;
}
