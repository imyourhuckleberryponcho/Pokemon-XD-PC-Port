extern "C" {
uint8_t peopleIsBlock();
void* peopleBiosGetPeopleWork(uint32_t,uint32_t);
void* peopleBiosGetModelPtr(void*);
void GSmodelGetPosition(void*,xd::storytrack::Vec*);
void GSmodelSetPosition(void*,xd::storytrack::Vec*);
uint32_t GSmodelGetMaxAnimIndex(void*);
void GSmodelGetAnimIndex(void*,uint32_t*,uint32_t*);
void GSmodelSetAnimIndex(void*,uint32_t);
float GSmodelGetAnimFrame(void*);
void GSmodelSetAnimFrame(void*,float);
float GSmodelGetAnimFrameCount(void*,uint32_t);
void* GScameraGetActiveCamera();
float (*GScameraGetMatrixPtr(void*))[4];
}

Value StoryScene(const std::string& mod,const std::vector<Value>& args,std::string&) {
  using namespace xd::storytrack;
  auto refuse=[&](const char* reason) {
    std::fprintf(stderr,"[scene %s] refused: %s\n",mod.c_str(),reason);
    return Value::Bool(false);
  };
  if(!InStory() || running || fightIsFight() || args.size()!=1) return refuse("requires an idle story call");
  auto& spec=args[0];
  auto integer=[](const Value* v,int fallback)->int {
    return v && v->kind==Value::Kind::Int && v->integer>=-100000 && v->integer<=100000?int(v->integer):fallback;
  };
  const int floor=integer(Field(spec,"floor"),-1);
  if(floor<0 || floor!=GSfloorGetCurrent()) return refuse("wrong floor");
  Track camera,path;
  auto read=[&](const char* name,Track& t,bool view) {
    auto* list=Field(spec,name);
    if(!list) return true;
    if(list->kind!=Value::Kind::List || list->fieldValues.empty() || list->fieldValues.size()>64) return false;
    for(auto& row:list->fieldValues) {
      auto& a=row.fieldValues;
      if(row.kind!=Value::Kind::List || a.size()!=(view?8:6)) return false;
      int n[8]{};
      for(size_t i=0;i<a.size();i++) if((n[i]=integer(&a[i],100001))==100001) return false;
      if(n[4]!=0 && n[4]!=1) return false;
      Key k;
      k.tick=n[0];k.pos={float(n[1]),float(n[2]),float(n[3])};k.ease=n[4]!=0;
      if(view) k.target={float(n[5]),float(n[6]),float(n[7])};
      else k.clip=n[5];
      t.push_back(k);
    }
    return Valid(t,view);
  };
  if(!read("camera",camera,true) || !read("path",path,false) || (camera.empty() && path.empty())) return refuse("invalid track");
  std::string name;
  if (!path.empty() && (!Text(spec,"actor",name,65) || name.empty() || name.size()>64)) return refuse("missing decorative person");
  auto actor=[&]()->void* {
    auto it=people.find({mod,unsigned(floor),name});
    if(it==people.end()) return nullptr;
    auto* work=peopleBiosGetPeopleWork(it->second.group,it->second.id);
    return work?peopleBiosGetModelPtr(work):nullptr;
  };
  Vec home;
  uint32_t idle=0;
  float frame=0;
  if(!path.empty()) {
    auto* m=actor();
    if(!m) return refuse("missing decorative person");
    uint32_t count=GSmodelGetMaxAnimIndex(m);
    for(auto& k:path) if(k.clip<0 || uint32_t(k.clip)>=count) return refuse("missing motion");
    GSmodelGetPosition(m,&home);
    GSmodelGetAnimIndex(m,&idle,nullptr);
    if(idle>=count) return refuse("no idle motion");
    frame=GSmodelGetAnimFrame(m);
  }
  int last=std::max(camera.empty()?0:camera.back().tick,path.empty()?0:path.back().tick);
  if(!camera.empty()) {
    auto* cam=GScameraGetActiveCamera();
    if(!cam) return refuse("missing camera");
    if(auto* back=Field(spec,"return_ticks")) {
      int duration=integer(back,-1);
      if(duration<1 || duration>600) return refuse("return duration");
      auto* v=GScameraGetMatrixPtr(cam);
      Key end;
      end.tick=last+duration;end.ease=true;
      for(int i=0;i<3;i++) end.pos=end.pos-Vec{v[i][0],v[i][1],v[i][2]}*v[i][3];
      end.target=end.pos-Vec{v[2][0],v[2][1],v[2][2]}*100.f;
      if(last>camera.back().tick) {auto hold=camera.back();hold.tick=last;camera.push_back(hold);}
      camera.push_back(end);
      if(!Valid(camera,true)) return refuse("unsafe return");
      last=end.tick;
    }
  }
  const unsigned serial=roomSerial;
  bool acquired=!peopleIsBlock();
  if(acquired) peopleBlock();
  running=true;acquiredBlock=acquired;activeFloor=floor;
  uint16_t held=PortInput_DeliveredButtons(0);
  uint32_t flip=PortVI_GetFlipCount();
  const bool trace=std::getenv("XD_STORY_SCENE_LOG")!=nullptr;
  bool skipped=false,done=false;
  int clip=-1;
  std::fprintf(stderr,"[scene %s] floor %d start, %d ticks, acquired %d\n",mod.c_str(),floor,last,int(acquired));
  for(int tick=0;tick<=last;tick++) {
    if(serial!=roomSerial || floor!=GSfloorGetCurrent() || fightIsFight() || !InStory()) break;
    auto now=PortInput_DeliveredButtons(0);
    if((now & ~held) & (kB|kStart)) {
      if(trace) std::fprintf(stderr,"[scene %s] skip tick %d\n",mod.c_str(),tick);
      tick=last;skipped=true;
    }
    held=now;
    if(!camera.empty()) {
      if(!GScameraGetActiveCamera()) break;
      Matrix(Sample(camera,tick),shot.view);
      shot.floor=floor;shot.active=true;
    }
    if(!path.empty()) {
      auto k=Sample(path,tick);
      auto* m=actor();
      if(!m || uint32_t(k.clip)>=GSmodelGetMaxAnimIndex(m)) break;
      if(k.clip!=clip) {GSmodelSetAnimIndex(m,k.clip);clip=k.clip;}
      float frames=GSmodelGetAnimFrameCount(m,clip);
      if(frames>0) GSmodelSetAnimFrame(m,std::fmod(float(tick-k.tick),frames));
      GSmodelSetPosition(m,&k.pos);
    }
    do {GSthreadSwitch();} while(PortVI_GetFlipCount()==flip && serial==roomSerial);
    flip=PortVI_GetFlipCount();
    if(tick==last) done=true;
  }
  if(serial!=roomSerial) return Value::Bool(false);
  shot={};
  const bool same=floor==GSfloorGetCurrent();
  done=done && same && !fightIsFight() && InStory();
  if(same && !fightIsFight() && !path.empty()) {
    auto* m=actor();
    if(!m || idle>=GSmodelGetMaxAnimIndex(m)) done=false;
    else {
      GSmodelSetAnimIndex(m,idle);GSmodelSetAnimFrame(m,frame);
      GSmodelSetPosition(m,done?&path.back().pos:&home);
    }
  }
  if(same && acquired) peopleUnblock();
  running=false;acquiredBlock=false;activeFloor=-1;
  if(trace && done && !path.empty()) {
    Vec position;
    if(auto* model=actor()) {
      GSmodelGetPosition(model,&position);
      std::fprintf(stderr,"[scene %s] restored active=%d blocked=%d pose=%.0f,%.0f,%.0f\n",
                   mod.c_str(),int(shot.active),int(peopleIsBlock()),position.x,position.y,position.z);
    }
  }
  std::fprintf(stderr,"[scene %s] %s\n",mod.c_str(),!done?"cancelled":skipped?"skipped":"finished");
  return Value::Bool(done);
}
