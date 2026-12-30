void App::FinishDraft() {
  if(draftState_.owns) studio::Design::DiscardDraft(game_.settingsFolder);
  draftState_={};
  planInput_={};
}
void App::TrackDraft() {
  using namespace studio;
  auto& d=design_;
  auto& state=draftState_;
  if(!d.active) return;
  if(!d.changed && d.stroke.empty()) {
    if(state.owns) FinishDraft();
    state={};
    return;
  }
  if(state.id.empty() && !state.pending && !state.prior && !state.owns)
    state.prior=Design::HasDraft(game_.settingsFolder);
  if(state.prior) return;
  uint64_t now=SDL_GetTicks();
  if(d.draftRevision!=state.revision || d.room.name!=state.id || d.stroke!=state.stroke || d.parts.size()!=state.parts) {
    state.revision=d.draftRevision;state.id=d.room.name;state.stroke=d.stroke;state.parts=d.parts.size();
    state.pending=true;state.due=now+1500;
  }
  if(!state.pending || now<state.due || ImGui::IsAnyItemActive() || ImGui::IsMouseDown(0)) return;
  if(!state.owns && Design::HasDraft(game_.settingsFolder)) {state.prior=true;return;}
  state.failed=!d.BackupDraft(game_.settingsFolder);
  if(state.failed) state.due=now+15000;
  else {state.owns=true;state.pending=false;}
}
