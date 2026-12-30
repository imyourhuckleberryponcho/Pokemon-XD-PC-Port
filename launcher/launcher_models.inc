void App::StopModelView() {
  auto& m=modelEdit_;
  if(m.game) {
    if(!sys::Ended(m.game,0)) sys::Stop(m.game);
    sys::Close(m.game);m.game=nullptr;
  }
  m.link.close();
  if(m.live) SDL_DestroyTexture(m.live);
  m.live=nullptr;m.serial=0;m.mismatch=false;
  std::error_code ec;
  if(script_.empty() && m.root.filename().string().find("model_view_")==0 &&
     m.root.parent_path()==fs::canonical(game_.settingsFolder,ec) && !ec) fs::remove_all(m.root,ec);
  m.root.clear();
}

static float MotionOffset(const std::map<std::array<int,4>,float>& keys,int slot,int bone,int channel,float t,float end) {
  auto next=keys.lower_bound({slot,bone,channel,int(std::ceil(t))});
  auto matches=[&](auto& k){return k[0]==slot && k[1]==bone && k[2]==channel;};
  float lo=0,hi=end,a=0,b=0;
  if(next!=keys.end() && matches(next->first)) {
    hi=float(next->first[3]);b=next->second;
    if(hi==t) return b;
  }
  if(next!=keys.begin()) {
    auto prev=std::prev(next);
    if(matches(prev->first)) {lo=float(prev->first[3]);a=prev->second;}
  }
  return hi>lo?a+(b-a)*(t-lo)/(hi-lo):a;
}

void App::UpdateModelView() {
  auto& m=modelEdit_;
  auto now=SDL_GetTicks();
  if(!m.enabled || (m.page == 1 && (m.importStep == 2 || (m.importStep == 1 && m.importAutoRig && m.weightBone >= 0))) ||
     !m.orbitReady || !game_.editorScenario || DiscPath().empty() ||
     !m.swaps.empty() || std::any_of(m.donors.begin(),m.donors.end(),[](auto& p){return !p.empty();})) {
    if(m.game) StopModelView();
    return;
  }
  auto fail=[&] {
    StopModelView();m.enabled=false;m.message=Tr("Test failed.");
  };
  if(!m.game && !m.process && m.valid) {
    try {
      auto token=std::to_string(SDL_GetPerformanceCounter());
      auto root=fs::canonical(game_.settingsFolder)/("model_view_"+token);
      if(!fs::create_directory(root)) throw std::runtime_error("model view");
      m.root=root;
      auto channel="Local\\RoomView_"+token;
      if(!m.link.open(channel,true)) throw std::runtime_error("model channel");
      fs::create_directory(root/"card");
      auto dest=root/"mods/editor_trial/models";
      fs::create_directories(dest);
      fs::copy_file(m.work/"source.pkx",dest/"preview.pkx");
      game_.editorScenario(root,true,0);
      std::ofstream(root/"settings.ini")<<"format = 1\npreset = original\n";
      std::ofstream(root/"mods.ini")<<"[profile default]\neditor_trial = on\n";
      sys::StartRequest r;
      r.program=game_.program;r.arguments={DiscPath()};r.folder=r.program.parent_path();
      r.outputFile=root/"game.log";r.killTree=r.hidden=r.ownEnvironment=true;
      r.environmentWithout={"XD_","APPDATA=","LOCALAPPDATA="};
      r.environmentAdd={"APPDATA="+Utf8(root),"LOCALAPPDATA="+Utf8(root),"XD_SETTINGS_DIR="+Utf8(root),
        "XD_CARD_DIR="+Utf8(root/"card"),"XD_CACHE_DIR="+Utf8(root/"cache"),"XD_RECORD=0",
        "XD_RENDER_ICON=pokemon:419","XD_RENDER_ICON_SIZE=384","XD_RENDER_ICON_POSE=0",
        "XD_RENDER_ICON_DIR="+Utf8(root),"XD_EDITOR_MODEL="+channel,"XD_POOL_LIMIT=6",
        "XD_MUTE=1","XD_WINDOW_OFFSCREEN=1","XD_NO_MESSAGE_BOXES=1","XD_TURBO=1"};
      std::string error;
#if !defined(_WIN32) && !defined(__ANDROID__)
      LiveEnvironment(r.environmentAdd,root,true);
#endif
      m.game=sys::StartProgram(r,error);
      if(!m.game) return fail();
      m.heartbeat=now;
    } catch(...) {return fail();}
  }
  if(!m.game) return;
  if(sys::Ended(m.game,0) || now-m.heartbeat>LiveTimeoutMs(m.serial != 0)) return fail();
  auto& link=*m.link.data;
  if(!link.writingScene.exchange(1)) {
    auto& pose=link.motion;
    auto& view=m.orbit.scene.view;
    pose.yaw=view.yaw;pose.elevation=view.elevation;pose.zoom=view.span/m.orbit.home.span;
    pose.bones=m.bones;pose.slot=m.slot;pose.frame=m.position*m.duration;pose.count=0;
    float end=std::round(m.duration),t=std::min(end,pose.frame);
    auto append=[&](int joint,int channel,float value) {
      if(pose.count<std::size(pose.changes)) pose.changes[pose.count++]={joint,channel,value};
    };
    int channel=m.axis+(m.axis<3?1:2);
    if(m.draft) append(m.bone,channel,m.offset);
    for(auto it=m.offsets.begin();it!=m.offsets.end();) {
      auto [slot,b,c,f]=it->first;
      if(slot==m.slot && !(m.draft && b==m.bone && c==channel))
        append(b,c,MotionOffset(m.offsets,slot,b,c,t,end));
      do {++it;} while(it!=m.offsets.end() && it->first[0]==slot && it->first[1]==b && it->first[2]==c);
    }
    link.writingScene.store(0);
  }
  if(!link.writingImage.exchange(1)) {
    if(link.serial!=m.serial && link.width==768 && link.height==768) {
      if(!m.live) {
        m.live=SDL_CreateTexture(renderer_,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STREAMING,768,768);
        if(m.live) SDL_SetTextureBlendMode(m.live,SDL_BLENDMODE_NONE);
      }
      if(m.live && SDL_UpdateTexture(m.live,nullptr,link.pixels,768*4)) {
        m.serial=link.serial;m.heartbeat=now;m.mismatch=link.missing!=0;
      }
    }
    link.writingImage.store(0);
  }
}

#include "launcher_model_recipe.inc"
#include "launcher_species.inc"
static fs::path ModelProgram() {
  auto path = sys::ProgramFolder() / "pbr_models" / "pokemon_model";
#ifdef _WIN32
  path += ".exe";
#endif
  return path;
}

void App::OpenToolsWindow() {
#ifndef __ANDROID__
  if (toolsOnly_ || toolsChild_) return;
  sys::StartRequest request;
  request.program = sys::ProgramFile();
  request.folder = sys::ProgramFolder();
  request.arguments = game_.restartArguments;
  request.toFront = true;
  request.ownEnvironment = true;
  request.environmentWithout = {"XD_LAUNCHER_SCRIPT=", "XD_LAUNCHER_MOD_TOOLS=", "XD_LAUNCHER_TOOLS_SCRIPT="};
  request.environmentAdd = {"XD_LAUNCHER_MOD_TOOLS=1"};
  if (!game_.script.empty()) {
    const char* steps = std::getenv("XD_LAUNCHER_TOOLS_SCRIPT");
    request.environmentAdd.push_back(std::string("XD_LAUNCHER_SCRIPT=") + (steps ? steps : "quit"));
  }
  toolsError_.clear();
  toolsChild_ = sys::StartProgram(request, toolsError_);
  if (toolsChild_) Log("mod tools: opened separate window, pid " + std::to_string(sys::IdOf(toolsChild_)));
#endif
}

