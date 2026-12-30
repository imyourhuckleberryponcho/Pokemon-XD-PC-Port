#include <map>
#include <thread>
#include <algorithm>
#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include "../../platform/video/room_preview_win.inc"
#elif !defined(__ANDROID__)
#include "../../platform/video/room_preview_posix.inc"
#endif

static int ParticleFixtures(const char* disc) {
  AssetLibrary lib;lib.disc=disc;
  lib.Scan();
  std::map<std::pair<std::string,std::string>,int> banks;
  std::ofstream list("effects.tsv");
  list<<"trial\tbank\tfile\tid\ttitle\tduration\tlife\trate\tsize\tradius\n";
  for(auto& fx:lib.emitters) {
    auto& e=fx.effect;
    auto [it,first]=banks.emplace(std::make_pair(e.bank,e.file),int(banks.size()));
    auto dir=std::to_string(it->second);
    if(first) {
      Design d;d.Start();CHECK(d.Choose(fx))
      d.Click({0,0});
      CHECK(d.Build(disc) && d.Save(Path(dir)/"mods",true,true))
      std::ofstream(Path(dir)/"mods.ini")<<"[profile default]\nnew_room = on\n";
      std::ofstream(Path(dir)/"settings.ini")<<"format = 1\npreset = original\n";
    }
    list<<dir<<'\t'<<e.bank<<'\t'<<e.file<<'\t'<<e.id<<'\t'<<fx.title<<'\t'
        <<fx.duration<<'\t'<<fx.life<<'\t'<<fx.rate<<'\t'<<fx.size<<'\t'<<fx.radius<<'\n';
  }
  CHECK(list && !lib.emitters.empty())
  return 0;
}

static int ParticleProbe(const char* name,bool slow) {
  using namespace room_preview;
  using Clock=std::chrono::steady_clock;
  Mapping owner;
  CHECK(owner.open(name,true))
  auto& link=*owner.data;
  Scene view{};
  view.floor=4002;view.slowMotion=slow;
  auto send=[&](int id,float height) {
    ++view.replay;
    view.effectCount=id<0?0:1;
    Payload packet;
    if(id>=0) packet.effects.push_back({id,0,height,0,0});
    auto until=Clock::now()+std::chrono::seconds(5);
    while(link.writingScene.exchange(1)) {
      if(Clock::now()>until) return false;
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    bool sent=packet.send(link,view);
    link.writingScene.store(0);
    return sent;
  };
  uint32_t serial=0,w=0,h=0,errors=0;
  std::vector<uint8_t> pixels,blank,best,previous;
  auto readFrame=[&]() {
    auto until=Clock::now()+std::chrono::seconds(serial?15:240);
    while(Clock::now()<until) {
      if(!link.writingImage.exchange(1)) {
        if(serial!=link.serial) {
          serial=link.serial;w=link.width;h=link.height;
          errors=link.missing;
          size_t bytes=size_t(w)*h*4;
          if(!bytes || bytes>sizeof(link.pixels)) {link.writingImage.store(0);return false;}
          pixels.assign(link.pixels,link.pixels+bytes);
          link.writingImage.store(0);
          for(size_t i=3;i<bytes;i+=4) pixels[i]=255;
          return true;
        }
        link.writingImage.store(0);
      }
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return false;
  };
  auto delta=[&](const std::vector<uint8_t>& ref,int threshold=6) {
    unsigned count=0;
    for(size_t i=0;i<pixels.size();i+=4)
      if(std::abs(int(pixels[i])-ref[i])>=threshold || std::abs(int(pixels[i+1])-ref[i+1])>=threshold ||
         std::abs(int(pixels[i+2])-ref[i+2])>=threshold) ++count;
    return count;
  };
  view.yaw=-18;view.tilt=38;view.span=110;view.center[1]=12;
  CHECK(send(-1,0))
  std::cout<<"ready"<<std::endl;
  int id,frames,index;
  float height;
  while(std::cin>>index>>id>>frames>>view.span>>view.tilt>>height>>view.center[1]) {
    CHECK(send(-1,0))
    for(int i=0;i<8;++i) CHECK(readFrame())
    CHECK(link.resolvedFloor.load()==4002)
    blank=pixels;
    auto width=w,rows=h;
    auto stem=std::to_string(index);
    CHECK(engine::hdtex::WritePngRgba(stem+"-off.png",w,h,blank.data()))
    CHECK(readFrame() && w==width && h==rows)
    unsigned noise=delta(blank);
    CHECK(send(id,height))
    unsigned peak=0,motion=0,visible=0,missingCount=0,peakFrame=0;
    best=blank;
    for(int f=0;f<frames;++f) {
      CHECK(readFrame() && w==width && h==rows)
      unsigned change=delta(blank);
      if(change>peak) {peak=change;best=pixels;peakFrame=f;}
      if(change>noise) ++visible;
      if(f && change>noise && delta(previous,1)>noise) ++motion;
      if(errors) ++missingCount;
      previous=pixels;
    }
    CHECK(engine::hdtex::WritePngRgba(stem+"-on.png",w,h,best.data()))
    CHECK(send(-1,0))
    for(int i=0;i<30;++i) {
      CHECK(readFrame() && w==width && h==rows)
      if(i>=6 && !delta(blank)) break;
    }
    std::cout<<index<<' '<<id<<' '<<frames<<' '<<noise<<' '<<peak<<' '<<peakFrame<<' '
             <<visible<<' '<<motion<<' '<<missingCount<<' '<<delta(blank)<<std::endl;
  }
  return 0;
}
