if (m.importAutoRig && m.valid && !m.orbit.weights.empty()) {
  ImGui::SeparatorText(Tr("Weight review"));
  ImGui::BeginDisabled(m.process != nullptr);
  const auto selectWeightBone = [&](int bone) {
    m.weightBone=bone;
    const auto edit=m.weightEdits.find(bone);
    m.weightTarget=edit!=m.weightEdits.end()?edit->second.first:bone==0 && m.bones>1?1:0;
    m.weightPercent=edit!=m.weightEdits.end()?edit->second.second:100;
  };
  const auto sourceLabel=m.weightBone<0 ? std::string(Tr("Show bone weights")) : Fmt(Tr("Bone j%d"),m.weightBone);
  ImGui::SetNextItemWidth(-1);
  if (ImGui::BeginCombo("##weightSource",sourceLabel.c_str())) {
    if (ImGui::Selectable(Tr("Hide heatmap"),m.weightBone<0)) selectWeightBone(-1);
    for (int bone=0;bone<m.bones;++bone) {
      const auto label=Fmt("j%d%s",bone,m.weightEdits.contains(bone)?"  *":"");
      if (ImGui::Selectable(label.c_str(),m.weightBone==bone)) selectWeightBone(bone);
    }
    ImGui::EndCombo();
  }
  if (m.weightBone>=0) {
    const ImVec2 p=ImGui::GetCursorScreenPos();
    const float width=ImGui::GetContentRegionAvail().x, height=6*scale_;
    constexpr ImU32 cold=IM_COL32(43,78,120,255),middle=IM_COL32(55,205,194,255),hot=IM_COL32(255,129,55,255);
    auto* draw=ImGui::GetWindowDrawList();
    draw->AddRectFilledMultiColor(p,{p.x+width/2,p.y+height},cold,middle,middle,cold);
    draw->AddRectFilledMultiColor({p.x+width/2,p.y},{p.x+width,p.y+height},middle,hot,hot,middle);
    ImGui::Dummy({width,height});
    ImGui::TextUnformatted(Tr("0% influence"));
    ImGui::SameLine(std::max(ImGui::GetCursorPosX(),ImGui::GetWindowContentRegionMax().x-ImGui::CalcTextSize("100%").x));
    ImGui::TextUnformatted("100%");

    if (m.bones>1) {
      const auto targetLabel=Fmt(Tr("Move to j%d"),m.weightTarget);
      ImGui::SetNextItemWidth(-1);
      if (ImGui::BeginCombo("##weightTarget",targetLabel.c_str())) {
        for (int bone=0;bone<m.bones;++bone) if (bone!=m.weightBone &&
            ImGui::Selectable(Fmt("j%d",bone).c_str(),m.weightTarget==bone)) m.weightTarget=bone;
        ImGui::EndCombo();
      }
      ImGui::SetNextItemWidth(-1);
      ImGui::SliderInt("##weightPercent",&m.weightPercent,1,100,"%d%%",ImGuiSliderFlags_AlwaysClamp);
      if (m.orbit.restSpan>0 && ImGui::Checkbox(Tr("Paint weights"),&m.weightBrush) && m.weightBrush) m.play=false;
      if (m.weightBrush) {
        ImGui::TextWrapped("%s",Tr("Paint on the mesh to transfer influence inside the brush. The preview updates after each stroke."));
        ImGui::SetNextItemWidth(-1);
        ImGui::SliderInt("##brushRadius",&m.brushSize,1,35,Tr("Brush radius %d%%"),ImGuiSliderFlags_AlwaysClamp);
        if (strokePointCount()>=512) ImGui::TextWrapped("%s",Tr("Brush limit reached. Undo strokes or reset weights to continue."));
      } else {
        if (ImGui::Button(Tr("Apply weight correction"),{-1,0})) correctWeight();
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s",Tr("Transfer the selected percentage across the mesh."));
      }
    }
    if (m.weightEdits.contains(m.weightBone) && ImGui::Button(Tr("Reset this bone"),{-1,0})) {
      m.weightEdits.erase(m.weightBone);
      selectWeightBone(m.weightBone);
      preview();
    }
  }
  if(!m.weightStrokes.empty()) {
    if(ImGui::Button(Tr("Undo paint stroke"),{-1,0})) undoStroke();
    if(ImGui::Button(Tr("Clear paint strokes"),{-1,0})) {
      m.weightStrokes.clear();
      preview();
    }
  }
  if (!m.weightEdits.empty() || !m.weightStrokes.empty()) {
    if(!m.weightEdits.empty()) ImGui::TextDisabled(Tr("Corrected bones: %zu"),m.weightEdits.size());
    if (ImGui::Button(Tr("Reset all weights"),{-1,0})) {
      m.weightEdits.clear();
      m.weightStrokes.clear();
      selectWeightBone(m.weightBone);
      preview();
    }
  }
  ImGui::EndDisabled();
  drawDeformation();
}
