void App::SelectRoomGraphTarget(const std::string& target) {
  auto& links=roomLinks_;
  if(links.target==target) return;
  links.target=target;
  const auto* existing=design_.GraphRoom(target);
  links.doors=existing?existing->shape.doors:studio::Design::LinkableDoors(game_.modsFolder,target);
  links.entry=-1;
  links.error.clear();
}

bool App::ConnectRoomGraph() {
  auto& links=roomLinks_;
  if(!design_.ConnectFloors(game_.modsFolder,links.origin,links.target,links.source,links.entry,links.back,links.error)) return false;
  StopLive();liveEnabled_=false;planWalking_=planWalkSet_=false;
  FinishDraft();ReloadMods();
  studio_.status=Tr("Connected. Save the destination room to update this link.");
  links.close=true;
  return true;
}

void App::DrawRoomGraph() {
  using studio::Design;
  auto& d=design_;
  auto& links=roomLinks_;
  if(!d.GraphRoom(links.origin)) links.origin.clear();
  const std::string title=std::string(Tr("Room graph"))+"###roomGraph";
  if(links.open) {
    links.open=false;
    links.projects=Design::LinkableRooms(game_.modsFolder);
    std::erase(links.projects,d.room.name);
    ImGui::OpenPopup(title.c_str());
  }
  const auto* viewport=ImGui::GetMainViewport();
  ImGui::SetNextWindowSize({std::min(960*scale_,viewport->WorkSize.x-24*scale_),
                           std::min(680*scale_,viewport->WorkSize.y-32*scale_)},ImGuiCond_Appearing);
  bool visible=true;
  if(!ImGui::BeginPopupModal(title.c_str(),&visible,ImGuiWindowFlags_NoSavedSettings)) return;

  auto walkable=[](const auto& door) {return door.exit>=0 && door.step>0;};
  auto validSource=[&](int index) {
    return index>=0 && size_t(index)<d.GraphRoom(links.origin)->shape.doors.size() && walkable(d.GraphRoom(links.origin)->shape.doors[index]);
  };
  auto selectSource=[&](int index) {links.source=index;links.error.clear();};
  auto doorName=[&](const char* prefix,int index) {
    return std::string(Tr(prefix))+" "+std::to_string(index+1);
  };
  auto routeName=[](const std::string& id) {
    return id.empty()?std::string(Tr("Original Agate exit")):
           id=="world_map"?std::string(Tr("Orre world map")):studio::RoomTitle(id);
  };

  if(links.close) {
    links.close=false;
    ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
    return;
  }
  auto connections=d.RoomConnections();
  auto display=[&](const std::string& id) {
    if(id.empty() || id==d.room.name) return studio::RoomTitle(d.room.name);
    for(const auto& node:connections) if(node.id==id && !node.source.empty()) return studio::RoomTitle(node.source);
    return studio::RoomTitle(id);
  };
  if(!connections.empty()) {
    ImGui::SetNextItemWidth(260*scale_);
    if(ImGui::BeginCombo(Tr("Departure room"),display(links.origin).c_str())) {
      auto choose=[&](const std::string& id) {
        ImGui::PushID(id.c_str());
        if(ImGui::Selectable(display(id).c_str(),id==links.origin)) {
          links.origin=id;links.source=links.entry=-1;links.target.clear();links.doors.clear();links.error.clear();
        }
        ImGui::PopID();
      };
      choose("");
      for(const auto& item:connections) choose(item.id);
      ImGui::EndCombo();
    }
    ImGui::SameLine();
  }
  const auto* originRoom=d.GraphRoom(links.origin);
  const auto& doors=originRoom->shape.doors;
  ImGui::TextWrapped("%s",Tr("Drag a door to a destination, or select both."));
  if(!links.projects.empty()) {
    ImGui::SetNextItemWidth(180*scale_);
    pad::InputText(Tr("Filter saved rooms"),&links.filter);
  }

  struct Node {
    std::string id,label,caption;
    bool saved=false;
  };
  std::vector<Node> nodes;
  std::map<std::string,size_t> current;
  std::set<std::string> represented;
  const auto filter=Lower(links.filter);
  auto projectNode=[&](const std::string& id) {
    if(id==originRoom->name) return;
    const auto& other=d.GraphRoom(id)->shape.doors;
    bool out=std::any_of(doors.begin(),doors.end(),[&](auto& door){return door.to==id;});
    bool in=std::any_of(other.begin(),other.end(),[&](auto& door){return door.to==originRoom->name;});
    current.emplace(id,nodes.size());
    nodes.push_back({id,display(id),out?(in?Tr("Connected both ways"):Tr("One-way connection")):
                     in?Tr("Incoming only"):Tr("In this project"),true});
  };
  projectNode(d.room.name);
  for(const auto& link:connections) {
    if(!link.source.empty()) represented.insert(link.source);
    projectNode(link.id);
  }
  for(const auto& door:doors) if(walkable(door) && !current.contains(door.to)) {
    current.emplace(door.to,nodes.size());
    nodes.push_back({door.to,routeName(door.to),Tr("Existing exit")});
  }
  for(const auto& project:links.projects)
    if(!represented.contains(project) && (filter.empty() || Lower(project).find(filter)!=std::string::npos ||
       Lower(studio::RoomTitle(project)).find(filter)!=std::string::npos))
      nodes.push_back({project,studio::RoomTitle(project),Tr("Saved room"),true});

  const float line=ImGui::GetTextLineHeightWithSpacing();
  const float footer=ImGui::GetFrameHeightWithSpacing()*3+line*(links.error.empty()?5:7)+8*scale_;
  ImGui::PushStyleColor(ImGuiCol_ChildBg,IM_COL32(15,23,33,255));
  if(ImGui::BeginChild("##roomGraphCanvas",{0,-footer},ImGuiChildFlags_Borders)) {
    auto* draw=ImGui::GetWindowDrawList();
    const auto origin=ImGui::GetCursorScreenPos();
    const float width=ImGui::GetContentRegionAvail().x;
    const float card=std::max(48.f,width*.38f);
    const float left=origin.x+9*scale_,right=origin.x+width-card-9*scale_;
    const float top=origin.y+8*scale_;
    const float nodeHeight=42*scale_,pitch=53*scale_,firstNode=top+27*scale_;
    const float firstDoor=firstNode+54*scale_,doorPitch=33*scale_;
    const ImU32 pale=IM_COL32(226,237,245,255),muted=IM_COL32(157,178,197,255);
    const ImU32 teal=IM_COL32(88,205,193,255),blue=IM_COL32(105,173,226,255);
    draw->ChannelsSplit(2);
    const auto clip=draw->GetClipRectMin();
    const auto clipEnd=draw->GetClipRectMax();
    const float dotPitch=18*scale_;
    for(float y=clip.y+9*scale_;y<clipEnd.y;y+=dotPitch)
      for(float x=clip.x+9*scale_;x<clipEnd.x;x+=dotPitch)
        draw->AddCircleFilled({x,y},scale_,IM_COL32(47,64,80,200),4);
    draw->ChannelsSetCurrent(1);

    auto label=[&](float x,float y,float w,ImU32 color,const std::string& value) {
      draw->PushClipRect({x,y},{x+w,y+ImGui::GetTextLineHeight()},true);
      draw->AddText({x,y},color,value.c_str());
      draw->PopClipRect();
    };
    auto cable=[&](ImVec2 start,ImVec2 end,ImU32 color,float thickness) {
      const float reach=std::max(18*scale_,(end.x-start.x)*.54f);
      draw->ChannelsSetCurrent(0);
      draw->AddBezierCubic(start,{start.x+reach,start.y},{end.x-reach,end.y},end,color,thickness*scale_);
      draw->ChannelsSetCurrent(1);
    };
    auto tile=[&](float x,float y,float w,float h,bool active,bool enabled) {
      draw->AddRectFilled({x,y},{x+w,y+h},active?IM_COL32(32,70,87,255):IM_COL32(27,41,56,255),6*scale_);
      draw->AddRect({x,y},{x+w,y+h},active?teal:enabled?IM_COL32(65,91,114,255):IM_COL32(52,68,83,255),6*scale_);
    };
    auto area=[&](float x,float y,float w,float h,const char* id) {
      ImGui::SetCursorScreenPos({x,y});
      ImGui::InvisibleButton(id,{w,h},ImGuiButtonFlags_EnableNav);
    };
    label(left,top,card,teal,Tr("Current room"));
    label(right,top,card,blue,Tr("Destinations"));
    const float roomHeight=firstDoor-firstNode+doorPitch*std::max(size_t(1),doors.size())+4*scale_;
    tile(left,firstNode,card,roomHeight,true,true);
    label(left+12*scale_,firstNode+9*scale_,card-24*scale_,pale,display(links.origin));
    label(left+12*scale_,firstNode+27*scale_,card-24*scale_,muted,
          std::to_string(doors.size())+" "+Tr("doors"));
    for(int i=0;i<int(doors.size());++i) {
      ImGui::PushID(i);
      const auto& door=doors[i];
      const float y=firstDoor+i*doorPitch;
      const ImVec2 port{left+card,y+13*scale_};
      const bool enabled=validSource(i);
      const auto target=current.find(door.to);
      if(enabled && target!=current.end() && !(links.source==i && !links.target.empty()))
        cable(port,{right,firstNode+target->second*pitch+nodeHeight/2},links.source==i?teal:blue,links.source==i?2.8f:1.7f);
      ImGui::BeginDisabled(!enabled);
      area(left+8*scale_,y,card-16*scale_,26*scale_,"##source");
      if(ImGui::IsItemClicked() || ImGui::IsItemActivated()) selectSource(i);
      if(ImGui::BeginDragDropSource()) {
        selectSource(i);
        ImGui::SetDragDropPayload("ROOM_GRAPH_DOOR",&i,sizeof i);
        ImGui::TextUnformatted(doorName("Door",i).c_str());
        ImGui::EndDragDropSource();
        cable(port,ImGui::GetMousePos(),teal,2.8f);
      }
      const bool highlighted=links.source==i || ImGui::IsItemHovered() || ImGui::IsItemFocused();
      if(highlighted && enabled)
        draw->AddRectFilled({left+7*scale_,y},{left+card-7*scale_,y+26*scale_},IM_COL32(42,90,105,255),4*scale_);
      const auto caption=doorName("Door",i)+(i==0?"  /  "+std::string(Tr("Player start")):"");
      label(left+14*scale_,y+4*scale_,card-28*scale_,enabled?pale:muted,caption);
      draw->AddCircleFilled(port,5*scale_,enabled?(highlighted?teal:blue):muted);
      if(ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
        ImGui::SetTooltip("%s",enabled?routeName(door.to).c_str():Tr("This door has no walkable exit."));
      ImGui::EndDisabled();
      ImGui::PopID();
    }

    for(size_t i=0;i<nodes.size();++i) {
      const auto& node=nodes[i];
      const float y=firstNode+i*pitch;
      bool targeted=false;
      if(node.saved) {
        ImGui::PushID(int(i));
        area(right,y,card,nodeHeight,"##target");
        if(ImGui::IsItemClicked() || ImGui::IsItemActivated()) SelectRoomGraphTarget(node.id);
        if(ImGui::BeginDragDropTarget()) {
          if(const auto* payload=ImGui::AcceptDragDropPayload("ROOM_GRAPH_DOOR",ImGuiDragDropFlags_AcceptBeforeDelivery)) {
            targeted=true;
            if(payload->IsDelivery() && payload->DataSize==sizeof(int)) {
              const int source=*static_cast<const int*>(payload->Data);
              if(validSource(source)) {selectSource(source);SelectRoomGraphTarget(node.id);}
            }
          }
          ImGui::EndDragDropTarget();
        }
        targeted=targeted || links.target==node.id || ImGui::IsItemHovered() || ImGui::IsItemFocused();
        ImGui::PopID();
      }
      tile(right,y,card,nodeHeight,targeted,node.saved);
      label(right+13*scale_,y+4*scale_,card-26*scale_,pale,node.label);
      label(right+13*scale_,y+21*scale_,card-26*scale_,node.saved?teal:muted,node.caption);
      draw->AddCircleFilled({right,y+nodeHeight/2},5*scale_,node.saved?teal:blue);
      if(node.saved && node.id==links.target && validSource(links.source))
        cable({left+card,firstDoor+links.source*doorPitch+13*scale_},
              {right,y+nodeHeight/2},IM_COL32(86,183,171,180),2.2f);
    }
    if(nodes.empty()) label(right,firstNode,card,muted,Tr("No destinations"));
    draw->ChannelsMerge();
    ImGui::SetCursorScreenPos(origin);
    ImGui::Dummy({1,std::max(roomHeight+firstNode-top,pitch*nodes.size()+firstNode-top)});
  }
  ImGui::EndChild();
  ImGui::PopStyleColor();

  ImGui::SeparatorText(Tr("Connect rooms"));
  if(links.projects.empty() && connections.empty()) ImGui::TextWrapped("%s",Tr("Save a second standalone room in Room Builder to add a destination."));
  else if(!filter.empty() && std::none_of(nodes.begin(),nodes.end(),[](const auto& node) {return node.saved;}))
    ImGui::TextDisabled("%s",Tr("No saved rooms match the filter."));
  else {
    const auto source=validSource(links.source)?doorName("Door",links.source):std::string(Tr("Choose a source door"));
    ImGui::Text("%s  >  %s",source.c_str(),links.target.empty()?Tr("Choose a room"):display(links.target).c_str());
  }
  if(!links.target.empty()) {
    const bool picked=links.entry>=0 && size_t(links.entry)<links.doors.size();
    const auto arrival=picked?doorName("Door",links.entry):std::string(Tr("Choose a door"));
    ImGui::SetNextItemWidth(170*scale_);
    if(ImGui::BeginCombo(Tr("Arrival door"),arrival.c_str())) {
      for(int n=0;n<int(links.doors.size());++n) {
        const auto& door=links.doors[n];
        char label[160];
        std::snprintf(label,sizeof label,"%s   X %.0f   Z %.0f",doorName("Door",n).c_str(),door.at[0],door.at[1]);
        ImGui::BeginDisabled(!walkable(door));
        if(ImGui::Selectable(label,links.entry==n)) {links.entry=n;links.error.clear();}
        ImGui::EndDisabled();
      }
      ImGui::EndCombo();
    }
    ImGui::SameLine();
    if(ImGui::Checkbox(Tr("Return through this door"),&links.back)) links.error.clear();
  }

  ImGui::TextWrapped("%s",Tr("A new project keeps the connected rooms together. The current project stays unchanged."));
  if(links.back && links.entry>=0 && size_t(links.entry)<links.doors.size() && !links.doors[links.entry].to.empty())
    ImGui::TextColored({1,.78f,.4f,1},"%s",Tr("The return route replaces the arrival door's existing exit."));
  if(!links.target.empty() && validSource(links.source) && !doors[links.source].to.empty())
    ImGui::TextColored({1,.78f,.4f,1},"%s",Tr("The selected door's exit changes in the linked project."));
  if(!links.error.empty()) {
    ImGui::PushStyleColor(ImGuiCol_Text,IM_COL32(252,185,116,255));
    ImGui::TextWrapped("%s",Tr(links.error.c_str()));
    ImGui::PopStyleColor();
  }
  const bool canLink=d.Ready() && validSource(links.source) && links.entry>=0 &&
                     size_t(links.entry)<links.doors.size() && walkable(links.doors[links.entry]);
  ImGui::BeginDisabled(!canLink);
  ImGui::PushStyleColor(ImGuiCol_Button,IM_COL32(35,104,103,255));
  const bool connect=ImGui::Button(Tr("Create linked project"));
  ImGui::PopStyleColor();
  ImGui::EndDisabled();
  if(!d.Ready() && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
    ImGui::SetTooltip("%s",Tr("Finish the room layout before connecting doors."));
  ImGui::SameLine();
  if(ImGui::Button(Tr("Close")) || (ImGui::IsKeyPressed(ImGuiKey_Escape,false) &&
      !ImGui::IsPopupOpen(nullptr,ImGuiPopupFlags_AnyPopupId))) ImGui::CloseCurrentPopup();
  if(connect && ConnectRoomGraph()) {
    links.close=false;
    ImGui::CloseCurrentPopup();
  }
  ImGui::EndPopup();
}
