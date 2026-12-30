#pragma once
#include "launcher_studio.h"
#include <cmath>
#include <optional>

namespace launcher::studio {
struct PlanCamera {
  View view;
  float distance=0,aspect=1.25f;
  std::optional<XY> Screen(Point p) const {
    auto q=view.project(p);
    if(distance>0 && q.z>=distance-.01f) return {};
    float factor=distance>0?distance/(distance-q.z):1.f;
    return XY{.5f+(q.x-View::width*.5f)*factor/View::width,
              .5f+(q.y-View::height*.5f)*factor*aspect/View::width};
  }
  std::optional<XY> Floor(float u,float v,float height=0) const {
    float x=u*View::width,y=View::height*.5f+(v-.5f)*View::width/aspect;
    auto near=view.unproject(x,y,0);
    auto eye=distance>0?view.unproject(View::width*.5f,View::height*.5f,distance):
                        view.unproject(x,y,view.span);
    if(eye.y-near.y<.001f || (distance>0 && eye.y<=height)) return {};
    float ratio=(height-near.y)/(eye.y-near.y);
    float px=near.x+(eye.x-near.x)*ratio,pz=near.z+(eye.z-near.z)*ratio;
    if(!std::isfinite(px) || !std::isfinite(pz) || std::abs(px)>10000 || std::abs(pz)>10000) return {};
    return XY{px,pz};
  }
};
}
