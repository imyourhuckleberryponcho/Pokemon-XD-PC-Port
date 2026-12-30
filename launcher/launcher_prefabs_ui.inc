void App::DrawRoomPrefabs() {
  using namespace studio;
  auto& ui=roomPrefabs_;
  auto& d=design_;
  if(ui.open) {
    ui.open=false;
    ui.names=FurniturePrefab::List(game_.settingsFolder);
    ui.name.clear();
    ui.error.clear();
    ImGui::OpenPopup("###furniturePrefabs");
  }
  const auto* viewport=ImGui::GetMainViewport();
  ImGui::SetNextWindowSize({std::min(400*scale_,viewport->WorkSize.x-24*scale_),0},ImGuiCond_Appearing);
  if(!ImGui::BeginPopupModal(Lbl(Tr("Furniture groups"),"furniturePrefabs").c_str(),nullptr,
                            ImGuiWindowFlags_AlwaysAutoResize|ImGuiWindowFlags_NoSavedSettings)) return;
  const auto count=d.SelectionSize();
  if(count) {
    ImGui::SeparatorText(Tr("Save selection"));
    ImGui::TextDisabled("%zu %s",count,Tr("selected"));
    ImGui::TextUnformatted(Tr("Group name"));
    ImGui::SetNextItemWidth(-1);
    pad::InputText("##groupName",&ui.name);
    if(!FurniturePrefab::ValidName(ui.name)) ImGui::TextWrapped("%s",Tr("Use up to 40 letters, numbers, spaces, hyphens or underscores."));
    ImGui::BeginDisabled(!FurniturePrefab::ValidName(ui.name));
    ImGui::PushStyleColor(ImGuiCol_Button,IM_COL32(35,104,103,255));
    if(ImGui::Button(Tr("Save group"))) {
      if(d.SavePrefab(game_.settingsFolder,ui.name)) {
        ui.names=FurniturePrefab::List(game_.settingsFolder);
        ui.name.clear();
        ui.error.clear();
      } else ui.error=Tr("Could not save the group. Check the name is unused and its models are available.");
    }
    ImGui::PopStyleColor();
    ImGui::EndDisabled();
  } else {
    ImGui::TextWrapped("%s",Tr("Shift-click furniture in the floor plan to select a group to save."));
  }
  ImGui::SeparatorText(Tr("Saved groups"));
  if(!ui.names.empty()) ImGui::TextWrapped("%s",Tr("Select a group, then click the floor to place it. Press R to rotate."));
  if(ui.names.empty()) ImGui::TextDisabled("%s",Tr("No saved groups"));
  else {
    ImGui::BeginChild("##savedFurnitureGroups",{0,std::min(float(ui.names.size()),6.f)*ImGui::GetFrameHeightWithSpacing()+12*scale_},ImGuiChildFlags_Borders);
    for(size_t i=0;i<ui.names.size();++i) {
      ImGui::PushID(int(i));
      const auto& name=ui.names[i];
      const bool usingGroup=d.tool==Design::Stamp && d.prefab.name==name;
      if(ImGui::Selectable(name.c_str(),usingGroup,0,{0,ImGui::GetFrameHeight()})) {
        if(d.ChoosePrefab(game_.settingsFolder,name)) {
          studio_.status.clear();
          ImGui::CloseCurrentPopup();
        } else ui.error=Tr("Could not open the group. Check its files and imported models.");
      }
      ImGui::PopID();
    }
    ImGui::EndChild();
  }
  if(!ui.error.empty()) {
    ImGui::PushStyleColor(ImGuiCol_Text,IM_COL32(255,181,115,255));
    ImGui::TextWrapped("%s",ui.error.c_str());
    ImGui::PopStyleColor();
  }
  if(ImGui::Button(Tr("Close"))) ImGui::CloseCurrentPopup();
  ImGui::EndPopup();
}
