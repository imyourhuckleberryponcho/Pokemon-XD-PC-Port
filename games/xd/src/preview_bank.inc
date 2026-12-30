struct PreviewBank {
  void* handle=nullptr;
  void* storage=nullptr;
  engine::rooms::ParticleBankInfo info;
};
static std::vector<PreviewBank> previewBanks;
static uint32_t previewBankRevision=0;
static bool previewBankRetiring=false,previewBankReady=false;

static void release_preview_bank() {
  for(auto& b:previewBanks) {
    if(b.handle) GSparticleFree(b.handle);
    if(b.storage) GSmemFree(b.storage);
  }
  previewBanks.clear();
  previewBankRetiring=false;
}

static bool validate_preview_commands(const uint8_t* bytes, size_t size) {
  if (size < 20) return false;
  const uint32_t cmd = gc_rd32(bytes + 4);
  if ((cmd & 3) || uint64_t(cmd) + 12 > size) return false;
  return uint64_t(gc_rd32(bytes + cmd + 4)) + gc_rd32(bytes + cmd + 8) <= INT32_MAX;
}

static bool validate_preview_textures(const uint8_t* bytes, size_t size,
                                      const engine::rooms::ParticleBankInfo& info) {
  const uint32_t tex = gc_rd32(bytes + 8);
  if (uint64_t(tex)+4>size || gc_rd32(bytes + 16) > size || (tex & 3)) return false;
  const uint64_t groups = gc_rd32(bytes + tex);
  if (uint64_t(tex) + 4 + groups * 4 > size) return false;
  for (const auto& generator : info.generators)
    if (uint64_t(generator.texGroup) >= groups) return false;
  for (uint64_t i = 0; i < groups; ++i) {
    const uint32_t offset = gc_rd32(bytes + tex + 4 + i * 4);
    if (!offset) continue;
    const uint64_t group = uint64_t(tex) + offset;
    if ((offset & 3) || group + 24 > size) return false;
    const uint64_t images = gc_rd32(bytes + group);
    const uint32_t format = gc_rd32(bytes + group + 4);
    uint64_t entries = images;
    if (format >= 8 && format <= 10) {
      const unsigned palettes = unsigned(bytes[group + 20]) * 256 + bytes[group + 21];
      entries += (bytes[group + 23] & 1) ? 1 : (palettes ? palettes : images);
    }
    if (group + 24 + entries * 4 > size) return false;
    for (uint64_t j = 0; j < entries; ++j) {
      const uint32_t data = gc_rd32(bytes + group + 24 + j * 4);
      if (data && uint64_t(tex) + data >= size) return false;
    }
  }
  return true;
}

static void* load_preview_bank(PreviewBank& result,uint32_t revision,const uint8_t* bytes,size_t size) {
  auto& previewBank=result.handle;
  auto& previewBankBytes=result.storage;
  auto& previewBankInfo=result.info;
  std::string why;
  if (size > UINT32_MAX - 62 ||
      !validate_preview_commands(bytes, size) ||
      !engine::rooms::ParticleBankRead(bytes, size, previewBankInfo, why) ||
      !validate_preview_textures(bytes, size, previewBankInfo)) {
    std::fprintf(stderr, "[live effects] invalid particle bank revision %u%s%s\n",
                 revision, why.empty() ? "" : ": ", why.c_str());
    return nullptr;
  }

  const auto alignedSize = uint32_t((size + 62) & ~size_t(31));
  previewBankBytes = GSmemAllocAlign(alignedSize, 32);
  if (previewBankBytes) {
    std::memcpy(previewBankBytes, bytes, size);
    std::memset(static_cast<uint8_t*>(previewBankBytes) + size, 0, alignedSize - size);
    auto* copy=static_cast<uint8_t*>(previewBankBytes);
    for(const auto& g:previewBankInfo.generators) {
      if(g.dormantRate) {copy[g.dormantRate]=0xbf;copy[g.dormantRate+1]=0x80;}
      if(g.flashWait) copy[g.flashWait]=3;
    }
    previewBank = GSparticleLoad(previewBankBytes);
    if (!previewBank) {
      GSmemFree(previewBankBytes);
      previewBankBytes = nullptr;
    }
  }
  if (!previewBank)
    std::fprintf(stderr, "[live effects] could not load particle bank revision %u\n", revision);
  return previewBank;
}

static bool prepare_preview_banks(uint32_t revision,const std::vector<uint8_t>& data) {
  if(previewBankRetiring) return false;
  if(previewBankRevision==revision) return previewBankReady;
  if(!previewBanks.empty()) {
    for(auto& b:previewBanks) if(b.handle) GSparticleDestroyAllGenerators(b.handle,true);
    previewBankRetiring=true;
    if(!GSthreadCreate(1,floorGetCurrentGroupID(),0x10000,1,1,
                       reinterpret_cast<void*>(&release_preview_bank))) previewBankRetiring=false;
    return false;
  }
  previewBankRevision=revision;
  previewBankReady=false;
  for(size_t pos=0;pos<data.size();) {
    if(data.size()-pos<4) return false;
    uint32_t size;
    std::memcpy(&size,data.data()+pos,4);pos+=4;
    if(size>data.size()-pos || !load_preview_bank(previewBanks.emplace_back(),revision,data.data()+pos,size))
      return false;
    pos+=size;
  }
  previewBankReady=!previewBanks.empty();
  return previewBankReady;
}
