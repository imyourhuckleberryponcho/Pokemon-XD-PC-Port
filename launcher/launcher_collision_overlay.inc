namespace {
constexpr ImU32 walkWash=IM_COL32(75,189,152,40);
constexpr ImU32 walkLabel=IM_COL32(108,215,175,255);
constexpr ImU32 blockerLine=IM_COL32(244,122,109,225);
constexpr ImU32 exitLine=IM_COL32(119,195,252,255);

template<class Position>
void DrawRoomCollision(const studio::Design& design,ImDrawList* draw,Position position) {
  if(design.walkFloor.empty() || design.rebuild || !design.error.empty()) return;
  for(const auto& tri:design.walkFloor) {
    draw->AddTriangleFilled(position({tri.v[0],tri.v[2]}),position({tri.v[6],tri.v[8]}),
                            position({tri.v[3],tri.v[5]}),walkWash);
  }
  for(const auto& edge:design.walkBlockers)
    draw->AddLine(position(edge.start),position(edge.end),blockerLine,2.2f);
  for(const auto& edge:design.walkExits)
    draw->AddLine(position(edge.start),position(edge.end),exitLine,3.f);
}

void RoomCollisionLegend(const studio::Design& design) {
  if(design.rebuild || !design.error.empty() || design.walkFloor.empty()) {
    ImGui::TextDisabled("%s",Tr("Collision preview needs a valid room."));
    return;
  }
  const char* labels[]={Tr("Walkable"),Tr("Blockers"),Tr("Exits")};
  constexpr ImU32 colors[]={walkLabel,blockerLine,exitLine};
  for(int i=0;i<3;++i) {
    const float panelEnd=ImGui::GetCursorScreenPos().x+ImGui::GetContentRegionAvail().x;
    if(i && panelEnd-ImGui::GetItemRectMax().x>=ImGui::CalcTextSize(labels[i]).x+ImGui::GetStyle().ItemSpacing.x)
      ImGui::SameLine();
    ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(colors[i]),"%s",labels[i]);
  }
}
}
