static bool EditorSoftwareVulkan() {
#ifdef __linux__
  static const bool software = [] {
    const char* gpu = std::getenv("XD_GPU_BACKEND");
    return gpu && std::string(gpu) == "vulkan_cpu";
  }();
  return software;
#else
  return false;
#endif
}

static uint64_t LiveTimeoutMs(bool receivedFrame) {
  if (receivedFrame) return 15000;
  return EditorSoftwareVulkan() ? 360000 : 120000;
}

#if !defined(_WIN32) && !defined(__ANDROID__)
static void LiveEnvironment(std::vector<std::string>& env,const fs::path& root,bool model) {
  env.insert(env.end(),{"HOME="+Utf8(root),"XDG_DATA_HOME="+Utf8(root),"XDG_CONFIG_HOME="+Utf8(root),
    "XDG_CACHE_HOME="+Utf8(root/"cache"),"SDL_WINDOW_ACTIVATE_WHEN_SHOWN=0","SDL_AUDIO_DRIVER=dummy",
    "XD_PARENT_PID="+std::to_string(getpid()),model?"XD_CAPTURE_WINDOW=640x480":"XD_CAPTURE_WINDOW=960x720"});
#ifdef __linux__
  env.push_back("XD_WINDOW_HIDDEN=1");
  if(EditorSoftwareVulkan())
    env.push_back("XD_GPU_BACKEND=vulkan_cpu");
#endif
}
#endif

static studio::Json LiveModel(int type,const studio::Json* row) {
  if(row) if(auto* p=row->find(type?"model":"look")) {
    if(type && p->kind==studio::Json::Int && p->i>=0 && p->i<=65534) return *p;
    if(!type && p->kind==studio::Json::Str) return *p;
  }
  return type?studio::Json(205):studio::Json("chest");
}

