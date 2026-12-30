void App::StartPlanWalk() {
  using namespace studio;
  auto& design=design_;
  if(!design.Ready() || design.walkFloor.empty()) return;
  planWalking_=true;
  planInput_={};
  design.Mode(Design::Select);
  studio_.status.clear();
  planWalkSet_=false;
  planWalkHeading_={0,-1};
  if(design.room.shape.doors.empty() || design.room.entrances.empty()) return;
  const auto& entry=design.room.entrances.front();
  XY spawn{entry.x,entry.z};
  if(design.CanStand(spawn)) {
    planWalkPosition_=spawn;
    planWalkSet_=true;
  }
  const auto& door=design.room.shape.doors.front();
  DoorPoint(design.room.shape,{door.at[0],door.at[1]},&planWalkHeading_);
}

bool App::StepPlanWalk(studio::XY delta) {
  if(!planWalking_ || !planWalkSet_ || !design_.Ready()) return false;
  float length=std::hypot(delta[0],delta[1]);
  if(!std::isfinite(length) || length<=0) return false;
  planWalkHeading_={delta[0]/length,delta[1]/length};
  studio::XY destination{planWalkPosition_[0]+delta[0],planWalkPosition_[1]+delta[1]};
  auto next=design_.WalkTo(planWalkPosition_,destination);
  if(next==planWalkPosition_) return false;
  planWalkPosition_=next;
  return true;
}

std::string App::PlanWalkSpawn() const {
  if(planWalking_ && planWalkSet_ && design_.CanStand(planWalkPosition_)) {
    if(auto y=design_.WalkHeight(planWalkPosition_)) {
      char coordinates[96];
      std::snprintf(coordinates,sizeof coordinates,"%.3f,%.3f,%.3f",planWalkPosition_[0],*y,planWalkPosition_[1]);
      return coordinates;
    }
  }
  return {};
}

static void DrawWalkMarker(ImDrawList* draw,ImVec2 feet,ImVec2 top,ImVec2 front,float radius) {
  constexpr ImU32 blue=IM_COL32(109,202,249,255);
  constexpr ImU32 shadow=IM_COL32(18,25,34,230);
  draw->AddCircleFilled(feet,radius+2,shadow);
  draw->AddCircleFilled(feet,radius,IM_COL32(40,114,164,180));
  draw->AddCircle(feet,radius,blue,16,2);
  draw->AddLine(feet,front,shadow,4);
  draw->AddLine(feet,front,blue,2);
  if(top.x!=feet.x || top.y!=feet.y) {
    draw->AddLine(feet,top,shadow,6);
    draw->AddLine(feet,top,blue,3);
    draw->AddCircleFilled(top,4,shadow);
    draw->AddCircleFilled(top,3,blue);
  } else {
    draw->AddCircleFilled(feet,2,blue);
  }
}
