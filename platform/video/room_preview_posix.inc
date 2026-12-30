#include "room_preview.h"
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <new>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

namespace room_preview {
inline void PublishFrame(Channel& out,const uint8_t* pixels,uint32_t w,uint32_t h,
                         float distance,float aspect,uint32_t missing) {
  if(!pixels || !w || !h || out.writingImage.exchange(1)) return;
  uint32_t step=1;
  for(;;++step) {
    out.width=1+(w-1)/step;
    out.height=1+(h-1)/step;
    if(out.width<=4096 && out.height<=4096 &&
       size_t(out.width)*out.height<=sizeof(out.pixels)/4) break;
  }
  if(step==1) std::memcpy(out.pixels,pixels,size_t(w)*h*4);
  else for(uint32_t y=0;y<out.height;++y) {
    auto* src=pixels+size_t(y)*step*w*4;
    auto* dst=out.pixels+size_t(y)*out.width*4;
    for(uint32_t x=0;x<out.width;++x) std::memcpy(dst+x*4,src+size_t(x)*step*4,4);
  }
  out.distance=distance;out.aspect=aspect;out.missing=missing;
  if(!out.serial) std::fprintf(stderr,"[live room frame] %ux%u -> %ux%u\n",w,h,out.width,out.height);
  ++out.serial;
  out.writingImage.store(0);
}

bool Mapping::open(const std::string& name,bool create) {
  close();
  constexpr char prefix[]="Local\\RoomView_";
  if(name.rfind(prefix,0)!=0) return false;
  auto token=name.substr(sizeof(prefix)-1);
  if(token.empty() || token.size()>20 || token.find_first_not_of("0123456789")!=std::string::npos) return false;
  auto path="/xdview_"+token;
  int fd=shm_open(path.c_str(),O_RDWR|(create?O_CREAT|O_EXCL:0),0600);
  if(fd<0) return false;
  struct stat info{};
  void* p=MAP_FAILED;
  if((!create || ftruncate(fd,sizeof(Channel))==0) && fstat(fd,&info)==0 &&
     info.st_uid==geteuid() && info.st_size>=static_cast<off_t>(sizeof(Channel))) {
    p=mmap(nullptr,sizeof(Channel),PROT_READ|PROT_WRITE,MAP_SHARED,fd,0);
  }
  ::close(fd);
  if(p==MAP_FAILED) {
    if(create) shm_unlink(path.c_str());
    return false;
  }
  data=static_cast<Channel*>(p);
  if(create) {
    ownedName=path;
    new(data) Channel;
  } else {
    shm_unlink(path.c_str());
  }
  return true;
}

void Mapping::close() {
  if(data) munmap(data,sizeof(Channel));
  data=nullptr;
  if(!ownedName.empty()) {
    shm_unlink(ownedName.c_str());
    ownedName.clear();
  }
}
}