void App::StartTrial(bool battle,bool capture,std::string position,bool live) {
  testRequest_.clear();
  const bool encounter = battle && position == "encounter";
  const bool speciesBattle = battle && (position == "species" || encounter);
  if (speciesBattle) position.clear();
  if(trial_ || !game_.editorScenario || DiscPath().empty() ||
     (battle && !speciesBattle && (!modelEdit_.valid || modelEdit_.process || !modelEdit_.swaps.empty() ||
        std::any_of(modelEdit_.donors.begin(),modelEdit_.donors.end(),[](auto& p){return !p.empty();})))) return;
  auto& s=studio_;
  auto& status=speciesBattle?species_.message:battle?modelEdit_.message:s.status;
  try {
    const auto root=fs::canonical(game_.settingsFolder)/("trial_"+std::to_string(SDL_GetPerformanceCounter()));
    if(!fs::create_directory(root)) throw std::runtime_error("trial");
    trialRoot_=root;
    auto write=[](const fs::path& file,const std::string& text) {
      fs::create_directories(file.parent_path());
      std::ofstream out(file,std::ios::binary);
      out.exceptions(std::ios::failbit|std::ios::badbit);
      out<<text;
      out.close();
    };
    fs::create_directory(root/"card");
    write(root/"settings.ini","format = 1\npreset = original\n");
    std::string id;
    std::string channel;
    if(live) {
      channel="Local\\RoomView_"+std::to_string(SDL_GetPerformanceCounter());
      if(!live_.open(channel,true)) throw std::runtime_error("room view channel");
      liveRoom_=s.loaded;liveFloor_=s.timeline.floor;liveHeartbeat_=SDL_GetTicks();
      liveFrame_=0;liveRestart_=0;
      if(design_.active) {
        id=design_.room.name;liveFloor_=4002;
        if(!design_.Save(root/"mods",true,true)) throw std::runtime_error("design preview");
      } else {
      id="editor_view";
      auto dest=root/"mods"/id;
      auto manifest=studio::Json::object();
      manifest.set("id",id);manifest.set("name","Room Builder");manifest.set("game",game_.textureGameId);
      manifest.set("version","1.0");manifest.set("applies","place");
      write(dest/"mod.json",manifest.dump());
      auto rows=studio::Json::object();
      for(int type=0;type<2;++type) {
        auto kind=type?"people":"chests";
        auto& models=liveModels_[type];models.clear();
        auto* src=s.data.find(kind);
        auto& list=rows.set(kind,studio::Json::array());
        int n=src?int(src->a.size()):0;
        for(int i=0;i<std::min(48,n+(type?2:4));++i) {
          auto row=studio::Json::object();
          auto name=std::string(type?"preview_person_":"preview_chest_")+std::to_string(i);
          row.set("name",name);row.set("x",0);row.set("y",0);row.set("z",0);
          auto model=LiveModel(type,i<n?&src->a[i]:nullptr);
          models.push_back(model.dump());
          if(type) {row.set("model",model);row.set("behavior","stand");}
          else {row.set("look",model);row.set("item","SUPER POTION");row.set("flag",name+"_open");}
          list.push(row);
        }
      }
      if(!studio::Identifier(s.loaded) || !studio::DeclareFlags(dest,rows)) throw std::runtime_error("room");
      write(dest/"objects"/(s.loaded+".json"),rows.dump(2));
      }
    } else if(battle) {
      id="editor_trial";
      if (!speciesBattle) {
        auto dest=root/"mods"/id/"models";
        fs::create_directories(dest);
        fs::copy_file(modelEdit_.work/"preview.pkx",dest/"preview.pkx");
      }
    } else if(design_.active) {
      id=design_.room.name;
      if(!design_.Save(root/"mods",true)) throw std::runtime_error("design");
    } else if(!s.mod.empty()) {
      for(auto& f:found_) if(f.folder==s.mod) id=f.manifest.id;
      if(id.empty() || id.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-.")!=std::string::npos ||
         id=="." || id==".." || !studio::Identifier(s.loaded)) throw std::runtime_error("project");
      const auto src=fs::canonical(s.mod),dest=root/"mods"/PathOf(id);
      if(src.parent_path()!=fs::canonical(game_.modsFolder)) throw std::runtime_error("folder");
      for(auto& file:fs::recursive_directory_iterator(src)) {
        auto path=file.path();
        if(file.is_symlink() || fs::canonical(path)!=path) throw std::runtime_error("linked file");
        auto target=dest/path.lexically_relative(src);
        if(file.is_directory()) fs::create_directories(target);
        else if(file.is_regular_file()) {
          fs::create_directories(target.parent_path());
          fs::copy_file(path,target);
        }
      }
      if(!studio::DeclareFlags(dest,s.data)) throw std::runtime_error("flags");
      write(dest/"objects"/(s.loaded+".json"),s.data.dump(2));
      if(s.changed) {
        if(!studio::Identifier(s.filename)) throw std::runtime_error("script");
        write(dest/"scripts"/(s.filename+".luau"),s.code);
      }
    }
    if(!id.empty()) write(root/"mods.ini","[profile default]\n"+id+" = on\n");
    sys::StartRequest r;
    r.program=game_.program;r.arguments={DiscPath()};r.folder=r.program.parent_path();
    r.outputFile=root/"game.log";r.killTree=true;r.toFront=!capture && !live;r.ownEnvironment=true;
    r.environmentWithout={"XD_","APPDATA=","LOCALAPPDATA="};
    auto& env=r.environmentAdd;
    env=game_.editorScenario(root,battle,!battle && design_.active?4002:s.timeline.floor);
    trialSpotRow_.clear();
    trialSpotSuffix_.clear();
    trialSpotPatch_.clear();
    trialSpeciesId_=0;
    bool trialUsesCurrentSpecies=speciesBattle;
    if (speciesBattle) {
      std::string actions;
      if(encounter) {
        auto& rows=species_.encounters;
        auto row=std::find_if(rows.begin(),rows.end(),[&](const auto& e){
          return species_.testSpot<0 || (e.spot==species_.testSpot && e.slot==species_.testSlot && e.group==species_.testGroup);
        });
        if(row==rows.end()) throw std::runtime_error(Tr("Choose a Poké Spot encounter first."));
        trialSpeciesId_=WriteSpeciesEncounterTrial(root / "mods" / id, *row);
        trialUsesCurrentSpecies=row->species.empty() && row->group.empty();
        env.push_back("XD_EDITOR_SPOT=1");
        const auto index=std::to_string(row->spot)+" "+std::to_string(row->slot);
        actions="XD_DEV_ACTIONS=6600:editorspot "+index;
        trialMinLevel_=row->minimum;
        trialMaxLevel_=row->maximum;
        trialSpotRow_="[editor spot] "+index+" species ";
        if (row->group.empty()) {
          trialSpotRow_+=std::to_string(trialSpeciesId_)+" levels "+std::to_string(row->minimum)+"-"+
            std::to_string(row->maximum)+" chance "+std::to_string(row->chance)+" rate "+std::to_string(row->baitRate);
        } else {
          actions+=" "+row->group;
          trialSpotSuffix_=" rate "+std::to_string(row->baitRate)+" group "+row->group;
          trialSpotPatch_="[spot encounters] esabapokemondata_E"+std::to_string(row->spot+1)+" "+row->group+
            " #"+std::to_string(row->slot)+" species ";
          env.push_back("XD_EDITOR_EXTRA_ASSETS="+Utf8(game_.settingsFolder / "extra_assets"));
          const bool gen57 = std::any_of(species_.spotPacks.begin(), species_.spotPacks.end(),
                                        [](const auto& pack) { return pack.id != "gen4"; });
          env.push_back(gen57 ? "XD_CHALLENGES=gen4_pokemon,gen4_spots,gen57_pokemon" :
                                "XD_CHALLENGES=gen4_pokemon,gen4_spots");
          env.push_back("XD_SPOTS_MAXGEN=7");
        }
      } else {
        WriteSpeciesProject(root / "mods" / id, true);
        trialSpeciesId_=species_.editNumber>0?species_.editNumber:415;
        int level=species_.moves.empty()?20:100;
        for (const auto& move : species_.moves) level=std::min(level,move.level);
        actions="XD_DEV_ACTIONS=6430:partyset 1 "+std::to_string(trialSpeciesId_)+" "+std::to_string(std::max(20,level))+",6600:battle 216";
      }
      for(auto& variable:env) if(variable.starts_with("XD_DEV_ACTIONS=")) variable=actions;
    }
    env.insert(env.end(),{"APPDATA="+Utf8(root),"LOCALAPPDATA="+Utf8(root),"XD_SETTINGS_DIR="+Utf8(root),
      "XD_CARD_DIR="+Utf8(root/"card"),"XD_CACHE_DIR="+Utf8(root/"cache"),"XD_RECORD=0",
      "XD_EDITOR_START="+(position.empty()?"entrance":position),"XD_POOL_LIMIT=6"});
    if(capture) env.push_back("XD_TURBO=16");
#if !defined(_WIN32) && !defined(__ANDROID__)
    if(live) LiveEnvironment(env,root,false);
    else if(EditorSoftwareVulkan()) env.push_back("XD_GPU_BACKEND=vulkan_cpu");
#endif
    if(live && design_.active) {
      env.push_back("XD_EDITOR_DESIGN=1");
      if(!script_.empty()) env.push_back("XD_EDITOR_TRACE=1");
    }
    if(live) env.insert(env.end(),{"XD_EDITOR_VIEW="+channel,"XD_WINDOW_OFFSCREEN=1","XD_MUTE=1","XD_NO_MESSAGE_BOXES=1"});
    else if(capture || !script_.empty()) {
      if(battle && !script_.empty()) {
        env.push_back("XD_CAPTURE_WINDOW=960x720");
        env.push_back("XD_SHOT_FRAMES=6300,7700,7730,7750,7780,7810,8200,8400");
      } else env.push_back(battle?"XD_SHOT_FRAMES=7750,8400":"XD_SHOT_FRAMES=6700");
      env.insert(env.end(),{"XD_WINDOW_OFFSCREEN=1","XD_MUTE=1","XD_NO_MESSAGE_BOXES=1",
          "XD_SHOT_DIR="+Utf8(root),"XD_SHOT_EXIT=1"});
    }
    std::string error;
    trial_=sys::StartProgram(r,error);
    if(!trial_) throw std::runtime_error(error);
    trialBattle_=battle;trialSpecies_=speciesBattle;capture_=capture;
    trialAttached_=trialUsesCurrentSpecies && (species_.useConversion ||
        (!species_.removeModel && species_.existingModel.ends_with(".pkx")));
    if(capture) {captureRoom_=s.loaded;showGame_=false;if(gameView_) SDL_DestroyTexture(gameView_);gameView_=nullptr;}
    status=Tr("Starting game with a temporary card...");
    Log("Editor trial "+Utf8(root));
  } catch(const std::exception& ex) {
    if(live) {live_.close();liveEnabled_=false;}
    status=speciesBattle?ex.what():Tr("Could not start test.");Log(ex.what());
  }
}

