#include "../video/room_preview_posix.inc"
#include <cassert>
#include <cstdio>
#include <sys/wait.h>
#include <vector>

#ifdef PORT_TEST_MAC_HALVES
int port_test_mac_has_stack_reserve=0;
int port_test_mac_has_reserve=0;
#endif

using namespace room_preview;
constexpr size_t largeBytes=19*1024*1024+3, many=513, emitters=200003;

int main(int argc,char** argv) {
  if(argc==2) {
    Mapping child;
    assert(child.open(argv[1],false));
    Channel& link=*child.data;
    Scene scene{};
    Payload incoming,active;
    auto read=[&] {
      for(int i=0;i<5000;++i) {
        if(!link.writingScene.exchange(1)) {
          bool done=incoming.receive(link,scene,active);
          link.writingScene.store(0);
          if(done) return;
        }
        usleep(1000);
      }
      assert(false);
    };
    read();
    assert(link.motion.changes[4096].joint==42 && scene.objects[capacity-1].x==12.f);
    assert(scene.mapRevision==1 && active.map.size()==largeBytes);
    assert(active.map.back()==97 && active.anchors.back().z==35);
    assert(active.bank.size()==109 && active.bank.back()==71);
    assert(scene.effectCount==emitters && scene.replay==0);
    assert(scene.pieceCount==many && active.pieces.back().scale==1.5f);
    auto fx=active.effects.back();
    assert(fx.id==12 && fx.x==-22 && fx.y==4 && fx.z==6 && fx.turn==0);
    link.resolvedFloor.store(scene.floor);
    read();
    fx=active.effects.back();
    assert(scene.replay==1 && scene.effectCount==emitters && fx.id==12);
    assert(active.pieces.back().x==-18 && active.pieces.back().turn==90);
    assert(active.anchors.back().x==1 && active.map.back()==97 && active.bank.back()==71);
    assert(fx.x==22 && fx.y==8 && fx.z==-2 && fx.turn==90);
    constexpr unsigned w=2561,h=1921;
    std::vector<uint8_t> rgba(size_t(w)*h*4);
    PublishFrame(link,rgba.data(),1600,1200,3,1,0);
    assert(link.serial==1 && link.width==1600 && link.height==1200);
    assert(!link.writingImage.exchange(1));
    PublishFrame(link,rgba.data(),w,h,4,1,0);
    assert(link.serial==1 && link.writingImage.load());
    link.pixels[sizeof(link.pixels)-1]=77;
    link.writingImage.store(0);
    const uint8_t colour[]={232,119,33,128};
    std::memcpy(rgba.data()+rgba.size()-4,colour,4);
    PublishFrame(link,rgba.data(),w,h,42,4.f/3,2);
    return 0;
  }
  std::string name="Local\\RoomView_"+std::to_string(getpid());
  Mapping parent,other,probe;
  assert(!probe.open("bad/name",true));
  assert(parent.open(name,true));
  assert(!probe.open(name,true));
  assert(other.open(name+"0",true));
  parent.data->motion.changes[4096].joint=42;
  Scene scene{};
  Payload out;
  scene.objects[capacity-1].x=12.f;
  out.map.resize(largeBytes,97);
  out.bank.resize(109,71);
  scene.mapRevision=scene.bankRevision=1;
  scene.floor=4002;
  scene.pieceCount=many;
  out.pieces.resize(many);
  out.pieces.back()={1,2,35,90,1.5f};
  auto send=[&] {
    for(int i=0;i<5000;++i) {
      if(!parent.data->writingScene.exchange(1)) {
        bool done=out.send(*parent.data,scene);
        parent.data->writingScene.store(0);
        if(done) return;
      }
      usleep(1000);
    }
    assert(false);
  };
  out.effects.resize(emitters);
  scene.effectCount=emitters;
  out.effects.back()={12,-22,4,6,0};
  pid_t child=fork();
  assert(child>=0);
  if(!child) {
    execl(argv[0],argv[0],name.c_str(),static_cast<char*>(nullptr));
    _exit(2);
  }
  send();
  for(int i=0;i<5000 && parent.data->resolvedFloor.load()!=4002;++i) usleep(1000);
  assert(parent.data->resolvedFloor.load()==4002);
  out.effects.back()={12,22,8,-2,90};
  out.pieces.back().x=-18;
  ++scene.replay;
  send();
  int status=0;
  assert(waitpid(child,&status,0)==child && WIFEXITED(status) && WEXITSTATUS(status)==0);
  assert(!probe.open(name,false));
  assert(!parent.data->writingImage.exchange(1));
  const auto& frame=*parent.data;
  assert(frame.pixels[sizeof(frame.pixels)-1]==77);
  assert(frame.serial==2 && frame.width==1281 && frame.height==961);
  assert(frame.distance==42 && frame.aspect==4.f/3 && frame.missing==2);
  auto* pixel=frame.pixels+4*(frame.width*frame.height-1);
  assert(pixel[0]==232 && pixel[1]==119 && pixel[2]==33 && pixel[3]==128);
  assert(other.data->serial==0 && other.data->scene.effectCount==0 && other.data->scene.replay==0);
  parent.close();
  other.close();
  assert(!probe.open(name+"0",false));
  std::puts("Passed editor shared memory test including particle movement and replay");
}
