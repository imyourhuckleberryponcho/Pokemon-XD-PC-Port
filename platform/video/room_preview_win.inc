#include "room_preview.h"
#include <new>
namespace room_preview {
bool Mapping::open(const std::string& name,bool create) {
  close();
  if(name.rfind("Local\\RoomView_",0)!=0) return false;
  HANDLE h=create?CreateFileMappingA(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,sizeof(Channel),name.c_str())
                 :OpenFileMappingA(FILE_MAP_ALL_ACCESS,FALSE,name.c_str());
  if(!h) return false;
  if(create && GetLastError()==ERROR_ALREADY_EXISTS) {CloseHandle(h);return false;}
  handle=h;
  data=static_cast<Channel*>(MapViewOfFile(h,FILE_MAP_ALL_ACCESS,0,0,sizeof(Channel)));
  if(!data) {close();return false;}
  if(create) new(data) Channel;
  return true;
}
void Mapping::close() {
  if(data) UnmapViewOfFile(data);
  if(handle) CloseHandle(handle);
  data=nullptr;handle=nullptr;
}
}