void App::PollTrial() {
  if(!trial_ || !sys::Ended(trial_,0)) return;
  if(live_.data) {liveFrame_=0;liveEnabled_=false;StopLive();studio_.status=std::string(Tr("Test failed."))+" "+Utf8(trialRoot_/"game.log");return;}
  bool ok=sys::ExitCode(trial_)==0;
  if(ok) {
    std::ifstream log(trialRoot_/"game.log");
    bool arrived=false,started=false,partySpecies=false,registered=false,loadedModel=false;
    const bool wild=!trialSpotRow_.empty();
    const bool pack=!trialSpotSuffix_.empty();
    int wildSpecies=trialSpeciesId_, patchedSpecies=0;
    const auto party="[devmenu] partyset: party slot 1 is species "+std::to_string(trialSpeciesId_)+" ";
    for(std::string text;std::getline(log,text);) {
      if(text.find("[warp] game frame")!=std::string::npos && text.find("arrived on floor")!=std::string::npos) arrived=true;
      if(text.find("[dev menu] done: battle ")!=std::string::npos) started=true;
      if(text.find("[mods] added: pokemon_data ")!=std::string::npos &&
         text.find("= species #415 (from the mod editor_trial")!=std::string::npos) registered=true;
      if(text.find("game reads pkx_m5001.fsys from a mod")!=std::string::npos) loadedModel=true;
      if((pack || trialSpeciesId_!=415) && text.find("[mods] Mods on: editor_trial ")!=std::string::npos) registered=true;
      if(!wild && text.find(party)!=std::string::npos) partySpecies=true;
      if(wild) {
        if(!pack && text==trialSpotRow_) partySpecies=true;
        if(pack && text.starts_with(trialSpotPatch_))
          std::sscanf(text.c_str()+trialSpotPatch_.size(),"%d",&patchedSpecies);
        if(pack && patchedSpecies>0 && text.starts_with(trialSpotRow_) && text.ends_with(trialSpotSuffix_)) {
          int id=0,low=0,high=0;
          if(std::sscanf(text.c_str()+trialSpotRow_.size(),"%d levels %d-%d",&id,&low,&high)==3 &&
             id==patchedSpecies && (trialSpeciesId_==0 || id==trialSpeciesId_) && low==trialMinLevel_ && high==trialMaxLevel_) {
            wildSpecies=id;
            partySpecies=true;
          }
        }
        int id=0,level=0;
        if(std::sscanf(text.c_str(),"[editor wild] species %d level %d",&id,&level)==2)
          started=id==wildSpecies && level>=trialMinLevel_ && level<=trialMaxLevel_;
      }
    }
    ok=arrived && (!trialBattle_ || started) && (!trialSpecies_ || (partySpecies && registered && (!trialAttached_ || loadedModel)));
  }
  sys::Close(trial_);trial_=nullptr;
  if(capture_ && ok && studio_.loaded==captureRoom_) {
    auto img=LoadPng(trialRoot_/"f6700.png");
    if(gameView_) SDL_DestroyTexture(gameView_);
    gameView_=img.Empty()?nullptr:MakeTexture(renderer_,img);
    ok=showGame_=gameView_!=nullptr;
    if(ok) gameAspect_=float(img.width)/img.height;
  }
  auto& status=trialSpecies_?species_.message:trialBattle_?modelEdit_.message:studio_.status;
  status=ok?Tr("Test finished."):Tr("Test failed.");
  if(!ok) status+=" "+Utf8(trialRoot_/"game.log");
  if(trialSpecies_) Log("species: " + status);
  if(script_.empty()) {
    std::error_code ec;
    for(auto name:{"mods","card","cache"}) fs::remove_all(trialRoot_/name,ec);
    if(ok) fs::remove_all(trialRoot_,ec);
  }
}

