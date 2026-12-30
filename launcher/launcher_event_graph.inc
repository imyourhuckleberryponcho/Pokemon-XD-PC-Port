static const char* EventKindName(studio::EventKind kind) {
  static const char* names[]={"Dialogue","Set flag","Flag branch","Start battle","Battle result","Item reward"};
  return Tr(names[int(kind)]);
}

static std::string EventCaption(const studio::EventStep& step) {
  using K=studio::EventKind;
  if(step.kind==K::Reward) return std::string(Tr("Item"))+" "+std::to_string(step.value)+"  x"+std::to_string(step.count);
  if(step.kind==K::BattleResult) return Tr("Last battle won?");
  if(step.kind==K::SetFlag || step.kind==K::FlagBranch) return step.text+" = "+std::to_string(step.value);
  auto line=step.text.find_first_of("\r\n");
  return step.text.substr(0,line);
}

static ImU32 EventColor(studio::EventKind kind) {
  static constexpr ImU32 colors[]={IM_COL32(112,193,240,255),IM_COL32(172,153,235,255),IM_COL32(196,171,238,255),
    IM_COL32(245,160,102,255),IM_COL32(248,183,114,255),IM_COL32(133,215,174,255)};
  return colors[int(kind)];
}

static void EventCanvas(studio::Studio& s,float height,float scale) {
  using K=studio::EventKind;
  const auto& graph=*s.eventGraph;
  ImGui::BeginChild("##eventCanvas",{0,height},ImGuiChildFlags_Borders|ImGuiChildFlags_NavFlattened,
                    ImGuiWindowFlags_HorizontalScrollbar);
  if(graph.steps.empty()) {
    ImGui::TextDisabled("%s",Tr("Add a step to begin."));
    ImGui::EndChild();
    return;
  }
  std::map<int,int> depth;
  for(const auto& step:graph.steps) depth[step.id]=step.id==graph.start?0:1;
  for(size_t pass=0;pass<graph.steps.size();++pass) {
    bool changed=false;
    for(const auto& step:graph.steps) {
      auto link=[&](int target) {
        if(target && depth[target]<=depth[step.id]) {depth[target]=depth[step.id]+1;changed=true;}
      };
      link(step.next);
      if(step.Branches()) link(step.alternate);
    }
    if(!changed) break;
  }
  int last=0;
  for(const auto& [id,row]:depth) last=std::max(last,row);
  std::vector<std::vector<int>> rows(last+1);
  std::set<int> visited;
  auto visit=[&](auto&& self,int id)->void {
    if(!id || !visited.insert(id).second) return;
    const auto* step=graph.Find(id);
    rows[depth[id]].push_back(id);
    self(self,step->next);
    if(step->Branches()) self(self,step->alternate);
  };
  visit(visit,graph.start);
  for(const auto& step:graph.steps) visit(visit,step.id);
  constexpr float inset=13;
  const float cardWidth=174*scale,tileHeight=(ImGui::GetTextLineHeightWithSpacing()*2+16*scale);
  const float rowGap=42*scale,columnGap=18*scale;
  float width=ImGui::GetContentRegionAvail().x;
  const float rowStride=tileHeight+rowGap;
  auto rowWidth=[&](size_t count) {return float(count)*(cardWidth+columnGap)-columnGap;};
  for(const auto& row:rows) width=std::max(width,rowWidth(row.size())+inset*2*scale);
  auto origin=ImGui::GetCursorScreenPos();
  std::map<int,ImVec2> positions;
  for(size_t row=0;row<rows.size();++row) {
    const float left=origin.x+(width-rowWidth(rows[row].size()))*.5f;
    for(size_t col=0;col<rows[row].size();++col)
      positions[rows[row][col]]={left+float(col)*(cardWidth+columnGap),origin.y+inset*scale+float(row)*rowStride};
  }
  auto* draw=ImGui::GetWindowDrawList();
  int active=-1;
  if(s.ran) if(auto it=s.eventLines.find(s.traceLine);it!=s.eventLines.end()) active=it->second;
  int focus=-1;
  if(active!=s.eventCanvasActive) {s.eventCanvasActive=active;focus=active;}
  if(s.eventInspector && s.eventSelection>0) focus=s.eventSelection;
  if(auto at=positions.find(focus);at!=positions.end()) {
    const auto pos=at->second,winPos=ImGui::GetWindowPos();
    const auto clip=ImGui::GetCurrentWindow()->InnerClipRect;
    if(pos.y<clip.Min.y || pos.y+tileHeight+22*scale>clip.Max.y)
      ImGui::SetScrollFromPosY(pos.y-winPos.y+tileHeight*.5f,.5f);
    if(pos.x<clip.Min.x || pos.x+cardWidth>clip.Max.x)
      ImGui::SetScrollFromPosX(pos.x-winPos.x+cardWidth*.5f,.5f);
  }
  struct PortLabel {ImVec2 center;std::string text;ImU32 color;};
  std::vector<PortLabel> labels;
  for(const auto& step:graph.steps) {
    auto edge=[&](int target,float offset,ImU32 color,const char* label=nullptr) {
      const auto from=positions.at(step.id);
      const ImVec2 a{from.x+cardWidth*offset,from.y+tileHeight};
      if(target) {
        const auto to=positions.at(target);
        const ImVec2 b{to.x+cardWidth*.5f,to.y};
        const float bend=std::max(12*scale,(b.y-a.y)*.32f);
        draw->AddBezierCubic(a,{a.x,a.y+bend},{b.x,b.y-bend},b,color,2*scale);
      } else draw->AddLine(a,{a.x,a.y+5*scale},color,scale);
      if(label || !target) {
        auto name=label?std::string(Tr(label)):std::string{};
        if(!target) {if(!name.empty()) name+="  /  ";name+=Tr("End");}
        labels.push_back({{a.x,a.y+6*scale},std::move(name),color});
      }
      draw->AddCircleFilled(a,2.5f*scale,color);
    };
    const ImU32 color=step.id==active?IM_COL32(255,205,109,255):IM_COL32(123,179,214,245);
    const ImU32 alternate=IM_COL32(181,152,225,245);
    if(step.kind==K::Battle) {
      edge(0,.24f,color,"Started");
      edge(step.next,.76f,alternate,"Failed");
    } else if(step.Branches()) {
      edge(step.next,.24f,color,step.kind==K::Reward?"Given":step.kind==K::BattleResult?"Won":"Yes");
      edge(step.alternate,.76f,alternate,step.kind==K::Reward?"Left over":step.kind==K::BattleResult?"No win":"No");
    } else edge(step.next,.5f,color);
  }
  for(const auto& label:labels) {
    const auto size=ImGui::CalcTextSize(label.text.c_str());
    const ImVec2 pos{label.center.x-size.x*.5f,label.center.y};
    draw->AddRectFilled({pos.x-3*scale,pos.y-1*scale},{pos.x+size.x+3*scale,pos.y+size.y},IM_COL32(35,39,44,255),3*scale);
    draw->AddText(pos,label.color,label.text.c_str());
  }
  for(const auto& [id,pos]:positions) {
    const auto* step=graph.Find(id);
    const ImVec2 end{pos.x+cardWidth,pos.y+tileHeight};
    const bool selected=id==s.eventSelection;
    const ImU32 accent=EventColor(step->kind);
    const ImU32 activeColor=IM_COL32(255,205,109,255);
    const bool visible=ImGui::IsRectVisible(pos,end);
    if(visible) {
      draw->AddRectFilled(pos,end,selected?IM_COL32(39,66,86,255):IM_COL32(28,44,60,255),6*scale);
      draw->AddRect(pos,end,id==active?activeColor:selected?accent:IM_COL32(60,89,111,255),6*scale,0,id==active?3*scale:scale);
    }
    ImGui::PushID(id);
    ImGui::SetCursorScreenPos(pos);
    ImGui::PushStyleColor(ImGuiCol_HeaderHovered,IM_COL32(112,193,240,30));
    ImGui::PushStyleColor(ImGuiCol_HeaderActive,IM_COL32(112,193,240,45));
    if(ImGui::Selectable("##step",false,ImGuiSelectableFlags_NoPadWithHalfSpacing,{cardWidth,tileHeight})) {
      s.eventSelection=id;s.eventInspector=true;
    }
    ImGui::PopStyleColor(2);
    ImGui::PopID();
    if(!visible) continue;
    const auto title=std::string(EventKindName(step->kind))+"  #"+std::to_string(id);
    const auto brief=EventCaption(*step);
    const auto caption=id==graph.start?std::string(Tr("Start"))+"  /  "+brief:brief;
    const float pad=11*scale;
    const float right=end.x-pad;
    auto render=[&](const std::string& text,float y,ImU32 color) {
      ImGui::PushStyleColor(ImGuiCol_Text,color);
      ImGui::RenderTextEllipsis(draw,{pos.x+pad,y},{right,y+ImGui::GetTextLineHeight()},right,right,text.data(),text.data()+text.size(),nullptr);
      ImGui::PopStyleColor();
    };
    render(title,pos.y+7*scale,id==active?activeColor:accent);
    render(caption,pos.y+7*scale+ImGui::GetTextLineHeightWithSpacing(),IM_COL32(203,219,234,255));
    if(ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal) &&
       (ImGui::CalcTextSize(caption.c_str()).x>cardWidth-2*pad || (step->kind==K::Dialogue && step->text!=brief))) {
      ImGui::BeginTooltip();
      ImGui::PushTextWrapPos(ImGui::GetFontSize()*28);
      ImGui::TextUnformatted(step->kind==K::Dialogue?step->text.c_str():caption.c_str());
      ImGui::PopTextWrapPos();
      ImGui::EndTooltip();
    }
  }
  ImGui::SetCursorScreenPos(origin);
  ImGui::Dummy({width,inset*2*scale+float(last)*rowStride+tileHeight+20*scale});
  ImGui::EndChild();
}