void App::ToolsFrame() {
  PollTrial();
  auto& style=ImGui::GetStyle();
  style.WindowRounding=style.ChildRounding=style.TabRounding=style.ScrollbarRounding=0;
  style.FrameRounding=style.GrabRounding=2*scale_;
  style.ItemSpacing={8*scale_,6*scale_}; style.FramePadding={8*scale_,5*scale_};
  style.WindowPadding={11*scale_,9*scale_}; style.ScrollbarSize=12*scale_;
  style.FrameBorderSize=1; style.ChildBorderSize=1;
  auto color=[&](int i,int r,int g,int b){style.Colors[i]=ImVec4(r/255.f,g/255.f,b/255.f,1);};
  color(ImGuiCol_PlotHistogram,60,135,182);color(ImGuiCol_TableBorderLight,55,62,70);
  color(ImGuiCol_TitleBg,35,40,48);color(ImGuiCol_TitleBgActive,43,60,77);
  color(ImGuiCol_WindowBg,29,31,35); color(ImGuiCol_ChildBg,36,39,43);
  color(ImGuiCol_MenuBarBg,25,27,32); color(ImGuiCol_PopupBg,37,40,45);
  color(ImGuiCol_Border,54,60,68); color(ImGuiCol_Separator,58,64,72);
  color(ImGuiCol_Text,225,229,235);color(ImGuiCol_TextDisabled,162,174,188);
  color(ImGuiCol_FrameBg,25,28,32);color(ImGuiCol_Button,50,55,62);
  color(ImGuiCol_Tab,40,43,48);color(ImGuiCol_TabSelected,51,63,76);
  color(ImGuiCol_Header,48,73,103);color(ImGuiCol_ScrollbarBg,30,32,36);
  color(ImGuiCol_ScrollbarGrab,76,83,93);
  for(int k:{ImGuiCol_TabHovered,ImGuiCol_HeaderHovered,ImGuiCol_ButtonHovered,ImGuiCol_FrameBgHovered})
    color(k,56,82,107);
  for(int k:{ImGuiCol_ButtonActive,ImGuiCol_HeaderActive,ImGuiCol_FrameBgActive,ImGuiCol_TextSelectedBg})
    color(k,45,96,137);
  for(int k:{ImGuiCol_CheckMark,ImGuiCol_SliderGrab,ImGuiCol_SliderGrabActive,ImGuiCol_TabSelectedOverline,ImGuiCol_NavCursor})
    color(k,112,193,240);
  const auto* vp = ImGui::GetMainViewport();
  ImGui::SetNextWindowPos(vp->WorkPos);
  ImGui::SetNextWindowSize(vp->WorkSize);
  ImGui::Begin("##modToolsDesktop", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
               ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_MenuBar);
  const int roomTab=hasModelTool_?1:0;
  const int count = ToolsIntroTab();
  const auto& imgui = *ImGui::GetCurrentContext();
  const auto& io = ImGui::GetIO();
  const bool shortcuts = controller_ && !osk_.Open() && !files_.IsOpen() && !io.WantTextInput && !toolsPopupWasOpen_ &&
      !ImGui::IsAnyItemActive() && imgui.ActiveIdPreviousFrame == 0 &&
      !ImGui::IsPopupOpen(0u, ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel);
  const int delta = shortcuts ? (padIn_.Pressed(pad::Btn::RB) ? 1 : padIn_.Pressed(pad::Btn::LB) ? -1 : 0) : 0;
  const bool back = shortcuts && !delta && BackPressed();
  const bool canBackToBrowse = hasModelTool_ && toolsTab_ == 0 && modelEdit_.page != 0 &&
      !modelEdit_.process && !meshConvert_.Busy();
  const bool backToBrowse = back && canBackToBrowse;
  if (toolsTab_ != count) {
    if(modelEdit_.game && toolsTab_!=0) StopModelView();
    if(live_.data && toolsTab_!=roomTab) StopLive();
  }
  editorSave_=ImGui::Shortcut(ImGuiMod_Ctrl|ImGuiKey_S,ImGuiInputFlags_RouteGlobal);
  editorUndo_=(toolsTab_==roomTab || (hasModelTool_ && toolsTab_==0 && modelEdit_.page==2)) && !ImGui::GetIO().WantTextInput && ImGui::Shortcut(ImGuiMod_Ctrl|ImGuiKey_Z);
  editorRedo_=(toolsTab_==roomTab || (hasModelTool_ && toolsTab_==0 && modelEdit_.page==2)) && !ImGui::GetIO().WantTextInput && ImGui::Shortcut(ImGuiMod_Ctrl|ImGuiKey_Y);
  editorRun_=toolsTab_==roomTab+1 && !io.WantTextInput &&
      (ImGui::IsKeyPressed(ImGuiKey_F5,false) || (shortcuts && !delta && padIn_.Pressed(pad::Btn::Y)));
  if(ImGui::BeginMenuBar()) {
    ImGui::PushFont(fonts_.nav);
    ImGui::TextUnformatted(Tr("Mod Tools"));
    ImGui::PopFont();
    if(ImGui::BeginMenu(Tr("File"))) {
      if(ImGui::MenuItem(Tr("Save"),"Ctrl+S",false,toolsTab_==roomTab || toolsTab_==roomTab+1 ||
          (hasModelTool_ && toolsTab_==0 && (modelEdit_.page==3 || (modelEdit_.page==2 && !modelEdit_.offsets.empty()))))) editorSave_=true;
      if(ImGui::MenuItem(Tr("Refresh"))) {ReloadMods();modelEdit_.indexed=false;}
      if(ImGui::MenuItem(Tr("Check and pack"))) toolRequest_=roomTab+2;
      ImGui::EndMenu();
    }
    if(ImGui::BeginMenu(Tr("Edit"))) {
      if(ImGui::MenuItem(Tr("Undo"),"Ctrl+Z",false,(toolsTab_==roomTab && (design_.active?!design_.undo.empty():!studio_.history.empty())) || (hasModelTool_ && toolsTab_==0 && !modelEdit_.undo.empty()))) editorUndo_=true;
      if(ImGui::MenuItem(Tr("Redo"),"Ctrl+Y",false,(toolsTab_==roomTab && (design_.active?!design_.redo.empty():!studio_.future.empty())) || (hasModelTool_ && toolsTab_==0 && !modelEdit_.redo.empty()))) editorRedo_=true;
      if(ImGui::MenuItem(Tr("Run all"),"F5",false,toolsTab_==roomTab+1)) editorRun_=true;
      ImGui::EndMenu();
    }
    if(ImGui::BeginMenu(Tr("View"))) {
      if(hasModelTool_ && ImGui::MenuItem(Tr("Models"))) toolRequest_=0;
      if(ImGui::MenuItem(Tr("Room Builder"))) toolRequest_=roomTab;
      if(ImGui::MenuItem(Tr("Script Lab"))) toolRequest_=roomTab+1;
      ImGui::EndMenu();
    }
    if (ImGui::BeginMenu(Tr("Help"))) {
      if (ImGui::MenuItem(Tr("Getting started"))) OpenToolsIntro();
      ImGui::EndMenu();
    }
    if(shortcuts) {
      const auto device = padIn_.Device();
      const auto buttons = pad::ButtonName(pad::Btn::LB,device)+" / "+pad::ButtonName(pad::Btn::RB,device);
      ImGui::TextDisabled("%s  %s", buttons.c_str(), Tr("Switch tabs"));
      ImGui::TextDisabled("%s  %s", pad::ButtonName(pad::Btn::Cancel,device).c_str(),
                          canBackToBrowse ? Tr("Browse") : Tr("Focus tabs"));
      if (toolsTab_ == roomTab+1)
        ImGui::TextDisabled("%s  %s", pad::ButtonName(pad::Btn::Y,device).c_str(), Tr("Run all"));
    }
    if(ImGui::GetContentRegionAvail().x>450*scale_) {
      std::string context;
      if(toolsTab_==roomTab && roomHome_ && !design_.active) context=Tr("Room Builder");
      else if(toolsTab_==roomTab && design_.active) context=studio::RoomTitle(design_.room.name)+(design_.changed?"  *":"");
      else if(toolsTab_==roomTab || toolsTab_==roomTab+1) {
        context=studio_.mod.empty()?Tr("Local mod"):Utf8(studio_.mod.filename());
        context+="    /    "+(toolsTab_==roomTab?studio_.loaded:studio_.filename+".luau");
        if(studio_.dirty || studio_.changed) context+="  *";
      } else if(hasModelTool_ && toolsTab_==0) {
        if(modelEdit_.page==3) {
          context=species_.name.empty()?Tr("Create Pokémon"):species_.name;
          if(!species_.id.empty()) context+="    /    "+species_.id;
        } else context=Utf8((modelEdit_.mesh.empty()?modelEdit_.base:modelEdit_.mesh).filename());
      }
      if(!context.empty()) {
        ImGui::SetCursorPosX(std::max(ImGui::GetCursorPosX(),(ImGui::GetWindowWidth()-ImGui::CalcTextSize(context.c_str()).x)/2));
        ImGui::TextDisabled("%s",context.c_str());
      }
    }
    ImGui::EndMenuBar();
  }
  const int visibleTabs = count + int(toolsIntroOpen_);
  const int requested = delta ? (toolsTab_ + delta + visibleTabs) % visibleTabs : toolRequest_;
  toolRequest_=-1;
  if (controller_ && requested >= 0) toolsPadFocusTab_ = requested;
  if (back && !backToBrowse && requested < 0) toolsPadFocusTab_ = toolsTab_;
  auto beginToolTab = [&](const char* label, int index) {
    if (!ImGui::BeginTabItem(label, nullptr, requested == index ? ImGuiTabItemFlags_SetSelected : 0)) return false;
    toolsTabId_ = ImGui::GetCurrentWindow()->IDStack.back();
    if (toolsPadFocusTab_ == index && shortcuts && imgui.LastItemData.ID == toolsTabId_) {
      pad::FocusLastItem();
      toolsPadFocusTab_ = -1;
    }
    return true;
  };
  if(trial_ && !live_.data && ImGui::Button(Tr("Stop test"))) sys::Stop(trial_);
  if (ImGui::BeginTabBar("##toolsTabs",ImGuiTabBarFlags_DrawSelectedOverline)) {
    if (hasModelTool_ && beginToolTab(Tr("Models"), 0)) {
      toolsTab_ = 0;
      DrawModels(backToBrowse);
      ImGui::EndTabItem();
    }
    for (int i = 0; i < 2; ++i) {
      const int index = count - 3 + i;
      if (beginToolTab(i ? Tr("Script Lab") : Tr("Room Builder"), index)) {
        toolsTab_ = index;
        DrawStudio(i != 0);
        ImGui::EndTabItem();
      }
    }
    if (beginToolTab(Tr("Check and pack"), count - 1)) {
      toolsTab_ = count - 1;
      ImGui::SeparatorText(Tr("Project validation"));
      ImGui::TextWrapped("%s",Tr("Check room connections, imports and mod conflicts. Open the report to review unused and duplicate imports. Packing runs the checks again and stops if there are problems."));
      ImGui::SetNextItemWidth(230*scale_);
      pad::InputText(Tr("Filter projects"),&projectFilter_);
      ImGui::SameLine();
      if (ImGui::Button(Tr("Refresh")) && !modTools_.Busy()) ReloadMods();
      const auto last=modTools_.LastResult();
      const auto query=Lower(projectFilter_);
      if(ImGui::BeginTable("##projects",3,ImGuiTableFlags_RowBg|ImGuiTableFlags_ScrollY|
          ImGuiTableFlags_BordersInnerH|ImGuiTableFlags_Resizable,{0,0})) {
        ImGui::TableSetupScrollFreeze(0,1);
        ImGui::TableSetupColumn(Tr("Project"),ImGuiTableColumnFlags_WidthStretch,4);
        ImGui::TableSetupColumn(Tr("Last result"),ImGuiTableColumnFlags_WidthStretch,3);
        ImGui::TableSetupColumn(Tr("Actions"),ImGuiTableColumnFlags_WidthFixed,315*scale_);
        ImGui::TableHeadersRow();
        bool any=false;
        for(const auto& f:found_) {
          const auto& id=f.manifest.id;
          if(f.texturePack || (!query.empty() && Lower(id+" "+f.manifest.name).find(query)==std::string::npos)) continue;
          any=true;
          ImGui::PushID(id.c_str());
          ImGui::TableNextRow();
          ImGui::TableNextColumn();
          ImGui::AlignTextToFramePadding();
          ImGui::TextWrapped("%s",f.manifest.name.empty() || f.manifest.name==id?studio::RoomTitle(id).c_str():f.manifest.name.c_str());
          ImGui::TextDisabled("%s",id.c_str());
          ImGui::TableNextColumn();
          if(last.id==id) {
            ImGui::PushStyleColor(ImGuiCol_Text,last.problems?kBad:kDim);
            ImGui::TextWrapped("%s",last.packed?Tr("ZIP saved"):last.verdict.c_str());
            ImGui::PopStyleColor();
          } else ImGui::TextDisabled("%s",Tr("No recent result"));
          ImGui::TableNextColumn();
          ImGui::BeginDisabled(modTools_.Busy());
          ImGui::PushStyleColor(ImGuiCol_Button,IM_COL32(35,104,103,255));
          if(ImGui::Button(Tr("Check this mod"))) modTools_.StartCheck(id);
          ImGui::PopStyleColor();
          ImGui::SameLine();
          if(ImGui::Button(Tr("Pack for sharing..."))) modTools_.StartPack(id);
          ImGui::EndDisabled();
          ImGui::PopID();
        }
        if(!any) {ImGui::TableNextColumn();ImGui::TextDisabled("%s",Tr("No matching projects."));}
        ImGui::EndTable();
      }
      ImGui::EndTabItem();
    }
    if (toolsIntroOpen_ && beginToolTab(Tr("Getting started"), count)) {
      if (toolsTab_ != count) toolsIntroBackTab_ = toolsTab_;
      toolsTab_ = count;
      DrawToolsIntro();
      ImGui::EndTabItem();
    }
    ImGui::EndTabBar();
  }
  modTools_.Poll();
  DrawModToolWindows();
  if (controller_) DrawFileBrowser();
  if (osk_.Open()) osk_.Draw(scale_, fonts_.nav, fonts_.caption, padIn_.Device());
  ImGui::End();
}

void App::SelectModelPage(int page) {
  auto& m = modelEdit_;
  m.page = page;
  m.importPickingBase = false;
  if (page == 3 && !species_.saved && species_.name.empty())
    species_.useConversion = m.valid && !m.importFitDirty && !m.mesh.empty() && m.base.extension() == ".fsys";
}

