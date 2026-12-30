#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
#include <string>
#include <map>
#include <tuple>

namespace xd::storytrack {
struct Vec { float x=0,y=0,z=0; };
inline Vec operator-(Vec a,Vec b) {return {a.x-b.x,a.y-b.y,a.z-b.z};}
inline Vec operator+(Vec a,Vec b) {return {a.x+b.x,a.y+b.y,a.z+b.z};}
inline Vec operator*(Vec a,float b) {return {a.x*b,a.y*b,a.z*b};}
inline float Dot(Vec a,Vec b) {return a.x*b.x+a.y*b.y+a.z*b.z;}
inline Vec Cross(Vec a,Vec b) {return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline bool Unit(Vec& v) {
  float n=Dot(v,v);
  if(!(n>1e-8f) || !std::isfinite(n)) return false;
  v=v*(1.f/std::sqrt(n));return true;
}
struct Key { int tick=0; Vec pos,target; bool ease=false; int clip=-1; };
using Track=std::vector<Key>;
inline Key Sample(const Track& t,int tick) {
  auto after=std::upper_bound(t.begin(),t.end(),tick,[](int n,const Key& k){return n<k.tick;});
  if(after==t.begin()) return t.front();
  Key k=*(after-1);
  if(after==t.end()) return k;
  float f=float(tick-k.tick)/(after->tick-k.tick);
  if(after->ease) f=f*f*(3-2*f);
  k.pos=k.pos+(after->pos-k.pos)*f;
  k.target=k.target+(after->target-k.target)*f;
  return k;
}
inline bool Matrix(const Key& k,float out[3][4]) {
  Vec z=k.pos-k.target;
  if(!Unit(z)) return false;
  Vec x=Cross({0,1,0},z);
  if(!Unit(x)) return false;
  Vec axes[]={x,Cross(z,x),z};
  for(int i=0;i<3;i++) {
    Vec a=axes[i];
    out[i][0]=a.x;out[i][1]=a.y;out[i][2]=a.z;out[i][3]=-Dot(a,k.pos);
  }
  return true;
}
inline bool Valid(const Track& t,bool camera) {
  if(t.empty()) return true;
  if(t.size()>64 || t.front().tick!=0 || t.back().tick>3600) return false;
  int prev=-1;
  for(auto& k:t) {
    if(k.tick<=prev) return false;
    prev=k.tick;
  }
  if(camera) {
    float m[3][4];
    for(int i=0;i<=prev;++i) if(!Matrix(Sample(t,i),m)) return false;
  }
  return true;
}
struct Shot {bool active=false; int floor=-1; float view[3][4]{};};
struct Person {unsigned group,id;};
inline std::map<std::tuple<std::string,unsigned,std::string>,Person> people;
inline Shot shot;
inline unsigned roomSerial=0;
inline bool running=false, acquiredBlock=false;
inline int activeFloor=-1;
inline void Cancel(){
  ++roomSerial;
  shot={};running=false;acquiredBlock=false;activeFloor=-1;
}
}