static bool EventInspector(studio::Studio& s,float scale) {
  using K=studio::EventKind;
  auto& graph=*s.eventGraph;
  auto* step=graph.Find(s.eventSelection);
  if(!step) {ImGui::TextWrapped("%s",Tr("Select a step to edit its actions and connections."));return false;}
  bool changed=false;
  ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(EventColor(step->kind)),"%s",EventKindName(step->kind));
  if(graph.start==step->id) {ImGui::SameLine();ImGui::TextDisabled("%s",Tr("Start"));}
  auto field=[&](const char* label,std::string& value) {
    ImGui::TextUnformatted(Tr(label));
    ImGui::SetNextItemWidth(-1);
    ImGui::PushID(label);
    changed|=pad::InputText("##value",&value);
    ImGui::PopID();
  };
  auto number=[&](const char* label,int& value,int min,int max) {
    ImGui::TextUnformatted(Tr(label));
    ImGui::SetNextItemWidth(-1);
    ImGui::PushID(label);
    if(ImGui::InputInt("##number",&value)) {value=std::clamp(value,min,max);changed=true;}
    ImGui::PopID();
  };
  ImGui::PushID(step->id);
  if(step->kind==K::Dialogue) {
    ImGui::SeparatorText(Tr("Player message"));
    ImGui::BeginChild("##dialogue",{0,100*scale});
    changed|=pad::InputTextMultiline("##message",&step->text);
    ImGui::EndChild();
  }
  if(step->kind==K::SetFlag || step->kind==K::FlagBranch) {
    field("Mod flag",step->text);
    number("Value",step->value,0,1);
  }
  if(step->kind==K::Battle) {
    field("Battle name or ID",step->text);
    ImGui::TextWrapped("%s",Tr("A queued battle begins when this story function returns."));
  }
  if(step->kind==K::BattleResult) ImGui::TextWrapped("%s",Tr("Checks the most recent battle. Run this event after the battle ends."));
  if(step->kind==K::Reward) {
    number("Item ID",step->value,1,65535);
    number("Quantity",step->count,1,999);
  }
  ImGui::SeparatorText(Tr("Connections"));
  auto connect=[&](const char* label,int& target) {
    auto caption=[&](int id) {
      if(auto* other=graph.Find(id)) return std::string(EventKindName(other->kind))+"  #"+std::to_string(id);
      return std::string(Tr("End event"));
    };
    ImGui::TextUnformatted(Tr(label));
    ImGui::SetNextItemWidth(-1);
    ImGui::PushID(label);
    if(ImGui::BeginCombo("##destination",caption(target).c_str())) {
      if(ImGui::Selectable(Tr("End event"),target==0)) {changed|=target!=0;target=0;}
      for(const auto& other:graph.steps) if(graph.CanLink(step->id,other.id) &&
          ImGui::Selectable(caption(other.id).c_str(),target==other.id)) {changed|=target!=other.id;target=other.id;}
      ImGui::EndCombo();
    }
    ImGui::PopID();
  };
  connect(step->kind==K::Battle?"If battle could not start":step->kind==K::Reward?"All items given":
          step->kind==K::BattleResult?"Battle won":step->kind==K::FlagBranch?"Flag matches":"Next step",step->next);
  if(step->Branches()) connect(step->kind==K::Reward?"Items left over":step->kind==K::BattleResult?"No win":"Flag differs",step->alternate);
  if(graph.start!=step->id && ImGui::Button(Tr("Set as start"))) {graph.start=step->id;changed=true;}
  if(ImGui::Button(Tr("Remove step"))) {
    graph.Remove(step->id);
    s.eventSelection=graph.start;
    changed=true;
  }
  ImGui::PopID();
  return changed;
}

