static bool ScriptSource(std::string& code,float height,int highlight) {
  ImGui::BeginChild("##scriptEditor",{0,height},ImGuiChildFlags_NavFlattened,ImGuiWindowFlags_NoScrollbar);
  auto* parent=ImGui::GetCurrentWindow();
  float line=ImGui::GetTextLineHeight();
  auto start=ImGui::GetCursorScreenPos();
  ImGui::SetCursorPosX(ImGui::GetCursorPosX()+line*3.5f);
  auto id=ImGui::GetID("##source");
  bool changed=pad::InputTextMultiline("##source",&code);
  auto* state=ImGui::GetInputTextState(id);
  for(auto* child:parent->DC.ChildWindows) if(child->ChildId==id && !child->SkipItems) {
    auto clip=child->InnerClipRect;
    float y=child->Pos.y+ImGui::GetStyle().FramePadding.y-child->Scroll.y;
    float left=child->Pos.x+ImGui::GetStyle().FramePadding.x;
    if(state && ImGui::GetActiveID()==id) left-=state->Scroll.x;
    auto* draw=child->DrawList;
    draw->PushClipRect(clip.Min,clip.Max,true);
    size_t at=0;
    for(int n=1;at<=code.size() && y<clip.Max.y;++n,y+=line) {
      size_t end=code.find('\n',at);
      if(end==std::string::npos) end=code.size();
      if(y+line>clip.Min.y) {
        if(n==highlight) draw->AddRectFilled({clip.Min.x,y},{clip.Max.x,y+line},IM_COL32(255,195,60,34));
        auto num=std::to_string(n);
        parent->DrawList->AddText({start.x+line*3-ImGui::CalcTextSize(num.c_str()).x,y},IM_COL32(128,152,180,255),num.c_str());
        float x=left;
        const char* text=code.data();
        for(size_t i=at;i<end && x<clip.Max.x;) {
          size_t j=i+1;
          ImU32 color=0;
          unsigned char c=code[i];
          if(c=='-' && j<end && code[j]=='-') { j=end;color=IM_COL32(130,188,141,255); }
          else if(c=='"' || c=='\'') {
            while(j<end) {
              char ch=code[j++];
              if(ch==c) break;
              if(ch=='\\' && j<end) ++j;
            }
            color=IM_COL32(255,182,125,255);
          } else if(std::isalnum(c) || c=='_') {
            while(j<end && (std::isalnum((unsigned char)code[j]) || code[j]=='_')) ++j;
            auto word=code.substr(i,j-i);
            if(word=="if" || word=="then" || word=="end" || word=="return" || word=="local" ||
               word=="function" || word=="else" || word=="elseif" || word=="for" || word=="do")
              color=IM_COL32(204,164,255,255);
            else if(j<end && code[j]=='(') color=IM_COL32(111,207,255,255);
            else if(std::isdigit(c)) color=IM_COL32(133,216,180,255);
          } else while(j<end && (code[j]&0xc0)==0x80) ++j;
          if(color) draw->AddText({x,y},color,text+i,text+j);
          auto* font=ImGui::GetFont();
          x+=font->CalcTextSizeA(line,FLT_MAX,0,text+i,text+j).x;
          i=j;
        }
      }
      at=end+1;
    }
    draw->PopClipRect();
  }
  ImGui::EndChild();
  return changed;
}

#include "launcher_event_graph.inc"

static void DrawScriptApiReference(const std::string& entry,ImFont* codeFont) {
  struct Call {
    const char* name;
    const char* signature;
    const char* description;
    const char* example;
  };
  static const Call calls[]={
    {"story_function","story_function(name, function() ... end)",
      "Register the function to run. Its name must match the field above the editor.",nullptr},
    {"flag","flag(name)",
      "Read a named flag. In these tests, gift_taken starts at 1 in Already taken.",
      "if flag(\"gift_taken\") == 1 then\n  return 1\nend"},
    {"set_flag","set_flag(name, value)",
      "Set a named flag in the test copy. Declare your mod's flags before playing in game.",
      "set_flag(\"gift_taken\", 1)"},
    {"give_item","give_item(item, count)",
      "Give an item and check the result. The lab simulates Super Potions and reports ok or bag_full, given, and left.",
      "local result = give_item(ITEM.SUPER_POTION, 1)\nif result.status == \"bag_full\" then\n  notice(\"Your bag is full.\")\nend"},
    {"have_item","have_item(item)",
      "Check whether the player has an item. Returns 1 or 0. The lab starts with no Super Potions.",
      "if have_item(ITEM.SUPER_POTION) == 1 then\n  notice(\"You have a Super Potion.\")\nend"},
    {"notice","notice(text)",
      "Show a player message. The lab displays the last message in the test result.",
      "notice(\"Welcome!\")"},
    {"start_battle","start_battle(battle)",
      "Queue a battle by number or mod battle name. It begins when the story function returns.",
      "start_battle(\"side_rival\")\nreturn 1"},
    {"battle_result","battle_result()",
      "Read the last battle's outcome. The result has a won field, or returns nil before a battle.",
      "local result = battle_result()\nif result and result.won == 1 then\n  notice(\"Well done!\")\nend"}
  };
  static std::string filter;
  static int selected=0;
  static double copiedUntil=0;
  static bool copied=false;
  ImGui::TextUnformatted(Tr("Find a function"));
  ImGui::SetNextItemWidth(-1);
  if(pad::InputText("##apiFilter",&filter)) copiedUntil=0;
  const auto query=Lower(filter);
  int first=-1;
  bool selectionVisible=false;
  for(int i=0;i<int(std::size(calls));++i) {
    const auto& call=calls[i];
    if(!query.empty() && Lower(std::string(call.signature)+" "+Tr(call.description)+" "+
       (call.example?call.example:"")).find(query)==std::string::npos) continue;
    if(first<0) first=i;
    if(ImGui::Selectable(call.name,selected==i)) {selected=i;copiedUntil=0;}
    if(selected==i) selectionVisible=true;
  }
  if(first<0) {
    ImGui::TextDisabled("%s",Tr("No matching functions."));
    return;
  }
  if(!selectionVisible) selected=first;

  const auto& call=calls[selected];
  const auto functionName=studio::Identifier(entry)?entry:"visitor_gift";
  const std::string example=call.example?std::string(call.example):
    "story_function(\""+functionName+"\", function()\n  notice(\"Welcome!\")\n  return 1\nend)";
  ImGui::Spacing();
  ImGui::Separator();
  ImGui::PushTextWrapPos();
  ImGui::TextColored({.52f,.81f,1,1},"%s",call.signature);
  ImGui::TextUnformatted(Tr(call.description));
  ImGui::Spacing();
  ImGui::PushFont(codeFont);
  ImGui::TextColored({.77f,.89f,.98f,1},"%s",example.c_str());
  ImGui::PopFont();
  ImGui::PopTextWrapPos();
  if(call.example) ImGui::TextWrapped("%s",Tr("Paste inside a story function."));
  if(ImGui::Button(Tr("Copy example"))) {
    copied=SDL_SetClipboardText(example.c_str());
    copiedUntil=ImGui::GetTime()+3.0;
  }
  if(ImGui::GetTime()<copiedUntil)
    ImGui::TextWrapped("%s",copied?Tr("Copied to clipboard."):Tr("Could not copy to clipboard."));
}

