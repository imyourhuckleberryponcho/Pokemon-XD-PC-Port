void App::InitToolsIntro() {
  std::error_code ec;
  toolsIntroSeen_ = fs::exists(game_.settingsFolder / L"mod_tools_intro_seen", ec);
  if (ec || toolsIntroSeen_ || !game_.script.empty() || !found_.empty() ||
      studio::Design::HasDraft(game_.settingsFolder)) return;
  if (fs::exists(game_.settingsFolder / L"model_preview", ec) || ec ||
      fs::exists(game_.settingsFolder / L"mod_tools_window", ec) || ec) return;
  OpenToolsIntro();
}

void App::OpenToolsIntro() {
  if (toolsTab_ != ToolsIntroTab()) toolsIntroBackTab_ = toolsTab_;
  toolsIntroOpen_ = true;
  toolRequest_ = ToolsIntroTab();
  if (!toolsIntroSeen_ && !game_.playerFilesReadOnly) {
    std::error_code ec;
    fs::create_directories(game_.settingsFolder, ec);
    toolsIntroSeen_ = !ec && WriteText(game_.settingsFolder / L"mod_tools_intro_seen", "seen\n");
    if (!toolsIntroSeen_) Log("mod tools: could not save the Getting started preference");
  }
}

void App::DismissToolsIntro() {
  if (toolsTab_ == ToolsIntroTab() || toolRequest_ == ToolsIntroTab()) toolRequest_ = toolsIntroBackTab_;
  toolsIntroOpen_ = false;
}

bool App::ToolsIntroShortcut(const std::string& target) {
  if (!toolsIntroOpen_ || toolsTab_ != ToolsIntroTab()) return false;
  const int roomTab = hasModelTool_ ? 1 : 0;
  if (target == "room") toolRequest_ = roomTab;
  else if (target == "lab") toolRequest_ = roomTab + 1;
  else if (target == "pack") toolRequest_ = roomTab + 2;
  else if (hasModelTool_ && (target == "models" || target == "pokemon")) {
    if (target == "pokemon") {
      if (modelEdit_.process || meshConvert_.Busy()) return false;
      SelectModelPage(3);
    }
    toolRequest_ = 0;
  } else return false;
  return true;
}

bool App::ToolsIntroScript(const std::string& arg) {
  if (arg == "open") OpenToolsIntro();
  else if (arg == "dismiss") DismissToolsIntro();
  else if (arg == "status") {
    const int room = hasModelTool_ ? 1 : 0;
    const char* tab = toolsTab_ == ToolsIntroTab() ? "guide" : toolsTab_ < room ? "models" :
                      toolsTab_ == room ? "room" : toolsTab_ == room + 1 ? "lab" : "pack";
    Log(std::string("mod tools guide: tab=") + tab + (toolsIntroOpen_ ? " open=yes" : " open=no") +
        (toolsIntroSeen_ ? " seen=yes" : " seen=no") + " modelpage=" + std::to_string(modelEdit_.page));
  } else return ToolsIntroShortcut(arg);
  return true;
}