static void ReadEventDocument(studio::Studio& s,bool open) {
  s.eventGraph=studio::EventGraph::Read(s.code,s.entry,s.eventLines);
  s.eventSelection=s.eventGraph?s.eventGraph->start:0;
  s.eventCanvasActive=-1;
  s.eventSource=s.code;
  if(open) s.eventVisual=s.eventGraph && s.code!=studio::Example();
}

static void ChangeEventDocument(studio::Studio& s) {
  s.code=s.eventGraph->Source(s.entry,s.eventLines);
  s.eventSource=s.code;
  s.changed=true;
  s.ran=false;
  s.traceLine=0;
}

static bool EventCommand(studio::Studio& s,const std::string& verb,std::string args) {
  using namespace studio;
  if(!s.eventGraph) return false;
  auto& graph=*s.eventGraph;
  auto part=[&] {
    const auto comma=args.find(',');
    const auto word=args.substr(0,comma);
    args=comma==std::string::npos?std::string{}:args.substr(comma+1);
    return word;
  };
  auto integer=[](const std::string& word,int& n) {
    char extra=0;
    return !word.empty() && word.size()<=6 && std::sscanf(word.c_str(),"%d%c",&n,&extra)==1 && n>=0;
  };
  if(verb=="add") {
    static const char* kinds[]={"dialogue","flag","branch","battle","result","reward"};
    for(int i=0;i<int(std::size(kinds));++i) if(args==kinds[i]) {
      const int id=graph.Add(EventKind(i),s.eventSelection);
      if(!id) return false;
      s.eventSelection=id;s.eventVisual=s.eventInspector=true;
      ChangeEventDocument(s);
      return true;
    }
    return false;
  }
  if(verb=="entry") {s.entry=args;ChangeEventDocument(s);return true;}
  if(verb=="battle-result") {
    int result=0;
    if(!integer(args,result) || result>2) return false;
    s.eventBattleResult=result;
    s.ran=false;
    return true;
  }
  if(verb=="trace") {
    int row=0;
    if(!s.ran || !integer(args,row)) return false;
    const auto& lines=s.trials[s.scenario].lines;
    auto it=lines.find(size_t(row));
    if(it==lines.end()) return false;
    s.traceLine=it->second;
    return true;
  }
  int id=0;
  if(!integer(part(),id)) return false;
  auto* step=graph.Find(id);
  if(!step) return false;
  if(verb=="select") {s.eventSelection=id;s.eventInspector=s.eventVisual=true;return true;}
  if(verb=="start") graph.start=id;
  else if(verb=="text") step->text=args;
  else if(verb=="values") {
    int value=0,count=1;
    if(!integer(part(),value) || (!args.empty() && !integer(args,count))) return false;
    step->value=value;step->count=count;
  } else if(verb=="link") {
    const auto port=part();
    int target=0;
    if(!integer(args,target) || !graph.CanLink(id,target)) return false;
    if(port=="next") step->next=target;
    else if(port=="alternate" && step->Branches()) step->alternate=target;
    else return false;
  } else if(verb=="remove") {
    graph.Remove(id);
    s.eventSelection=graph.start;
  } else return false;
  ChangeEventDocument(s);
  return true;
}