void App::StopLive() {
  if(!live_.data) return;
  if(trial_) {
    if(!sys::Ended(trial_,0)) sys::Stop(trial_);
    sys::Close(trial_);trial_=nullptr;
  }
  bool completed=liveFrame_!=0;
  live_.close();
  if(liveImage_) SDL_DestroyTexture(liveImage_);
  liveImage_=nullptr;liveFrame_=0;liveRestart_=0;livePayload_={};
  studio_.render=true;
  std::error_code ec;
  if(script_.empty() && trialRoot_.filename().string().find("trial_")==0 &&
     trialRoot_.parent_path()==fs::canonical(game_.settingsFolder,ec) && !ec) {
    if(completed) fs::remove_all(trialRoot_,ec);
    else for(auto name:{"mods","cache","card"}) fs::remove_all(trialRoot_/name,ec);
  }
}

void App::UpdateLive() {
  auto& s=studio_;
  if(live_.data && (!liveEnabled_ || s.loaded!=liveRoom_ || s.timeline.floor!=liveFloor_)) StopLive();
  if(!liveEnabled_ || s.loaded.empty() || !game_.editorScenario || DiscPath().empty() ||
     s.timeline.floor<-1 || s.timeline.floor>65535) return;
  if(!trial_) {
    auto p=s.room.view.center;
    std::string position;
    if(s.room.Ground(p)) position=std::to_string(p.x)+","+std::to_string(p.y)+","+std::to_string(p.z);
    StartTrial(false,false,position,true);
  }
  if(!live_.data) return;
  int floor=live_.data->resolvedFloor.load();
  if(liveFloor_==-1 && floor>=0 && floor<=65535) liveFloor_=s.timeline.floor=floor;
  auto& v=s.room.view;
  room_preview::Scene scene{};
  scene.floor=s.timeline.floor;
  scene.center[0]=v.center.x;scene.center[1]=v.center.y;scene.center[2]=v.center.z;
  scene.yaw=v.yaw;scene.tilt=v.elevation;scene.span=v.span;
  bool reload=false,unsupported=false;
  for(int type=0;type<2;++type) {
    auto* rows=s.data.find(type?"people":"chests");
    if(!rows) continue;
    auto& models=liveModels_[type];
    bool used[48]{};
    for(auto& row:rows->a) {
      if(type) {
        auto* source=row.find("model");
        if(!source || source->kind!=studio::Json::Int || source->i<0 || source->i>65534) {
          unsupported=true;
          continue;
        }
      }
      auto model=LiveModel(type,&row).dump();
      size_t i=0;
      while(i<models.size() && (used[i] || models[i]!=model)) ++i;
      if(i>=models.size()) {reload=true;continue;}
      used[i]=true;
      auto value=[&](const char* key) {
        auto p=row.find(key);
        return p?(p->kind==studio::Json::Num?std::strtof(p->s.c_str(),nullptr):float(p->i)):0.f;
      };
      scene.objects[i+48*type]={value("x"),value("y"),value("z"),value("angle"),type?s.showPeople:s.showChests};
    }
  }
  uint64_t now=SDL_GetTicks();
  if(!reload) liveRestart_=0;
  else if(!liveRestart_ || ImGui::IsAnyItemActive()) liveRestart_=now+600;
  else if(now>=liveRestart_) {StopLive();return;}
  ExchangeLive(scene,unsupported);
}

