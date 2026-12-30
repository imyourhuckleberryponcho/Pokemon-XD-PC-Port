void App::DrawAssets() {
  using namespace studio;
  auto& lib=assets_;
  auto& d=design_;
  auto& status=studio_.status;
  if(lib.disc!=DiscPath()) {
    ClearCards();lib.Begin(DiscPath(),game_.settingsFolder);
  }
  bool ready=lib.Poll();
  if(lib.showFx) {
    if(ImGui::Button(Tr("Back to assets"))) {lib.showFx=false;d.Mode(Design::Select);return;}
    ImGui::SameLine();
    if(ImGui::Button(Tr("Select / move"))) d.Mode(Design::Select);
    if(!ready) {ImGui::TextUnformatted(Tr("Reading room archives..."));return;}
    if(lib.emitters.empty()) {ImGui::TextWrapped("%s",Tr("No room particle files found on the disc."));return;}
    if(lib.selectedFx<0) {
      lib.selectedFx=0;
      for(int i=0;i<int(lib.emitters.size());++i) {
        auto& e=lib.emitters[i];
        if(d.room.effects.empty()?e.effect.bank=="M2_out":e.Matches(d.room.effects.front())) {lib.selectedFx=i;break;}
      }
    }
    auto& fx=lib.emitters.at(lib.selectedFx);
    auto& e=fx.effect;
    double now=ImGui::GetTime();
    auto key="fx/"+std::to_string(lib.selectedFx);
    if(sampleKey_!=key) {
      sampleKey_=key;lib.fxStart=now;lib.fxFrame=0;
      if(sampleImage_) SDL_DestroyTexture(sampleImage_);
      sampleImage_=nullptr;
    }
    if(now>=lib.fxFrame) {
      auto frame=lib.Swatch(fx,float(now-lib.fxStart));
      if(!sampleImage_) sampleImage_=MakeTexture(renderer_,frame);
      else SDL_UpdateTexture(sampleImage_,nullptr,frame.rgba.data(),frame.width*4);
      lib.fxFrame=now+1./30;
    }
    ImGui::SeparatorText(fx.title.c_str());
    ImGui::TextWrapped("%s  /  #%d  /  %s",EffectSource(e).c_str(),e.id,e.loop?Tr("Loop"):Tr("One shot"));
    if(sampleImage_) {
      float w=std::min(ImGui::GetContentRegionAvail().x,280*scale_);
      ImGui::Image(TexId(sampleImage_),{w,w*.625f});
    }
    ImGui::TextDisabled("%s",Tr("Approximate preview"));
    if(fx.duration==1 && fx.rate>0) ImGui::TextWrapped("%s",Tr("This effect can skip a burst at random. Try Replay."));
    if(ImGui::Button(Tr("Place effect"))) {
      d.Choose(fx);status.clear();
      if(d.native && d.room.effects.empty()) {d.audition=true;++d.replay;}
    }
    ImGui::SameLine();
    if(ImGui::Button(Tr("Replay"))) {lib.fxStart=now;d.animationStart=now;++d.replay;}
    if(game_.editorScenario) {
      if(ImGui::Button(d.audition?Tr("End preview"):Tr("Preview in room"))) {
        bool start=!d.audition;
        d.Mode(Design::Select);
        if(start) {
          d.emitter=e;d.turn=0;d.elevation=0;d.audition=true;++d.replay;
          d.nativeStarted=d.native=liveEnabled_=true;
        }
      }
      if(d.audition) ImGui::TextWrapped("%s",Tr("Preview only. End preview to restore placed effects."));
    }
    const auto* clearSearch=Tr("Clear search");
    const auto& style=ImGui::GetStyle();
    const float clearWidth=ImGui::CalcTextSize(clearSearch).x+2*style.FramePadding.x+style.ItemSpacing.x;
    const bool filtered=!lib.fxFilter.empty();
    const bool inlineClear=filtered && ImGui::GetContentRegionAvail().x>=clearWidth+80*scale_;
    ImGui::SetNextItemWidth(inlineClear?-clearWidth:-1);
    pad::InputText("##effectsSearch",&lib.fxFilter);
    if(lib.fxFilter.empty() && !ImGui::IsItemActive()) {
      auto pos=ImGui::GetItemRectMin();
      ImGui::GetWindowDrawList()->AddText({pos.x+6,pos.y+3},IM_COL32(151,167,187,255),Tr("Search effects or rooms"));
    }
    if(filtered) {
      if(inlineClear) ImGui::SameLine();
      if(ImGui::Button(clearSearch)) lib.fxFilter.clear();
    }
    auto lower=[](std::string t){for(auto& c:t)c=char(std::tolower((unsigned char)c));return t;};
    auto query=lower(lib.fxFilter);
    ImGui::BeginChild("##effectsList",{0,std::max(125*scale_,ImGui::GetContentRegionAvail().y)});
    int count=0;
    for(int i=0;i<int(lib.emitters.size());++i) {
      auto& candidate=lib.emitters[i];auto& entry=candidate.effect;
      auto title=candidate.title+"   /   "+EffectSource(entry);
      if(!query.empty() && lower(title+" "+RoomTitle(entry.bank)+" #"+std::to_string(entry.id)+(entry.loop?" loop":" one shot")).find(query)==std::string::npos) continue;
      ++count;ImGui::PushID(i);
      if(ImGui::Selectable(title.c_str(),i==lib.selectedFx)) {
        lib.selectedFx=i;d.Mode(Design::Select);status.clear();
        if(game_.editorScenario && d.native) {
          d.emitter=entry;d.turn=0;d.elevation=0;d.audition=true;++d.replay;
        }
      }
      if(ImGui::IsItemHovered()) ImGui::SetTooltip("%s   /   #%d   /   %s",EffectSource(entry).c_str(),entry.id,entry.loop?Tr("Loop"):Tr("One shot"));
      ImGui::PopID();
    }
    if(!count) ImGui::TextWrapped("%s",Tr("No matches"));
    ImGui::EndChild();return;
  }
  if(ImGui::Button(Tr("Particle effects"),{-1,0})) {lib.showFx=true;lib.selectedFx=-1;lib.fxFilter.clear();d.Mode(Design::Select);return;}
  std::string picked;
  {std::lock_guard<std::mutex> lock(pickMutex_);picked.swap(assetPicked_);}
  if(!picked.empty() && NeedsBlender(picked)) {
    propRoom_=d.room.name;
    if(propConvert_.Start(PathOf(picked),game_.settingsFolder,status)) status=Tr("Converting prop in Blender...");
    picked.clear();
  }
  fs::path converted;
  if(propConvert_.Busy() && propConvert_.Poll(converted,status) && !converted.empty()) {
    if(propRoom_==d.room.name) picked=Utf8(converted);
    else status=Tr("Room changed. Drop the model again in this room.");
  }
  ImGui::BeginDisabled(propConvert_.Busy());
  if(ImGui::Button(Tr("Import asset..."))) {
    static SDL_DialogFileFilter filters[]={{"3D models / PNG","glb;png;blend;fbx;obj;gltf"}};
    ShowOpenDialog([](void* user,const char*const* files,int) {
      auto* app=static_cast<App*>(user);
      std::lock_guard<std::mutex> lock(app->pickMutex_);
      if(files && files[0]) app->assetPicked_=files[0];
    },this,window_,filters,1,nullptr,false);
  }
  ImGui::EndDisabled();
  if(ImGui::IsItemHovered()) ImGui::SetTooltip("%s",Tr("Drop GLB or PNG here. Blender can convert .blend, FBX, OBJ and glTF."));
  if(!picked.empty()) {
    RoomAsset a;std::string why;
    if(d.Import(PathOf(picked),a,why)) {
      lib.refresh=true;lib.tab=a.Material();lib.page=0;lib.category.clear();lib.source="parts/";lib.search.clear();status.clear();
      selectedAsset_=a;
      if(!a.Material()) d.Use(a,lib.target);
    } else status=why.empty()?Tr("Import failed."):why;
  }
  ImGui::SameLine();
  if(ImGui::Button(Tr("Select / move"))) d.Mode(Design::Select);
  const char* tabs[]={Tr("Props"),Tr("Textures"),Tr("Favorites"),Tr("Recent")};
  for(int i=0;i<4;i++) {
    if(i) ImGui::SameLine();
    if(i==lib.tab) ImGui::PushStyleColor(ImGuiCol_Button,IM_COL32(36,116,119,255));
    bool active=i==lib.tab;
    if(ImGui::Button(tabs[i])) {lib.tab=i;lib.category.clear();lib.page=0;lib.source.clear();lib.search.clear();}
    if(active) ImGui::PopStyleColor();
  }
  ImGui::SetNextItemWidth(-1);
  if(ImGui::BeginCombo("##archive",lib.source.empty()?Tr("All rooms"):lib.source=="parts/"?Tr("Imported"):RoomTitle(lib.source).c_str())) {
    auto option=[&](const char* name,const std::string& key) {
      if(ImGui::Selectable(name,lib.source==key)) {lib.source=key;lib.category.clear();lib.page=0;}
    };
    option(Tr("All rooms"),"");option(Tr("Imported"),"parts/");
    std::string last;
    for(auto& a:lib.entries) if(last!=a.source) {
      last=a.source;ImGui::PushID(last.c_str());option(RoomTitle(last).c_str(),last);
      if(ImGui::IsItemHovered()) ImGui::SetTooltip("%s",last.c_str());
      ImGui::PopID();
    }
    ImGui::EndCombo();
  }
  ImGui::SetNextItemWidth(-1);
  if(ImGui::BeginCombo("##category",lib.category.empty()?Tr("All categories"):lib.category.c_str(),ImGuiComboFlags_HeightLarge)) {
    if(ImGui::Selectable(Tr("All categories"),lib.category.empty())) {
      lib.category.clear();lib.featured=false;lib.refresh=true;lib.page=0;
    }
    for(auto& [name,count]:lib.categories) {
      auto item=name+"  ("+std::to_string(count)+")";
      if(ImGui::Selectable(item.c_str(),lib.category==name)) {
        lib.category=name;lib.featured=false;lib.page=0;
      }
    }
    ImGui::EndCombo();
  }
  ImGui::AlignTextToFramePadding();ImGui::TextUnformatted(Tr("Search"));ImGui::SameLine();
  const auto* clearFilters=Tr("Clear filters");
  const bool filtered=!lib.source.empty() || !lib.category.empty() || !lib.search.empty();
  const auto& style=ImGui::GetStyle();
  const float clearWidth=ImGui::CalcTextSize(clearFilters).x+2*style.FramePadding.x+style.ItemSpacing.x;
  const bool inlineClear=filtered && ImGui::GetContentRegionAvail().x>=clearWidth+80*scale_;
  ImGui::SetNextItemWidth(inlineClear?-clearWidth:-1);
  if(pad::InputText("##filter",&lib.search)) lib.page=0;
  if(filtered) {
    if(inlineClear) ImGui::SameLine();
    if(ImGui::Button(clearFilters)) {
      lib.source.clear();
      lib.category.clear();
      lib.search.clear();
      lib.page=0;
    }
  }
  const char* slots[]={Tr("Floor"),Tr("Wall"),Tr("Trim"),Tr("Exterior"),Tr("Ceiling"),Tr("Doorstep")};
  if(lib.tab<2 && (lib.tab==0 || !lib.images) && lib.source.empty() && lib.search.empty() && lib.category.empty()) {
    if(ImGui::Checkbox(Tr("Starter picks"),&lib.featured)) {lib.page=0;lib.refresh=true;}
    if(ImGui::IsItemHovered()) ImGui::SetTooltip("%s",Tr("Turn off to see every piece. Search always includes the full library."));
  }
  if(lib.tab==1 && ImGui::Checkbox(Tr("Full images"),&lib.images)) {lib.category.clear();lib.page=0;lib.refresh=true;}
  if(lib.tab!=0) {
    ImGui::SetNextItemWidth(-1);
    ImGui::Combo("##surface",&lib.target,slots,6);
    if(lib.tab==1) if(auto surface=d.SurfaceAsset(lib.target)) {
      const auto name=lib.Name(*surface);
      if(ImGui::Button(Tr("Copy current surface"))) ImGui::OpenPopup("##copySurface");
      if(ImGui::IsItemHovered()) ImGui::SetTooltip("%s\n%s",name.c_str(),
        Tr("Copy this surface's crop, size, tint and orientation to another slot."));
      if(ImGui::BeginPopup("##copySurface")) {
        ImGui::TextUnformatted(name.c_str());
        ImGui::TextDisabled("%s",surface->Custom()?Tr("Imported"):RoomTitle(surface->source).c_str());
        ImGui::SeparatorText(Tr("Copy to"));
        for(int target=0;target<int(std::size(slots));++target) if(target!=lib.target &&
            ImGui::Selectable(slots[target]) && d.CopySurface(lib.target,target)) {
          lib.target=target;
          status=Tr("Surface copied");
          break;
        }
        ImGui::EndPopup();
      }
    }
  }
  if(!ready) {
    ImGui::ProgressBar(float(lib.scanned.load())/std::max(1,lib.total.load()),{-1,0},Tr("Reading room archives..."));
  }
  if(lib.cacheCategory!=lib.category || lib.cacheTab!=lib.tab || lib.cacheSearch!=lib.search || lib.cacheSource!=lib.source ||
     lib.count!=lib.entries.size()+d.parts.size() || lib.refresh) {
    lib.Filter(d);
  }
  int n=int(lib.filtered.size());
  constexpr int pageSize=12;
  int pages=std::max(1,(n+pageSize-1)/pageSize);
  lib.page=std::clamp(lib.page,0,pages-1);
  if(ImGui::Button("<") && lib.page) --lib.page;
  ImGui::SameLine();ImGui::SetNextItemWidth(60*scale_);
  int page=lib.page+1;
  if(ImGui::InputInt("##page",&page,0,0)) lib.page=std::clamp(page,1,pages)-1;
  ImGui::SameLine();ImGui::Text("/ %d",pages);ImGui::SameLine();
  if(ImGui::Button(">") && lib.page+1<pages) ++lib.page;
  ImGui::SameLine();ImGui::TextDisabled("%d",n);
  if(!n && ready) ImGui::TextWrapped("%s",Tr("No matches"));
  auto space=ImGui::GetContentRegionAvail();
  float cell=(space.x-ImGui::GetStyle().ItemSpacing.x*2)/3;
  bool decoded=false;
  for(int j=0;j<pageSize && lib.page*pageSize+j<n;j++) {
    auto& entry=lib.filtered[lib.page*pageSize+j];
    auto key=entry.Key();
    auto& card=cards_[j];
    if(card.key!=key) {
      if(card.picture) SDL_DestroyTexture(card.picture);
      card={};card.key=key;card.problem=entry.issue;
    }
    if(!decoded && !card.done) {
      Room scene;
      if(d.Sample(entry,scene,card.problem)) card.picture=MakeTexture(renderer_,scene.Draw(false));
      else if(card.problem.empty()) card.problem=Tr("Preview unavailable");
      decoded=card.done=true;
    }
    if(j%3) ImGui::SameLine();
    ImGui::PushID(j);
    auto pos=ImGui::GetCursorScreenPos();
    auto* draw=ImGui::GetWindowDrawList();
    float h=cell*.8f,fh=ImGui::GetTextLineHeight();
    bool selected=key==selectedAsset_.Key();
    ImGui::InvisibleButton("##pick",{cell,h+2*fh+5});
    bool over=ImGui::IsItemHovered();
    bool saved=std::find(lib.favorites.begin(),lib.favorites.end(),key)!=lib.favorites.end();
    if(card.picture) draw->AddImage(TexId(card.picture),pos,{pos.x+cell,pos.y+h});
    else draw->AddText(pos,IM_COL32(212,162,99,255),card.done?"--":"...");
    draw->PushClipRect(pos,{pos.x+cell,pos.y+h+2*fh+5},true);
    auto fit=[&](std::string label) {
      if(ImGui::CalcTextSize(label.c_str()).x<=cell-6) return label;
      while(!label.empty() && ImGui::CalcTextSize((label+"...").c_str()).x>cell-6) {
        auto end=label.size()-1;
        while(end && (static_cast<unsigned char>(label[end])&0xc0)==0x80) --end;
        label.resize(end);
      }
      return label+"...";
    };
    draw->AddText({pos.x+3,pos.y+h},IM_COL32(224,230,244,255),fit(lib.Name(entry)).c_str());
    draw->AddText({pos.x+3,pos.y+h+fh},IM_COL32(142,170,190,255),entry.Custom()?Tr("Imported"):fit(RoomTitle(entry.source)).c_str());
    if(saved) draw->AddText({pos.x+cell-14,pos.y+3},IM_COL32(252,188,75,255),"*");
    draw->PopClipRect();
    if(over || selected) draw->AddRect(pos,{pos.x+cell,pos.y+h+2*fh+4},selected?IM_COL32(65,210,186,255):IM_COL32(108,148,193,255),3,0,2);
    if(over) ImGui::SetTooltip("%s  /  %s  /  %s\n%s\n%s",lib.Name(entry).c_str(),entry.Info().category,RoomTitle(entry.source).c_str(),key.c_str(),card.problem.empty()?Tr("Drag onto the plan. Right-click to favorite."):card.problem.c_str());
    if(ImGui::IsItemClicked(1)) lib.Remember(key,true);
    if(ImGui::IsItemClicked(0)) {
      selectedAsset_=entry;status=card.problem;
      if(!entry.Material() && entry.issue.empty()) d.Use(entry,lib.target);
    }
    if(entry.issue.empty() && ImGui::BeginDragDropSource()) {
      draggedAsset_=selected?selectedAsset_:entry;
      ImGui::SetDragDropPayload("ROOM_PART",&j,sizeof(j));
      ImGui::TextUnformatted(lib.Name(entry).c_str());
      ImGui::EndDragDropSource();
    }
    ImGui::PopID();
  }
}
void App::ClearCards() {
  for(auto& c:cards_) {if(c.picture) SDL_DestroyTexture(c.picture);c={};}
  if(sampleImage_) SDL_DestroyTexture(sampleImage_);
  sampleImage_=nullptr;sampleKey_.clear();selectedAsset_={};
}
void App::AssetInspector() {
  using namespace studio;
  auto& d=design_;auto& a=selectedAsset_;
  if(a.source.empty()) return;
  ImGui::SeparatorText(assets_.Name(a).c_str());
  ImGui::TextDisabled("%s  /  %s",a.Info().category,a.Custom()?Tr("Imported"):RoomTitle(a.source).c_str());
  if(ImGui::IsItemHovered()) ImGui::SetTooltip("%s",a.Key().c_str());
  auto key=a.Key();
  if(sampleKey_!=key) {
    if(sampleImage_) SDL_DestroyTexture(sampleImage_);
    sampleImage_=nullptr;sampleKey_=key;sample_={};
    std::string why;
    if(d.Sample(a,sample_,why)) sampleImage_=MakeTexture(renderer_,sample_.Draw(false));
  }
  if(sampleImage_) {
    float w=std::min(ImGui::GetContentRegionAvail().x*.45f,195*scale_);
    auto pos=ImGui::GetCursorScreenPos();
    ImGui::BeginGroup();
    ImGui::Image(TexId(sampleImage_),{w,w*.8f});
    if(a.Material() && (a.layer>=0 || a.Custom())) {
      float side=w/1.26f;
      ImVec2 origin{pos.x+(w-side)*.5f,pos.y+(w*.8f-side)*.5f};
      ImGui::SetCursorScreenPos(origin);
      ImGui::InvisibleButton("##sampleCrop",{side,side});
      auto m=ImGui::GetMousePos();
      ImVec2 uv{std::clamp((m.x-origin.x)/side,0.f,1.f),std::clamp((m.y-origin.y)/side,0.f,1.f)};
      if(ImGui::IsItemHovered()) ImGui::SetTooltip("%s",Tr("Drag to crop. Double-click to reset."));
      if(ImGui::IsItemActivated()) cropStart_=uv;
      if(ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(0)) a.crop={0,0,1,1};
      if(ImGui::IsItemActive() && ImGui::IsMouseDragging(0) &&
         std::abs(uv.x-cropStart_.x)>.005f && std::abs(uv.y-cropStart_.y)>.005f)
        a.crop={std::min(uv.x,cropStart_.x),std::min(uv.y,cropStart_.y),std::max(uv.x,cropStart_.x),std::max(uv.y,cropStart_.y)};
      ImGui::GetWindowDrawList()->AddRect({origin.x+a.crop[0]*side,origin.y+a.crop[1]*side},
          {origin.x+a.crop[2]*side,origin.y+a.crop[3]*side},IM_COL32(255,194,66,255),0,0,2);
    }
    if(!a.Material() && ImGui::IsItemHovered() && ImGui::IsMouseDragging(0)) {
      sample_.view.yaw+=ImGui::GetIO().MouseDelta.x;
      sample_.view.elevation=std::clamp(sample_.view.elevation+ImGui::GetIO().MouseDelta.y,-85.f,85.f);
      sampleDirty_=true;
    }
    ImGui::EndGroup();
    ImGui::SameLine();
  }
  ImGui::BeginGroup();
  if(ImGui::Button(Tr("Rename"))) {renameAsset_=assets_.Name(a);ImGui::OpenPopup("##nameAsset");}
  if(ImGui::BeginPopup("##nameAsset")) {
    ImGui::TextDisabled("%s",key.c_str());
    if(ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
    pad::InputText("##name",&renameAsset_);
    bool save=ImGui::Button(Tr("Save"));
    ImGui::SameLine();if(ImGui::Button(Tr("Reset"))) {renameAsset_.clear();save=true;}
    ImGui::SameLine();if(ImGui::Button(Tr("Cancel"))) ImGui::CloseCurrentPopup();
    if(save) {
      if(assets_.Rename(a,renameAsset_)) ImGui::CloseCurrentPopup();
      else studio_.status=Tr("Save failed. Check the file for outside changes.");
    }
    ImGui::EndPopup();
  }
  bool favorite=std::find(assets_.favorites.begin(),assets_.favorites.end(),key)!=assets_.favorites.end();
  if(ImGui::Button(favorite?Tr("Unfavorite"):Tr("Favorite"))) assets_.Remember(key,true);
  if(!a.Custom()) {
    auto browse=[&](std::string source,std::string search) {
      assets_.tab=a.Material()?1:0;
      if(a.Material()) assets_.images=a.layer>=0;
      assets_.source=std::move(source);
      assets_.search=std::move(search);
      assets_.category.clear();
      assets_.page=0;
      assets_.refresh=true;
    };
    const auto* source=Tr("Browse source room");
    if(ImGui::Button(source)) browse(a.source,{});
    if(ImGui::IsItemHovered()) ImGui::SetTooltip("%s",Tr("Show other assets from this room."));
    if(*a.Info().title) {
      const auto* similar=Tr("Find similar");
      const auto& style=ImGui::GetStyle();
      const float width=ImGui::CalcTextSize(source).x+ImGui::CalcTextSize(similar).x+
                        4*style.FramePadding.x+style.ItemSpacing.x;
      if(ImGui::GetContentRegionAvail().x>=width) ImGui::SameLine();
      if(ImGui::Button(similar)) browse({},a.Info().title);
      if(ImGui::IsItemHovered()) ImGui::SetTooltip("%s",Tr("Search all rooms using this asset's catalog name."));
    }
  }
  if(!a.issue.empty()) {
    ImGui::TextWrapped("%s",a.issue.c_str());
    if(a.reference && !a.Material() && a.issue.starts_with("Emitter") && ImGui::Button(Tr("Browse effects"))) {
      assets_.showFx=true;assets_.selectedFx=a.linkedFx;
      assets_.fxFilter=a.linkedFx>=0?assets_.emitters[a.linkedFx].effect.bank:"";
      d.Mode(Design::Select);
    }
  }
  else if(a.Material()) {
    ImGui::Text("%.0f x %.0f",a.width*(a.crop[2]-a.crop[0]),a.depth*(a.crop[3]-a.crop[1]));
    if((a.Custom() || a.layer>=0) && ImGui::Button(Tr("Reset crop"))) a.crop={0,0,1,1};
    if(ImGui::Button(Tr("Apply texture"))) {d.Use(a,assets_.target);assets_.Remember(key,false);}
  } else {
    if(ImGui::Button(Tr("Place"))) d.Use(a,assets_.target);
  }
  ImGui::EndGroup();
}
