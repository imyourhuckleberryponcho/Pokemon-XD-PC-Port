struct Payload {
  std::vector<Effect> effects;
  std::vector<PieceTransform> pieces,anchors;
  std::vector<uint8_t> map,bank;
  uint64_t offset=0;

  static void slice(uint8_t* chunk,uint64_t begin,size_t count,uint64_t start,
                    void* data,size_t bytes,bool send) {
    auto left=std::max(begin,start),right=std::min(begin+count,start+bytes);
    if(left>=right) return;
    auto* ptr=static_cast<uint8_t*>(data)+(left-start);
    if(send) std::memcpy(chunk+(left-begin),ptr,size_t(right-left));
    else std::memcpy(ptr,chunk+(left-begin),size_t(right-left));
  }

  bool send(Channel& link,const Scene& scene) {
    if(link.pending || scene.effectCount!=effects.size() || scene.pieceCount!=pieces.size()) return false;
    link.scene=scene;
    link.mapSize=uint32_t(map.size());
    link.bankSize=uint32_t(bank.size());
    link.offset=offset;
    auto bytes=pieces.size()*sizeof(PieceTransform);
    auto effectBytes=effects.size()*sizeof(Effect);
    auto total=uint64_t(bytes)+map.size()+bank.size()+effectBytes;
    link.chunkSize=uint32_t(std::min<uint64_t>(sizeof(link.chunk),total-offset));
    slice(link.chunk,offset,link.chunkSize,0,pieces.data(),bytes,true);
    slice(link.chunk,offset,link.chunkSize,bytes,map.data(),map.size(),true);
    slice(link.chunk,offset,link.chunkSize,bytes+map.size(),bank.data(),bank.size(),true);
    slice(link.chunk,offset,link.chunkSize,total-effectBytes,effects.data(),effectBytes,true);
    link.pending=true;
    offset+=link.chunkSize;
    if(offset<total) return false;
    offset=0;
    map.clear();bank.clear();
    return true;
  }

  bool receive(Channel& link,Scene& scene,Payload& active) {
    if(!link.pending) return false;
    link.pending=false;
    auto bytes=uint64_t(link.scene.pieceCount)*sizeof(PieceTransform);
    auto effectBytes=uint64_t(link.scene.effectCount)*sizeof(Effect);
    auto total=bytes+link.mapSize+link.bankSize+effectBytes;
    if(link.offset!=offset || offset>total || total>SIZE_MAX ||
       link.chunkSize!=std::min<uint64_t>(sizeof(link.chunk),total-offset)) {
      offset=0;link.staticGeometry.store(1);return false;
    }
    if(!offset) {
      effects.resize(link.scene.effectCount);
      pieces.resize(link.scene.pieceCount);
      map.resize(link.mapSize);bank.resize(link.bankSize);
    } else if(effects.size()!=link.scene.effectCount || pieces.size()!=link.scene.pieceCount || map.size()!=link.mapSize || bank.size()!=link.bankSize) {
      offset=0;link.staticGeometry.store(1);return false;
    }
    slice(link.chunk,offset,link.chunkSize,0,pieces.data(),size_t(bytes),false);
    slice(link.chunk,offset,link.chunkSize,bytes,map.data(),map.size(),false);
    slice(link.chunk,offset,link.chunkSize,bytes+map.size(),bank.data(),bank.size(),false);
    slice(link.chunk,offset,link.chunkSize,total-effectBytes,effects.data(),size_t(effectBytes),false);
    offset+=link.chunkSize;
    if(offset<total) return false;
    offset=0;
    scene=link.scene;
    active.effects.swap(effects);
    active.pieces.swap(pieces);
    if(!map.empty()) {
      active.map.swap(map);
      active.anchors=active.pieces;
    }
    if(!bank.empty()) active.bank.swap(bank);
    return true;
  }
};
