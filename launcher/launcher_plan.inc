#include "launcher_drafts.inc"
#include "launcher_viewport.inc"
#include "launcher_walk.inc"
#include "launcher_collision_overlay.inc"
#include "launcher_graph.inc"
#include "launcher_prefabs_ui.inc"
void App::StartDesign(int layout) {
  using namespace studio;
  liveEnabled_=false;StopLive();liveStaticFurniture_=false;studio_.status.clear();ClearCards();
  assets_.open=assets_.showFx=false;assets_.refresh=true;assets_.LoadNames(game_.settingsFolder);
  draftState_={};planInput_={};
  planWalking_=planWalkSet_=false;
  design_.Start(layout);
  auto base=design_.room.name;
  std::error_code ec;
  for(int n=2;n<=1000 && fs::exists(game_.modsFolder/design_.room.name,ec);++n)
    design_.room.name=base+"_"+std::to_string(n);
  roomHome_=true;
}
void App::RoomHome() {
  using namespace studio;
  auto path=DiscPath();
  if(path!=starterDisc_) {
    FreeStarters();starterDisc_=path;
  }
  float width=ImGui::GetContentRegionAvail().x;
  float body=std::min(width-20*scale_,1180*scale_);
  float left=ImGui::GetCursorPosX()+(width-body)*.5f;
  auto margin=[&]{ImGui::SetCursorPosX(left);};
  ImGui::Dummy({0,14*scale_});margin();
  ImGui::PushFont(fonts_.nav);
  ImGui::TextUnformatted(Tr("Create a room"));
  ImGui::PopFont();
  margin();ImGui::TextWrapped("%s",path.empty()?Tr("Select a game disc in the launcher to start building."):
    Tr("Build a room, check clearances in Walk, then choose Play to try it in game."));
  ImGui::Dummy({0,8*scale_});
  if(Design::HasDraft(game_.settingsFolder)) {
    margin();ImGui::TextColored({1,.78f,.39f,1},"%s",Tr("Unsaved room available"));
    ImGui::SameLine();
    if(ImGui::Button(Tr("Recover draft"))) {
      if(design_.Recover(game_.settingsFolder,game_.modsFolder)) {
        StopLive();liveEnabled_=false;liveStaticFurniture_=false;ClearCards();assets_.LoadNames(game_.settingsFolder);
        assets_.open=false;assets_.refresh=true;studio_.status.clear();
        planInput_={};draftState_={};draftState_.owns=true;
        planWalking_=planWalkSet_=false;
      } else studio_.status=Tr("The draft could not be opened. Your saved rooms are unchanged.");
    }
    ImGui::SameLine();
    if(ImGui::Button(Tr("Discard draft"))) ImGui::OpenPopup("##discardBackup");
    if(ImGui::BeginPopup("##discardBackup")) {
      ImGui::TextUnformatted(Tr("Delete this unsaved room draft?"));
      if(ImGui::Button(Tr("Delete draft"))) {Design::DiscardDraft(game_.settingsFolder);ImGui::CloseCurrentPopup();}
      ImGui::SameLine();if(ImGui::Button(Tr("Cancel"))) ImGui::CloseCurrentPopup();
      ImGui::EndPopup();
    }
  }
  float w=(body-ImGui::GetStyle().ItemSpacing.x*2)/3;
  float h=std::min(w*.73f,ImGui::GetContentRegionAvail().y*.43f);
  const char* titles[]={Tr("Empty room"),Tr("Draw a floor plan"),Tr("Reading room")};
  const char* hints[]={Tr("Start with four walls and a door. Pick furniture and click to place it."),
    Tr("Click to add corners. Close the outline to build the walls."),
    Tr("Explore a furnished example. Move a chair or change the floor.")};
  const char* actions[]={Tr("Furnish a room"),Tr("Start drawing"),Tr("Edit example")};
  margin();
  for(int i=0;i<3;i++) {
    if(i) ImGui::SameLine();
    ImGui::PushID(i);
    ImGui::BeginChild("##starter",{w,h+ImGui::GetTextLineHeightWithSpacing()*5+ImGui::GetFrameHeight()+36*scale_},ImGuiChildFlags_Borders);
    auto p=ImGui::GetCursorScreenPos();
    float cw=ImGui::GetContentRegionAvail().x;
    ImGui::InvisibleButton("##preview",{cw,h});
    bool start=ImGui::IsItemClicked();
    auto* draw=ImGui::GetWindowDrawList();
    draw->AddRectFilled(p,{p.x+cw,p.y+h},IM_COL32(20,29,39,255),4);
    if(i==1 || path.empty()) {
      float step=h/14;
      for(float x=0;x<cw;x+=step) draw->AddLine({p.x+x,p.y},{p.x+x,p.y+h},IM_COL32(48,65,81,255));
      for(int y=0;y<=14;y++) draw->AddLine({p.x,p.y+y*step},{p.x+cw,p.y+y*step},IM_COL32(48,65,81,255));
      auto at=[&](int x,int y){return ImVec2(p.x+cw/2+x*step,p.y+y*step);};
      const auto wall=IM_COL32(85,211,200,255);
      const auto fill=IM_COL32(50,156,158,50);
      const auto amber=IM_COL32(251,193,80,255);
      if(i==1) {
        ImVec2 pts[]={at(-5,2),at(2,2),at(2,6),at(5,6),at(5,12),at(-5,12)};
        draw->AddConcavePolyFilled(pts,6,fill);
        draw->AddPolyline(pts,6,wall,0,3*scale_);
        for(auto q:pts) draw->AddCircleFilled(q,4*scale_,IM_COL32(102,225,214,255));
        for(int y=2;y<12;y++) draw->AddLine(at(-5,y),ImVec2(pts[0].x,p.y+(y+.55f)*step),amber,2*scale_);
        draw->AddCircle(pts[0],9*scale_,amber,0,2*scale_);
      } else {
        draw->AddRectFilled(at(-6,2),at(6,12),fill);
        ImVec2 outline[]={at(-1,12),at(-6,12),at(-6,2),at(6,2),at(6,12),at(1,12)};
        draw->AddPolyline(outline,6,wall,0,3*scale_);
        draw->AddLine(at(-1,12),at(1,12),amber,3*scale_);
        if(i==2) {
          auto block=[&](int x,int y,int w,int height) {
            draw->AddRectFilled(at(x,y),at(x+w,y+height),IM_COL32(107,159,190,105),2*scale_);
            draw->AddRect(at(x,y),at(x+w,y+height),IM_COL32(155,202,229,255),2*scale_);
          };
          block(-5,3,4,1);block(1,3,4,1);block(-2,6,4,2);
          block(-4,6,1,2);block(3,6,1,2);block(-5,10,3,1);
        }
      }
    } else {
      if(!starters_[i]) {
        Design example;example.Start(i);
        if(example.Build(path)) {
          example.preview.view={{0,7,0},-19,49,124};
          starters_[i]=MakeTexture(renderer_,example.preview.Draw(false,true));
        }
      }
      float iw=std::min(cw,h*1.25f);
      float x=p.x+(cw-iw)/2,y=p.y+(h-iw*.8f)/2;
      if(starters_[i]) draw->AddImage(TexId(starters_[i]),{x,y},{x+iw,y+iw*.8f});
    }
    if(ImGui::IsItemHovered()) draw->AddRect(p,{p.x+cw,p.y+h},IM_COL32(95,210,201,255),4,0,2);
    ImGui::Spacing();ImGui::TextColored({.45f,.87f,.81f,1},"%s",titles[i]);
    ImGui::TextWrapped("%s",hints[i]);
    ImGui::SetCursorPosY(std::max(ImGui::GetCursorPosY(),ImGui::GetWindowHeight()-ImGui::GetFrameHeight()-12*scale_));
    ImGui::BeginDisabled(path.empty());
    if(!i) ImGui::PushStyleColor(ImGuiCol_Button,IM_COL32(24,115,111,255));
    if((ImGui::Button(actions[i],{-1,0}) || start) && !path.empty()) StartDesign(i);
    if(!i) ImGui::PopStyleColor();
    ImGui::EndDisabled();
    ImGui::EndChild();ImGui::PopID();
  }
  ImGui::Dummy({0,12*scale_});margin();
  if(ImGui::Button(Tr("Edit a game room"))) {roomHome_=false;studio_.firstRoom=true;}
  ImGui::SameLine();ImGui::TextDisabled("%s",Tr("Place people and chests in an existing room."));
}
void App::FreeStarters() {
  for(auto& img:starters_) {if(img) SDL_DestroyTexture(img);img=nullptr;}
}
void App::DrawPlan() {
  using namespace studio;
  auto& d=design_;
  auto& s=d.room.shape;
  auto& io=ImGui::GetIO();
  auto& status=studio_.status;
  TrackDraft();
  auto same=[](){ImGui::SameLine();};
  auto button=[](const char* label,bool enabled=true) {
    ImGui::BeginDisabled(!enabled);bool clicked=ImGui::Button(label);ImGui::EndDisabled();return clicked;
  };
  const bool graphOpen=roomLinks_.open || ImGui::IsPopupOpen("###roomGraph");
  if(button(Tr("Back"))) {
    if(d.changed || !d.stroke.empty()) ImGui::OpenPopup("##discardPlan");
    else d.active=false;
  }
  if(ImGui::BeginPopup("##discardPlan")) {
    if(button(Tr("Discard changes"))) {FinishDraft();d.active=false;ImGui::CloseCurrentPopup();}
    same();if(button(Tr("Cancel"))) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
  }
  same();ImGui::TextUnformatted(Tr("Room ID"));same();ImGui::SetNextItemWidth(145*scale_);
  ImGui::BeginDisabled(d.file.existed || planWalking_);
  if(pad::InputText("##roomId",&d.room.name)) {d.changed=d.rebuild=true;status.clear();}
  ImGui::EndDisabled();
  same();ImGui::TextUnformatted(d.changed?"*":" ");
  same();if(button(Tr("Undo"),!planWalking_ && (!d.stroke.empty() || !d.undo.empty())) ||
             (!planWalking_ && editorUndo_ && !graphOpen)) {
    if(d.stroke.empty()) d.History(true);
    else {d.stroke.pop_back();d.rebuild=true;}
  }
  same();if((button(Tr("Redo"),!planWalking_ && !d.redo.empty() && d.stroke.empty()) || (editorRedo_ && !graphOpen)) &&
            !planWalking_ && d.stroke.empty()) d.History(false);
  same();if(button(Tr("Save room"),d.Ready()) || (editorSave_ && d.Ready() && !graphOpen)) {
    if(d.Save(game_.modsFolder)) {FinishDraft();ReloadMods();status=d.linkStatus.empty()?Tr("Saved"):d.linkStatus;}
    else status=Tr("Save failed. Check the file for outside changes.");
  }
  if(!d.active) {
    draftState_={};planInput_={};planWalking_=planWalkSet_=false;liveEnabled_=false;StopLive();return;
  }
  DrawRoomPrefabs();
  auto modeButton=[&](const char* label,bool selected,bool enabled=true) {
    if(selected) ImGui::PushStyleColor(ImGuiCol_Button,IM_COL32(39,82,112,255));
    bool clicked=button(label,enabled);
    if(selected) ImGui::PopStyleColor();
    return clicked;
  };
  same();
  if(modeButton(Tr("Build"),!planWalking_)) planWalking_=false;
  if(ImGui::IsItemHovered()) ImGui::SetTooltip("%s",Tr("Edit and furnish the room."));
  same();
  if(modeButton(Tr("Walk"),planWalking_,d.Ready() && !d.walkFloor.empty()) && !planWalking_) StartPlanWalk();
  if(ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
    ImGui::SetTooltip("%s",d.Ready()?Tr("Check the floor and collision inside the editor."):
                        Tr("Finish the room layout to walk through it."));
  }
  same();
  if(button(Tr("Play"),d.Ready() && game_.editorScenario && (!trial_ || live_.data))) {
    liveEnabled_=false;StopLive();StartTrial(false,false,PlanWalkSpawn());
  }
  if(ImGui::IsItemHovered()) ImGui::SetTooltip("%s",planWalking_ && planWalkSet_?
    Tr("Test in game from the walk marker on a temporary card."):
    Tr("Test in game from the entrance on a temporary card."));
  same();
  if(button(Tr("Room graph"),!s.doors.empty())) {roomLinks_={};roomLinks_.open=true;}
  if(draftState_.failed || draftState_.prior || draftState_.owns) {
    same();
    ImGui::TextDisabled("%s",draftState_.prior?Tr("Earlier draft kept"):draftState_.failed?Tr("Backup failed"):
                       draftState_.pending?Tr("Backing up..."):Tr("Draft backed up"));
    if(draftState_.prior && ImGui::IsItemHovered()) ImGui::SetTooltip("%s",Tr("Automatic backup paused. Recover or discard the previous draft on the room home screen."));
  }
  auto duplicate=[&] {
    if(!d.Duplicate()) status=Tr("No space nearby for a copy.");
    else status.clear();
  };
  bool controlsReady=!graphOpen && !io.WantTextInput && !ImGui::IsAnyItemActive() &&
                     !ImGui::IsPopupOpen(nullptr,ImGuiPopupFlags_AnyPopupId);
  if(controlsReady && planWalking_ && ImGui::IsKeyPressed(ImGuiKey_Escape)) planWalking_=false;
  if(controlsReady && planWalking_ && (!trial_ || live_.data)) {
    auto held=[](ImGuiKey a,ImGuiKey b) {return ImGui::IsKeyDown(a) || ImGui::IsKeyDown(b);};
    float x=float(held(ImGuiKey_D,ImGuiKey_RightArrow))-float(held(ImGuiKey_A,ImGuiKey_LeftArrow));
    float z=float(held(ImGuiKey_S,ImGuiKey_DownArrow))-float(held(ImGuiKey_W,ImGuiKey_UpArrow));
    if(x==0 && z==0 && controller_) {
      for(auto* pad:pads_) {
        x=SDL_GetGamepadAxis(pad,SDL_GAMEPAD_AXIS_LEFTX)/32767.f;
        z=SDL_GetGamepadAxis(pad,SDL_GAMEPAD_AXIS_LEFTY)/32767.f;
        if(std::hypot(x,z)>.2f) break;
        x=z=0;
      }
    }
    float speed=23.f*std::min(io.DeltaTime,.05f)/std::max(1.f,std::hypot(x,z));
    StepPlanWalk({x*speed,z*speed});
  }
  if(controlsReady && !planWalking_) {
    if(d.kind==Design::Item && io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_D,false)) duplicate();
    if(d.kind==Design::Item && !io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_I,false)) d.PickBrush(d.index);
    if(ImGui::IsKeyPressed(ImGuiKey_Escape)) d.Mode(Design::Select);
    if(ImGui::IsKeyPressed(ImGuiKey_Delete)) d.Remove();
    if(ImGui::IsKeyPressed(ImGuiKey_R)) d.Rotate();
  }
  if(!Identifier(d.room.name)) ImGui::TextUnformatted(Tr("Use letters, numbers and underscores."));
  else if(!d.error.empty()) ImGui::TextColored({1,.65f,.35f,1},"%s",d.error.c_str());
  else if(!status.empty()) ImGui::TextUnformatted(status.c_str());
  else if(planWalking_) ImGui::TextDisabled("%s",Tr("Click the floor to move the start marker. Play opens the game at that spot."));
  else if(d.kind==Design::Exit) ImGui::TextDisabled("%s",Tr("Choose a destination under the preview. Use Select / move to drag a door."));
  else if(d.tool==Design::Select && !d.changed && !d.file.existed && d.room.pieces.empty())
    ImGui::TextColored({.46f,.87f,.81f,1},"%s",Tr("Pick a piece of furniture, then click inside the floor plan. Drag a corner to resize the room."));
  else ImGui::TextDisabled("%s",d.tool==Design::Floor?Tr("Click corners, then click the first point to finish."):
    d.tool==Design::Wall?Tr("Click both ends of a wall."):d.tool==Design::Door?Tr("Click an outer wall. The first door sets the entrance."):
    d.tool==Design::Emit?Tr("Click inside the room to place an effect. R rotates. Esc finishes."):
    d.tool==Design::Stamp?Tr("Click inside the room to place the group. R rotates. Esc finishes."):
    d.tool==Design::Place?Tr("Click to place furniture. R rotates. Esc finishes."):Tr("Drag to move. Shift-click to group. R rotates. Ctrl+D duplicates. I samples a piece."));
  float width=ImGui::GetContentRegionAvail().x;
  float rail=assets_.open && !planWalking_?std::min(width*.32f,405*scale_):std::min(width*.235f,235*scale_);
  if(sampleDirty_) {
    if(sampleImage_) SDL_DestroyTexture(sampleImage_);
    sampleImage_=MakeTexture(renderer_,sample_.Draw(false));sampleDirty_=false;
  }
  auto panel=[](const char* id,float w){ImGui::BeginChild(id,{w,0},ImGuiChildFlags_Borders);};
  panel("##kit",rail);
  const char* labels[]={Tr("Bookcase"),Tr("Chair"),Tr("Table"),Tr("Sofa"),Tr("Side table"),Tr("Counter"),Tr("Rug"),Tr("Shelves")};
  if(planWalking_) {
    ImGui::SeparatorText(Tr("Walk test"));
    ImGui::TextWrapped("%s",Tr("Move with WASD, the arrow keys or the left stick. The marker stops at walls and solid furniture."));
    if(!planWalkSet_) ImGui::TextWrapped("%s",Tr("Choose a clear spot on the floor to start walking."));
    ImGui::Spacing();
    if(button(Tr("Reset to entrance"),d.Ready())) StartPlanWalk();
    ImGui::Spacing();
    RoomCollisionLegend(d);
  } else {
  ImGui::BeginDisabled(!d.stroke.empty());
  if(ImGui::Button(assets_.open?Tr("Back to building"):Tr("Asset browser"),{-1,0})) assets_.open=!assets_.open;
  if(ImGui::Button(Tr("Furniture groups"),{-1,0})) roomPrefabs_.open=true;
  if(!assets_.open) d.audition=false;
  if(assets_.open) DrawAssets();
  else {
  ImGui::SeparatorText(Tr("Build"));
  auto choice=[&](const char* name,Design::Tool t,int asset=-1) {
    bool on=d.tool==t && (asset<0 || asset==d.asset);
    if(ImGui::Selectable(name,on,0,{0,ImGui::GetFrameHeight()})) {
      d.Mode(t);if(asset>=0) {d.asset=asset;d.turn=0;}status.clear();
    }
  };
  choice(Tr("Select / move"),Design::Select);
  choice(Tr("Draw floor"),Design::Floor);
  choice(Tr("Wall"),Design::Wall);
  choice(Tr("Door"),Design::Door);
  if(button(Tr("Particle effects"))) {
    assets_.open=assets_.showFx=true;assets_.selectedFx=-1;assets_.fxFilter.clear();d.Mode(Design::Select);
  }
  ImGui::SeparatorText(Tr("Furniture"));
  bool generated=false;
  float gap=ImGui::GetStyle().ItemSpacing.x;
  float tile=(ImGui::GetContentRegionAvail().x-gap)*.5f;
  float height=std::clamp((ImGui::GetContentRegionAvail().y-2*ImGui::GetFrameHeightWithSpacing())*.25f-6*scale_,62*scale_,std::max(62*scale_,tile*1.3f));
  for(int i=0;i<8;i++) {
    auto spec=Design::catalog[i];
    RoomAsset entry{spec.house?"M3_houseC_1F":"M3_houseD_1F",spec.model,spec.joint};
    auto& img=starters_[3+i];
    if(!img && !generated && !DiscPath().empty()) {
      Room scene;std::string why;
      if(entry.Preview(DiscPath(),scene,why)) img=MakeTexture(renderer_,scene.Draw(false));
      generated=true;
    }
    if(i%2) same();
    ImGui::PushID(300+i);
    auto p=ImGui::GetCursorScreenPos();
    auto* dl=ImGui::GetWindowDrawList();
    if(ImGui::InvisibleButton("##piece",{tile,height})) {d.Mode(Design::Place);d.asset=i;d.turn=0;status.clear();}
    bool on=d.tool==Design::Place && d.asset==i;
    bool hot=ImGui::IsItemHovered();
    float fh=ImGui::GetTextLineHeight(),w=std::min(tile,(height-fh-5)*1.25f);
    float offset=(tile-w)/2;
    dl->AddRectFilled(p,{p.x+tile,p.y+height},IM_COL32(24,29,37,255),4);
    if(img) dl->AddImage(TexId(img),{p.x+offset,p.y},{p.x+offset+w,p.y+.8f*w});
    std::string label=assets_.names.count(entry.Key())?assets_.Name(entry):labels[i];
    dl->PushClipRect(p,{p.x+tile,p.y+height},true);
    dl->AddText({p.x+std::max(3.f,(tile-ImGui::CalcTextSize(label.c_str()).x)*.5f),p.y+height-fh-4},
      on?IM_COL32(106,224,202,255):IM_COL32(224,229,235,255),label.c_str());
    dl->PopClipRect();
    if(hot || on) dl->AddRect(p,{p.x+tile,p.y+height},on?IM_COL32(81,209,189,255):IM_COL32(108,150,182,255),4,0,2);
    if(hot) ImGui::SetTooltip("%s",label.c_str());
    ImGui::PopID();
  }
  ImGui::Separator();
  if(button(Tr("Rotate"),d.kind==Design::Item || d.kind==Design::Particle || d.tool==Design::Place || d.tool==Design::Emit || d.tool==Design::Stamp)) d.Rotate();
  same();if(button(Tr("Delete"),d.kind!=Design::None)) d.Remove();
  }
  ImGui::EndDisabled();
  if(d.tool==Design::Place) ImGui::Text("R   %.1f deg",d.PlacementTurn());
  }
  ImGui::EndChild();same();
  panel("##drawing",(width-rail)*.49f);
  ImGui::SeparatorText(Tr("Floor plan"));
  if(!planWalking_) {
    ImGui::SetNextItemWidth(74*scale_);ImGui::SliderInt("##snap",&d.snap,1,5,"%d");
    same();ImGui::TextUnformatted(Tr("Snap"));same();ImGui::TextDisabled("|");same();
  }
  ImGui::TextUnformatted(Tr("Zoom"));same();if(button("-")) {d.span=std::min(360.f,d.span*1.2f);d.paint=true;}
  same();if(button("+")) {d.span=std::max(50.f,d.span/1.2f);d.paint=true;}
  if(planWalking_) {
    ImGui::TextDisabled("%s",Tr("Collision preview"));
  } else {
    same();ImGui::Checkbox(Tr("Collision"),&d.showCollision);
  }
  if(!planWalking_ && d.tool!=Design::Select) {
    if(d.tool==Design::Emit) {
      ImGui::Text("%s  #%d  %d deg",d.emitter.bank.c_str(),d.emitter.id,d.turn);same();
    }
    if(d.tool==Design::Place) {
      auto current=d.asset<0?assets_.Name(d.brush):std::string(labels[d.asset]);
      ImGui::TextColored({.47f,.85f,.79f,1},"%s",current.c_str());same();
      if(button(Tr("Rotate"))) d.Rotate();same();
    }
    if(d.tool==Design::Stamp) {
      ImGui::TextColored({.47f,.85f,.79f,1},"%s",d.prefab.name.c_str());same();
      if(button(Tr("Rotate"))) d.Rotate();same();
    }
    if(d.tool==Design::Floor) {
      if(button(Tr("Close outline"),d.stroke.size()>=3)) d.Click(d.stroke.front());
      same();
    }
    if(d.tool!=Design::Select && button(d.tool==Design::Floor || !d.stroke.empty()?Tr("Cancel"):Tr("Done"))) d.Mode(Design::Select);
  } else if(!planWalking_) {
    ImGui::Checkbox(Tr("Smart snap"),&d.smartSnap);
    if(ImGui::IsItemHovered()) ImGui::SetTooltip("%s",Tr("Align furniture with nearby centers as you drag."));
    if(d.kind==Design::Item) {
      same();if(button(Tr("Duplicate"))) duplicate();
      same();if(button(Tr("Eyedropper"))) d.PickBrush(d.index);
    }
  }
  auto origin=ImGui::GetCursorScreenPos(),avail=ImGui::GetContentRegionAvail();
  float size=std::max(100.f,std::min(avail.x,avail.y-2*ImGui::GetFrameHeightWithSpacing()));
  origin.x+=(avail.x-size)/2;
  ImGui::SetCursorScreenPos(origin);
  ImGui::InvisibleButton("##canvas",{size,size});
  bool hover=ImGui::IsItemHovered();
  auto* draw=ImGui::GetWindowDrawList();
  float unit=size/d.span;
  auto pos=[&](XY p){return ImVec2(origin.x+size/2+p[0]*unit,origin.y+size/2+p[1]*unit);};
  auto coord=[&](float x){return std::round((x-size/2)/(unit*d.snap))*d.snap;};
  XY p={coord(io.MousePos.x-origin.x),coord(io.MousePos.y-origin.y)};
  if(planWalking_) {
    p={(io.MousePos.x-origin.x-size/2)/unit,(io.MousePos.y-origin.y-size/2)/unit};
    if(hover && ImGui::IsMouseClicked(0) && d.Ready() && d.CanStand(p)) {
      planWalkPosition_=p;
      planWalkSet_=true;
      status.clear();
    }
  } else if(hover && ImGui::IsMouseClicked(0)) {
    d.Click(p,io.KeyCtrl || io.KeyShift);status.clear();
    if(d.tool==Design::Emit) d.animationStart=ImGui::GetTime();
    if(d.tool==Design::Place && d.asset<0 && d.Inside(p)) assets_.Remember(d.brush.Key(),false);
  }
  if(!planWalking_ && ImGui::BeginDragDropTarget()) {
    if(ImGui::AcceptDragDropPayload("ROOM_PART")) {
      d.Use(draggedAsset_,assets_.target);
      if(!draggedAsset_.Material()) d.Click(p);
      assets_.Remember(draggedAsset_.Key(),false);
    }
    ImGui::EndDragDropTarget();
  }
  if(!planWalking_ && hover && ImGui::IsMouseClicked(1)) {
    if(d.stroke.empty()) d.Mode(Design::Select);
    else {d.stroke.pop_back();d.rebuild=true;}
  }
  if(!planWalking_ && d.tool==Design::Select && d.kind!=Design::None && ImGui::IsItemActive() && hover && ImGui::IsMouseDragging(0)) {
    if(!d.drag) {d.Change();d.drag=true;}
    d.Move(p);
  }
  if(!ImGui::IsMouseDown(0)) d.drag=false;
  ImVec2 end={origin.x+size,origin.y+size};
  draw->PushClipRect(origin,end,true);
  draw->AddRectFilled(origin,end,IM_COL32(18,25,34,255));
  auto teal=IM_COL32(82,211,197,255),gold=IM_COL32(255,190,74,255),white=IM_COL32(195,211,228,255);
  auto line=[&](XY a,XY b,ImU32 color,float w){draw->AddLine(pos(a),pos(b),color,w);};
  auto& v=s.outline;
  std::vector<ImVec2> poly;
  for(auto q:v) poly.push_back(pos(q));
  float area=0;
  for(size_t i=0;i<v.size();i++) area+=v[i][0]*v[(i+1)%v.size()][1]-v[i][1]*v[(i+1)%v.size()][0];
  if(area<0) std::reverse(poly.begin(),poly.end());
  if(d.tool!=Design::Floor && d.stroke.empty() && d.error.empty() && (!d.rebuild || d.kind==Design::Item)) draw->AddConcavePolyFilled(poly.data(),int(poly.size()),IM_COL32(39,66,77,255));
  for(int i=-int(d.span/2);i<=d.span/2;i++) if(i%d.snap==0) {
    auto c=IM_COL32(135,171,202,i==0?105:i%(5*d.snap)==0?58:22);
    line({float(i),-d.span},{float(i),d.span},c,1);
    line({-d.span,float(i)},{d.span,float(i)},c,1);
  }
  auto color=[&](Design::Kind k,int i,ImU32 normal){return (k==Design::Item?d.Selected(i):d.kind==k && d.index==i)?gold:normal;};
  int i=0;
  if(d.tool!=Design::Floor) {
  for(size_t i=0;i<v.size();i++) {
    line(v[i],v[(i+1)%v.size()],white,4);
    draw->AddCircleFilled(pos(v[i]),5,color(Design::Corner,int(i),teal));
  }
  for(auto& w:s.extraWalls) line({w.line[0],w.line[1]},{w.line[2],w.line[3]},color(Design::Partition,i++,white),6);
  i=0;
  for(auto& door:s.doors) {
    XY n{},q=DoorPoint(s,{door.at[0],door.at[1]},&n);
    line({q[0]-7*n[1],q[1]+7*n[0]},{q[0]+7*n[1],q[1]-7*n[0]},color(Design::Exit,i++,teal),8);
    draw->AddCircleFilled(pos(q),4,gold);
    if(i==1) draw->AddCircle(pos({q[0]+7*n[0],q[1]+7*n[1]}),6,gold,0,2);
  }
  auto footprint=[&](int a,XY center,float angle,ImU32 c,bool ghost,float factor) {
    auto spec=a>=0?Design::catalog[a]:Design::AssetSpec{0,0,0,10,10};
    if(a<0 && ghost && d.tool==Design::Place) {spec.width=d.brush.width;spec.depth=d.brush.depth;}
    float t=angle*.01745329f;
    auto local=[&](float x,float z) {
      return pos({center[0]+x*std::cos(t)+z*std::sin(t),center[1]+z*std::cos(t)-x*std::sin(t)});
    };
    float w=spec.width*factor/2,h=spec.depth*factor/2;
    ImVec2 corners[]={local(-w,-h),local(w,-h),local(w,h),local(-w,h)};
    draw->AddConvexPolyFilled(corners,4,(c&0xffffff)|((ghost?45u:85u)<<24));
    draw->AddPolyline(corners,4,c,ImDrawFlags_Closed,1.6f);
    if(a!=6) {
      draw->AddLine(local(-w*.8f,h*.65f),local(w*.8f,h*.65f),c,2.5f);
      draw->AddCircleFilled(pos(center),3,c);
    }
  };
  i=0;
  for(auto& f:d.room.pieces) {
    int a=Design::Asset(f);
    footprint(a,{f.at[0],f.at[2]},f.turn,color(Design::Item,i++,a==6?teal:IM_COL32(153,190,248,255)),false,f.scale);
  }
  auto marker=[&](XY q,float turn,ImU32 c) {
    auto center=pos(q);
    draw->AddCircleFilled(center,7,IM_COL32(35,24,48,240));
    draw->AddCircle(center,7,c,16,2);draw->AddCircleFilled(center,2,c);
    float rad=turn*.0174532925f;
    draw->AddLine(center,{center.x+14*std::sin(rad),center.y+14*std::cos(rad)},c,2);
  };
  i=0;
  for(auto& e:d.room.effects) marker({e.at[0],e.at[2]},e.turn,color(Design::Particle,i++,IM_COL32(222,154,255,255)));
  if(hover && d.tool==Design::Emit) marker(p,float(d.turn),d.Inside(p)?gold:IM_COL32(255,97,90,255));
  for(int iDoor=0;iDoor<int(s.doors.size());++iDoor) {
    bool selected=d.kind==Design::Exit && iDoor==d.index;
    if(iDoor && !selected) continue;
    const auto& door=s.doors[iDoor];auto pt=pos({door.at[0],door.at[1]});
    std::string text=iDoor?Tr("Door"):Tr("Entrance");
    if(selected) {
      text+="  /  ";
      text+=door.to.empty()?Tr("Agate"):door.to=="world_map"?Tr("Orre world map"):RoomTitle(door.to);
    }
    auto label=text.c_str();float labelW=ImGui::CalcTextSize(label).x;
    float x=std::clamp(pt.x-labelW/2,origin.x+3,std::max(origin.x+3,end.x-labelW-3));
    float y=pt.y+(pt.y>origin.y+size-30?-26:10)*scale_;
    draw->AddRectFilled({x-3,y-2},{x+labelW+3,y+ImGui::GetTextLineHeight()+2},IM_COL32(21,30,40,226),3);
    draw->AddText({x,y},gold,label);
  }
  if(hover && d.tool==Design::Place) footprint(d.asset,p,d.PlacementTurn(),d.Inside(p)?gold:IM_COL32(255,97,90,255),true,d.asset<0?d.size:1.f);
  if(hover && d.tool==Design::Stamp) {
    const auto tint=d.PrefabFits(p)?gold:IM_COL32(255,97,90,255);
    for(const auto& piece:d.prefab.pieces)
      footprint(Design::Asset(piece),d.PrefabCenter(piece,p),piece.turn+d.turn,tint,true,piece.scale);
  }
  }
  for(size_t j=0;j<d.stroke.size();j++) {
    if(!j && d.stroke.size()>2) line(d.stroke.back(),d.stroke.front(),IM_COL32(255,190,74,128),2);
    draw->AddCircleFilled(pos(d.stroke[j]),j?4:7,gold);
    if(j) line(d.stroke[j-1],d.stroke[j],gold,3);
  }
  if(hover && !planWalking_) {
    if(!d.stroke.empty()) line(d.stroke.back(),p,gold,2);
    draw->AddCircle(pos(d.tool==Design::Door?DoorPoint(s,p):p),7,gold,0,2);
  }
  if(d.showCollision || planWalking_) DrawRoomCollision(d,draw,pos);
  if(planWalking_ && planWalkSet_) {
    float reach=Design::WalkRadius+2;
    XY front{planWalkPosition_[0]+planWalkHeading_[0]*reach,
             planWalkPosition_[1]+planWalkHeading_[1]*reach};
    auto feet=pos(planWalkPosition_);
    DrawWalkMarker(draw,feet,feet,pos(front),std::max(4.f,Design::WalkRadius*unit));
  }
  draw->PopClipRect();
  if(planWalking_ && planWalkSet_) {
    ImGui::Text("X  %.1f     Z  %.1f",planWalkPosition_[0],planWalkPosition_[1]);
  } else if(hover) {
    ImGui::Text("X  %.0f     Z  %.0f",p[0],p[1]);
    if(d.tool==Design::Stamp && !d.PrefabFits(p))
      ImGui::TextColored({1,.65f,.35f,1},"%s",Tr("Move all group pieces inside the room."));
    if(d.tool==Design::Place) {
      auto warning=d.PlacementWarning(p);
      if(!warning.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text,IM_COL32(255,181,115,255));
        ImGui::TextWrapped("%s",Tr(warning.c_str()));
        ImGui::PopStyleColor();
      }
    }
  }
  if(d.showCollision && !planWalking_) RoomCollisionLegend(d);
  ImGui::EndChild();same();
  panel("##result",0);
  ImGui::SeparatorText(Tr("3D preview"));
  bool movingFx=d.kind==Design::Particle && ImGui::IsMouseDown(0) && d.drag;
  bool movingPiece=liveEnabled_ && liveImage_ && !liveRestart_ && !liveStaticFurniture_ &&
                   d.kind==Design::Item && (d.drag || planInput_.moving) && ImGui::IsMouseDown(0);
  bool nativeOnly=liveEnabled_ && liveImage_ && !liveRestart_ && !liveStaticFurniture_;
  if(d.disc!=DiscPath() || (d.rebuild && !movingFx && !movingPiece) || (d.localStale && !nativeOnly))
    d.Build(DiscPath(),nativeOnly);
  if(d.paint) {
    if(planImage_) SDL_DestroyTexture(planImage_);
    d.preview.view={{0,7,0},d.yaw,d.pitch,d.span*1.16f};
    d.baseFrame=d.preview.Draw(false,false,&d.depth);
    planImage_=MakeTexture(renderer_,d.baseFrame);d.paint=false;d.lastFrame=0;
  }
  bool effects=!d.room.effects.empty() || d.audition;
  if(!d.nativeStarted && d.native && effects && game_.editorScenario) {
    d.nativeStarted=true;liveEnabled_=true;
  }
  ImGui::BeginDisabled(!game_.editorScenario || (trial_ && !live_.data));
  if(ImGui::Checkbox(Tr("Live view"),&liveEnabled_)) {
    d.nativeStarted=true;d.native=liveEnabled_;
    if(!liveEnabled_) {d.audition=false;StopLive();}
  }
  ImGui::EndDisabled();
  if(liveEnabled_) UpdateDesignLive();
  auto* native=liveEnabled_ && (!liveRestart_ || (planInput_.moving && planInput_.camera.distance>0)) && d.error.empty()?liveImage_:nullptr;
  if(native) {
    same();ImGui::TextColored({.52f,.89f,.68f,1},"%s %u",Tr("Frame"),liveFrame_);
  } else if(liveEnabled_ && d.error.empty()) {
    same();ImGui::TextDisabled("%s",Tr("Local preview while game loads"));
  } else if(effects) {
    same();ImGui::TextDisabled("%s",Tr("Approximate preview"));
  }
  if(effects) {
    same();
    if(button(Tr("Replay"))) {++d.replay;d.animationStart=ImGui::GetTime();}
    if(native) {
      if(ImGui::GetContentRegionAvail().x>ImGui::CalcTextSize(Tr("Slow motion")).x+45*scale_) same();
      if(ImGui::Checkbox(Tr("Slow motion"),&d.slowMotion)) ++d.replay;
    }
  }
  if(!native && !d.room.effects.empty() && planImage_) {
    if(assets_.disc!=DiscPath()) {ClearCards();assets_.Begin(DiscPath(),game_.settingsFolder);}
    if(assets_.Poll() && ImGui::GetTime()>=d.lastFrame) {
      auto frame=d.baseFrame;
      assets_.Animate(frame,d.preview.view,d.depth,d.room.effects,float(ImGui::GetTime()-d.animationStart));
      SDL_UpdateTexture(planImage_,nullptr,frame.rgba.data(),frame.width*4);
      d.lastFrame=ImGui::GetTime()+1./30;
    }
  }
  if(d.tool==Design::Floor && d.stroke.size()<3) {
    ImGui::TextWrapped("%s",Tr("Click three or more corners on the grid to preview your room."));
    ImGui::Spacing();
    ImGui::TextWrapped("%s",Tr("Use Undo to remove the last point. Choose Close outline to finish."));
    ImGui::EndChild();return;
  }
  if(native || planImage_) {
    float w=ImGui::GetContentRegionAvail().x;
    float h=native?w*float(native->h)/native->w:w*.8f;
    const auto previewOrigin=ImGui::GetCursorScreenPos();
    PlanViewport(native?native:planImage_,native!=nullptr,w,h);
    if(planWalking_ && ImGui::IsItemActive() && ImGui::IsMouseDragging(1)) {
      d.yaw+=io.MouseDelta.x*.5f;
      d.pitch=std::clamp(d.pitch+io.MouseDelta.y*.5f,10.f,90.f);
      d.paint=true;
    }
    if(planWalking_ && planWalkSet_) {
      PlanCamera camera{d.preview.view,native?liveDistance_:0.f,native?liveAspect_:1.25f};
      if(auto height=d.WalkHeight(planWalkPosition_)) {
        const auto [x,z]=planWalkPosition_;
        auto feet=camera.Screen({x,*height,z});
        auto head=camera.Screen({x,*height+7,z});
        auto nose=camera.Screen({x+5*planWalkHeading_[0],*height,z+5*planWalkHeading_[1]});
        if(feet && head && nose) {
          auto screen=[&](XY uv) {return ImVec2(previewOrigin.x+uv[0]*w,previewOrigin.y+uv[1]*h);};
          auto* overlay=ImGui::GetWindowDrawList();
          overlay->PushClipRect(previewOrigin,{previewOrigin.x+w,previewOrigin.y+h},true);
          DrawWalkMarker(overlay,screen(*feet),screen(*head),screen(*nose),5*scale_);
          overlay->PopClipRect();
        }
      }
    }
    ImGui::TextDisabled("%s",planWalking_?Tr("Walk marker   /   Right-drag to orbit"):
      d.tool==Design::Place || d.tool==Design::Emit?
      Tr("Click to place   /   Right-drag to orbit"):Tr("Drag a marker to move   /   Right-drag to orbit"));
  }
  if(planWalking_) {
    ImGui::EndChild();
    return;
  }
  ImGui::SetNextItemWidth(-105*scale_);d.paint|=ImGui::SliderFloat(Tr("Orbit"),&d.yaw,-180,180,"%.0f deg");
  ImGui::SetNextItemWidth(-105*scale_);d.paint|=ImGui::SliderFloat(Tr("Tilt"),&d.pitch,10,90,"%.0f deg");
  if(!s.ceilingSurface.empty()) {
    if(ImGui::Checkbox(Tr("Show ceiling"),&d.cover)) d.rebuild=true;
    same();if(button(Tr("Remove ceiling"))) {
      d.Change();s.ceilingSurface.clear();
      std::erase_if(s.surfaces,[](auto& sf){return sf.name=="ceiling";});
    }
  }
  if(d.kind==Design::Exit && d.index>=0 && d.index<int(s.doors.size())) {
    auto& door=s.doors[d.index];
    ImGui::SeparatorText(Tr("Door destination"));
    const char* original=Tr("Original Agate exit");
    const char* world=Tr("Orre world map");
    std::string title=door.to.empty()?original:door.to=="world_map"?world:RoomTitle(door.to);
    ImGui::SetNextItemWidth(-1);
    if(ImGui::BeginCombo("##destination",title.c_str(),ImGuiComboFlags_HeightLarge)) {
      if(ImGui::IsWindowAppearing()) {d.destinationSearch.clear();ImGui::SetKeyboardFocusHere();}
      ImGui::TextDisabled("%s",Tr("Find a room by name or ID"));
      ImGui::SetNextItemWidth(-1);pad::InputText("##findRoom",&d.destinationSearch);
      const auto query=Lower(d.destinationSearch);
      auto match=[&](const std::string& label) {
        return query.empty() || Lower(label).find(query)!=std::string::npos;
      };
      if(match(original) && ImGui::Selectable(original,door.to.empty())) d.RouteDoor(d.index,"",0);
      if(match(world) && ImGui::Selectable(world,door.to=="world_map")) d.RouteDoor(d.index,"world_map",0);
      ImGui::Separator();
      if(assets_.disc!=DiscPath()) {ClearCards();assets_.Begin(DiscPath(),game_.settingsFolder);}
      if(!assets_.Poll()) ImGui::TextDisabled("%s",Tr("Reading rooms from disc..."));
      else {
        std::map<std::string,std::string> rooms;
        for(const auto& asset:assets_.entries)
          if(!asset.Custom() && !rooms.count(asset.source))
            rooms.emplace(asset.source,RoomTitle(asset.source)+"  /  "+asset.source);
        bool found=false;
        for(const auto& [id,label]:rooms) if(match(label)) {
          found=true;
          if(ImGui::Selectable(label.c_str(),door.to==id) && door.to!=id) d.RouteDoor(d.index,id,0);
        }
        if(!found && !match(original) && !match(world)) ImGui::TextDisabled("%s",Tr("No matching rooms"));
      }
      ImGui::EndCombo();
    }
    if(!door.to.empty() && door.to!="world_map") {
      ImGui::TextDisabled("%s",door.to.c_str());
      int entry=door.toEntrance;
      ImGui::SetNextItemWidth(118*scale_);
      if(ImGui::InputInt(Tr("Entrance"),&entry)) d.RouteDoor(d.index,door.to,std::clamp(entry,0,63));
      ImGui::TextWrapped("%s",Tr("Start with entrance 0. Test the exit in game to check the landing spot."));
    }
    if(!d.index) ImGui::TextColored({.98f,.77f,.39f,1},"%s",Tr("Player starts here"));
    else if(button(Tr("Start player here"))) d.StartAtDoor(d.index);
#include "launcher_link_ui.inc"
  }
  if(assets_.open && !assets_.showFx) AssetInspector();
  if(d.tool==Design::Emit || d.kind==Design::Particle) {
    bool placingFx=d.tool==Design::Emit;
    auto& e=placingFx?d.emitter:d.room.effects[d.index];
    ImGui::SeparatorText(Tr("Particle effect"));
    ImGui::TextWrapped("%s   /   #%d",studio::EffectSource(e).c_str(),e.id);
    float height=placingFx?d.elevation:e.at[1];
    ImGui::SetNextItemWidth(105*scale_);
    if(ImGui::DragFloat(Tr("Height"),&height,.1f,-100,500,"%.1f",ImGuiSliderFlags_AlwaysClamp)) {
      if(placingFx) d.elevation=height;
      else {if(!ImGui::GetCurrentContext()->ActiveIdHasBeenEditedBefore) d.Change();e.at[1]=height;d.rebuild=true;}
    }
    if(!placingFx && ImGui::IsItemActive()) d.drag=true;
    ImGui::PushID("particleControls");
    if(button(Tr("Rotate"))) d.Rotate();
    same();
    if(placingFx) {if(button(Tr("Done"))) d.Mode(Design::Select);}
    else if(button(Tr("Delete"))) d.Remove();
    ImGui::PopID();
  }
  if(!d.room.effects.empty()) {
    auto title=std::string(Tr("Placed effects"))+"  ("+std::to_string(d.room.effects.size())+")";
    ImGui::SeparatorText(title.c_str());
    ImGuiListClipper rows;
    rows.Begin(int(d.room.effects.size()));
    while(rows.Step()) for(int id=rows.DisplayStart;id<rows.DisplayEnd;++id) {
      auto& e=d.room.effects[id];
      auto* fx=assets_.task.valid()?nullptr:assets_.FindEffect(e);
      std::string label=fx?fx->title:e.bank+" #"+std::to_string(e.id);
      char row[256];std::snprintf(row,sizeof row,"%02d   %s    X %.0f   Y %.1f   Z %.0f",id+1,label.c_str(),e.at[0],e.at[1],e.at[2]);
      if(ImGui::Selectable(row,d.kind==Design::Particle && d.index==id)) {d.Mode(Design::Select);d.kind=Design::Particle;d.index=id;}
      if(ImGui::IsItemHovered()) ImGui::SetTooltip("%s   /   #%d",studio::EffectSource(e).c_str(),e.id);
    }
  }
  bool placing=d.tool==Design::Place && d.asset<0;
  if(d.SelectionSize()>1 && !placing) {
    ImGui::Text("%zu  %s",d.SelectionSize(),Tr("pieces selected"));
    if(button(Tr("Rotate group"))) d.Rotate();
    same();if(button(Tr("Delete group"))) d.Remove();
    if(button(Tr("Save as furniture group"))) roomPrefabs_.open=true;
  } else if(placing || d.kind==Design::Item) {
    auto* item=placing?nullptr:&d.room.pieces[d.index];
    if(item) {
      auto warning=d.PlacementWarning({item->at[0],item->at[2]},d.index);
      if(!warning.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text,IM_COL32(255,181,115,255));
        ImGui::TextWrapped("%s",Tr(warning.c_str()));
        ImGui::PopStyleColor();
      }
    }
    float value=item?item->scale:d.size;
    ImGui::SetNextItemWidth(120*scale_);
    if(ImGui::DragFloat(Tr("Scale"),&value,.01f,.01f,100.f,"%.2f",ImGuiSliderFlags_AlwaysClamp)) {
      if(item) {if(!ImGui::GetCurrentContext()->ActiveIdHasBeenEditedBefore) d.Change();item->scale=value;d.rebuild=true;}
      else d.size=value;
    }
    auto& mode=item?item->collide:d.collisionMode;
    int selected=mode=="none"?0:mode=="box"?1:2;
    const char* types[]={Tr("None"),Tr("Box"),Tr("Mesh")};
    ImGui::SetNextItemWidth(120*scale_);
    if(ImGui::Combo(Tr("Collision"),&selected,types,3)) {
      if(item) d.Change();
      mode=selected==0?"none":selected==1?"box":"mesh";
    }
    if(item && button(Tr("Delete"))) d.Remove();
  }
  ImGui::SeparatorText(Tr("Furniture"));
  for(size_t k=0;k<d.room.pieces.size();k++) {
    auto& f=d.room.pieces[k];
    int a=Design::Asset(f);
    RoomAsset ref{f.gltf.empty()?f.from:f.gltf,f.model,f.joint};
    auto title=a>=0 && !assets_.names.count(ref.Key())?std::string(labels[a]):assets_.Name(ref);
    char row[256];std::snprintf(row,sizeof row,"%02d   %s     X %.0f   Z %.0f     %.0f deg",int(k+1),title.c_str(),f.at[0],f.at[2],f.turn);
    if(ImGui::Selectable(row,d.Selected(int(k)))) d.SelectPiece(int(k),io.KeyCtrl || io.KeyShift);
  }
  ImGui::EndChild();
  DrawRoomGraph();
}