void App::DrawToolsIntro() {
  const float available = ImGui::GetContentRegionAvail().x;
  const float width = std::min(available, 1020 * scale_);
  ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (available - width) * .5f);
  ImGui::PushStyleColor(ImGuiCol_ChildBg, ImGui::GetStyleColorVec4(ImGuiCol_WindowBg));
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14 * scale_, 15 * scale_));
  const bool visible = ImGui::BeginChild("##toolsIntro", {width, 0}, ImGuiChildFlags_AlwaysUseWindowPadding |
                                         ImGuiChildFlags_NavFlattened);
  ImGui::PopStyleVar();
  ImGui::PopStyleColor();
  if (visible) {
    const auto& style = ImGui::GetStyle();
    const char* title = Tr("Build your first mod");
    const char* dismiss = Tr("Dismiss guide");
    const float lineWidth = ImGui::GetContentRegionAvail().x;
    const float dismissWidth = ImGui::CalcTextSize(dismiss).x + 2 * style.FramePadding.x;
    ImGui::PushFont(fonts_.title);
    const bool inlineDismiss = lineWidth > ImGui::CalcTextSize(title).x + dismissWidth + 24 * scale_;
    ImGui::TextWrapped("%s", title);
    ImGui::PopFont();
    if (inlineDismiss) {
      ImGui::SameLine();
      ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - dismissWidth);
    }
    if (ImGui::Button(dismiss)) DismissToolsIntro();
    if (DiscPath().empty()) {
      ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
      ImGui::TextWrapped("%s", Tr("Select your game disc in the launcher to build rooms or preview models from the disc."));
      ImGui::PopStyleColor();
    }
    ImGui::Dummy({0, 8 * scale_});

    const int columns = lineWidth >= 780 * scale_ ? 2 : 1;
    if (ImGui::BeginTable("##introTools", columns, ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_NoPadOuterX)) {
      ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(15 * scale_, 13 * scale_));
      auto card = [&](const char* id, const char* heading, const char* instructions, const char* button) {
        ImGui::TableNextColumn();
        ImGui::BeginChild(id, {0, 0}, ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY |
                                       ImGuiChildFlags_AlwaysUseWindowPadding | ImGuiChildFlags_NavFlattened);
        const bool illustrated=columns==2 && ImGui::GetContentRegionAvail().x>=335*scale_;
        const float top=ImGui::GetCursorPosY();
        if(illustrated) {
          auto* pen=ImGui::GetWindowDrawList();
          auto p=ImGui::GetCursorScreenPos();
          const float unit=scale_;
          p.x+=ImGui::GetContentRegionAvail().x-112*unit;
          auto at=[&](float x,float y){return ImVec2(p.x+x*unit,p.y+y*unit);};
          auto teal=IM_COL32(96,207,195,255),blue=IM_COL32(123,184,235,255),gold=IM_COL32(249,193,97,255);
          auto line=[&](float x,float y,float a,float b,ImU32 c){pen->AddLine(at(x,y),at(a,b),c,1.6f*unit);};
          pen->AddRectFilled(at(0,0),at(112,92),IM_COL32(25,33,43,255),4*unit);
          for(int x=8;x<112;x+=12) for(int y=10;y<92;y+=12)
            pen->AddCircleFilled(at(float(x),float(y)),1*unit,IM_COL32(62,78,94,255));
          const std::string kind=id;
          if(kind=="room") {
            const ImVec2 wall[]={at(48,74),at(20,74),at(20,18),at(68,18),at(68,35),at(92,35),at(92,74),at(64,74)};
            pen->AddConcavePolyFilled(wall,8,IM_COL32(63,170,159,49));
            pen->AddPolyline(wall,8,teal,0,2.4f*unit);
            for(auto v:wall) pen->AddCircleFilled(v,2.7f*unit,teal);
            line(48,74,48,58,gold);
            pen->PathArcTo(at(48,74),16*unit,-1.57f,0);
            pen->PathStroke(gold,0,1.4f*unit);
          } else if(kind=="models") {
            const ImVec2 hull[]={at(56,10),at(87,28),at(87,64),at(56,82),at(25,64),at(25,28)};
            pen->AddConvexPolyFilled(hull,6,IM_COL32(88,147,205,42));
            pen->AddPolyline(hull,6,blue,ImDrawFlags_Closed,1.7f*unit);
            for(auto v:hull) {pen->AddLine(v,at(56,46),blue,unit);pen->AddCircleFilled(v,2.7f*unit,blue);}
            line(43,63,56,46,gold);line(56,46,68,25,gold);
            for(auto v:{at(43,63),at(56,46),at(68,25)}) pen->AddCircleFilled(v,3.7f*unit,gold);
          } else if(kind=="lab") {
            line(56,29,56,44,blue);line(26,44,85,44,blue);
            line(26,44,26,61,teal);line(85,44,85,61,gold);
            auto node=[&](float x,float y,ImU32 c) {
              pen->AddRectFilled(at(x-16,y-9),at(x+16,y+9),IM_COL32(38,55,75,255),3*unit);
              pen->AddRect(at(x-16,y-9),at(x+16,y+9),c,3*unit,0,1.5f*unit);
              line(x-8,y,x+8,y,c);
            };
            node(56,20,blue);node(26,70,teal);node(85,70,gold);
          } else {
            pen->AddRectFilled(at(29,13),at(83,79),IM_COL32(39,54,69,255),3*unit);
            pen->AddRect(at(29,13),at(83,79),blue,3*unit,0,1.5f*unit);
            for(int y:{28,46,64}) {
              line(37,y,41,y+4,teal);line(41,y+4,48,y-4,teal);line(55,y,74,y,blue);
            }
          }
          ImGui::PushTextWrapPos(ImGui::GetCursorPosX()+ImGui::GetContentRegionAvail().x-128*unit);
        }
        ImGui::PushFont(fonts_.nav);
        ImGui::TextColored({.62f,.83f,.97f,1.f},"%s",heading);
        ImGui::PopFont();
        if(!illustrated) ImGui::PushTextWrapPos(0);
        ImGui::TextUnformatted(instructions);
        if(illustrated) {
          ImGui::PopTextWrapPos();
          ImGui::SetCursorPosY(std::max(ImGui::GetCursorPosY(),top+98*scale_));
        } else ImGui::PopTextWrapPos();
        ImGui::Dummy({0, 4 * scale_});
        if (ImGui::Button(button)) ToolsIntroShortcut(id);
      };
      card("room", Tr("Room Builder"),
           Tr("Choose Reading room to explore a furnished example, then move a piece of furniture and try Walk."),
           Tr("Open Room Builder"));
      ImGui::EndChild();
      if (hasModelTool_) {
        const char* pokemon = Tr("Create Pokémon");
        card("models", Tr("Models"),
             Tr("Import a mesh or open Create Pokémon to edit a species, change its moves and add wild encounters."),
             Tr("Open Models"));
        if (ImGui::GetContentRegionAvail().x >= ImGui::GetItemRectSize().x + style.ItemSpacing.x +
                                                 ImGui::CalcTextSize(pokemon).x + 2 * style.FramePadding.x)
          ImGui::SameLine();
        ImGui::BeginDisabled(modelEdit_.process || meshConvert_.Busy());
        if (ImGui::Button(pokemon)) ToolsIntroShortcut("pokemon");
        ImGui::EndDisabled();
        ImGui::EndChild();
      }
      card("lab", Tr("Script Lab"),
           Tr("Choose Create gift mod to open a starter script. Press F5 to run its test cases and inspect the results."),
           Tr("Open Script Lab"));
      ImGui::EndChild();
      card("pack", Tr("Check and pack"),
           Tr("Select a saved project and choose Check this mod. Review the report, then use Pack for sharing to make a ZIP."),
           Tr("Open Check and pack"));
      ImGui::EndChild();
      ImGui::PopStyleVar();
      ImGui::EndTable();
    }
  }
  ImGui::EndChild();
}