void App::DrawModels(bool backToBrowse) {
  auto& m = modelEdit_;
  std::error_code ec;
  if (m.work.empty()) {
    auto folder = game_.settingsFolder / "model_preview" / std::to_string(SDL_GetPerformanceCounter());
    if (!fs::create_directories(folder, ec)) {
      ImGui::TextUnformatted(Tr("Could not create a private model preview folder."));
      return;
    }
    m.work = folder;
  }
  const auto origins = game_.settingsFolder / "mod_browser" / "installed.json";
  auto isLocal = [&](const auto& f) {
    return !f.texturePack && !engine::modbrowse::OriginOfLocal(m.installed, f.manifest.id, false);
  };
  auto localDestination = [&] {
    return !m.dest.empty() && std::any_of(found_.begin(), found_.end(), [&](const auto& f) {
      return f.folder == m.dest && isLocal(f);
    });
  };
  const auto log = m.work / "converter.log";
  const auto guides = game_.settingsFolder / "model_guides" / m.work.filename();
  auto scan = [&] {
    m.installed = engine::modbrowse::LoadOrigins(origins);
    m.files.clear();
    std::ifstream list(m.work / "catalog.txt");
    std::string line;
    auto folder = [&](const fs::path& root, const std::string& label) {
      if (root.empty()) return;
      fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec), end;
      for (; it != end; it.increment(ec)) {
        const auto& p = it->path();
        if (Lower(Utf8(p.extension())) == ".pkx" && it->is_regular_file(ec))
          m.files.push_back({label, Utf8(p.filename()), p});
      }
    };
    for (const auto& f : found_) if (!f.texturePack) folder(f.folder / "models", f.manifest.id);
    for (const auto& s : sources_) folder(ExtraFolder(s), s.id);
    if (!m.disc.empty()) {
      if(m.labelDisc!=m.disc && game_.modelDisplayNames && !bg_.busy && !modTools_.Busy()) {
        m.modelLabels.clear();
        for(auto& [file,name]:game_.modelDisplayNames(m.disc)) if(!name.empty()) m.modelLabels.emplace(file,name);
        m.labelDisc=m.disc;
        Log("Disc model names: "+std::to_string(m.modelLabels.size()));
      }
      const auto first=m.files.size();
      while (std::getline(list, line)) m.files.push_back({Tr("Disc"), line, PathOf(line)});
      auto key=[&](const auto& file) {
        auto it=m.modelLabels.find(file.name);
        return it==m.modelLabels.end()?"~"+file.name:it->second;
      };
      std::stable_sort(m.files.begin()+first,m.files.end(),[&](auto& a,auto& b){return key(a)<key(b);});
    }
    m.indexed = true;
  };
  auto start = [&](int job, std::vector<std::string> args) {
    if (m.process) return;
    sys::StartRequest r;
    r.program = ModelProgram();
    r.hidden = r.killTree = true;
    r.arguments = std::move(args);
    r.outputFile = log;
    m.message.clear();
    m.job = job;
    m.process = sys::StartProgram(r, m.message);
    if (!m.process) {
      m.message = Fmt(Tr("Cannot start %s. %s"), Utf8(r.program).c_str(), m.message.c_str());
      if (job == 1) scan();
    }
  };
  auto resetBoneMapping = [&] {
    m.importBoneMatches.clear();
    m.importBaseParents.clear();
    m.importBoneMap.clear();
  };
  auto resetWeights = [&] {
    m.weightEdits.clear();
    m.weightStrokes.clear();
    m.weightStroke={};
    m.weightBrush=false;
    m.weightBone=-1;
    m.weightTarget=0;
    m.weightPercent=100;
  };
  auto resetImportFit = [&] {
    m.importScale = 1;
    m.importYaw = m.importPitch = 0;
    m.importFitHeight = m.importFitDirty = false;
  };
  auto preview = [&](bool motionOnly=false) {
    m.draft=false;
    if(!motionOnly && m.game) StopModelView();
    if (m.base.empty()) return;
    if (m.process) {
      m.motionQueued=motionOnly && (!m.previewQueued || m.motionQueued);
      m.previewQueued = true;
      return;
    }
    m.previewQueued = false;
    m.importFitDirty = false;
    if(!motionOnly || !m.live) m.valid = false;
    std::vector<std::string> a{"preview", Utf8(m.base), Utf8(m.work), "--slot", std::to_string(m.slot),
                               "--texture-size", std::to_string(m.size)};
    if (m.base.extension() == ".fsys") a.insert(a.end(), {"--disc", m.disc});
    if (!m.mesh.empty()) {
      a.insert(a.end(), {"--mesh", Utf8(m.mesh)});
      if (m.importAutoRig) {
        a.insert(a.end(), {"--auto-rig", "1"});
        if (!m.weightEdits.empty()) {
          const auto path = m.work / "weight-edits.txt";
          std::ofstream out(path);
          for (const auto& [source, edit] : m.weightEdits)
            out << source << ' ' << edit.first << ' ' << edit.second << '\n';
          out.close();
          if (!out) {m.message=Tr("Cannot save weight corrections.");return;}
          a.insert(a.end(), {"--weight-edits", Utf8(path)});
        }
        if (!m.weightStrokes.empty()) {
          const auto path=m.work/"weight-strokes.txt";
          std::ofstream out(path);
          out.precision(9);
          for(const auto& stroke:m.weightStrokes) {
            out<<stroke.source<<' '<<stroke.target<<' '<<stroke.percent<<' '<<stroke.radius<<' '<<stroke.points.size()<<'\n';
            for(const auto& p:stroke.points) out<<p.x<<' '<<p.y<<' '<<p.z<<'\n';
          }
          out.close();
          if(!out) {m.message=Tr("Cannot save painted weights.");return;}
          a.insert(a.end(),{"--weight-strokes",Utf8(path)});
        }
      }
      else if (!m.importBoneMap.empty()) {
        const auto path = m.work / "bone-map.txt";
        std::ofstream out(path);
        for (int target : m.importBoneMap) out << target << '\n';
        out.close();
        if (!out) {m.message=Tr("Cannot save the bone mapping.");return;}
        a.insert(a.end(), {"--bone-map", Utf8(path)});
      }
      if (m.importScale != 1) a.insert(a.end(), {"--scale", std::to_string(m.importScale)});
      if (m.importYaw) a.insert(a.end(), {"--yaw", std::to_string(m.importYaw)});
      if (m.importPitch) a.insert(a.end(), {"--pitch", std::to_string(m.importPitch)});
      if (!m.importAutoRig && m.importFitHeight) a.insert(a.end(), {"--fit-height", "1"});
    }
    for (size_t i = 0; i < m.assignments.size(); ++i)
      if (!m.importAutoRig && !m.assignments[i].empty()) a.insert(a.end(), {"--clip", std::to_string(i) + "=" + m.assignments[i]});
    for (size_t i = 0; i < m.donors.size(); ++i)
      if (!m.donors[i].empty()) a.insert(a.end(), {"--borrow", std::to_string(i), std::to_string(m.donorSlots[i]), Utf8(m.donors[i])});
    for (const auto& pair : m.swaps) a.insert(a.end(), {"--swap", pair});
    if(!m.offsets.empty()) {
      auto path=m.work/"motion.txt";
      std::ofstream out(path);
      out.precision(9);
      for(auto& [key,value]:m.offsets)
        out<<key[0]<<' '<<key[1]<<' '<<key[2]<<' '<<key[3]<<' '<<value<<'\n';
      out.close();
      if(!out) {m.message=Tr("Cannot save motion keys.");return;}
      a.insert(a.end(),{"--keys",Utf8(path)});
    }
    start(2, std::move(a));
  };
  auto setImportRig = [&](bool automatic) {
    m.importAutoRig = automatic;
    m.importFitHeight = false;
    m.reviewBones = m.applyBoneMap = false;
    resetBoneMapping();
    resetWeights();
    m.clips.clear();
    for (auto& clip : m.assignments) clip.clear();
    if (!m.mesh.empty()) preview();
  };
  if (m.process && sys::Ended(m.process, 0)) {
    bool ok = sys::ExitCode(m.process) == 0;
    sys::Close(m.process);
    m.process = nullptr;
    if (!ok) {
      if(m.job==2) m.valid=false;
      std::ifstream in(log);
      std::string line;
      while (std::getline(in, line)) if (!line.empty()) m.message = line;
      if (m.message.empty()) m.message = Fmt(Tr("Conversion failed. See %s"), Utf8(log).c_str());
    }
    if (m.job == 1) {
      if (!ok) m.disc.clear();
      scan();
    } else if (ok && m.job == 5) {
      std::ifstream input(m.work/"matches.txt");
      m.matches.clear();
      std::string file;
      while(input>>file && m.matches.size()<6)
        if(std::any_of(m.files.begin(),m.files.end(),[&](auto& f){return f.path==PathOf(file);}))
          m.matches.push_back(file);
      m.rankedMesh=m.mesh; m.rankedPitch=m.importPitch; m.rankedYaw=m.importYaw;
      if(m.matches.empty()) m.message=Tr("No compatible bases found.");
    } else if (ok && m.job == 6) {
      std::ifstream input(m.work/"comparison.txt");
      const auto current=Utf8(m.base.stem());
      bool retain=m.compareMesh==m.mesh && !m.compareBase.empty() && m.compareBase!=current;
      if(retain) m.previousBase=m.compareBase;
      else if(m.compareMesh!=m.mesh) m.previousBase.clear();
      m.compareMesh=m.mesh;
      m.compareBase=current;
      for(int i=0;i<4;++i) {
        auto& texture=m.comparison[i];
        if(retain) std::swap(texture,m.comparison[i+4]);
        if(texture) SDL_DestroyTexture(texture);
        texture=nullptr;
        int slot=-1;
        if(input>>slot && slot>=0)
          texture=MakeTexture(renderer_,LoadPng(m.work/("compare"+std::to_string(i))/"sheet.png"));
        m.compareSlots[i]=slot;
      }
      m.compareOpen=true;
      m.compareTime=0;
    } else if (ok && m.job == 3) {
      m.message = Fmt(Tr("Blender guide saved to %s"), Utf8(guides / "skeleton.glb").c_str());
      OpenInSystem(guides);
    } else if (ok && m.job == 4) {
      std::ifstream report(m.work / "bone-suggestions.txt");
      size_t count = 0;
      if (report >> count && count && count <= 1024) {
        std::vector<int> parents(count);
        std::vector<ModelEditor::BoneMatch> bones(count);
        auto index = [count](int id) {return id == -1 || (id >= 0 && size_t(id) < count);};
        bool valid = true;
        for (auto& parent : parents) {
          report >> parent;
          valid &= index(parent);
        }
        for (size_t i = 0; i < count; ++i) {
          auto& bone = bones[i];
          report >> bone.parent >> bone.target >> std::quoted(bone.name);
          valid &= index(bone.parent) && index(bone.target);
          if (m.importBoneMap.size() == count) bone.target = m.importBoneMap[i];
        }
        if (report && valid) {
          m.importBaseParents = std::move(parents);
          m.importBoneMatches = std::move(bones);
        }
      }
      if (m.importBoneMatches.empty()) m.message = Tr("Could not read bone mapping suggestions.");
    } else if (ok) {
      m.valid=false;
      std::ifstream info(m.work / "info.txt");
      if (info >> m.bones >> m.slots >> m.bytes >> m.duration >> m.tris) {
        auto previous=m.orbit.scene.view;
        bool retain=m.orbitReady;
        m.orbit={};
        m.orbitReady=m.orbit.Load(m.work/"orbit.bin",m.slots);
        if(m.orbitReady && retain) m.orbit.scene.view=previous;
        if(!m.orbitReady) m.orbit={};
        m.lastPosition=-1;
        m.clips.clear();
        std::string line;
        while (std::getline(info, line)) if (!m.importAutoRig && !line.empty()) m.clips.push_back(line);
        m.assignments.resize(m.slots);
        m.donors.resize(m.slots);
        m.donorSlots.resize(m.slots);
        m.other = std::min(m.other, m.slots - 1);
        if (m.sheet) SDL_DestroyTexture(m.sheet);
        m.sheet = MakeTexture(renderer_, LoadPng(m.work / "sheet.png"));
        m.valid = m.sheet != nullptr;
        ++m.previewGeneration;
        if(m.play) m.position = 0;
        if(m.restoreFrame>=0) {
          m.position=std::min(1.f,m.restoreFrame/std::max(1.f,m.duration));
          m.restoreFrame=-1;
        }
      }
      if (!m.valid) m.message = Tr("Could not read the preview.");
    }
  }
  if (!m.process && m.previewQueued) preview(m.motionQueued);
  if(!m.process && m.indexed && game_.modelDisplayNames && !m.disc.empty() &&
     m.labelDisc!=m.disc && !bg_.busy && !modTools_.Busy()) scan();
  if(!m.process && m.indexed && !DiscPath().empty() && m.disc.empty() && !m.discAttempted) m.indexed=false;
  if (!m.process && !m.indexed) {
    m.disc = DiscPath();m.discAttempted=!m.disc.empty();
    if (m.disc.empty()) scan();
    else start(1, {"catalog", m.disc, Utf8(m.work / "catalog.txt")});
  }
  auto select = [&](const fs::path& path) {
    m.orbitReady=false;
    m.offsets.clear();m.undo.clear();m.redo.clear();m.bone=0;m.offset=0;
    m.restoreFrame=-1;m.position=0;m.base = path;
    m.dest.clear();
    m.output = "custom";
    for (const auto& f : found_) {
      if (isLocal(f) && path.parent_path() == f.folder / "models") {
        m.dest = f.folder;
        m.output = Utf8(path.stem());
        break;
      }
    }
    m.mesh.clear();
    resetBoneMapping();
    resetWeights();
    m.importSource.clear();
    m.importAutoRig = m.requestAutoRig = false;
    m.reviewBones = m.applyBoneMap = false;
    resetImportFit();
    m.importStep = 0;
    if (m.importPickingBase) m.page = 1;
    m.importPickingBase = false;
    m.slot = m.slots = 0;
    m.swaps.clear();
    m.assignments.clear();
    m.clips.clear();
    m.donors.clear();
    preview();
  };
  if (!m.process) {
    std::string picked;
    {
      std::lock_guard<std::mutex> lock(pickMutex_);
      picked.swap(m.picked);
    }
    if(!picked.empty() && NeedsBlender(picked)) {
      m.pickingMotion=false;
      meshBase_=m.base;
      if(meshConvert_.Start(PathOf(picked),game_.settingsFolder,m.message)) {
        m.convertingSource=PathOf(picked);
        m.message=Tr("Converting model in Blender...");
      }
      picked.clear();
    }
    fs::path converted;
    fs::path source;
    if(meshConvert_.Busy() && meshConvert_.Poll(converted,m.message)) {
      source=std::move(m.convertingSource);
      m.convertingSource.clear();
      if(!converted.empty()) {
        if(meshBase_==m.base) {picked=Utf8(converted);m.pickingMotion=false;}
        else m.message=Tr("Base changed. Drop the mesh again on the intended model.");
      }
    }
    if (!picked.empty()) {
      const auto path = PathOf(picked);
      if (m.pickingMotion && m.slot < int(m.donors.size())) {
        m.donors[m.slot] = path;
        m.donorSlots[m.slot] = m.other;
        m.assignments[m.slot].clear();
        preview();
      } else if (Lower(Utf8(path.extension())) == ".pkx" || path.extension() == ".fsys") select(path);
      else {
        if (!m.mesh.empty()) m.importAutoRig = false;
        m.mesh = path;
        resetBoneMapping();
        resetWeights();
        m.reviewBones = m.applyBoneMap = false;
        m.importSource = source.empty() ? path : source;
        resetImportFit();
        m.importStep = 1;
        for (auto& clip : m.assignments) clip.clear();
        preview();
      }
    }
  }
  if (m.requestAutoRig && !m.process && !meshConvert_.Busy()) {
    m.requestAutoRig = false;
    setImportRig(true);
  }
  auto correctWeight = [&] {
    m.weightEdits[m.weightBone] = {m.weightTarget,m.weightPercent};
    preview();
  };
  auto undoStroke = [&] {
    if (m.weightStrokes.empty()) return;
    m.weightStrokes.pop_back();
    preview();
  };
  const auto strokePointCount=[&] {
    size_t count=m.weightStroke.points.size();
    for(const auto& stroke:m.weightStrokes) count+=stroke.points.size();
    return count;
  };
  if (!m.weightRequest.empty() && !m.process && !meshConvert_.Busy()) {
    std::string request;
    request.swap(m.weightRequest);
    if (!m.importAutoRig || m.mesh.empty()) {
      Log("model weights: choose automatic rigging and a mesh first");
    } else if (request == "clearweights") {
      resetWeights();
      preview();
      Log("model weights: cleared corrections");
    } else if (request == "undo-paint") {
      undoStroke();
      Log("model weights: undid paint stroke");
    } else if (m.valid && !m.orbit.weights.empty()) {
      if (request == "weights") {
        m.weightBone=m.orbit.weights.front().front().first;
        m.weightTarget=m.weightBone==0 && m.bones>1 ? 1 : 0;
        m.play=false;
        Log("model weights: showing j"+std::to_string(m.weightBone));
      } else if(request.starts_with("paint=")) {
        int source=-1,target=-1,percent=0,x=-1,y=-1,end=0;
        if(std::sscanf(request.c_str(),"paint=%d,%d,%d,%d,%d%n",&source,&target,&percent,&x,&y,&end)==5 &&
           size_t(end)==request.size() && source>=0 && source<m.bones && target>=0 && target<m.bones &&
           source!=target && percent>=1 && percent<=100 && m.orbit.restSpan>0 && strokePointCount()<512) {
          m.orbit.Frame(m.position,source);
          if(auto picked=m.orbit.PickRest(x,y)) {
            m.weightStrokes.push_back({source,target,percent,m.orbit.restSpan*m.brushSize*.01f,{*picked}});
            m.weightBone=source;m.weightTarget=target;m.weightPercent=percent;
            m.weightBrush=true;m.play=false;
            preview();
            Log("model weights: applied "+request);
          } else Log("model weights: no surface at brush point");
        } else Log("model weights: invalid brush stroke");
      } else {
        int source=-1,target=-1,percent=0,end=0;
        if (std::sscanf(request.c_str(),"weight=%d,%d,%d%n",&source,&target,&percent,&end)==3 &&
            size_t(end)==request.size() && source>=0 && source<m.bones && target>=0 && target<m.bones &&
            source!=target && percent>=1 && percent<=100) {
          m.weightBone=source;m.weightTarget=target;m.weightPercent=percent;
          m.play=false;
          correctWeight();
          Log("model weights: applied "+request);
        } else Log("model weights: invalid correction");
      }
    } else Log("model weights: preview unavailable");
  }
  auto pick = [&](bool mesh, bool motion = false) {
    m.pickingMotion = motion;
    static const SDL_DialogFileFilter filters[] = {{"Pokemon model", "pkx"}, {"3D model", "glb;blend;fbx;obj;gltf"}};
    ShowOpenDialog([](void* user, const char* const* files, int) {
      auto* app = static_cast<App*>(user);
      if (files && files[0]) {
        std::lock_guard<std::mutex> lock(app->pickMutex_);
        app->modelEdit_.picked = files[0];
      }
    }, this, window_, filters + (mesh ? 1 : 0), 1, nullptr, false);
  };
  if (backToBrowse) SelectModelPage(0);
  auto adjust = [](const char* label, auto& value, auto low, auto high, auto step) {
    ImGui::PushID(label);
    const auto before = value;
    const float width = ImGui::GetFrameHeight();
    ImGui::BeginDisabled(value <= low);
    if (ImGui::Button("-", ImVec2(width, width))) value = std::max(low, value - step);
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(value >= high);
    if (ImGui::Button("+", ImVec2(width, width))) value = std::min(high, value + step);
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::SetNextItemWidth(std::max(width, ImGui::GetContentRegionAvail().x - ImGui::CalcTextSize(label).x - ImGui::GetStyle().ItemInnerSpacing.x));
    if constexpr (std::is_same_v<decltype(step), int>)
      ImGui::SliderInt(label, &value, low, high, "%d", ImGuiSliderFlags_AlwaysClamp);
    else
      ImGui::SliderFloat(label, &value, low, high, high > 1.f ? "%.1fx" : "%.2f", ImGuiSliderFlags_AlwaysClamp);
    ImGui::PopID();
    return before != value;
  };
  const char* pages[]={Tr("Browse"),Tr("Import"),Tr("Animations"),Tr("Create Pokémon")};
  ImGui::BeginDisabled(m.process!=nullptr || meshConvert_.Busy());
  for(int i=0;i<int(std::size(pages));i++) {
    if(i) ImGui::SameLine();
    ImGui::BeginDisabled(i==2 && m.base.empty());
    if(ImGui::Selectable(pages[i],m.page==i,0,{ImGui::CalcTextSize(pages[i]).x+18*scale_,ImGui::GetFrameHeight()})) {
      SelectModelPage(i);
    }
    if (backToBrowse && i == 0) pad::FocusLastItem();
    ImGui::EndDisabled();
  }
  if(m.page==3) {
    ImGui::EndDisabled();
    if(m.game) StopModelView();
    DrawSpecies();
    return;
  }
  ImGui::SameLine();
  ImGui::BeginDisabled(!game_.editorScenario || trial_ || !m.valid || m.importFitDirty || DiscPath().empty() || !m.swaps.empty() ||
                       std::any_of(m.donors.begin(),m.donors.end(),[](auto& p){return !p.empty();}));
  if(ImGui::Button(Tr("Test in battle")) || testRequest_=="battle") StartTrial(true,false);
  ImGui::EndDisabled();
  if(m.page!=1 || m.process || meshConvert_.Busy()) ImGui::SameLine();
  if(m.process || meshConvert_.Busy()) ImGui::TextUnformatted(Tr("Working..."));
  else if(!m.message.empty() && m.page!=1) ImGui::TextWrapped("%s",m.message.c_str());
  else if(m.page!=1 && m.base.empty()) ImGui::TextDisabled("%s",Tr("Choose a model to enable animation tools."));
  else if(m.page!=1) ImGui::TextDisabled("%s",Utf8((m.mesh.empty()?m.base:m.mesh).filename()).c_str());
  const bool discBase = m.base.extension() == ".fsys";
  const bool hasMesh = !m.mesh.empty();
  const auto baseName = Utf8(m.base.filename());
  const auto meshName = Utf8((m.importSource.empty() ? m.mesh : m.importSource).filename());
  const char* importSteps[] = {Tr("Base model"), Tr("Mesh and rig"), Tr("Fit and materials"), Tr("Review and convert")};
  const bool canOpenStep[] = {true, !m.base.empty(), hasMesh, hasMesh};
  const bool previewOnlyMotion = !m.swaps.empty() || std::any_of(m.donors.begin(), m.donors.end(),
      [](const auto& donor) { return !donor.empty(); });
  auto openImportStep = [&](int step) {
    m.importStep = step;
    if (step == 2) {
      m.play = false;
      m.position = 0;
    }
  };
  auto validName = [&] {
    return !m.output.empty() && m.output.size() < 80 &&
        m.output.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-") == std::string::npos;
  };
  auto saveRecipe = [&] {
    m.installed = engine::modbrowse::LoadOrigins(origins);
    const auto base = fs::canonical(m.dest, ec);
    fs::path backup;
    if (!ec && localDestination() && base.parent_path() == fs::canonical(game_.modsFolder, ec) && !ec &&
        SaveModelRecipe(base, m.work, Utf8(m.base), m.output, backup)) {
      m.message = Fmt(Tr("Saved. Set the species model to models/%s.pkx."), m.output.c_str());
      m.message += " " + Fmt(Tr("Backup saved to %s"), Utf8(backup).c_str());
      scan();
    } else m.message = Tr("Choose a writable mod without another make script.");
  };
  auto drawTextures = [&](int limit) {
    if (!m.orbitReady) {
      ImGui::TextDisabled("%s", Tr("Build a preview to inspect textures."));
      return;
    }
    const auto& textures = m.orbit.scene.textures;
    if (textures.empty()) {
      ImGui::TextDisabled("%s",Tr("Solid colors"));
      std::set<std::array<int,3>> colors;
      for(const auto& tri:m.orbit.scene.mesh) {
        if(!colors.insert(tri.color).second) continue;
        const auto& c=tri.color;
        if(colors.size()>1 && (colors.size()-1)%6) ImGui::SameLine();
        ImGui::PushID(int(colors.size()));
        ImGui::ColorButton("##sample",{c[0]/255.f,c[1]/255.f,c[2]/255.f,1},ImGuiColorEditFlags_NoPicker|ImGuiColorEditFlags_NoDragDrop);
        ImGui::PopID();
        if(colors.size()==12) break;
      }
      ImGui::TextWrapped("%s",Tr("No image textures. For textured materials, embed the images and UVs in the GLB."));
      return;
    }
    const float spacing = ImGui::GetStyle().ItemSpacing.x;
    const float size = std::clamp((ImGui::GetContentRegionAvail().x - spacing * 2) / 3, 1.f, 68 * scale_);
    for (int i = 0; i < std::min(limit, int(textures.size())); ++i) {
      const auto& tex = textures[i];
      if (tex.w <= 0 || tex.h <= 0 || tex.px.size() < size_t(tex.w) * tex.h * 4) continue;
      if (i % 3) ImGui::SameLine();
      auto* draw = ImGui::GetWindowDrawList();
      auto p = ImGui::GetCursorScreenPos();
      float w = size * std::min(1.f, float(tex.w) / tex.h);
      float h = size * std::min(1.f, float(tex.h) / tex.w);
      for (int y = 0; y < 16; ++y) for (int x = 0; x < 16; ++x) {
        const auto* c = tex.px.data() + 4 * ((y * tex.h / 16) * tex.w + x * tex.w / 16);
        ImVec2 a{p.x + size * x / 16, p.y + size * y / 16};
        ImVec2 b{p.x + size * (x + 1) / 16, p.y + size * (y + 1) / 16};
        draw->AddRectFilled(a, b, (x + y) % 2 ? IM_COL32(71,75,81,255) : IM_COL32(49,53,59,255));
        a = {p.x + (size - w) / 2 + w * x / 16, p.y + (size - h) / 2 + h * y / 16};
        b = {p.x + (size - w) / 2 + w * (x + 1) / 16, p.y + (size - h) / 2 + h * (y + 1) / 16};
        draw->AddRectFilled(a, b, IM_COL32(c[0],c[1],c[2],c[3]));
      }
      ImGui::Dummy({size, size});
      if (ImGui::IsItemHovered()) ImGui::SetTooltip("%d x %d", tex.w, tex.h);
    }
  };
  const bool importing = m.page == 1;
  auto drawDeformation = [&] {
    if (!m.importAutoRig || !m.valid || m.process || m.orbit.weights.empty()) return;
    const auto& report=m.orbit.deformation;
    const auto total=[](const auto& counts){return counts[0]+counts[1];};
    const auto worst=std::max_element(report.begin(),report.end(),
        [&](const auto& a,const auto& b){return total(a)<total(b);});
    ImGui::SeparatorText(Tr("Deformation check"));
    if (!total(*worst)) {
      ImGui::TextWrapped(Tr("No large stretches or collapses in the 16 sampled poses of slot %d."),m.slot);
      return;
    }
    const float position=float(worst-report.begin())/(report.size()-1);
    ImGui::PushStyleColor(ImGuiCol_Text,kWarn);
    ImGui::TextWrapped(Tr("Slot %d, frame %.0f. Stretched faces: %u. Collapsed faces: %u."),
                      m.slot,position*m.duration,(*worst)[0],(*worst)[1]);
    ImGui::PopStyleColor();
    if (ImGui::Button(Tr("Show flagged pose"),{-1,0})) {m.play=false;m.position=position;}
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s",Tr("A face is flagged when an edge grows past twice its bind length or shrinks below 40%."));
  };
  if(ImGui::BeginTable(importing ? "##modelimport" : "##modeltools",3,
                       ImGuiTableFlags_Resizable|ImGuiTableFlags_BordersInnerV,{0,ImGui::GetContentRegionAvail().y})) {
    ImGui::TableSetupColumn("##library",ImGuiTableColumnFlags_WidthStretch,importing ? 20 : 18);
    ImGui::TableSetupColumn("##preview",ImGuiTableColumnFlags_WidthStretch,importing ? 50 : 57);
    ImGui::TableSetupColumn("##inspector",ImGuiTableColumnFlags_WidthStretch,importing ? 30 : 25);
    ImGui::TableNextRow();
    auto panel=[](const char* id) {
      ImGui::TableNextColumn();
      ImGui::BeginChild(id,{0,0},ImGuiChildFlags_Borders|ImGuiChildFlags_NavFlattened);
    };
    panel("##author");
    if(!m.page) {
      ImGui::SeparatorText(Tr("Model library"));
      ImGui::TextWrapped("%s",Tr("Search disc, packs and mods"));
      ImGui::SetNextItemWidth(-1);pad::InputText("##search",&m.search);
      if(!m.modelLabels.empty()) ImGui::TextDisabled(Tr("%zu named models"),m.modelLabels.size());
      if(ImGui::Button(Tr("Open PKX..."))) pick(false);
      if(ImGui::GetContentRegionAvail().x>180*scale_) ImGui::SameLine();
      if(ImGui::Button(Tr("Refresh"))) m.indexed=false;
      ImGui::BeginChild("##catalog",{0,0},ImGuiChildFlags_NavFlattened);
      m.source.clear();
      bool expanded=true;
      for (const auto& file : m.files) {
        auto found=m.modelLabels.find(file.name);
        const char* species=found==m.modelLabels.end()?"":found->second.c_str();
        const std::string label = (*species ? std::string(species) + "   /   " : "") + file.name;
        if (!m.search.empty() && Lower(file.source+" "+label).find(Lower(m.search)) == std::string::npos) continue;
        const auto source=file.path.extension()==".fsys" && !m.modelLabels.empty() ?
          std::string(*species?Tr("Pokémon"):Tr("Other disc models")):file.source;
        if(m.source!=source) {
          m.source=source;
          ImGui::SetNextItemOpen(true,ImGuiCond_Once);
          expanded=ImGui::CollapsingHeader(source.c_str());
        }
        if(!expanded) continue;
        std::string display=*species?species:Utf8(file.path.stem());
        if(display.starts_with("pkx_")) display.erase(0,4);
        std::replace(display.begin(),display.end(),'_',' ');
        if(!display.empty() && display[0]>='a' && display[0]<='z') display[0]-=32;
        ImGui::PushID(&file);
        if (ImGui::Selectable(display.c_str(),file.path==m.base)) select(file.path);
        if(ImGui::IsItemHovered()) ImGui::SetTooltip("%s",label.c_str());
        ImGui::PopID();
      }
      ImGui::EndChild();
    } else if (m.page == 1) {
      ImGui::SeparatorText(Tr("Model import"));
      for (int i = 0; i < int(std::size(importSteps)); ++i) {
        const std::string label = Fmt("%d   %s", i + 1, importSteps[i]);
        ImGui::BeginDisabled(!canOpenStep[i]);
        if (ImGui::Selectable(label.c_str(), m.importStep == i, 0, {0, ImGui::GetFrameHeight()}))
          openImportStep(i);
        ImGui::EndDisabled();
      }
      ImGui::Spacing();
      ImGui::SeparatorText(Tr("Base"));
      ImGui::TextWrapped("%s", m.base.empty() ? Tr("Choose a base model") : baseName.c_str());
      ImGui::SeparatorText(Tr("Source"));
      ImGui::TextWrapped("%s", hasMesh ? meshName.c_str() : Tr("Choose a mesh"));
      if (hasMesh && m.valid) {
        ImGui::Spacing();
        ImGui::TextDisabled(Tr("%d bones"), m.bones);
        ImGui::TextDisabled(Tr("%d triangles"), m.tris);
        ImGui::TextDisabled(m.slots==1?Tr("%d animation slot"):Tr("%d animation slots"), m.slots);
      }
      if(hasMesh && m.importAutoRig) {
#include "launcher_donor_panel.inc"
      }
    } else {
      ImGui::SeparatorText(Tr("Animation slots"));
      for(int i=0;i<int(m.assignments.size());++i) {
        ImGui::PushID(i);
        const auto& clip=m.assignments[i];
        auto section=m.orbitReady?m.orbit.uses[i]:0u;
        const char* role=section&1?Tr("Idle"):section&(1<<10)?Tr("Faint"):section&(3<<8)?Tr("Hit"):
          section&0xbc?Tr("Physical attack"):section&0x7002?Tr("Special attack"):Tr("Base motion");
        auto label=std::to_string(i)+"    "+role;
        if(!clip.empty() || !m.donors[i].empty()) label+="  *";
        if(ImGui::Selectable(label.c_str(),m.slot==i) && m.slot!=i) {m.slot=i;preview(true);}
        if(m.orbitReady && size_t(i)<m.orbit.durations.size() && ImGui::GetContentRegionAvail().x>175*scale_) {
          ImGui::SameLine(ImGui::GetWindowWidth()-55*scale_);
          ImGui::TextDisabled("%.0f",m.orbit.durations[i]);
        }
        ImGui::PopID();
      }
      if(!m.clips.empty()) {
        ImGui::SeparatorText(Tr("Clip library"));
        for(auto& name:m.clips) if(m.slot<int(m.assignments.size()) &&
          ImGui::Selectable(name.c_str(),m.assignments[m.slot]==name)) {
          m.assignments[m.slot]=name;m.donors[m.slot].clear();preview();
        }
      }
    }
    ImGui::EndChild();
    panel("##motion");
#ifndef __ANDROID__
    if(!m.initialized) {m.enabled=script_.empty();m.initialized=true;}
#endif
    if(m.play || m.page!=2 || m.draftKey!=std::array<int,4>{m.slot,m.bone,m.axis,int(std::round(m.position*m.duration))}) m.draft=false;
    UpdateModelView();
    bool native=m.live && m.serial && !m.mismatch;
    if(m.valid) {
      auto& view=m.orbit.scene.view;
      const int heatJoint=importing && m.importStep==1 && m.importAutoRig && !m.orbit.weights.empty() ? m.weightBone : -1;
      const bool brush=m.weightBrush && heatJoint>=0 && m.orbit.restSpan>0 && m.weightTarget!=heatJoint && !m.process;
      if(!brush) m.weightStroke={};
      bool redraw=m.lastPosition<0 || m.orbit.heatJoint!=heatJoint;
      if(ImGui::Button(Tr("Reset view"))) {view=m.orbit.home;redraw=true;}
#ifndef __ANDROID__
      if(!DiscPath().empty() && m.orbitReady && !(importing && m.importStep == 2) && heatJoint<0) {
        ImGui::SameLine();ImGui::Checkbox(Tr("Live view"),&m.enabled);
      }
#endif
      if(!native) {ImGui::SameLine();ImGui::Checkbox(Tr("Grid"),&m.grid);}
      if(m.orbitReady) {
        if(!native) {ImGui::SameLine();ImGui::Checkbox(Tr("Bones"),&m.showBones);}
        if(ImGui::GetContentRegionAvail().x>300*scale_) ImGui::SameLine();
        ImGui::SetNextItemWidth(-1);
        redraw|=ImGui::SliderFloat("##orbit",&view.yaw,-180,180,"%.0f°");
      }
      if(m.play && m.weightStroke.radius==0) {
        m.position+=ImGui::GetIO().DeltaTime*m.speed*60/std::max(1.f,m.duration);
        if(m.position>=1){m.position=m.loop?0.f:1.f;m.play=m.loop;}
      }
      const float row=ImGui::GetFrameHeightWithSpacing();
      const auto area=ImGui::GetContentRegionAvail();
      const float tracks=m.page==2 && m.orbitReady && !m.orbit.keys.empty()?std::min(4*row,area.y*.2f):0;
      const float w=area.x,h=std::max(140*scale_,area.y-row*(m.page==2?5.5f:4.4f)-tracks);
      auto startPos=ImGui::GetCursorScreenPos();
      auto pos=[&](float x,float y){return ImVec2(startPos.x+x,startPos.y+y);};
      ImGui::InvisibleButton("##orbitView",{w,h},brush?ImGuiButtonFlags_MouseButtonLeft|ImGuiButtonFlags_MouseButtonRight:0);
      auto& io=ImGui::GetIO();
      if(m.orbitReady) {
        if(ImGui::IsItemActive() && ImGui::IsMouseDragging(brush?1:0)) {
          view.yaw=std::remainder(view.yaw+io.MouseDelta.x*.5f,360.f);
          view.elevation=std::clamp(view.elevation+io.MouseDelta.y*.5f,-89.f,89.f);redraw=true;
        }
        if(ImGui::IsItemHovered() && !m.process && io.MouseWheel) {
          view.span=std::clamp(view.span*std::pow(.88f,io.MouseWheel),160.f,2200.f);redraw=true;
        }
        if(native) m.lastPosition=-1;
        else if(redraw || m.lastPosition!=m.position) {
          if(m.image) SDL_DestroyTexture(m.image);
          m.image=MakeTexture(renderer_,m.orbit.Frame(m.position,heatJoint));
          m.lastPosition=m.position;
        }
      }
      auto* draw=ImGui::GetWindowDrawList();
      draw->PushClipRect(pos(0,0),pos(w,h),true);
      ImU32 top=IM_COL32(61,69,78,255),bottom=IM_COL32(36,42,50,255);
      draw->AddRectFilledMultiColor(pos(0,0),pos(w,h),top,top,bottom,bottom);
      if(!native && m.grid) for(int k=-20;k<=20;k++) {
        draw->AddLine(pos(w/2+k*w*.028f,h*.64f),pos(w/2+k*w*.13f,h),IM_COL32(160,185,203,42));
        if(k>=0 && k<12) draw->AddLine(pos(0,h*(.64f+k*k*.003f)),pos(w,h*(.64f+k*k*.003f)),IM_COL32(160,185,203,42));
      }
      if(native) {
        float a=std::min(w,h)*.5f;
        draw->AddRectFilled(pos(0,0),pos(w,h),IM_COL32(41,46,54,255));
        draw->AddImage(TexId(m.live),pos(w/2-a,h/2-a),pos(w/2+a,h/2+a));
      } else if(m.orbitReady && m.image) {
        float a=std::min(w,h*1.25f)*.5f;
        draw->AddImage(TexId(m.image),pos(w/2-a,h/2-a*.8f),pos(w/2+a,h/2+a*.8f));
        if(brush && ImGui::IsItemHovered() && !ImGui::IsMouseDown(1)) {
          const float radius=m.orbit.restSpan*m.brushSize*.01f;
          int px=int((io.MousePos.x-pos(w/2-a,0).x)*(studio::View::width/(2*a)));
          int py=int((io.MousePos.y-pos(0,h/2-a*.8f).y)*(studio::View::height/(1.6f*a)));
          if(const auto point=m.orbit.PickRest(px,py)) {
            const float displayed=radius*m.orbit.modelScale*2*a/view.span;
            draw->AddCircle(io.MousePos,displayed,IM_COL32(255,226,165,235),0,1.5f);
            if(ImGui::IsItemActivated() && ImGui::IsMouseDown(0)) {
              m.play=false;
              m.weightStroke={heatJoint,m.weightTarget,m.weightPercent,radius,{}};
            }
            auto& points=m.weightStroke.points;
            if(m.weightStroke.radius>0 && ImGui::IsMouseDown(0) && strokePointCount()<512) {
              bool spaced=points.empty();
              if(!spaced) {
                const auto delta=studio::Point{point->x-points.back().x,point->y-points.back().y,point->z-points.back().z};
                spaced=delta.x*delta.x+delta.y*delta.y+delta.z*delta.z>radius*radius*.0625f;
              }
              if(spaced) points.push_back(*point);
            }
          }
        }
        auto projected=[&](studio::Point pt) {
          auto q=view.project(pt);
          return pos(w/2-a+2*a*q.x/studio::View::width,h/2-a*.8f+1.6f*a*q.y/studio::View::height);
        };
        if(m.showBones || heatJoint>=0) for(size_t i=0;i<m.orbit.pose.size();++i) {
          if(!m.showBones && int(i)!=heatJoint) continue;
          auto point=projected(m.orbit.pose[i]);
          int parent=m.orbit.parents[i];
          if(parent>=0) draw->AddLine(point,projected(m.orbit.pose[parent]),IM_COL32(125,214,255,215),2);
          draw->AddCircleFilled(point,int(i)==heatJoint?5.f:3.f,IM_COL32(255,210,119,255));
        }
        auto center=pos(w-52*scale_,55*scale_);
        for(int i=0;i<3;++i) {
          studio::Point axis{};
          (i==0?axis.x:i==1?axis.y:axis.z)=view.span*32*scale_/studio::View::width;
          auto q=view.project(axis);
          ImVec2 tip{center.x+q.x-studio::View::width/2,center.y+q.y-studio::View::height/2};
          auto color=i==0?IM_COL32(253,135,124,255):i==1?IM_COL32(140,226,160,255):IM_COL32(114,189,255,255);
          draw->AddLine(center,tip,color,1.5f);
          draw->AddCircleFilled(tip,9*scale_,color);
          draw->AddText({tip.x-4*scale_,tip.y-8*scale_},IM_COL32(30,35,40,255),i==0?"X":i==1?"Y":"Z");
        }
      } else {
        float a=std::min(w,h)*.5f;
        int frame=std::min(15,int(m.position*16));
        float x=(frame%4)*.25f,y=(frame/4)*.25f;
        draw->AddImage(TexId(m.sheet),pos(w/2-a,h/2-a),pos(w/2+a,h/2+a),{x,y},{x+.25f,y+.25f});
      }
      draw->AddText(pos(12,10),IM_COL32_WHITE,hasMesh?meshName.c_str():baseName.c_str());
      if(m.enabled) {
        auto label=native?(m.draft?Tr("Unsaved offset"):Tr("Game renderer")):
          (m.game && !m.serial?Tr("Starting renderer..."):Tr("Local preview"));
        draw->AddText(pos(w-ImGui::CalcTextSize(label).x-12,10),
          native && !m.draft?IM_COL32(121,225,190,255):IM_COL32(255,196,95,255),label);
      }
      if(m.orbitReady) draw->AddText(pos(12,h-26),IM_COL32(200,210,224,255),
        brush?Tr("Drag to paint    Right-drag to orbit"):Tr("Drag to orbit    Wheel to zoom"));
      draw->PopClipRect();
      if(m.weightStroke.radius>0 && ImGui::IsMouseReleased(0)) {
        if(!m.weightStroke.points.empty()) {
          m.weightStrokes.push_back(std::move(m.weightStroke));
          preview();
        }
        m.weightStroke={};
      }
      if(ImGui::Button(m.play?Tr("Pause"):Tr("Play"))){if(m.position>=1)m.position=0;m.play=!m.play;}
      ImGui::SameLine();ImGui::Checkbox(Tr("Loop"),&m.loop);
      ImGui::SameLine();ImGui::Text("%.0f / %.0f",m.position*m.duration,m.duration);
      if(m.page==2) {
        ImGui::SeparatorText(Tr("Timeline"));
        if(tracks>0) {
          ImGui::BeginChild("##tracks",{0,tracks},ImGuiChildFlags_NavFlattened);
          for(auto& [id,times]:m.orbit.keys) {
            ImGui::PushID(id);
            if(ImGui::Selectable(Fmt("j%d",id).c_str(),m.bone==id,0,{50*scale_,0})) {m.bone=id;m.play=false;}
            ImGui::SameLine(60*scale_);
            auto a=ImGui::GetCursorScreenPos();
            float span=std::max(1.f,ImGui::GetContentRegionAvail().x-6);
            float ht=ImGui::GetTextLineHeight();
            ImGui::InvisibleButton("##track",{span,ht});
            if(ImGui::IsItemActive()) {m.play=false;m.bone=id;m.position=std::clamp((io.MousePos.x-a.x)/span,0.f,1.f);}
            if(ImGui::IsItemVisible()) {
              auto* pen=ImGui::GetWindowDrawList();
              pen->AddRectFilled(a,{a.x+span,a.y+ht},IM_COL32(27,31,37,255));
              float previous=-10;
              for(float t:times) {
                float x=span*t/std::max(1.f,m.duration);
                if(x-previous<4 || x>span) continue;
                previous=x;
                pen->AddCircleFilled({a.x+x,a.y+ht*.5f},3,IM_COL32(129,200,243,255),4);
              }
              for(auto& [k,v]:m.offsets) if(k[0]==m.slot && k[1]==id)
                pen->AddCircleFilled({a.x+span*k[3]/std::max(1.f,m.duration),a.y+ht*.5f},6,IM_COL32(255,190,84,255),4);
              float x=a.x+m.position*span;
              pen->AddLine({x,a.y},{x,a.y+ht},IM_COL32(255,185,79,255),2);
            }
            ImGui::PopID();
          }
          ImGui::EndChild();
        }
        auto p=ImGui::GetCursorScreenPos();
        for(int i=0;i<16;i++) {
          auto x=p.x+(w-1)*i/15;
          draw->AddLine({x,p.y},{x,p.y+8},IM_COL32(117,183,222,255));
        }
        ImGui::Dummy({w,9});
      }
      int current=int(std::round(m.position*m.duration));
      if(adjust(Tr("Scrub"),current,0,std::max(1,int(std::round(m.duration))),1)) {
        m.position=std::min(1.f,current/std::max(m.duration,1.f));m.play=false;
      }
      adjust(Tr("Speed"),m.speed,.1f,2.f,.1f);
      if(m.page!=2 && adjust(Tr("Slot"),m.slot,0,m.slots-1,1)) preview(true);
    } else if (m.page==1 && m.importStep==1 && !m.importBoneMatches.empty() && !m.process) {
      ImGui::SeparatorText(Tr("Skeleton comparison"));
      const auto& matches=m.importBoneMatches;
      std::vector<int> count(matches.size());
      for(const auto& bone:matches) if(bone.target>=0) ++count[bone.target];
      auto compatible=[&](const auto& bone) {
        if(bone.target<0 || count[bone.target]!=1) return false;
        const int parent=bone.parent<0?-1:matches[bone.parent].target;
        return (bone.parent<0 || parent>=0) && parent==m.importBaseParents[bone.target];
      };
      int aligned=int(std::count_if(matches.begin(),matches.end(),compatible));
      ImGui::Text(Tr("%d of %d joints match the hierarchy"),aligned,int(matches.size()));
      ImGui::ProgressBar(float(aligned)/matches.size(),{-1,6*scale_},"");
      ImGui::TextWrapped("%s",Tr("Review the base joints in the inspector. Apply the mapping to verify the bind pose and preview the mesh."));
      ImGui::Spacing();
      if(ImGui::BeginTable("##skeletonComparison",3,ImGuiTableFlags_RowBg|ImGuiTableFlags_BordersInnerH|ImGuiTableFlags_ScrollY)) {
        ImGui::TableSetupScrollFreeze(0,1);
        ImGui::TableSetupColumn(Tr("Source bone"));
        ImGui::TableSetupColumn(Tr("Base joint"));
        ImGui::TableSetupColumn(Tr("Hierarchy"));
        ImGui::TableHeadersRow();
        for(const auto& bone:matches) {
          ImGui::TableNextRow();ImGui::TableNextColumn();
          ImGui::TextWrapped("%s",bone.name.empty()?Tr("Unnamed"):bone.name.c_str());
          ImGui::TableNextColumn();
          if(bone.target<0) ImGui::TextDisabled("%s",Tr("Unmapped"));
          else ImGui::Text("j%d",bone.target);
          ImGui::TableNextColumn();
          const bool match=compatible(bone);
          ImGui::TextColored(match?kGood:kWarn,"%s",match?Tr("Matches"):bone.target<0?Tr("Choose joint"):
                             count[bone.target]>1?Tr("Duplicate"):Tr("Check parent"));
        }
        ImGui::EndTable();
      }
    } else if (m.page == 1) {
      const ImVec2 space = ImGui::GetContentRegionAvail();
      const ImVec2 origin = ImGui::GetCursorScreenPos();
      const ImVec2 end{origin.x + space.x, origin.y + space.y};
      auto* draw = ImGui::GetWindowDrawList();
      draw->PushClipRect(origin, end, true);
      draw->AddRectFilled(origin, end, IM_COL32(36,42,50,255));
      const char* label = m.process || meshConvert_.Busy() ? Tr("Building preview...") :
                          m.base.empty() ? Tr("Choose a base to see the model here") : Tr("Preview unavailable");
      const float labelWidth = ImGui::CalcTextSize(label).x;
      draw->AddText({origin.x + std::max(8.f, (space.x - labelWidth) / 2),
                     origin.y + (space.y - ImGui::GetTextLineHeight()) / 2},
                    IM_COL32(200,210,224,255), label);
      draw->PopClipRect();
      ImGui::Dummy(space);
    } else if(!m.process) {
      ImGui::SeparatorText(Tr("Choose a base model"));
      if(DiscPath().empty()) {
        ImGui::TextWrapped("%s",Tr("Select a disc in the launcher to browse game models, or open a local PKX file here."));
        if(ImGui::Button(Tr("Choose PKX file..."))) pick(false);
      } else {
        ImGui::TextWrapped("%s",Tr("Search by Pokémon name or choose a starting point below. Match the stance and proportions of your mesh."));
        ImGui::Spacing();
        for(const auto& [file,stance]:std::array<std::pair<const char*,const char*>,3>{{
          {"pkx_pikachu.fsys",Tr("Upright")},{"pkx_eievui.fsys",Tr("Four legs")},{"pkx_poppo.fsys",Tr("Wings")}}}) {
          auto found=m.modelLabels.find(file);
          if(found==m.modelLabels.end()) continue;
          const std::string label=found->second+"    /    "+stance;
          if(ImGui::Button(label.c_str(),{-1,ImGui::GetFrameHeight()*1.35f})) { select(PathOf(file)); break; }
        }
      }
      if (m.page != 1) {
        ImGui::Spacing();
        ImGui::SeparatorText(Tr("Edit an animation"));
        ImGui::TextWrapped("%s",Tr("Open Animations, choose a clip and move the playhead. Select a bone and add a key at the current frame."));
        ImGui::TextWrapped("%s",Tr("Save your keys, then choose Test in battle to check the edited motion in the game."));
      }
    }
    ImGui::EndChild();
    const char* importPanels[] = {"##importBase", "##importRig", "##importFit", "##importReview"};
    panel(importing ? importPanels[m.importStep] : "##inspector");
    if (m.page == 1) {
      ImGui::PushID("import");
      const int step = m.importStep;
      ImGui::SeparatorText(importSteps[step]);
      const auto check = [&](bool ok, const char* label) {
        ImGui::TextColored(ok ? ImVec4{.54f,.9f,.72f,1} : ImVec4{1,.74f,.39f,1}, "%s",
                           ok ? Tr("Passed") : Tr("Needs attention"));
        ImGui::TextWrapped("%s", label);
        ImGui::Spacing();
      };
      if (step == 0) {
        ImGui::TextWrapped("%s", Tr("Choose a Pokémon whose skeleton and movements suit your model. Use a disc model if you plan to save the import to a mod."));
        if (ImGui::Button(Tr("Browse model library"), {-1,0})) {
          m.importPickingBase = true;
          m.page = 0;
        }
        if (ImGui::Button(Tr("Open a local PKX..."), {-1,0})) pick(false);
        if (!m.base.empty()) {
          ImGui::Spacing();
          ImGui::TextWrapped("%s", baseName.c_str());
          ImGui::TextWrapped("%s", discBase ? Tr("Disc base selected.") : Tr("Local PKX selected for preview."));
        }
      } else if (step == 1) {
        if (ImGui::RadioButton(Tr("Match base skeleton"), !m.importAutoRig) && m.importAutoRig)
          setImportRig(false);
        if (ImGui::RadioButton(Tr("Automatic rigging"), m.importAutoRig) && !m.importAutoRig)
          setImportRig(true);
        if (m.importAutoRig) {
          ImGui::TextWrapped("%s", Tr("Use this for an unrigged mesh or a mesh with a different skeleton. The converter generates weights for the base skeleton and uses its animations."));
          ImGui::TextWrapped("%s", Tr("Choose a base with similar proportions and limb placement. Check how the mesh bends in several animation slots before converting."));
        } else {
          ImGui::TextWrapped("%s", Tr("Bind and weight your mesh to the base skeleton and export skinning and embedded images. Use bone mapping to review renamed joints."));
          if (ImGui::Button(Tr("Export Blender skeleton"), {-1,0}))
            start(3, {"skeleton", Utf8(discBase ? m.work / "disc.pkx" : m.base), Utf8(guides / "skeleton.glb")});
        }
        ImGui::Spacing();
        ImGui::TextWrapped("%s", Tr("Drop your mesh here or choose a file. Open GLB directly, or use Blender to convert .blend, FBX, OBJ and glTF."));
        if (ImGui::Button(Tr("Choose mesh..."), {-1,0})) pick(true);
        if (hasMesh) {
          ImGui::TextWrapped("%s", meshName.c_str());
          if (ImGui::Button(Tr("Reload mesh"))) {
            resetBoneMapping();
            preview();
          }
          ImGui::SameLine();
          if (ImGui::Button(Tr("Remove mesh"))) {
            m.mesh.clear();
            m.importSource.clear();
            m.importAutoRig = m.requestAutoRig = false;
            m.reviewBones = m.applyBoneMap = false;
            resetBoneMapping();
            resetWeights();
            resetImportFit();
            for (auto& clip : m.assignments) clip.clear();
            preview();
          }
          if (!m.importAutoRig && !m.mesh.empty() && m.importBoneMatches.empty()) {
            if (ImGui::Button(Tr("Review bone mapping"), {-1,0}) || m.reviewBones) {
              start(4, {"bone-map", Utf8(discBase ? m.work / "disc.pkx" : m.base), Utf8(m.mesh),
                        Utf8(m.work / "bone-suggestions.txt")});
            }
          }
          m.reviewBones = false;
          if (!m.importBoneMatches.empty()) {
            ImGui::SeparatorText(Tr("Bone mapping"));
            ImGui::TextWrapped("%s", Tr("Review the suggested base joint for each source bone. Every bone needs a unique match with the same hierarchy, rest pose, and bind pose."));
            auto jointLabel = [&](int j) {
              if (j < 0) return std::string(Tr("Unmapped"));
              const int parent = m.importBaseParents[j];
              return parent < 0 ? Fmt(Tr("j%d (root)"),j) : Fmt(Tr("j%d (parent j%d)"),j,parent);
            };
            std::vector<int> targets;
            std::set<int> unique;
            bool complete = true;
            const bool scroll=m.importBoneMatches.size()>4;
            if(scroll) ImGui::BeginChild("##jointList",{0,245*scale_},ImGuiChildFlags_Borders|ImGuiChildFlags_NavFlattened);
            for (size_t i = 0; i < m.importBoneMatches.size(); ++i) {
              auto& bone = m.importBoneMatches[i];
              ImGui::PushID(int(i));
              ImGui::TextWrapped(Tr("Source %d  %s"), int(i), bone.name.c_str());
              if (bone.parent >= 0) ImGui::TextDisabled(Tr("Parent source %d"), bone.parent);
              ImGui::SetNextItemWidth(-1);
              if (ImGui::BeginCombo("##boneMatch", jointLabel(bone.target).c_str())) {
                for (int j = -1; j < int(m.importBaseParents.size()); ++j)
                  if (ImGui::Selectable(jointLabel(j).c_str(), bone.target == j) && bone.target!=j) {
                    bone.target=j;
                    m.valid=false;
                    m.message=Tr("Apply your mapping to refresh the preview.");
                  }
                ImGui::EndCombo();
              }
              targets.push_back(bone.target);
              complete &= bone.target >= 0 && unique.insert(bone.target).second;
              ImGui::PopID();
            }
            if(scroll) ImGui::EndChild();
            if (!complete) ImGui::TextWrapped("%s", Tr("Choose a different base joint for each source bone."));
            ImGui::BeginDisabled(!complete);
            if (ImGui::Button(Tr("Apply bone mapping and preview"), {-1,0}) || (complete && m.applyBoneMap)) {
              m.importBoneMap = std::move(targets);
              preview();
            }
            ImGui::EndDisabled();
          }
          m.applyBoneMap = false;
          if (m.valid) {
            ImGui::Spacing();
            check(true, m.importAutoRig ? Tr("The mesh is weighted to the base skeleton.") :
                                         Tr("The mesh skin matches the base rig."));
          }
#include "launcher_weight_review.inc"
        }
      } else if (step == 2) {
        if (m.importAutoRig)
          ImGui::TextWrapped("%s", Tr("Automatic rigging matches the base model’s height, centers the mesh horizontally, and aligns the bottom of the mesh with the base. Use the controls below to refine the fit."));
        ImGui::TextWrapped("%s", Tr("Enable Bones in the local preview and orbit to inspect how the mesh aligns with the base skeleton."));
        if (!m.weightStrokes.empty())
          ImGui::TextWrapped("%s",Tr("Reset painted weights in Mesh and rig to change the fit."));
        ImGui::BeginDisabled(!m.weightStrokes.empty());
        bool changed = !m.importAutoRig && ImGui::Checkbox(Tr("Fit height to base model"), &m.importFitHeight);
        ImGui::TextUnformatted(Tr("Scale"));
        ImGui::SetNextItemWidth(-1);
        m.importFitDirty |= ImGui::SliderFloat("##importScale", &m.importScale, .01f, 100.f, "%.2fx",
                                              ImGuiSliderFlags_Logarithmic | ImGuiSliderFlags_AlwaysClamp);
        changed |= ImGui::IsItemDeactivatedAfterEdit();
        ImGui::TextUnformatted(Tr("Yaw"));
        ImGui::SetNextItemWidth(-1);
        m.importFitDirty |= ImGui::SliderInt("##importYaw", &m.importYaw, -180, 180, "%d°", ImGuiSliderFlags_AlwaysClamp);
        changed |= ImGui::IsItemDeactivatedAfterEdit();
        ImGui::TextUnformatted(Tr("Pitch"));
        ImGui::SetNextItemWidth(-1);
        m.importFitDirty |= ImGui::SliderInt("##importPitch", &m.importPitch, -180, 180, "%d°", ImGuiSliderFlags_AlwaysClamp);
        changed |= ImGui::IsItemDeactivatedAfterEdit();
        if (ImGui::Button(Tr("Reset fit"))) {
          resetImportFit();
          changed = true;
        }
        if (m.importFitDirty && !changed) {
          ImGui::SameLine();
          changed = ImGui::Button(Tr("Apply fit"));
        }
        ImGui::EndDisabled();
        ImGui::SeparatorText(Tr("Materials"));
        ImGui::SetNextItemWidth(-1);
        const auto textureSize = Fmt(Tr("Texture size  %d × %d"), m.size, m.size);
        if (ImGui::BeginCombo("##importTextureSize", textureSize.c_str())) {
          for (int size : {32, 64, 128, 256}) {
            if (ImGui::Selectable(Fmt("%d × %d", size, size).c_str(), size == m.size)) {
              m.size = size;
              changed = true;
            }
          }
          ImGui::EndCombo();
        }
        if (changed) preview();
        if (m.valid) {
          drawTextures(6);
          if (m.orbit.scene.textures.size() > 6)
            ImGui::TextDisabled(Tr("%zu textures in preview"), m.orbit.scene.textures.size());
        }
      } else {
        const bool previewPassed = m.valid && hasMesh && !m.importFitDirty;
        const bool fits = previewPassed && m.bytes <= 614400;
        check(previewPassed, previewPassed ? Tr("Mesh and rig converted successfully.") :
              m.importFitDirty ? Tr("Apply your changes in Fit and materials.") :
                                 Tr("Fix the mesh or rig and build the preview again."));
        check(fits, previewPassed ? Fmt(Tr("%d / 614400 bytes"), m.bytes).c_str() :
                                    Tr("A successful preview is needed to check the game’s model size limit."));
        if (previewPassed && !fits)
          ImGui::TextWrapped("%s", Tr("Lower the texture size or reduce the triangle count."));
        if (previewPassed) drawDeformation();
        if (!discBase)
          check(false, Tr("Choose a disc base to save this model as a mod recipe."));
        if (previewOnlyMotion)
          check(false, Tr("Restore base motions or remove borrowed motions and slot swaps before saving."));
        ImGui::SeparatorText(Tr("Destination"));
        ImGui::SetNextItemWidth(-1);
        if (ImGui::BeginCombo("##importDestination", m.dest.empty() ? Tr("Choose local mod") : Utf8(m.dest.filename()).c_str())) {
          bool any = false;
          for (const auto& f : found_) if (isLocal(f)) {
            any = true;
            if (ImGui::Selectable(f.manifest.id.c_str(), m.dest == f.folder)) m.dest = f.folder;
          }
          if (!any) ImGui::TextDisabled("%s", Tr("No local mods available."));
          ImGui::EndCombo();
        }
        ImGui::TextUnformatted(Tr("File name"));
        ImGui::SetNextItemWidth(-1);
        pad::InputText("##importName", &m.output);
        const bool safe = validName();
        if (safe) ImGui::TextWrapped(Tr("Model path: models/%s.pkx"), m.output.c_str());
        else ImGui::TextWrapped("%s", Tr("Use 1 to 79 letters, numbers, underscores or dashes."));
        if (safe && !m.dest.empty() && fs::exists(m.dest / "make" / PathOf(m.output + ".skin"), ec))
          ImGui::TextWrapped("%s", Tr("Saving keeps a backup next to the mod folder."));
        ImGui::BeginDisabled(!safe || !fits || !discBase || previewOnlyMotion || !localDestination());
        ImGui::PushStyleColor(ImGuiCol_Button, IM_COL32(34,87,126,255));
        if (ImGui::Button(Tr("Convert model"), {-1,0})) saveRecipe();
        ImGui::PopStyleColor();
        ImGui::EndDisabled();
        if (safe && !m.dest.empty() && ImGui::Button(Tr("Copy model path")))
          SDL_SetClipboardText(("models/" + m.output + ".pkx").c_str());
        ImGui::BeginDisabled(!fits || !discBase || previewOnlyMotion || (species_.saved && species_.editFile.empty()));
        if (ImGui::Button(species_.editFile.empty() ? Tr("Create Pokémon with this model") : Tr("Attach to open Pokémon"), {-1,0})) {
          species_.useConversion = true;
          species_.removeModel = false;
          species_.step = 3;
          m.page = 3;
        }
        ImGui::EndDisabled();
      }
      if (!m.message.empty()) {
        ImGui::Spacing();
        ImGui::TextWrapped("%s", m.message.c_str());
      }
      ImGui::Spacing();
      ImGui::Separator();
      if (step > 0 && ImGui::Button(Tr("Back"))) openImportStep(step - 1);
      if (step < 3) {
        if (step > 0) ImGui::SameLine();
        ImGui::BeginDisabled(!canOpenStep[step + 1] || m.process);
        if (ImGui::Button(Tr("Next"), {-1,0})) openImportStep(step + 1);
        ImGui::EndDisabled();
      }
      ImGui::PopID();
    } else {
    ImGui::SeparatorText(Tr("Inspector"));
    if(m.valid) {
      ImGui::TextWrapped("%s",Utf8((m.mesh.empty()?m.base:m.mesh).filename()).c_str());
      auto metric=[&](const char* name,int value){
        ImGui::TextDisabled("%s",name);ImGui::SameLine(ImGui::GetWindowWidth()*.72f);ImGui::Text("%d",value);
      };
      metric(Tr("Bones"),m.bones);metric(Tr("Triangles"),m.tris);
      metric(Tr("Animation slots"),m.slots);
      if (!m.page && m.orbitReady) {
        ImGui::SeparatorText(Tr("Textures"));
        drawTextures(3);
      }
      ImGui::SeparatorText(Tr("File size"));
      ImGui::ProgressBar(m.bytes/614400.f,{-1,0},Fmt(Tr("%d / 614400 bytes"),int(m.bytes)).c_str());
    }
    if(m.page==2 && !m.base.empty()) {
      ImGui::SeparatorText(Tr("Motion keys"));
      auto history=[&](auto& from,auto& to) {
        if(from.empty() || m.process) return;
        to.push_back(std::move(m.offsets));
        m.offsets=std::move(from.back());from.pop_back();m.play=false;preview(true);
      };
      if(ImGui::Button(Tr("Undo")) || editorUndo_) history(m.undo,m.redo);
      ImGui::SameLine();
      if(ImGui::Button(Tr("Redo")) || editorRedo_) history(m.redo,m.undo);
      if(m.valid && m.duration>=1) {
        m.bone=std::clamp(m.bone,0,std::max(0,m.bones-1));
        ImGui::SetNextItemWidth(-1);
        if(ImGui::SliderInt("##joint",&m.bone,0,m.bones-1,"j%d")) m.draft=false;
        ImGui::SetNextItemWidth(-1);
        if(ImGui::Combo("##axis",&m.axis,"RX (deg)\0RY (deg)\0RZ (deg)\0X\0Y\0Z\0SX\0SY\0SZ\0")) m.draft=false;
        const int lastFrame=int(std::round(m.duration));
        int frame=int(std::round(m.position*m.duration));
        std::array<int,4> key{m.slot,m.bone,m.axis+(m.axis<3?1:2),frame};
        auto seek=[&](int destination) {
          m.play=false;
          m.position=std::min(1.f,destination/m.duration);
          m.draft=false;
          frame=key[3]=destination;
        };
        auto onChannel=[&](auto it) {
          return it!=m.offsets.end() && it->first[0]==key[0] && it->first[1]==key[1] &&
                 it->first[2]==key[2] && it->first[3]>=0 && it->first[3]<=lastFrame;
        };
        auto previous=m.offsets.lower_bound(key);
        const bool hasPrevious=previous!=m.offsets.begin() && onChannel(--previous);
        const auto next=m.offsets.upper_bound(key);
        const bool hasNext=onChannel(next);
        ImGui::BeginDisabled(!hasPrevious);
        if(ImGui::ArrowButton("##previousMotionKey",ImGuiDir_Left)) seek(previous->first[3]);
        ImGui::EndDisabled();
        if(ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
          ImGui::SetTooltip("%s",Tr("Previous authored key on this joint and axis"));
        ImGui::SameLine();
        ImGui::BeginDisabled(!hasNext);
        if(ImGui::ArrowButton("##nextMotionKey",ImGuiDir_Right)) seek(next->first[3]);
        ImGui::EndDisabled();
        if(ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
          ImGui::SetTooltip("%s",Tr("Next authored key on this joint and axis"));
        ImGui::SameLine();
        auto it=m.offsets.find(key);
        bool exists=it!=m.offsets.end();
        ImGui::Text("%s %d / %d",Tr("Frame"),frame,lastFrame);
        ImGui::TextUnformatted(Tr("Offset"));
        if(exists) {ImGui::SameLine();ImGui::TextDisabled("%.3f",it->second);}
        if(!m.draft && !m.setKey) {
          m.offset=MotionOffset(m.offsets,m.slot,m.bone,key[2],float(frame),std::round(m.duration));
        }
        ImGui::SetNextItemWidth(-1);
        if(ImGui::DragFloat("##offset",&m.offset,m.axis<3?.25f:.01f,-10000,10000)) {
          m.play=false;m.position=std::min(1.f,frame/m.duration);
          m.draft=true;m.draftKey={m.slot,m.bone,m.axis,frame};
        }
        bool set=ImGui::Button(exists?Tr("Update key"):Tr("Add key")) || m.setKey;
        m.setKey=false;
        ImGui::SameLine();
        ImGui::BeginDisabled(!exists);
        bool erase=ImGui::Button(Tr("Delete"));
        ImGui::EndDisabled();
        ImGui::BeginDisabled(!exists || m.play);
        if(ImGui::Button(Tr("Copy key"))) {
          m.copiedAxis=m.axis;
          m.copiedOffset=it->second;
        }
        ImGui::EndDisabled();
        if(ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
          ImGui::SetTooltip("%s",Tr("Pause on an authored key to copy its saved offset."));
        const char* pasteLabel=exists?Tr("Replace key"):Tr("Paste key");
        if(ImGui::GetContentRegionAvail().x>
           ImGui::GetItemRectSize().x+ImGui::GetStyle().ItemSpacing.x+
             ImGui::CalcTextSize(pasteLabel).x+2*ImGui::GetStyle().FramePadding.x) ImGui::SameLine();
        const bool compatible=m.copiedAxis>=0 && m.copiedAxis/3==m.axis/3;
        const bool unchanged=exists && it->second==m.copiedOffset;
        ImGui::BeginDisabled(m.play || !compatible || unchanged || (!exists && m.offsets.size()>=4096));
        bool paste=ImGui::Button(pasteLabel);
        ImGui::EndDisabled();
        if(ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
          if(m.copiedAxis<0) ImGui::SetTooltip("%s",Tr("Copy an authored key first."));
          else if(m.play) ImGui::SetTooltip("%s",Tr("Pause to paste a key."));
          else if(!compatible) ImGui::SetTooltip("%s",Tr("Paste onto the same kind of axis (rotation, position, or scale)."));
          else if(unchanged) ImGui::SetTooltip("%s",Tr("This key already has the copied offset."));
          else if(!exists && m.offsets.size()>=4096) ImGui::SetTooltip("%s",Tr("This model has reached the motion key limit."));
          else ImGui::SetTooltip(exists?Tr("Replace the offset with %+.3f. Undo can restore the original."):
            Tr("Paste offset %+.3f at this frame."),m.copiedOffset);
        }
        auto& target=m.target;
        bool move=false;
        if(exists && !m.play) {
          ImGui::SetNextItemWidth(ImGui::GetWindowWidth()*.48f);
          ImGui::DragInt("##newFrame",&target,1,0,lastFrame,"%d",ImGuiSliderFlags_AlwaysClamp);
          ImGui::SameLine();
          ImGui::BeginDisabled(m.offsets.count({m.slot,m.bone,key[2],target})!=0 || target>lastFrame);
          move=ImGui::Button(Tr("Move key"));
          ImGui::EndDisabled();
        }
        if(set || erase || move || paste) {
          seek(frame);
          if(m.undo.size()>=32) m.undo.erase(m.undo.begin());
          m.undo.push_back(m.offsets);m.redo.clear();
          if(move) {
            m.offset=it->second;m.offsets.erase(it);
            seek(target);m.offsets[key]=m.offset;
          } else if(erase) m.offsets.erase(key);
          else {
            if(paste) m.offset=m.copiedOffset;
            m.offsets[key]=m.offset;
          }
          preview(true);
        }
        auto library=game_.settingsFolder/"motion_keys"/m.base.filename();
        ImGui::BeginDisabled(m.offsets.empty() || !m.valid || m.process);
        if((ImGui::Button(Tr("Save keys")) || editorSave_ || m.saveKeys) && m.valid && !m.process && !m.offsets.empty()) {
          fs::create_directories(library,ec);
          if(!ec && fs::weakly_canonical(library,ec)==library && !ec) {
            auto id=std::to_string(std::chrono::duration_cast<std::chrono::milliseconds>(
                       std::chrono::system_clock::now().time_since_epoch()).count());
            auto now=std::time(nullptr);
            std::tm local{};
#ifdef _WIN32
            localtime_s(&local,&now);
#else
            localtime_r(&now,&local);
#endif
            char date[32]{};
            std::strftime(date,sizeof date,"%Y-%m-%d_%H-%M-%S",&local);
            auto dest=library/(std::string(date)+"-"+id.substr(id.size()-3)+".keys");
            if(fs::copy_file(m.work/"motion.txt",dest,ec)) m.message=Utf8(dest);
            else m.message=Tr("Cannot save motion keys.");
          } else m.message=Tr("Cannot save motion keys.");
        }
        m.saveKeys=false;
        ImGui::EndDisabled();
        ImGui::SameLine();
        bool open=ImGui::BeginCombo("##motionLibrary",Tr("Load keys"),ImGuiComboFlags_WidthFitPreview);
        if(open || m.loadKeys) {
          std::vector<fs::path> versions;
          for(fs::directory_iterator i(library,ec),end;!ec && i!=end;i.increment(ec)) {
            auto path=i->path();
            if(path.extension()==".keys" && fs::is_regular_file(path,ec) && fs::canonical(path,ec)==path &&
               !ec && fs::file_size(path,ec)<=262144) versions.push_back(path);
          }
          std::sort(versions.rbegin(),versions.rend());
          for(auto& path:versions) {
            if(!m.loadKeys && !ImGui::Selectable(Utf8(path.stem()).c_str())) continue;
            ModelEditor::Motion next;
            std::ifstream in(path);
            std::array<int,4> k;
            float v;
            bool valid=bool(in);
            while(valid && !(in>>std::ws).eof()) {
              valid=bool(in>>k[0]>>k[1]>>k[2]>>k[3]>>v) && next.size()<4096 &&
                k[0]>=0 && k[0]<m.slots && k[1]>=0 && k[1]<m.bones && k[2]>=1 && k[2]<=10 && k[2]!=4 &&
                k[3]>=0 && k[3]<=10000 && std::isfinite(v) && std::abs(v)<=10000 && next.emplace(k,v).second;
            }
            if(valid && !next.empty()) {
              if(m.undo.size()>=32) m.undo.erase(m.undo.begin());
              m.undo.push_back(m.offsets);m.redo.clear();m.offsets=std::move(next);
              auto& [first,value]=*m.offsets.begin();
              m.restoreFrame=first[3];m.slot=first[0];m.bone=first[1];m.axis=first[2]-(first[2]<4?1:2);m.offset=value;
              m.play=false;preview(true);
            } else m.message=Tr("Could not read the preview.");
            break;
          }
          if(open) ImGui::EndCombo();
          m.loadKeys=false;
        }
        if(!m.offsets.empty()) {
          ImGui::BeginChild("##authored",{0,ImGui::GetFrameHeightWithSpacing()*2},ImGuiChildFlags_NavFlattened);
          static const char* axes[]={"","RX","RY","RZ","","X","Y","Z","SX","SY","SZ"};
          for(auto& [k,v]:m.offsets) if(k[0]==m.slot) {
            if(ImGui::Selectable(Fmt("j%d   %s   @%d    %+.3f",k[1],axes[k[2]],k[3],v).c_str(),key==k)) {
              m.play=false;m.bone=k[1];m.axis=k[2]-(k[2]<4?1:2);m.position=std::min(1.f,k[3]/m.duration);m.offset=v;
            }
          }
          ImGui::EndChild();
        }
      }
    }
    if(!m.page) {
      if(m.base.empty()) {
        ImGui::TextWrapped("%s",Tr("To change stats, moves or encounters, open the Pokémon wizard. No mesh is required."));
        if(ImGui::Button(Tr("Create or edit Pokémon"),{-1,0})) SelectModelPage(3);
        ImGui::Spacing();
      }
      ImGui::BeginDisabled(m.base.empty());
      if(ImGui::Button(Tr("Import model"),{-1,0})) m.page=1;
      if(ImGui::Button(Tr("Inspect model"),{-1,0})) m.page=2;
      ImGui::EndDisabled();
    } else {
      ImGui::SeparatorText(Tr("Skeleton"));
      ImGui::TextWrapped(Tr("Base model: %s"), Utf8(m.base.filename()).c_str());
      ImGui::BeginDisabled(!m.valid);
      if (ImGui::Button(Tr("Export Blender skeleton"),{-1,0}))
        start(3, {"skeleton", Utf8(m.base.extension() == ".fsys" ? m.work / "disc.pkx" : m.base), Utf8(guides / "skeleton.glb")});
      ImGui::EndDisabled();

      ImGui::BeginDisabled(meshConvert_.Busy());
      if (ImGui::Button(Tr("Choose mesh..."))) pick(true);
      ImGui::EndDisabled();
      if(m.mesh.empty()) ImGui::TextWrapped("%s",Tr("Use Import for automatic rigging or a matching skeleton. GLB opens directly. Blender can convert .blend, FBX, OBJ and glTF."));
      if (!m.mesh.empty()) {
        ImGui::SameLine();
        if (ImGui::Button(Tr("Reload"))) preview();
        ImGui::TextWrapped("%s", Utf8(m.mesh.filename()).c_str());
      }

      ImGui::SeparatorText(Tr("Motion"));
      if (!m.mesh.empty()) {
        ImGui::SetNextItemWidth(-1);
        if(ImGui::BeginCombo("##textureSize",(std::string(Tr("Texture size"))+"    "+std::to_string(m.size)).c_str())) {
        for (int size : {32, 64, 128, 256}) {
          if(ImGui::Selectable(std::to_string(size).c_str(),size==m.size)) {m.size=size;preview();}
        }
        ImGui::EndCombo();
        }
      }
      if (m.slots > 0 && !m.assignments.empty()) {
        ImGui::Separator();
        if (m.importAutoRig) ImGui::TextWrapped(Tr("Slot %d of %d"), m.slot, m.slots - 1);
        else ImGui::TextWrapped(Tr("Slot %d of %d   /   %d file clips"), m.slot, m.slots - 1, int(m.clips.size()));
        auto& clip = m.assignments[m.slot];
        const char* motion = m.donors[m.slot].empty() ? Tr("Base motion") : Tr("Borrowed motion");
        if (ImGui::BeginCombo(Tr("Motion"), clip.empty() ? motion : clip.c_str())) {
          if (ImGui::Selectable(Tr("Base motion"), clip.empty())) { clip.clear(); m.donors[m.slot].clear(); preview(); }
          if (!m.importAutoRig)
            for (const auto& name : m.clips)
              if (ImGui::Selectable(name.c_str(), clip == name)) { clip = name; m.donors[m.slot].clear(); preview(); }
          ImGui::EndCombo();
        }
        adjust(Tr("Other slot"), m.other, 0, m.slots - 1, 1);
        if (ImGui::Button(Tr("Borrow other slot from PKX..."),{-1,0})) pick(false, true);
        if (!m.donors[m.slot].empty())
          ImGui::TextWrapped(Tr("Borrowing %d from %s"), m.donorSlots[m.slot], Utf8(m.donors[m.slot].filename()).c_str());
        if (ImGui::Button(Tr("Swap slots"),{-1,0}) && m.other != m.slot) {
          m.swaps.push_back(std::to_string(m.slot) + ":" + std::to_string(m.other));
          preview();
        }
        for (const auto& pair : m.swaps) ImGui::Text(Tr("Swap after assignment   %s"), pair.c_str());
        if (ImGui::Button(Tr("Restore base motions"),{-1,0})) {
          for (auto& clip : m.assignments) clip.clear();
          for (auto& donor : m.donors) donor.clear();
          if(!m.offsets.empty()) {m.undo.push_back(m.offsets);m.redo.clear();m.offsets.clear();}
          m.swaps.clear();
          preview();
        }
      }
      ImGui::Separator();
      ImGui::SeparatorText(Tr("Destination"));
      if (ImGui::BeginCombo(Tr("Mod"), m.dest.empty() ? Tr("Choose destination") : Utf8(m.dest.filename()).c_str())) {
        for (const auto& f : found_) if (isLocal(f) && ImGui::Selectable(f.manifest.id.c_str(), m.dest == f.folder))
          m.dest = f.folder;
        ImGui::EndCombo();
      }
      pad::InputText(Tr("File name"), &m.output);
      if(m.mesh.empty() && !m.offsets.empty()) ImGui::TextWrapped("%s",Tr("Save motion keys with a disc base."));
      else ImGui::TextWrapped("%s", Tr("Save a disc base and your GLB as a recipe. Borrowed motions and swaps are preview only."));
      const auto& name = m.output;
      const bool safe = validName();
      if (!safe) ImGui::TextWrapped("%s", Tr("Use letters A-Z, numbers, underscores or dashes."));
      if (safe && !m.dest.empty() && fs::exists(m.dest / "make" / PathOf(name + ".skin"), ec))
        ImGui::TextWrapped("%s", Tr("Saving keeps a backup next to the mod folder."));
      if (m.dest.empty()) Dim(Tr("Select your local mod folder to enable saving."));
      else if (safe) ImGui::TextWrapped(Tr("Model path: models/%s.pkx"), name.c_str());
      const bool shareable = discBase && (hasMesh || !m.offsets.empty()) && !previewOnlyMotion;
      ImGui::BeginDisabled(!safe || !m.valid || m.importFitDirty || m.process || !shareable || !localDestination() || m.bytes > 614400);
      ImGui::PushStyleColor(ImGuiCol_Button,IM_COL32(34,87,126,255));
      if (ImGui::Button(Tr("Re-convert model"),{-1,0})) saveRecipe();
      ImGui::PopStyleColor();
      ImGui::EndDisabled();
      if (safe && !m.dest.empty() && ImGui::Button(Tr("Copy model path")))
        SDL_SetClipboardText(("models/" + name + ".pkx").c_str());
    }
    }
    ImGui::EndChild();
    ImGui::EndTable();
  }
  ImGui::EndDisabled();
}