void App::UpdateDesignLive() {
  auto& d=design_;
  if(!liveEnabled_ || !d.native || !game_.editorScenario || DiscPath().empty()) {
    StopLive();return;
  }
  if(live_.data && livePayload_.offset) {
    ExchangeLive(livePacket_,false,&livePayload_);
    return;
  }
  auto recipe=d.LiveRecipe();
  auto effects=std::move(recipe.effects);
  recipe.effects.clear();
  if(live_.data && live_.data->staticGeometry.load()) liveStaticFurniture_=true;
  const bool stream=!liveStaticFurniture_ && recipe.patches.empty();
  room_preview::Scene scene{};
  livePayload_.pieces.clear();
  if(stream) for(auto& p:recipe.pieces) {
    livePayload_.pieces.push_back({p.at[0],p.at[1],p.at[2],p.turn,p.scale});
    ++scene.pieceCount;
    p.at[0]=p.at[1]=p.at[2]=p.turn=0;
    p.scale=1;
  }
  auto key=DiscPath()+(stream?"\ndynamic\n":"\nstatic\n")+engine::rooms::RecipeToJson(recipe);
  std::vector<const studio::Effect*> sources;
  std::map<std::pair<std::string,std::string>,std::pair<unsigned,unsigned>> slots;
  std::string bank;
  livePayload_.effects.clear();
  for(const auto& e:effects) {
    auto& [index,used]=slots[{e.bank,e.file}];
    if(used%room_preview::effectsPerBank==0) {
      index=unsigned(sources.size());
      sources.push_back(&e);
      bank+=e.bank+"/"+e.file+"\n";
    }
    ++used;
    livePayload_.effects.push_back({e.id,e.at[0],e.at[1],e.at[2],e.turn,index});
    ++scene.effectCount;
  }
  if(effects.empty() && live_.data) bank=liveBank_;
  auto pack=[&] {
    if(sources.empty()) return false;
    std::vector<uint8_t> payload;
    for(auto* fx:sources) {
      auto* bytes=d.LiveBank(*fx);
      if(!bytes || bytes->empty() || uint64_t(payload.size())+4+bytes->size()>UINT32_MAX) return false;
      uint32_t length=uint32_t(bytes->size());
      auto start=payload.size();
      payload.resize(start+4);
      std::memcpy(payload.data()+start,&length,4);
      payload.insert(payload.end(),bytes->begin(),bytes->end());
    }
    livePayload_.bank=std::move(payload);
    ++liveBankRevision_;
    return true;
  };
  uint64_t now=SDL_GetTicks();
  if(live_.data && (liveRoom_!=key || bank!=liveBank_)) {
    if(!d.Ready()) return;
    if((liveRoom_==key || (stream && !d.liveMap.empty() && d.liveMap.size()<=UINT32_MAX)) &&
       (bank==liveBank_ || pack())) {
      liveBank_=bank;
      if(liveRoom_!=key) {
        livePayload_.map=d.liveMap;
        if(!script_.empty() && std::getenv("XD_TEST_LARGE_MAP") && livePayload_.map.size()>=32) {
          auto& data=livePayload_.map;
          auto read=[&](size_t i) {
            return uint32_t(data[i])<<24 | uint32_t(data[i+1])<<16 | uint32_t(data[i+2])<<8 | data[i+3];
          };
          constexpr uint32_t pad=17*1024*1024;
          if(read(4)<=data.size()-32 && read(0)<=UINT32_MAX-pad) {
            data.insert(data.begin()+32+read(4),pad,0);
            for(unsigned i:{0u,4u}) {
              uint32_t n=read(i)+pad;
              for(unsigned j=0;j<4;++j) data[i+j]=uint8_t(n>>(24-8*j));
            }
          }
        }
        ++liveRevision_;
        liveRoom_=key;
      }
    } else {
      if(!liveRestart_ || ImGui::IsAnyItemActive()) liveRestart_=now+450;
      if(now<liveRestart_) return;
      StopLive();
      return;
    }
  }
  liveRestart_=0;
  if(!trial_ && d.Ready()) {
    StartTrial(false,false,{},true);
    if(live_.data) {
      liveRoom_=key;liveBank_=bank;liveRevision_=liveBankRevision_=0;
      livePayload_.map.clear();livePayload_.bank.clear();
      if(sources.size()>1 && !pack()) {
        StopLive();liveEnabled_=false;studio_.status=Tr("Cannot read the room's particle files.");return;
      }
    }
  }
  if(!live_.data) return;
  scene.mapRevision=liveRevision_;scene.bankRevision=liveBankRevision_;
  scene.floor=4002;scene.center[1]=7;
  scene.yaw=d.yaw;scene.tilt=d.pitch;scene.span=d.span*1.16f;
  scene.replay=d.replay;
  scene.slowMotion=d.slowMotion && !effects.empty();
  livePacket_=scene;
  ExchangeLive(livePacket_,false,&livePayload_);
}