void App::DrawStudio(bool lab) {
  using namespace studio;
  auto& s=studio_;
  if(!lab && design_.active) {DrawPlan();return;}
  auto safe=[&](const auto& f) {
    std::error_code ec;
    auto folder=fs::canonical(f.folder,ec);
    return !ec && folder.parent_path()==fs::canonical(game_.modsFolder,ec) && !ec &&
      !fs::is_symlink(f.folder,ec) && !ec && !f.texturePack &&
      !engine::modbrowse::OriginOfLocal(modelEdit_.installed,f.manifest.id,false);
  };
  auto refresh=[&] {
    modelEdit_.installed=engine::modbrowse::LoadOrigins(game_.settingsFolder/"mod_browser"/"installed.json");
  };
  auto writable=[&] {
    refresh();
    for(auto& f:found_) if(f.folder==s.mod && safe(f)) return true;
    return false;
  };
  auto field=[](const char* label,std::string& str) {
    ImGui::SetNextItemWidth(-1);
    return pad::InputText(label,&str);
  };
  auto selectMod=[&](const auto& path) {
    StopLive();showGame_=false;captureRoom_.clear();
    s.mod=path; s.script={}; s.objects={}; s.loaded.clear(); s.selected=-1;
    s.data=Json::object(); s.history.clear();s.future.clear(); s.code=Example(); s.ran=false; s.status.clear();
    s.firstRoom=s.firstLab=true; s.filename="gift";s.entry="visitor_gift";
    if(s.script.Open(s.mod,"scripts",s.filename) && s.script.existed) {
      s.code=s.script.original;
      s.firstLab=false;
    }
    ReadEventDocument(s,true);
  };
  if(!requestedProject_.empty() && !s.changed && !s.dirty) {
    refresh();
    for(auto& f:found_) if(f.manifest.id==requestedProject_ && safe(f)) selectMod(f.folder);
    requestedProject_.clear();
  }
  if(!lab && roomHome_ && !s.dirty && !s.changed) {
    RoomHome();
    float startX=ImGui::GetCursorPosX();
    float area=ImGui::GetContentRegionAvail().x;
    float body=std::min(area-20*scale_,1180*scale_);
    ImGui::SetCursorPosX(startX+(area-body)*.5f);
    ImGui::BeginChild("##savedRooms",{body,0},ImGuiChildFlags_NavFlattened);
    ImGui::SeparatorText(Tr("Saved rooms"));
    if(ImGui::Button(Tr("Refresh"))) {ReloadMods();refresh();}
    bool any=false;
    for(auto& f:found_) if(safe(f) && Identifier(f.manifest.id)) {
      std::error_code ec;
      if(!fs::is_regular_file(f.folder/"rooms"/f.manifest.id/"room.json",ec)) continue;
      any=true;
      ImGui::PushID(f.manifest.id.c_str());
      if(ImGui::Selectable(RoomTitle(f.manifest.id).c_str())) {
        refresh();
        if(safe(f) && design_.Open(f.folder)) {
          StopLive();liveEnabled_=false;ClearCards();assets_.LoadNames(game_.settingsFolder);
          assets_.open=false;assets_.refresh=true;s.status.clear();
        } else s.status=Tr("Choose a project created with New room.");
      }
      ImGui::PopID();
    }
    if(!any) {ImGui::SameLine();ImGui::TextDisabled("%s",Tr("Rooms you save will appear here."));}
    if(!s.status.empty() && s.status!=s.loaded) ImGui::TextWrapped("%s",s.status.c_str());
    ImGui::EndChild();
    return;
  }
  ImGui::AlignTextToFramePadding();
  ImGui::TextUnformatted(Tr("Project")); ImGui::SameLine();
  ImGui::BeginDisabled(s.dirty || s.changed);
  ImGui::SetNextItemWidth(220*scale_);
  if(ImGui::BeginCombo("##project",s.mod.empty()?Tr("Local mod"):Utf8(s.mod.filename()).c_str())) {
    if(ImGui::IsWindowAppearing()) refresh();
    for(auto& f:found_) if(safe(f) && ImGui::Selectable(f.manifest.id.c_str(),s.mod==f.folder)) {
      selectMod(f.folder);
    }
    ImGui::EndCombo();
  }
  ImGui::SameLine();
  if(ImGui::Button(Tr("Refresh"))) ReloadMods();
  ImGui::SameLine();
  if(ImGui::Button(Tr("Create gift mod"))) {
    if(Starter(game_.modsFolder)) { ReloadMods();selectMod(game_.modsFolder/"visitor-gift"); }
    else s.status=Tr("Cannot create visitor-gift. Check for an existing folder.");
  }
  if(!lab) {
    ImGui::SameLine();
    if(ImGui::Button(Tr("New room"))) {
      liveEnabled_=false;StopLive();s.status.clear();roomHome_=true;
    }
    if(!s.mod.empty()) {
      ImGui::SameLine();
      if(ImGui::Button(Tr("Open design"))) {
        if(writable() && design_.Open(s.mod)) {ClearCards();assets_.open=false;assets_.refresh=true;liveEnabled_=false;StopLive();s.status.clear();}
        else s.status=Tr("Choose a project created with New room.");
      }
    }
  }
  ImGui::EndDisabled();
  ImGui::SameLine();
  ImGui::TextWrapped("%s%s", (s.dirty || s.changed)?"* ":"",s.status.c_str());
  const float width=ImGui::GetContentRegionAvail().x;
  auto panel=[&](const char* id,float fraction) {
    auto flags=ImGuiChildFlags_Borders|ImGuiChildFlags_NavFlattened;
    float w=0;
    if(fraction>0) {
      float limit=std::max(140.f,ImGui::GetContentRegionAvail().x-(fraction<.4f?width*.54f:width*.20f));
      ImGui::SetNextWindowSizeConstraints({140,0},{limit,FLT_MAX});
      w=width*fraction;
      flags|=ImGuiChildFlags_ResizeX;
    }
    ImGui::BeginChild(id,{w,0},flags);
  };
  auto next=[&](const char* id,float fraction) {ImGui::EndChild();ImGui::SameLine();panel(id,fraction);};
  auto save=[&](Document& doc,const std::string& content,bool& dirty) {
    if(writable() && doc.Save(content)) {dirty=false; s.status=Tr("Saved");}
    else s.status=Tr("Save failed. Check the file for outside changes.");
  };
  panel(lab?"##files":"##scene",.17f);
  if(lab) {
    auto command=std::exchange(s.eventCommand,std::string{});
    const auto comma=command.find(',');
    const auto verb=command.substr(0,comma);
    const auto args=comma==std::string::npos?std::string{}:command.substr(comma+1);
    if(s.eventSource!=s.code) ReadEventDocument(s,false);
    auto commandResult=[&](bool ok) {if(!command.empty()) Log("event graph: "+command+(ok?" OK":" failed"));};
    ImGui::SeparatorText(Tr("Scripts"));
    bool openFile=false;
    ImGui::BeginDisabled(s.changed);
    if(field("##script",s.filename)) {s.script={};s.ran=false;}
    if(verb=="open" && !s.changed) {s.filename=args;s.script={};openFile=true;}
    if(!s.mod.empty()) {
      std::error_code ec;
      auto dir=s.mod/"scripts";
      if(fs::canonical(dir,ec)==dir && !ec) {
        for(auto it=fs::directory_iterator(dir,ec);!ec && it!=fs::directory_iterator();it.increment(ec)) {
          auto path=it->path();
          if(path.extension()==".luau" && ImGui::Selectable(Utf8(path.filename()).c_str(),s.filename==Utf8(path.stem()))) {
            s.filename=Utf8(path.stem()); s.script={};openFile=true;
          }
        }
      }
    }
    if(ImGui::Button(Tr("Open or create")) || openFile) {
      if(writable() && s.script.Open(s.mod,"scripts",s.filename)) {
        if(s.script.existed) s.code=s.script.original;
        else {
          EventGraph graph;
          graph.Add(EventKind::Dialogue,0);
          s.code=graph.Source(s.filename,s.eventLines);
        }
        s.ran=false; s.status=Utf8(s.script.path.filename());
        ReadEventDocument(s,true);
        if(verb=="open") commandResult(true);
      } else {
        s.status=Tr("Choose a local mod and a valid file name.");
        if(verb=="open") commandResult(false);
      }
    }
    ImGui::EndDisabled();
    if(verb=="visual" || verb=="source") {s.eventVisual=verb=="visual";commandResult(true);}
    else if(verb!="open" && verb!="save" && verb!="run" && verb!="inspect" && !verb.empty())
      commandResult(EventCommand(s,verb,args));
    if(!s.mod.empty()) {
      ImGui::SeparatorText(Tr("Project"));
      for(const char* kind:{"objects","data"}) if(ImGui::TreeNode(kind)) {
        std::error_code ec;
        auto dir=s.mod/kind;
        if(fs::canonical(dir,ec)==dir && !ec) {
          for(auto it=fs::directory_iterator(dir,ec);!ec && it!=fs::directory_iterator();it.increment(ec))
            if(it->path().extension()==".json") ImGui::TextDisabled("%s",Utf8(it->path().filename()).c_str());
        }
        ImGui::TreePop();
      }
    }
    ImGui::SeparatorText(Tr("Test cases"));
    const char* cases[]={Tr("Normal"),Tr("Bag full"),Tr("Already taken")};
    for(int i=0;i<3;i++) if(ImGui::Selectable(cases[i],s.scenario==i)) {s.scenario=i;s.traceLine=0;}
    ImGui::SeparatorText(Tr("At start"));
    ImGui::TextWrapped("%s",s.scenario==1?Tr("Bag full"):Tr("Bag has space"));
    ImGui::Text("gift_taken    %d",int(s.scenario==2));
    if(s.eventVisual && s.eventGraph && std::any_of(s.eventGraph->steps.begin(),s.eventGraph->steps.end(),[](const auto& step){return step.kind==EventKind::BattleResult;})) {
      const char* states[]={Tr("No battle"),Tr("Won"),Tr("Lost")};
      ImGui::TextUnformatted(Tr("Previous battle"));
      ImGui::SetNextItemWidth(-1);
      if(ImGui::Combo("##previousBattle",&s.eventBattleResult,states,3)) s.ran=false;
    }
    ImGui::Spacing();
    ImGui::TextWrapped("%s",Tr("Temporary items and flags. No save file is used."));
    next("##code",.57f);
    ImGui::AlignTextToFramePadding();
    ImGui::TextColored({.52f,.81f,1,1},"%s.luau%s",s.filename.c_str(),s.changed?" *":"");
    ImGui::SameLine();
    ImGui::BeginDisabled(s.script.path.empty());
    if(ImGui::Button(Tr("Save")) || (editorSave_ && !s.script.path.empty()) || verb=="save") {
      bool saved=false;
      if(s.eventGraph) {
        if(auto* problem=s.eventGraph->Problem(s.entry)) s.status=Tr(problem);
        else if(s.code.size()>65536) s.status=Tr("The event script is too large to save.");
        else if(!writable() || !s.script.IsCurrent()) s.status=Tr("Save failed. Check the file for outside changes.");
        else if(!EnableEventScripts(s.mod) || !DeclareFlags(s.mod,Json::object(),{},s.eventGraph->Flags()))
          s.status=Tr("Could not update the project's script settings or flags.");
        else {save(s.script,s.code,s.changed);saved=s.status==Tr("Saved");}
      } else {save(s.script,s.code,s.changed);saved=s.status==Tr("Saved");}
      if(verb=="save") commandResult(saved);
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if(ImGui::Button(Tr("Revert"))) {
      if(s.script.existed) s.code=s.script.original;
      else if(!s.script.path.empty()) {
        EventGraph graph;
        graph.Add(EventKind::Dialogue,0);
        s.code=graph.Source(s.filename,s.eventLines);
      } else s.code=Example();
      s.changed=s.ran=false;
      ReadEventDocument(s,true);
    }
    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_Text,IM_COL32(146,225,183,255));
    auto runLabel=std::string(Tr("Run all"))+"  ["+
        (controller_?pad::ButtonName(pad::Btn::Y,padIn_.Device()):std::string("F5"))+"]";
    const bool runRequested=ImGui::Button(runLabel.c_str()) || editorRun_ || verb=="run";
    const bool ranNow=runRequested || s.firstLab;
    if(ranNow) {
      s.firstLab=false;
      const char* problem=s.eventVisual && s.eventGraph?s.eventGraph->Problem(s.entry):nullptr;
      if(problem) {s.status=Tr(problem);s.ran=false;}
      else {
        for(int i=0;i<3;i++) s.trials[i]=studio::Run(s.code,s.entry,i,s.eventBattleResult);
        s.ran=true;s.traceLine=0;
        if(runRequested && !script_.empty()) Log("script lab: ran 3 cases");
      }
      if(verb=="run") commandResult(s.ran && std::all_of(s.trials.begin(),s.trials.end(),[](const auto& trial){return trial.ok;}));
    }
    ImGui::PopStyleColor();
    if(ImGui::IsItemHovered()) ImGui::SetTooltip("%s",Tr("Run all three cases with temporary items and flags."));
    ImGui::TextUnformatted("story_function");ImGui::SameLine();
    if(field("##entry",s.entry)) {
      if(s.eventVisual && s.eventGraph) ChangeEventDocument(s);
      else s.ran=false;
    }
    auto& t=s.trials[s.scenario];
    if(s.ran && !s.traceLine && !t.lines.empty()) s.traceLine=t.lines.begin()->second;
    if(verb=="inspect") {
      const auto step=s.eventLines.find(s.traceLine);
      Log("event graph: file="+s.filename+" steps="+std::to_string(s.eventGraph?s.eventGraph->steps.size():0)+
          " selected="+std::to_string(s.eventSelection)+" active="+std::to_string(step==s.eventLines.end()?0:step->second)+
          " ran="+std::to_string(int(s.ran))+(s.ran?" message="+t.message+" battle="+t.battle:""));
    }
    auto viewButton=[&](const char* name,bool visual) {
      const bool active=s.eventVisual==visual;
      if(active) ImGui::PushStyleColor(ImGuiCol_Button,ImGui::GetStyleColorVec4(ImGuiCol_HeaderActive));
      if(ImGui::Button(Tr(name))) s.eventVisual=visual;
      if(active) ImGui::PopStyleColor();
    };
    viewButton("Luau source",false);ImGui::SameLine();viewButton("Visual event",true);
    if(s.eventVisual && s.eventGraph) {
      ImGui::SameLine();
      ImGui::BeginDisabled(s.eventGraph->steps.size()>=EventGraph::MaxSteps);
      if(ImGui::Button(Tr("Add step"))) ImGui::OpenPopup("##eventSteps");
      ImGui::EndDisabled();
      if(ImGui::BeginPopup("##eventSteps")) {
        for(int i=0;i<=int(EventKind::Reward);++i) {
          const auto kind=EventKind(i);
          if(ImGui::MenuItem(EventKindName(kind))) {
            s.eventSelection=s.eventGraph->Add(kind,s.eventSelection);
            s.eventInspector=true;
            ChangeEventDocument(s);
          }
        }
        ImGui::EndPopup();
      }
    }
    float sourceHeight=ImGui::GetContentRegionAvail().y*.65f;
    if(s.eventVisual && s.eventGraph) EventCanvas(s,sourceHeight,scale_);
    else if(s.eventVisual) {
      ImGui::BeginChild("##noEvent",{0,sourceHeight},ImGuiChildFlags_Borders);
      ImGui::TextWrapped("%s",Tr("This file contains custom Luau. Create a new script to build a visual event."));
      ImGui::EndChild();
    } else {
      ImGui::PushFont(fonts_.code && ImGui::GetContentRegionAvail().x>610*scale_?fonts_.code:fonts_.body);
      if(ScriptSource(s.code,sourceHeight,s.ran?s.traceLine:0)) {s.changed=true;s.ran=false;}
      ImGui::PopFont();
    }
    if(ImGui::BeginTabBar("##log",ImGuiTabBarFlags_DrawSelectedOverline)) {
      if(ImGui::BeginTabItem(Tr("Run history"))) {
        ImGui::BeginChild("##events",{0,0},ImGuiChildFlags_NavFlattened);
        if(s.ran) for(size_t i=0;i<t.trace.size();++i) {
          ImGui::PushID(int(i));
          if(auto event=t.lines.find(i);event!=t.lines.end()) {
            auto label=std::to_string(event->second);
            if(ImGui::Selectable(label.c_str(),s.traceLine==event->second,0,{40*scale_,0})) s.traceLine=event->second;
          } else ImGui::TextDisabled("    -");
          ImGui::PopID();ImGui::SameLine();
          ImGui::TextWrapped("%s",t.trace[i].c_str());
        }
        ImGui::EndChild();
        ImGui::EndTabItem();
      }
      if(ImGui::BeginTabItem(Tr("Problems"))) {
        if(s.ran) for(int i=0;i<3;i++) if(!s.trials[i].ok)
          ImGui::TextWrapped("%s   %s",cases[i],s.trials[i].error.c_str());
        if(s.ran && std::all_of(s.trials.begin(),s.trials.end(),[](const auto& trial){return trial.ok;}))
          ImGui::TextDisabled("%s",Tr("No script errors in the three test cases."));
        ImGui::EndTabItem();
      }
      ImGui::EndTabBar();
    }
    next("##result",0);
    if(ImGui::BeginTabBar("##inspector",ImGuiTabBarFlags_DrawSelectedOverline)) {
      if(s.eventVisual && s.eventGraph) {
        if(ImGui::BeginTabItem(Tr("Step"),nullptr,s.eventInspector && !ranNow?ImGuiTabItemFlags_SetSelected:0)) {
          if(EventInspector(s,scale_)) ChangeEventDocument(s);
          ImGui::EndTabItem();
        }
        s.eventInspector=false;
      }
      if(ImGui::BeginTabItem(Tr("Test result"),nullptr,ranNow?ImGuiTabItemFlags_SetSelected:0)) {
        ImGui::TextUnformatted(cases[s.scenario]);
        if(s.ran) {
          if(!t.ok) ImGui::TextWrapped("%s",t.error.c_str());
          else ImGui::TextColored({.53f,.92f,.72f,1},"%s",Tr("Run completed"));
          ImGui::SeparatorText(Tr("Player message"));
          ImGui::TextWrapped("%s",t.message.empty()?Tr("No message"):t.message.c_str());
          ImGui::SeparatorText(Tr("Before / after"));
          if(ImGui::BeginTable("##diff",3,ImGuiTableFlags_BordersInnerH)) {
            ImGui::TableSetupColumn(Tr("Value"),ImGuiTableColumnFlags_WidthStretch,2);
            ImGui::TableSetupColumn(Tr("Before"),ImGuiTableColumnFlags_WidthFixed,ImGui::CalcTextSize(Tr("Before")).x+4*scale_);
            ImGui::TableSetupColumn(Tr("After"),ImGuiTableColumnFlags_WidthFixed,ImGui::CalcTextSize(Tr("After")).x+4*scale_);
            ImGui::TableHeadersRow();
            auto change=[](const char* key,int before,int after) {
              ImGui::TableNextColumn();ImGui::TextWrapped("%s",key);
              ImGui::TableNextColumn();ImGui::Text("%d",before);
              ImGui::TableNextColumn();ImGui::TextColored(before!=after?ImVec4(.55f,.9f,.75f,1):ImVec4(.82f,.85f,.89f,1),"%d",after);
            };
            change(Tr("Super Potion"),t.before,t.after);change("gift_taken",s.scenario==2,t.taken);
            for(const auto& [id,count]:t.items) if(id!=22) change((std::string(Tr("Item"))+" "+std::to_string(id)).c_str(),0,count);
            ImGui::EndTable();
          }
          if(!t.status.empty()) {
            ImGui::SeparatorText("give_item");
            ImGui::Text("result.status     %s",t.status.c_str());
            ImGui::Text("result.given      %d",t.given);
            ImGui::Text("result.left       %d",t.left);
          }
          if(!t.battle.empty()) {
            ImGui::SeparatorText(Tr("Queued battle"));
            ImGui::TextWrapped("%s",t.battle.c_str());
          }
          ImGui::SeparatorText(Tr("Test cases"));
          for(int i=0;i<3;i++) {
            ImGui::TextColored(s.trials[i].ok?ImVec4(.52f,.88f,.72f,1):ImVec4(1,.53f,.45f,1),"%s",s.trials[i].ok?"OK":"!");
            ImGui::SameLine();
            if(ImGui::Selectable(cases[i],s.scenario==i)) {s.scenario=i;s.traceLine=0;}
          }
        } else ImGui::TextDisabled("%s   F5",Tr("Run all"));
        ImGui::EndTabItem();
      }
      if(ImGui::BeginTabItem(Tr("API reference"))) {
        DrawScriptApiReference(s.entry,fonts_.code?fonts_.code:fonts_.body);
        ImGui::EndTabItem();
      }
      ImGui::EndTabBar();
    }
    ImGui::EndChild();
    return;
  }

  auto& room=s.room;
  auto& view=room.view;
  ImGui::SeparatorText(Tr("Room Builder"));
  ImGui::BeginDisabled(s.dirty);
  field("##archive",s.archive);
  if(ImGui::Button(Tr("Load room")) || (s.firstRoom && !DiscPath().empty())) {
    s.firstRoom=false;
    Document doc;
    try {
      if(!s.mod.empty() && (!writable() || !doc.Open(s.mod,"objects",s.archive))) throw std::runtime_error("objects");
      auto data=doc.existed?Json::parse(doc.original):Json::object();
      if(data.kind!=Json::Obj) throw std::runtime_error("objects");
      for(auto kind:{"chests","people"}) if(auto* list=data.find(kind)) {
        if(list->kind!=Json::Arr) throw std::runtime_error(kind);
        for(auto& row:list->a) if(row.kind!=Json::Obj) throw std::runtime_error(kind);
      }
      if(!room.Load(DiscPath(),s.archive)) throw std::runtime_error("disc");
      StopLive();showGame_=false;captureRoom_.clear();
#ifndef __ANDROID__
      if(script_.empty()) liveEnabled_=true;
#endif
      s.objects=std::move(doc);s.data=std::move(data);s.loaded=s.archive;
      s.history.clear();s.future.clear();s.selected=-1;s.render=true;s.status=s.loaded;
      for(auto kind:{"chests","people"}) if(auto* list=s.data.find(kind);list && !list->a.empty()) {
        s.group=kind;s.selected=0;break;
      }
      s.timeline={};s.timeline.home=view;s.timeline.floor=s.loaded=="M3_out"?132:-1;
    } catch(const std::exception&) {s.status=Tr("Check the disc, room name and object file.");}
  }
  ImGui::EndDisabled();
  ImGui::SeparatorText(Tr("Scene"));
  ImGui::SetNextItemWidth(-1);
  ImGui::InputTextWithHint("##filter",Tr("Find object..."),&s.filter);
  if(!s.loaded.empty()) ImGui::TextDisabled("%s   /   %zu",s.loaded.c_str(),room.mesh.size());
  for(std::string kind:{"people","chests"}) if(auto* list=s.data.find(kind)) {
    ImGui::SetNextItemOpen(true,ImGuiCond_Once);
    if(!ImGui::CollapsingHeader(kind=="people"?Tr("People"):Tr("Chests"))) continue;
    ImGui::PushID(kind.c_str());
    for(int i=0;i<int(list->a.size());i++) {
      ImGui::PushID(i);
      auto name=list->a[i].find("name");
      if(name && Lower(name->s).find(Lower(s.filter))==std::string::npos) {ImGui::PopID(); continue;}
      if(ImGui::Selectable(name?name->s.c_str():kind.c_str(),kind==s.group && s.selected==i)) {
        s.group=kind;s.selected=i;
      }
      ImGui::PopID();
    }
    ImGui::PopID();
  }
  if(!s.loaded.empty()) {
    if(ImGui::Selectable(Tr("View"),s.selected<0)) {s.selected=-1;s.axis=-1;}
    for(int i=0;i<int(s.timeline.keys.size());++i) {
      auto& key=s.timeline.keys[i];
      ImGui::PushID(i);
      if(ImGui::Selectable(("Camera   /   "+std::to_string(key.tick)).c_str(),key.tick==s.timeline.cursor)) {
        s.timeline.cursor=key.tick;view=key.view;s.render=true;
      }
      ImGui::PopID();
    }
  }
  if(!s.loaded.empty()) ImGui::InputInt(Tr("Floor ID"),&s.timeline.floor);
  ImGui::SeparatorText(Tr("Layers"));
  s.render|=ImGui::Checkbox(Tr("Walkable floor"),&s.collision);
  ImGui::Checkbox(Tr("People"),&s.showPeople);
  ImGui::Checkbox(Tr("Chests"),&s.showChests);
  ImGui::Checkbox(Tr("Camera paths"),&s.showPaths);
  ImGui::SeparatorText(Tr("View"));
  ImGui::TextWrapped("%s",Tr("Right drag to orbit. Middle drag to pan. Scroll to zoom."));
  next("##viewport",.59f);
  if(s.loaded.empty()) {
    ImGui::TextWrapped("%s",Tr("Load a room from the disc. Choose a local mod to save changes."));
    ImGui::EndChild();return;
  }
  ImGui::BeginDisabled(s.objects.path.empty());
  auto add=[&](const char* kind) {
    Point p=view.center;
    if(room.Ground(p) || room.Pick(.5f,.5f,p)) s.Add(kind,p);
    else s.status=Tr("Center the view on a walkable floor.");
  };
  if(ImGui::Button(Tr("Add chest"))) add("chests");
  ImGui::SameLine();
  if(ImGui::Button(Tr("Add person"))) add("people");
  ImGui::SameLine();
  ImGui::BeginDisabled(s.history.empty());
  if(ImGui::Button(Tr("Undo")) || editorUndo_) s.Undo();
  ImGui::EndDisabled();
  ImGui::SameLine();
  ImGui::BeginDisabled(s.future.empty());
  if(ImGui::Button(Tr("Redo")) || editorRedo_) s.Redo();
  ImGui::EndDisabled();
  ImGui::SameLine();
  if(ImGui::Button(Tr("Save")) || (editorSave_ && !s.objects.path.empty())) {
    if(writable() && DeclareFlags(s.mod,s.data)) save(s.objects,s.data.dump(2)+"\n",s.dirty);
    else s.status=Tr("Check data/story_flags.json and the flag names.");
    if(!s.dirty) {s.history.clear();s.future.clear();}
  }
  ImGui::EndDisabled();
  ImGui::SameLine();
  ImGui::BeginDisabled(!s.dirty);
  if(ImGui::Button(Tr("Revert")) && !s.history.empty()) {
    s.data=std::move(s.history.front());s.history.clear();s.future.clear();s.selected=-1;s.dirty=false;
  }
  ImGui::EndDisabled();
  if(ImGui::GetContentRegionAvail().x>810*scale_) ImGui::SameLine();
  ImGui::RadioButton(Tr("Select"),&s.tool,0);ImGui::SameLine();
  ImGui::RadioButton(Tr("Move"),&s.tool,1);ImGui::SameLine();
  ImGui::RadioButton(Tr("Rotate"),&s.tool,2);
  if(s.render && (!liveImage_ || s.collision)) {
    if(studioImage_) SDL_DestroyTexture(studioImage_);
    studioImage_=MakeTexture(renderer_,room.Draw(s.collision));s.render=false;
  }
  auto number=[](const Json& row,const char* key) {
    auto* a=row.find(key);
    float n=!a?0:a->kind==Json::Num?std::strtof(a->s.c_str(),nullptr):float(a->i);
    return std::isfinite(n)?std::clamp(n,-100000.f,100000.f):0.f;
  };
  auto point=[&](const Json& row){return Point{number(row,"x"),number(row,"y"),number(row,"z")};};
  auto place=[](Json& row,Point p) {
    row.set("x",int(std::round(p.x))); row.set("y",int(std::round(p.y))); row.set("z",int(std::round(p.z)));
  };
#ifndef __ANDROID__
  ImGui::BeginDisabled(!game_.editorScenario || (trial_ && !live_.data));
  if(ImGui::Checkbox(Tr("Live view"),&liveEnabled_)) {showGame_=false;if(!liveEnabled_) StopLive();}
  ImGui::EndDisabled();
  ImGui::SameLine();
#endif
  ImGui::BeginDisabled((trial_ && !live_.data) || !game_.editorScenario || s.timeline.floor<0 || s.timeline.floor>65535);
  bool capture=testRequest_=="capture";
  if(ImGui::Button(Tr("Test from here")) || testRequest_=="room" || capture) {
    StopLive();
    if(capture) liveEnabled_=false;
    Point start=s.Selection()?point(*s.Selection()):view.center;
    if(s.Selection()) {
      auto nearby=start;nearby.x-=5;nearby.z+=5;
      if(room.Ground(nearby) && std::abs(nearby.y-start.y)<3) start=nearby;
      else start.z+=5;
    }
    if(room.Ground(start)) StartTrial(false,capture,std::to_string(start.x)+","+std::to_string(start.y)+","+std::to_string(start.z));
    else StartTrial(false,capture);
  }
  ImGui::EndDisabled();
  UpdateLive();
  bool live=liveImage_ && !s.collision;
  if(live_.data) {
    ImGui::SameLine();
    if(liveImage_ && !s.collision) ImGui::TextColored({.52f,.89f,.68f,1},"%s   %u",Tr("Frame"),liveFrame_);
    else if(s.collision) ImGui::TextDisabled("%s",Tr("Walkable floor"));
    else ImGui::TextDisabled("%s",Tr("Working..."));
  }
  if(gameView_ && s.loaded==captureRoom_ && !liveEnabled_) {
    ImGui::SameLine();
    ImGui::Checkbox(Tr("Show capture"),&showGame_);
  }
  if(showGame_ && gameView_) {
    auto space=ImGui::GetContentRegionAvail();
    float width=std::min(space.x,std::max(140.f,space.y-3*ImGui::GetFrameHeightWithSpacing())*gameAspect_);
    ImGui::SetCursorPosX(ImGui::GetCursorPosX()+(space.x-width)/2);
    ImGui::Image(TexId(gameView_),{width,width/gameAspect_});
  } else if(live || studioImage_) {
    auto origin=ImGui::GetCursorScreenPos();
    auto space=ImGui::GetContentRegionAvail();
    float ratio=live?float(liveImage_->w)/liveImage_->h:1.25f;
    float w=std::min(space.x,std::max(165.f,(space.y-2.5f*ImGui::GetFrameHeightWithSpacing())*ratio)),h=w/ratio;
    origin.x+=(space.x-w)/2;
    ImGui::SetCursorScreenPos(origin);
    ImGui::Image(TexId(live?liveImage_:studioImage_),{w,h});
    auto& io=ImGui::GetIO();
    auto* draw=ImGui::GetWindowDrawList();
    draw->PushClipRect(origin,{origin.x+w,origin.y+h},true);
    bool hover=ImGui::IsItemHovered();
    auto screen=[&](Point a) {
      auto q=view.project(a);
      if(live) {
        float f=liveDistance_/std::max(.01f,liveDistance_-q.z);
        return ImVec2{origin.x+w*(.5f+(q.x-View::width*.5f)*f/View::width),
                      origin.y+h*(.5f+(q.y-View::height*.5f)*f*liveAspect_/View::width)};
      }
      return ImVec2{origin.x+q.x*w/View::width,origin.y+q.y*h/View::height};
    };
    if(s.showPaths) {
      ImVec2 last{};
      for(auto& key:s.timeline.keys) {
        auto p=screen(key.view.center);
        if(&key!=&s.timeline.keys.front()) draw->AddLine(last,p,IM_COL32(255,191,94,255),2);
        draw->AddCircleFilled(p,4,IM_COL32(255,191,94,255));last=p;
      }
    }
    bool pressed=hover && ImGui::IsMouseClicked(0);
    if(!ImGui::IsMouseDown(0)) {s.drag=false;s.axis=-1;}
    if(pressed) s.axis=-1;
    for(std::string kind:{"people","chests"}) if(auto* list=s.data.find(kind)) {
      if(kind=="people"?!s.showPeople:!s.showChests) continue;
      for(int i=0;i<int(list->a.size());i++) {
        auto pos3=point(list->a[i]);
        if(live && view.project(pos3).z>=liveDistance_) continue;
        ImVec2 p=screen(pos3);
        if(pressed && std::hypot(io.MousePos.x-p.x,io.MousePos.y-p.y)<13*scale_) {
          s.selected=i;s.group=kind;
          s.axis=s.tool==2?4:s.tool==1?3:-1;
          s.start=point(list->a[i]);s.deltaX=number(list->a[i],"angle");
        }
        if(!live) {
        draw->AddCircleFilled(p,9*scale_,IM_COL32(25,30,40,255));
        if(kind=="people") {
          draw->AddCircleFilled({p.x,p.y-9},5,IM_COL32(130,221,255,255));
          draw->AddRectFilled({p.x-6,p.y-3},{p.x+6,p.y+6},IM_COL32(70,180,232,255),3);
        } else {
          draw->AddRectFilled({p.x-12,p.y-9},{p.x+12,p.y+7},IM_COL32(107,59,41,255),3);
          draw->AddRect({p.x-12,p.y-9},{p.x+12,p.y+7},IM_COL32(255,205,112,255),3,0,2);
          draw->AddLine({p.x-11,p.y-2},{p.x+11,p.y-2},IM_COL32(255,205,112,255),2);
          draw->AddRectFilled({p.x-2,p.y-4},{p.x+2,p.y+1},IM_COL32(255,219,121,255));
        }
        }
        if(s.group==kind && s.selected==i) {
          draw->AddCircle(p,17*scale_,IM_COL32_WHITE,24,2);
          if(auto* name=list->a[i].find("name")) {
            auto size=ImGui::CalcTextSize(name->s.c_str());
            draw->AddRectFilled({p.x+15,p.y-34},{p.x+27+size.x,p.y-12},IM_COL32(24,28,34,235),3);
            draw->AddText({p.x+21,p.y-31},IM_COL32_WHITE,name->s.c_str());
          }
          if(s.tool==2) draw->AddCircle(p,27,IM_COL32(250,194,89,255),40,2);
          if(s.tool==1) for(int j=0;j<3;j++) {
            auto axis=point(list->a[i]);float d=view.span*.08f;
            (j==0?axis.x:j==1?axis.y:axis.z)+=d;
            auto end=screen(axis);
            auto color=j==0?IM_COL32(255,105,91,255):j==1?IM_COL32(116,245,153,255):IM_COL32(92,180,255,255);
            float dx=end.x-p.x,dy=end.y-p.y,len=std::hypot(dx,dy);
            if(len<6) continue;
            float a=dx/len,b=dy/len;
            draw->AddLine(p,end,color,2.5f);
            draw->AddTriangleFilled(end,{end.x-11*a-5*b,end.y-11*b+5*a},{end.x-11*a+5*b,end.y-11*b-5*a},color);
            float u=io.MousePos.x-p.x,v=io.MousePos.y-p.y,along=u*a+v*b;
            if(pressed && along>12 && along<len+5 && std::abs(u*b-v*a)<7) {
              s.axis=j;s.start=point(list->a[i]);
              s.deltaX=a*d/len;s.deltaY=b*d/len;
            }
          }
        }
      }
    }
    draw->PopClipRect();
    if(!ImGui::IsMouseDown(0)) s.drag=false;
    if(hover) {
      if(io.MouseWheel) {view.span=std::clamp(view.span*std::pow(.85f,io.MouseWheel),20.f,20000.f);s.render=true;}
      if(ImGui::IsMouseDragging(1)) {
        view.yaw=std::remainder(view.yaw+io.MouseDelta.x*.4f,360.f);
        view.elevation=std::clamp(view.elevation+io.MouseDelta.y*.4f,10.f,90.f);s.render=true;
      }
      if(ImGui::IsMouseDragging(2)) {
        auto p=view.unproject(400-io.MouseDelta.x*800/w,320-io.MouseDelta.y*(live?800/liveAspect_:640)/h,0);
        view.center.x=p.x;view.center.z=p.z;s.render=true;
      }
      if(s.Selection() && s.axis>=0 && ImGui::IsMouseDragging(0)) {
        auto delta=ImGui::GetMouseDragDelta();
        auto p=s.start;
        bool valid=true;
        float fine=io.KeyShift?.1f:1.f;
        if(s.axis<3) (s.axis==0?p.x:s.axis==1?p.y:p.z)+=(delta.x*s.deltaX+delta.y*s.deltaY)*fine;
        if(s.axis==3) {
          float u=(io.MousePos.x-origin.x)/w,v=(io.MousePos.y-origin.y)/h;
          valid=live?room.PickLive(u,v,liveDistance_,liveAspect_,p):room.Pick(u,v,p);
        }
        if(valid) {
          if(!s.drag) s.Change();
          s.drag=true;
          if(s.axis==4) s.Selection()->set("angle",int(std::round(s.deltaX+delta.x*fine))%360);
          else place(*s.Selection(),p);
        }
      }
    }
  }
  auto& line=s.timeline;
  if(ImGui::Button(Tr("Reset view"))) {view=line.home;s.render=true;}
  ImGui::SameLine();
  ImGui::BeginDisabled(line.keys.size()>=60);
  if(ImGui::Button(Tr("Add camera key"))) {
    int tick=line.keys.empty()?0:line.keys.back().tick+60;
    if(tick<=3540) {line.keys.push_back({view,tick});line.cursor=tick;}
  }
  ImGui::EndDisabled();
  if(!line.keys.empty()) {
    ImGui::SameLine();
    if(ImGui::Button(Tr("Remove key"))) line.keys.pop_back();
  }
  if(line.keys.size()>1) {
    if(ImGui::SliderInt(Tr("Preview"),&line.cursor,0,line.keys.back().tick)) {
      view=line.Preview(line.cursor);s.render=true;
    }
    for(size_t i=1;i<line.keys.size();i++) {
      ImGui::PushID(int(i));
      int hi=i+1<line.keys.size()?line.keys[i+1].tick-1:3540;
      ImGui::SliderInt(Tr("Key time"),&line.keys[i].tick,line.keys[i-1].tick+1,hi,"%d",ImGuiSliderFlags_AlwaysClamp);
      ImGui::PopID();
    }
  }
  ImGui::Separator();
  if(showGame_) ImGui::TextWrapped("%s",Tr("Game view captures the current edits. Refresh after changes."));
  else if(s.Selection()) ImGui::TextWrapped("%s",Tr("Drag an axis to move. Shift for fine adjustments. F to focus."));
  else ImGui::TextWrapped("%s",Tr("Right drag to orbit. Middle drag to pan. Scroll to zoom."));
  next("##properties",0);
  ImGui::SeparatorText(Tr("Inspector"));
  if(auto* row=s.Selection()) {
    if(auto name=row->find("name")) ImGui::TextWrapped("%s   /   %s",s.group.c_str(),name->s.c_str());
    auto p=point(*row);
    if(room.Ground(p) && std::abs(p.y-point(*row).y)<1.1f)
      ImGui::TextColored({.56f,.89f,.72f,1},"%s",Tr("On walkable floor"));
    else ImGui::TextWrapped("%s",Tr("Check floor placement"));
  } else ImGui::TextWrapped("%s",Tr("Select a person or chest to edit its properties."));
  if(ImGui::CollapsingHeader(Tr("View"),s.Selection()?0:ImGuiTreeNodeFlags_DefaultOpen)) {
  s.render|=ImGui::SliderFloat(Tr("Rotate"),&view.yaw,-180,180,"%.0f");
  s.render|=ImGui::SliderFloat(Tr("Tilt"),&view.elevation,10,90,"%.0f");
  s.render|=ImGui::SliderFloat(Tr("Zoom"),&view.span,20,20000,"%.0f",ImGuiSliderFlags_Logarithmic);
  s.render|=ImGui::SliderFloat("X##pan",&view.center.x,-10000,10000,"%.0f");
  s.render|=ImGui::SliderFloat("Z##pan",&view.center.z,-10000,10000,"%.0f");
  }
  if(!line.keys.empty()) {
    ImGui::SeparatorText(Tr("On room entry"));
    ImGui::Checkbox(Tr("Once per save"),&line.once);
    auto name="arrival_"+s.loaded;
    ImGui::BeginDisabled(s.mod.empty() || s.changed || line.floor<0 || line.floor>65535 || !Identifier(name));
    if(ImGui::Button(Tr("Create arrival script"))) {
      Document script;
      if(writable() && script.Open(s.mod,"scripts",name) && !script.existed &&
          (!line.once || DeclareFlags(s.mod,Json::object(),name)) && script.Save(line.Script(name))) {
        s.filename=s.entry=name;s.script=std::move(script);s.code=s.script.original;s.ran=false;
        s.firstLab=false;s.status=Utf8(s.script.path.filename());
      } else s.status=Tr("Save failed. Check the file for outside changes.");
    }
    ImGui::EndDisabled();
  }
  if(auto* row=s.Selection()) {
    ImGui::SeparatorText(Tr("Transform"));
    if(ImGui::Button(Tr("Focus")) || (ImGui::IsKeyPressed(ImGuiKey_F) && !ImGui::GetIO().WantTextInput)) {view.center=point(*row);view.span=std::min(view.span,145.f);s.render=true;}
    if(ImGui::GetContentRegionAvail().x>210*scale_) ImGui::SameLine();
    if(ImGui::Button(Tr("Snap to floor"))) {
      auto p=point(*row);
      if(room.Ground(p)) {s.Change();place(*row,p);}
    }
    auto label=[&](const char* key,const char* text) {
      ImGui::AlignTextToFramePadding();
      ImGui::TextUnformatted(text);
      if(ImGui::GetWindowWidth()>210*scale_) ImGui::SameLine(ImGui::GetWindowWidth()*.38f);
      ImGui::SetNextItemWidth(-1);
      return std::string("##")+key;
    };
    for(auto key:{"x","y","z","angle","count","model"}) if(auto* val=row->find(key);val && val->kind!=Json::Str) {
      const char* caption=!strcmp(key,"angle")?Tr("Facing"):!strcmp(key,"count")?Tr("Quantity"):
        !strcmp(key,"model")?Tr("Model"):!strcmp(key,"x")?"X":!strcmp(key,"y")?"Y":"Z";
      auto id=label(key,caption);
      int n=int(number(*row,key));
      if(ImGui::InputInt(id.c_str(),&n)) {
        s.Change();row->set(key,std::clamp(n,(!strcmp(key,"count")?1:-100000),100000));
      }
    }
    ImGui::SeparatorText(Tr("Properties"));
    for(auto key:{"name","item","flag","talk_lua"}) if(auto* val=row->find(key);val && val->kind==Json::Str) {
      std::string str=val->s;
      auto id=label(key,!strcmp(key,"name")?Tr("Name"):!strcmp(key,"item")?Tr("Item"):
        !strcmp(key,"flag")?Tr("Opened flag"):Tr("Talk script"));
      if(pad::InputText(id.c_str(),&str)) {s.Change();row->set(key,str);}
    }
    if(ImGui::Button(Tr("Remove"))) {
      s.Change();auto& a=s.data.find(s.group)->a;a.erase(a.begin()+s.selected);s.selected=-1;
    }
  }
  ImGui::EndChild();
}
