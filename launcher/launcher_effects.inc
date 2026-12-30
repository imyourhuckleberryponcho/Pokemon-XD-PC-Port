namespace {
void ReadEmitters(const std::string& room,const std::string& file,const Bytes& b,std::vector<Emitter>& effects) {
  using namespace engine::rooms;
  ParticleBankInfo bank;std::string why;
  if(!SourceName(room) || (!file.empty() && !SourceName(file)) ||
     !ParticleBankRead(b.data(),b.size(),bank,why)) return;
  auto u32=[&](size_t p)->uint32_t {
    if(p>b.size() || b.size()-p<4) return 0;
    return uint32_t(b[p])<<24 | uint32_t(b[p+1])<<16 | uint32_t(b[p+2])<<8 | b[p+3];
  };
  size_t cmd=u32(4),tex=u32(8);
  for(auto& gen:bank.generators) {
    if(gen.id<0 || gen.id>65535 || effects.size()>=4096) continue;
    size_t p=cmd+u32(cmd+12+4*(gen.id-u32(cmd+4)));
    auto value=[&](size_t offset) {
      float v=std::bit_cast<float>(u32(p+offset));
      return std::isfinite(v)?std::clamp(v,-1000.f,1000.f):0.f;
    };
    Emitter e;
    e.effect.bank=room;e.effect.file=file;e.effect.id=gen.id;e.effect.loop=!gen.genLife;
    e.life=gen.life;e.duration=gen.genLife;
    e.gravity=value(12);e.friction=value(16);
    e.vx=value(20);e.vy=value(24);e.vz=value(28);
    e.radius=value(32);e.angle=value(36);e.rate=value(40);e.size=value(44);
    size_t cursor=p+60;
    auto byte=[&](){return cursor<b.size()?int(b[cursor++]):255;};
    auto number=[&](){auto offset=cursor-p;cursor+=4;return value(offset);};
    auto time=[&](){int t=byte();return t<128?t:((t&127)<<8)+byte();};
    for(int step=0;step<24 && cursor<b.size();++step) {
      int op=byte();
      if(op==0x40) e.first=byte();
      else if(op==0xbc) {e.first=byte();byte();}
      else if(op==0xf0) {
        int id=byte()<<8;id+=byte();byte();
        size_t refs=u32(16);
        if(refs) {
          if(refs+size_t(id)*4+4>b.size()) break;
          id=int(u32(refs+size_t(id)*4));
        }
        if(id!=gen.id && bank.Find(id) && e.children.size()<8) e.children.push_back(id);
      } else if(op==0xed) {number();number();byte();}
      else if(op==0xf3) {byte();number();number();time();}
      else if(op==0xb6) {time();number();}
      else if(op==0xbd) {
        float speed=number();speed+=.5f*number();
        float len=std::hypot(e.vx,e.vy,e.vz);
        if(len>.00001f) {e.vx*=speed/len;e.vy*=speed/len;e.vz*=speed/len;}
      }
      else if(op==0xad) continue;
      else if(op>=0x88 && op<0x90) {
        for(int j=0;j<3;++j) if(op&(1<<j)) e.offset[j]=number();
      } else if(op==0x97) {
        e.vx=number();e.vy=number();e.vz=number();
      } else if(op==0xa8) {
        for(auto& v:e.scatter) v=number();
      } else if(op==0xa9) e.angle=number();
      else if(op==0xa2) e.gravity=number();
      else if(op==0xa3) e.friction=number();
      else if(op==0xa0 || op==0xac) {
        e.ramp=time();e.target=number();
        if(op==0xac) e.target+=.5f*number();
        if(!e.ramp) e.size=e.target;
      } else if(op==0xcf || op==0xdf) {
        int duration=time();
        for(int j=0;j<4;j++) {
          int color=byte();
          if(op==0xcf && !duration && j<3) e.tint[j]=color;
          if(op==0xcf && j==3 && color) e.alpha=color/255.f;
        }
      } else break;
    }
    size_t group=tex+u32(tex+4+4*gen.texGroup);
    if(uint32_t(gen.texGroup)<u32(tex) && group>tex && group<b.size()) {
      engine::hdtex::DiscTexture t;
      uint32_t n=u32(group);
      t.format=u32(group+4);t.tlutFormat=u32(group+8);
      t.width=u32(group+12);t.height=u32(group+16);
      if(n && n<=1024 && t.width && t.height && t.width<=512 && t.height<=512) {
        for(unsigned j=0;j<std::min(n,16u);++j) {
          size_t offset=tex+u32(group+24+j*4);
          if(offset<=tex || offset>=b.size()) continue;
          size_t bytes=size_t((t.width+7)&~7u)*((t.height+7)&~7u)*4;
          t.level0.assign(b.begin()+offset,b.begin()+std::min(b.size(),offset+bytes));
          if(t.format>=8 && t.format<=10) {
            size_t pal=tex+u32(group+24+4*n);
            if(pal<=tex || pal>=b.size()) continue;
            t.tlut.assign(b.begin()+pal,b.begin()+std::min(b.size(),pal+32768));
          }
          pbr::Rgba im(t.width,t.height);
          if(engine::hdtex::DecodeRgba(t,im.px)) {
            if(im.w>64 || im.h>64) im=pbr::gx_resize(im,64,64);
            e.frames.push_back(std::move(im));
          }
        }
      }
    }
    std::string label=file.empty()?room:file;
    if(room=="M2_out") label="Rising steam";
    if(room.starts_with("M1_out")) label="Fountain spray";
    if(room.starts_with("D1_labo") && !e.duration) label="Lab glitter";
    if(room.starts_with("D2_magma") || room.starts_with("D2_cloud") || room=="D2_crater_colo") {
      label=gen.texGroup==0?"Volcanic smoke":"Volcanic embers";
    }
    if(file.starts_with("roomsmoke")) label="Smoke puff";
    if(file=="bike_effect") label="Bike trail";
    if(file.find("exp")!=std::string::npos) label="Explosion";
    if(file=="M2_cave") label="Cave particles";
    if(file=="M3_shrine_1F_particle" || file=="RELIVE") label="Shrine particles";
    if(file=="poke_exchange_gpt") label="Exchange particles";
    if(file=="M3_pati") label="Outdoor mist";
    if(file=="ending_seinaru") label="Closing scene particles";
    e.title=label+" #"+std::to_string(gen.id);
    effects.push_back(std::move(e));
  }
}
}
const Emitter* AssetLibrary::FindEffect(const Effect& e) const {
  for(auto& fx:emitters) if(fx.Matches(e)) return &fx;
  return nullptr;
}
namespace {
float Noise(uint32_t x) {
  x^=x>>16;x*=0x7feb352d;x^=x>>15;x*=0x846ca68b;x^=x>>16;
  return float(x&65535)/65535.f;
}
void PaintEmitter(icon::Image& target,const View& view,const std::vector<float>& depth,
                  const Emitter& fx,const Effect& e,float seconds,unsigned seed,int& budget) {
  int w=target.width,h=target.height;
  float life=std::clamp(float(fx.life),6.f,300.f);
  float rate=std::clamp(std::abs(fx.rate)*(fx.rate>0?.5f:1.f),.02f,10.f);
  int count=std::clamp(int(std::ceil(life*rate)),2,64);
  float clock=std::max(0.f,seconds)*60;
  if(fx.duration) clock=std::fmod(clock,life+std::min(180,fx.duration)+12);
  float turn=e.turn*.01745329252f,s=std::sin(turn),c=std::cos(turn);
  for(int j=count-1;j>=0 && budget>0;--j) {
    float t=fx.duration?clock-j*std::min(180.f,float(fx.duration))/count:std::fmod(clock+life*j/count,life);
    if(t<0 || t>=life) continue;
    float u=t/life;
    unsigned k=seed*397+j*97+fx.effect.id*71;
    float a=6.2831853f*Noise(k+1),r=std::sqrt(Noise(k+2));
    float f=fx.friction>0 && fx.friction<1?fx.friction:1;
    float travel=f<1?(1-std::pow(f,t))/(1-f):t;
    float speed=std::hypot(fx.vx,fx.vy,fx.vz);
    float spread=r*(std::abs(fx.radius)+travel*speed*std::abs(std::sin(fx.angle)));
    float x=std::cos(a)*spread+fx.vx*travel,z=std::sin(a)*spread+fx.vz*travel;
    float y=fx.vy*travel*(.8f+.4f*Noise(k+3))-.5f*fx.gravity*t*t;
    x+=fx.offset[0]+fx.scatter[0]*(2*Noise(k+4)-1);
    y+=fx.offset[1]+fx.scatter[1]*(2*Noise(k+5)-1);
    z+=fx.offset[2]+fx.scatter[2]*(2*Noise(k+6)-1);
    Point p=view.project({e.at[0]+x*c+z*s,e.at[1]+y,e.at[2]+z*c-x*s});
    float scale=w/view.span;
    float cx=p.x*w/View::width,cy=h*.5f+(p.y-View::height*.5f)*w/View::width;
    float width=fx.ramp?std::lerp(fx.size,fx.target,std::min(1.f,t/fx.ramp)):fx.size;
    float size=std::clamp(std::abs(width)*scale*(.55f+.6f*u),2.f,w*.32f);
    if(!(cx>=-size && cx<w+size && cy>=-size && cy<h+size)) continue;
    auto* im=fx.frames.empty()?nullptr:&fx.frames[(fx.first+size_t(u*fx.frames.size()))%fx.frames.size()];
    float alpha=fx.alpha*std::min({u*8,1.f,(1-u)*3});
    for(int iy=std::max(0,int(cy-size));iy<std::min(h,int(cy+size+1));++iy)
      for(int ix=std::max(0,int(cx-size));ix<std::min(w,int(cx+size+1));++ix) {
        if(--budget<=0) return;
        int index=iy*w+ix;
        if(!depth.empty() && p.z<depth[index]-.05f) continue;
        float dx=(ix-cx)/size,dy=(iy-cy)/size;
        if(std::abs(dx)>=1 || std::abs(dy)>=1) continue;
        auto* dst=&target.rgba[index*4];
        const uint8_t* src=nullptr;
        if(im) {
          int tx=std::min(im->w-1,int((dx+1)*.5f*im->w)),ty=std::min(im->h-1,int((dy+1)*.5f*im->h));
          src=&im->px[4*(ty*im->w+tx)];
        }
        float opacity=alpha*(src?src[3]/255.f:std::max(0.f,1-dx*dx-dy*dy));
        for(int ch=0;ch<3;++ch) {
          float color=fx.tint[ch]*(src?src[ch]/255.f:1.f);
          dst[ch]=uint8_t(std::clamp(dst[ch]+opacity*(color-dst[ch]),0.f,255.f));
        }
      }
  }
}
}