void App::ExchangeLive(const room_preview::Scene& scene,bool unsupported,room_preview::Payload* payload) {
  auto& s=studio_;
  uint64_t now=SDL_GetTicks();
  auto& link=*live_.data;
  if(!link.writingScene.exchange(1)) {
    if(payload) payload->send(link,scene);
    else link.scene=scene;
    link.writingScene.store(0);
  }
  if(!link.writingImage.exchange(1)) {
    if(link.serial!=liveFrame_ && link.width>0 && link.height>0 && link.width<=4096 && link.height<=4096 &&
       size_t(link.width)*link.height*4<=sizeof(link.pixels) && link.distance>0 && link.aspect>0) {
      if(liveImage_ && (liveImage_->w!=int(link.width) || liveImage_->h!=int(link.height))) {
        SDL_DestroyTexture(liveImage_);liveImage_=nullptr;
      }
      if(!liveImage_) {
        liveImage_=SDL_CreateTexture(renderer_,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STREAMING,link.width,link.height);
        if(liveImage_) SDL_SetTextureBlendMode(liveImage_,SDL_BLENDMODE_NONE);
      }
      if(liveImage_ && SDL_UpdateTexture(liveImage_,nullptr,link.pixels,link.width*4)) {
        const auto* warning=design_.active?Tr("Some effects could not be displayed."):Tr("Some models could not be displayed.");
        if(unsupported || link.missing) s.status=warning;
        else if(!liveFrame_ || s.status==warning) s.status=design_.active?"":s.loaded;
        liveHeartbeat_=now;liveFrame_=link.serial;liveDistance_=link.distance;liveAspect_=link.aspect;
      }
    }
    link.writingImage.store(0);
  }
  if(now-liveHeartbeat_>LiveTimeoutMs(liveFrame_ != 0)) {
    liveFrame_=0;StopLive();liveEnabled_=false;s.status=std::string(Tr("Test failed."))+" "+Utf8(trialRoot_/"game.log");
  }
}
