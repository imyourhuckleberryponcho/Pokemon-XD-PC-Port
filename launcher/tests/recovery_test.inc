static int DraftRecoveryTest(const Path& root) {
  namespace fs=std::filesystem;
  const auto settings=root/"settings",mods=root/"mods";
  Design draft,restored;
  CHECK(!Design::HasDraft(settings))
  draft.Start();
  draft.room.name="an unfinished \"room\"";
  draft.Mode(Design::Floor);
  draft.Click({-30,24});
  draft.Click({30,24});
  const std::string prop="parts/imported.glb";
  const std::string unused="parts/unused.png";
  draft.parts[prop]={0,1,2,3,255};
  draft.parts[unused]={4,5,6};
  draft.room.pieces.emplace_back().gltf=prop;
  CHECK(draft.BackupDraft(settings) && Design::HasDraft(settings))
  CHECK(restored.Recover(settings,mods))
  CHECK(restored.active && restored.changed && restored.tool==Design::Floor)
  CHECK(restored.room.name==draft.room.name && restored.stroke==draft.stroke)
  CHECK(restored.room.pieces.front().gltf==prop && restored.parts==draft.parts)
  CHECK(!restored.file.existed && !fs::exists(mods))
  draft.parts.erase(prop);
  CHECK(!draft.BackupDraft(settings) && restored.Recover(settings,mods))
  draft.parts=restored.parts;

  draft.room.name="room_to_edit";
  draft.Mode(Design::Select);
  draft.rebuild=false;
  CHECK(draft.Save(mods))
  CHECK(draft.BackupDraft(settings) && restored.Recover(settings,mods))
  CHECK(restored.file.existed && restored.file.path==draft.file.path && restored.file.original==draft.file.original)

  const auto existing=draft.file.path;
  std::ofstream(existing,std::ios::binary|std::ios::app)<<" ";
  CHECK(restored.Recover(settings,mods))
  CHECK(!restored.file.existed && restored.room.name=="room_to_edit_recovered")
  restored.rebuild=false;
  CHECK(restored.Save(mods))
  std::ifstream source(existing,std::ios::binary);
  std::string original((std::istreambuf_iterator<char>(source)),{});
  CHECK(original==draft.file.original+" ")
  source.close();

  const auto backup=settings/"room_builder_draft.bin";
  fs::resize_file(backup,fs::file_size(backup)-1);
  const auto name=restored.room.name;
  CHECK(!restored.Recover(settings,mods) && restored.room.name==name)
  Design::DiscardDraft(settings);
  CHECK(!Design::HasDraft(settings) && !restored.Recover(settings,mods))
  return 0;
}
