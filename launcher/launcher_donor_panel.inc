if(m.mesh!=m.rankedMesh || m.importPitch!=m.rankedPitch || m.importYaw!=m.rankedYaw) m.matches.clear();
ImGui::Spacing();
ImGui::SeparatorText(Tr("Skeleton fit"));
const bool ready=m.valid && !m.process && !m.importFitDirty;
ImGui::BeginDisabled(!ready);
if(ImGui::Button(Tr("Compare motions"),{-1,0}) || (ready && m.compareRequest=="compare")) {
  m.compareRequest.clear();
  start(6,{"compare",Utf8(m.work)});
}
ImGui::BeginDisabled(m.disc.empty());
if(ImGui::Button(Tr("Find similar bases"),{-1,0}) || (ready && m.compareRequest=="recommend")) {
  m.compareRequest.clear();
  start(5,{"recommend",m.disc,Utf8(m.work)});
}
ImGui::EndDisabled();
ImGui::EndDisabled();
if(!m.matches.empty()) {
  ImGui::TextWrapped("%s",Tr("Closest proportions first"));
  const bool locked=!m.offsets.empty() || !m.weightEdits.empty() || !m.weightStrokes.empty() || previewOnlyMotion;
  if(locked) ImGui::TextWrapped("%s",Tr("Clear motion and weight edits before switching bases."));
  ImGui::BeginDisabled(locked || m.process || m.importFitDirty);
  for(auto& name:m.matches) {
    auto path=PathOf(name);
    auto label=m.modelLabels.count(name)?m.modelLabels.at(name):Utf8(path.stem()).substr(4);
    label[0]=char(std::toupper(static_cast<unsigned char>(label[0])));
    if((ImGui::Selectable(label.c_str(),m.base==path) || m.compareRequest=="trybest") && path!=m.base && !locked && !m.process) {
      m.compareRequest.clear();
      m.base=path;
      m.slot=m.slots=m.weightTarget=0;
      m.weightBone=-1;
      m.bone=0; m.position=0; m.restoreFrame=-1;
      m.undo.clear(); m.redo.clear();
      m.orbitReady=m.valid=false;
      m.assignments.clear(); m.donors.clear(); m.donorSlots.clear();
      resetBoneMapping();
      preview();
      break;
    }
    if(ImGui::IsItemHovered()) ImGui::SetTooltip("%s",name.c_str());
  }
  ImGui::EndDisabled();
}
const auto title=Lbl(Tr("Compare motions"),"rig_compare");
if(m.compareOpen) { ImGui::OpenPopup(title.c_str()); m.compareOpen=false; }
const auto display=ImGui::GetIO().DisplaySize;
const int rows=m.previousBase.empty()?1:2;
const float cell=std::clamp(std::min((display.x-120*scale_)/4,(display.y-236*scale_)/rows),60.f,248.f*scale_);
ImGui::SetNextWindowSize({cell*4+88*scale_,0},ImGuiCond_Always);
if(ImGui::BeginPopupModal(title.c_str(),nullptr,ImGuiWindowFlags_AlwaysAutoResize|ImGuiWindowFlags_NoSavedSettings)) {
  const char* labels[]={Tr("Idle"),Tr("Physical attack"),Tr("Special attack"),Tr("Faint")};
  m.compareTime=std::fmod(m.compareTime+ImGui::GetIO().DeltaTime*.55f,1.f);
  const int frame=std::min(15,int(m.compareTime*16));
  const float x=(frame%4)*.25f,y=(frame/4)*.25f;
  for(int r=0;r<rows;++r) {
    const auto& base=r?m.previousBase:m.compareBase;
    auto found=m.modelLabels.find(base+".fsys");
    auto caption=std::string(r?Tr("Previous"):Tr("Current"))+"    /    "+(found==m.modelLabels.end()?base:found->second);
    ImGui::SeparatorText(caption.c_str());
    ImGui::PushID(r);
    if(ImGui::BeginTable("##motions",4,ImGuiTableFlags_SizingStretchSame|ImGuiTableFlags_BordersInnerV)) {
      for(int i=0;i<4;++i) {
        ImGui::TableNextColumn();
        ImGui::TextUnformatted(labels[i]);
        auto* texture=m.comparison[4*r+i];
        if(texture) ImGui::Image(TexId(texture),{cell,cell},{x,y},{x+.25f,y+.25f});
        else ImGui::TextDisabled("%s",Tr("Unavailable"));
      }
      ImGui::EndTable();
    }
    ImGui::PopID();
  }
  ImGui::TextWrapped("%s",Tr("Motions play in sync. Try another base and compare again to see both versions."));
  if(ImGui::Button(Tr("Back to import")) || m.compareRequest=="closecompare") {
    m.compareRequest.clear();
    ImGui::CloseCurrentPopup();
  }
  ImGui::EndPopup();
}