static float Reach(const Emitter& fx) {
  float age=.45f*std::clamp(float(fx.life),6.f,300.f);
  float distance=std::hypot(fx.vx,fx.vy,fx.vz)*age;
  return std::abs(fx.radius)+distance+std::max(std::abs(fx.size),std::abs(fx.target))+
         std::hypot(fx.scatter[0],fx.scatter[1],fx.scatter[2]);
}
icon::Image AssetLibrary::Swatch(const Emitter& fx,float seconds) const {
  icon::Image frame{320,200,Bytes(320*200*4,255)};
  for(size_t i=0;i<frame.rgba.size();i+=4) {
    frame.rgba[i]=49;frame.rgba[i+1]=57;frame.rgba[i+2]=68;
  }
  float age=.4f*std::clamp(float(fx.life),6.f,300.f);
  float reach=Reach(fx);
  auto key=fx.effect;
  for(int id:fx.children) {
    key.id=id;
    if(auto child=FindEffect(key)) reach=std::max(reach,Reach(*child));
  }
  View camera{{fx.vx*age+fx.offset[0],fx.vy*age+fx.offset[1],fx.vz*age+fx.offset[2]},-20,18,std::clamp(2.8f*reach,8.f,1800.f)};
  Animate(frame,camera,{},{fx.effect},seconds);
  return frame;
}
void AssetLibrary::Animate(icon::Image& frame,const View& view,const std::vector<float>& depth,
                           const std::vector<Effect>& placed,float seconds) const {
  if(frame.Empty() || (!depth.empty() && depth.size()!=frame.rgba.size()/4)) return;
  for(size_t i=0;i<placed.size();++i) if(auto fx=FindEffect(placed[i])) {
    int budget=std::max(16000,3000000/int(placed.size()));
    if(fx->children.empty()) PaintEmitter(frame,view,depth,*fx,placed[i],seconds,unsigned(i+1),budget);
    else {
      auto child=placed[i];
      for(int id:fx->children) {
        child.id=id;
        int share=budget/int(fx->children.size());
        if(auto layer=FindEffect(child)) PaintEmitter(frame,view,depth,*layer,child,seconds,unsigned(i+1),share);
      }
    }
  }
}
