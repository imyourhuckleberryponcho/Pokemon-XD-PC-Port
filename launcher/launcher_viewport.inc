void App::PlanViewport(SDL_Texture* texture,bool live,float w,float h) {
  using namespace studio;
  auto& d=design_;
  auto& gesture=planInput_;
  auto& io=ImGui::GetIO();
  auto origin=ImGui::GetCursorScreenPos();
  ImVec2 end{origin.x+w,origin.y+h};
  ImGui::InvisibleButton("##roomViewport",{w,h},ImGuiButtonFlags_MouseButtonLeft|ImGuiButtonFlags_MouseButtonRight);
  auto* pen=ImGui::GetWindowDrawList();
  pen->AddImage(TexId(texture),origin,end);
  if(planWalking_) {gesture={};return;}
  bool hover=ImGui::IsItemHovered();
  bool pressed=hover && ImGui::IsMouseClicked(0);
  bool select=d.tool==Design::Select;
  bool stamp=d.tool==Design::Stamp;
  bool place=d.tool==Design::Place || d.tool==Design::Emit || stamp;
  if(!ImGui::IsMouseDown(0) && !ImGui::IsMouseDown(1)) gesture={};
  if(!select || d.kind!=Design::Item) gesture.moving=false;
  PlanCamera camera{d.preview.view,live?liveDistance_:0.f,live?liveAspect_:1.25f};
  if(gesture.moving) camera=gesture.camera;
  if(!script_.empty()) {
    planProbe_.origin=origin;planProbe_.size={w,h};planProbe_.camera=camera;
  }
  float u=(io.MousePos.x-origin.x)/w,v=(io.MousePos.y-origin.y)/h;
  auto snap=[&](float x){return std::round(x/d.snap)*d.snap;};
  auto screen=[&](const auto& piece) -> std::optional<ImVec2> {
    auto p=camera.Screen({piece.at[0],piece.at[1],piece.at[2]});
    if(!p) return {};
    return ImVec2{origin.x+w*(*p)[0],origin.y+h*(*p)[1]};
  };
  int hit=-1;
  float nearest=13*scale_;
  if(hover && select) for(int i=0;i<int(d.room.pieces.size());++i) {
    if(auto p=screen(d.room.pieces[i])) {
      float r=std::hypot(p->x-io.MousePos.x,p->y-io.MousePos.y);
      if(r<=nearest) {nearest=r;hit=i;}
    }
  }
  if(hover && ImGui::IsMouseClicked(1)) {gesture={};gesture.orbit=true;}
  if(pressed) {
    gesture={};
    if(hit>=0) {
      d.SelectPiece(hit,io.KeyCtrl || io.KeyShift);
      if(d.Selected(hit)) {
        auto& piece=d.room.pieces[hit];
        if(auto p=camera.Floor(u,v,piece.at[1])) {
          gesture.moving=true;gesture.camera=camera;gesture.height=piece.at[1];
          gesture.offset={piece.at[0]-(*p)[0],piece.at[2]-(*p)[1]};
        }
      }
    } else if(place) {
      if(auto p=camera.Floor(u,v)) {
        XY target{snap((*p)[0]),snap((*p)[1])};
        if(d.Inside(target)) {
          d.Click(target);
          if(d.tool==Design::Emit) d.animationStart=ImGui::GetTime();
          if(d.tool==Design::Place && d.asset<0) assets_.Remember(d.brush.Key(),false);
        }
      }
    } else gesture.orbit=true;
  }
  if(gesture.orbit && (ImGui::IsMouseDragging(1) || ImGui::IsMouseDragging(0))) {
    d.yaw+=io.MouseDelta.x*.5f;
    d.pitch=std::clamp(d.pitch+io.MouseDelta.y*.5f,10.f,90.f);d.paint=true;
  }
  if(gesture.moving && ImGui::IsMouseDragging(0) && u>=0 && u<=1 && v>=0 && v<=1) {
    if(auto p=camera.Floor(u,v,gesture.height)) {
      XY target{snap((*p)[0]+gesture.offset[0]),snap((*p)[1]+gesture.offset[1])};
      auto& active=d.room.pieces[d.index];
      if(d.Inside(target) && (target[0]!=active.at[0] || target[1]!=active.at[2])) {
        if(!gesture.recorded) {d.Change();gesture.recorded=true;}
        d.Move(target);
      }
    }
  }
  pen->PushClipRect(origin,end,true);
  if(select) for(int i=0;i<int(d.room.pieces.size());++i) {
    bool chosen=d.Selected(i);
    if(!chosen && (!hover || gesture.orbit || gesture.moving)) continue;
    auto p=screen(d.room.pieces[i]);
    if(!p) continue;
    bool focus=chosen || i==hit;
    float r=(focus?6.f:4.f)*scale_;
    auto tint=focus?IM_COL32(255,192,78,255):IM_COL32(102,221,210,230);
    if(chosen && gesture.moving && live) {
      const auto& piece=d.room.pieces[i];
      int id=Design::Asset(piece);
      float dx=piece.scale*(id<0?5:Design::catalog[id].width*.5f);
      float dz=piece.scale*(id<0?5:Design::catalog[id].depth*.5f);
      float c=std::cos(piece.turn*.01745329252f),s=std::sin(piece.turn*.01745329252f);
      ImVec2 corners[4];int count=0;
      for(XY offset:std::array<XY,4>{{{-dx,-dz},{dx,-dz},{dx,dz},{-dx,dz}}}) {
        if(auto q=camera.Screen({piece.at[0]+offset[0]*c+offset[1]*s,piece.at[1],piece.at[2]-offset[0]*s+offset[1]*c}))
          corners[count++]={origin.x+w*(*q)[0],origin.y+h*(*q)[1]};
      }
      if(count==4) {
        pen->AddConvexPolyFilled(corners,4,IM_COL32(255,192,78,65));
        pen->AddPolyline(corners,4,tint,ImDrawFlags_Closed,1.6f);
      }
    }
    pen->AddCircleFilled(*p,r+2,IM_COL32(14,22,30,215));
    pen->AddCircle(*p,r,tint,16,1.6f);
    pen->AddCircleFilled(*p,1.6f,tint);
    if(chosen && i==d.index) {
      auto& f=d.room.pieces[i];
      for(int axis:{0,2}) {
        auto q=camera.Screen({f.at[0]+(axis==0?9:0),f.at[1],f.at[2]+(axis==2?9:0)});
        if(q) pen->AddLine(*p,{origin.x+w*(*q)[0],origin.y+h*(*q)[1]},
                          axis?IM_COL32(94,182,255,255):IM_COL32(255,123,107,255),2);
      }
    }
  }
  if(place && hover) if(auto p=camera.Floor(u,v)) {
    XY t{snap((*p)[0]),snap((*p)[1])};
    const auto tint=(stamp?d.PrefabFits(t):d.Inside(t))?IM_COL32(90,222,190,255):IM_COL32(248,104,91,255);
    auto mark=[&](XY target,float y) {
      if(auto q=camera.Screen({target[0],y,target[1]}))
        pen->AddCircle({origin.x+w*(*q)[0],origin.y+h*(*q)[1]},7*scale_,tint,20,2);
    };
    if(stamp) for(const auto& piece:d.prefab.pieces) mark(d.PrefabCenter(piece,t),piece.at[1]);
    else mark(t,0);
  }
  pen->PopClipRect();
  if(hit>=0 || gesture.moving) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
  if(hit>=0 && !gesture.moving) {
    auto& f=d.room.pieces[hit];
    RoomAsset ref{f.gltf.empty()?f.from:f.gltf,f.model,f.joint};
    ImGui::SetTooltip("%s  /  %s",assets_.Name(ref).c_str(),Tr("Drag to move. Shift-click to select more."));
  }
}
