namespace {
struct SpeciesAsset {
  const char* label;
  const char* field;
  const char* path;
};
constexpr SpeciesAsset kSpeciesAssets[] = {
    {"Box and party icon", "icon", "textures/icons/species.png"},
    {"Summary portrait", "face", "textures/faces/species.png"},
    {"Battle cry", "cry", "sounds/species.wav"},
};

constexpr const char* kSpeciesTypes[] = {
    "Normal", "Fighting", "Flying", "Poison", "Ground", "Rock", "Bug", "Ghost", "Steel",
    "", "Fire", "Water", "Grass", "Electric", "Psychic", "Ice", "Dragon", "Dark",
};

constexpr const char* kSpeciesStatLabels[] = {"HP", "Attack", "Defense", "Special Attack", "Special Defense", "Speed"};
constexpr const char* kSpeciesStatFields[] = {"maxHp", "phyAtk", "phyDef", "speAtk", "speDef", "nimbleness"};
constexpr const char* kSpeciesEvolutionLabels[] = {"Level up", "Friendship", "Use a stone", "Trade"};
constexpr int kSpeciesEvolutionMethods[] = {4, 1, 7, 5};

std::string SpeciesSlug(const std::string& name) {
  std::string id = "pokemon";
  bool separator = true;
  for (char c : Lower(name)) {
    if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) {
      if (separator) id += '-';
      id += c;
      separator = false;
    } else {
      separator = true;
    }
    if (id.size() >= 48) break;
  }
  return id == "pokemon" ? std::string{} : id;
}

int SpeciesChoice(const std::vector<std::pair<int, std::string>>& choices, const std::string& key) {
  const std::string folded = Lower(key);
  for (const auto& [id, label] : choices)
    if (folded == Lower(label) || key == "#" + std::to_string(id)) return id;
  return -1;
}

void SpeciesChoiceCombo(const char* label, const std::vector<std::pair<int, std::string>>& choices,
                        std::string& key, bool optional = false) {
  int selected = SpeciesChoice(choices, key);
  const char* preview = key.empty() || key == "#0" ? Tr(optional ? "None" : "Choose...") : key.c_str();
  for (const auto& [id, name] : choices)
    if (selected == id) { preview = name.c_str(); break; }
  ImGui::SetNextItemWidth(std::min(270.f, ImGui::GetContentRegionAvail().x * .66f));
  if (!ImGui::BeginCombo(label, preview)) return;
  static std::string search;
  if (ImGui::IsWindowAppearing()) search.clear();
  ImGui::SetNextItemWidth(-1);
  ImGui::InputTextWithHint("##filter", Tr("Search"), &search);
  if (optional && ImGui::Selectable(Tr("None"), key.empty() || key == "#0")) key = "#0";
  const auto query = Lower(search);
  std::vector<size_t> filtered;
  for (size_t i = 0; i < choices.size(); ++i)
    if (query.empty() || Lower(choices[i].second).find(query) != std::string::npos) filtered.push_back(i);
  ImGuiListClipper clipper;
  clipper.Begin(int(filtered.size()));
  while (clipper.Step()) for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i) {
    const auto& [id, name] = choices[filtered[i]];
    ImGui::PushID(id);
    if (ImGui::Selectable(name.c_str(), id == selected)) key = "#" + std::to_string(id);
    ImGui::PopID();
  }
  ImGui::EndCombo();
}

void WriteSpeciesJson(const fs::path& file, const studio::Json& value) {
  fs::create_directories(file.parent_path());
  std::ofstream out(file, std::ios::binary);
  out.exceptions(std::ios::failbit | std::ios::badbit);
  out << value.dump(2) << '\n';
  out.close();
}

void CopySpeciesAsset(const fs::path& source, const fs::path& dest, bool cry) {
  const auto size = fs::file_size(source);
  if (!fs::is_regular_file(source) || size < 24 || size > 16 * 1024 * 1024)
    throw std::runtime_error(Tr("Choose an asset file under 16 MB."));
  if (cry) {
    SDL_AudioSpec spec{};
    Uint8* data = nullptr;
    Uint32 length = 0;
    const bool read = SDL_LoadWAV(Utf8(source).c_str(), &spec, &data, &length);
    SDL_free(data);
    if (!read || !length || spec.freq <= 0 || spec.channels < 1 || spec.channels > 2)
      throw std::runtime_error(Tr("Choose a mono or stereo WAV file for the cry."));
  } else {
    std::array<unsigned char, 29> header{};
    std::ifstream in(source, std::ios::binary);
    in.read(reinterpret_cast<char*>(header.data()), header.size());
    auto sizeAt = [&](size_t offset) {
      const auto* p = header.data() + offset;
      return uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | uint32_t(p[3]);
    };
    if (!in || sizeAt(0) != 0x89504e47 || sizeAt(12) != 0x49484452 ||
        header[24] != 8 || header[28] || sizeAt(16) > 4096 || sizeAt(20) > 4096 || LoadPng(source).Empty())
      throw std::runtime_error(Tr("Choose an 8-bit, non-interlaced PNG no larger than 4096 pixels on either side."));
  }
  fs::create_directories(dest.parent_path());
  fs::copy_file(source, dest);
}
}

#include "launcher_species_edit.inc"
#include "launcher_species_encounters.inc"

void App::WriteSpeciesProject(const fs::path& folder, bool trial) {
  const auto& s = species_;
  const auto& m = modelEdit_;
  if (!s.editFile.empty()) { WriteSpeciesEdit(folder, trial, s); return; }
  const std::string id = s.id.empty() ? SpeciesSlug(s.name) : s.id;
  if (trial && s.saved) {
    const auto source = fs::canonical(game_.modsFolder) / PathOf(id);
    auto readPath = [&](const fs::path& rel) {
      const auto file = source / rel;
      if (fs::canonical(file) != file || !fs::is_regular_file(file))
        throw std::runtime_error(Tr("The saved mod is missing an original project file."));
      return file;
    };
    auto copy = [&](const fs::path& rel, const fs::path& target) {
      fs::create_directories(target.parent_path());
      fs::copy_file(readPath(rel), target, fs::copy_options::overwrite_existing);
    };
    std::ifstream in(readPath("mod.json"), std::ios::binary);
    auto manifest = studio::Json::parse(std::string(std::istreambuf_iterator<char>(in), {}));
    manifest.set("id", "editor_trial");
    WriteSpeciesJson(folder / "mod.json", manifest);
    copy("data/species.json", folder / "data/model.json");
    if (s.useConversion) {
      copy("make/model.luau", folder / "make/model.luau");
      copy("make/species.skin", folder / "make/species.skin");
    }
    for (size_t i = 0; i < s.assets.size(); ++i)
      if (!s.assets[i].empty()) copy(PathOf(kSpeciesAssets[i].path), folder / PathOf(kSpeciesAssets[i].path));
    return;
  }
  if (s.name.empty() || s.name.size() > 48 ||
      s.name.find_first_not_of(" \t\r\n") == std::string::npos ||
      s.name.front() == ' ' || s.name.back() == ' ' ||
      s.name.find_first_of("#:\t\r\n") != std::string::npos || SpeciesChoice(s.choices[0], s.name) >= 0)
    throw std::runtime_error(Tr("Enter a unique species name of up to 48 UTF-8 bytes."));
  if (!trial && (!em::ValidModId(id) || id == "." || id == ".." || !engine::modcheck::UnsafeNameReason(id).empty()))
    throw std::runtime_error(Tr("Enter a valid mod folder name."));
  const int base = SpeciesChoice(s.choices[0], s.base);
  if (base <= 0) throw std::runtime_error(Tr("Choose a base species from your disc."));
  if (s.type1 < 0 || s.type1 >= int(std::size(kSpeciesTypes)) || !*kSpeciesTypes[s.type1] ||
      s.type2 < -1 || s.type2 >= int(std::size(kSpeciesTypes)) || s.type2 == 9)
    throw std::runtime_error(Tr("Choose valid Pokémon types."));

  auto row = studio::Json::object();
  row.set("copy", "#" + std::to_string(base));
  row.set("dex", "own");
  row.set("height", s.height);
  row.set("weight", s.weight);
  auto& words = row.set("text", studio::Json::object());
  words.set("name", s.name);
  if (!s.category.empty()) words.set("typeName", s.category);
  if (!s.description.empty()) words.set("doc", s.description);
  if (game_.modRules && game_.modRules->checkMessageText) {
    for (const auto& [field, word] : words.o) {
      std::string why;
      if (!game_.modRules->checkMessageText(word.s, why)) throw std::runtime_error(why);
    }
  }

  auto& types = row.set("zokuseiDataId", studio::Json::array());
  types.push(s.type1);
  types.push(s.type2 < 0 ? s.type1 : s.type2);
  auto& abilities = row.set("tokuseiDataId", studio::Json::array());
  for (const auto& key : s.abilities) {
    const int ability = key == "#0" || key.empty() ? 0 : SpeciesChoice(s.choices[2], key);
    if (ability < 0) throw std::runtime_error(Tr("Choose abilities available on your disc."));
    abilities.push(ability);
  }
  for (size_t i = 0; i < s.stats.size(); ++i)
    row.set(std::string("basisStatus[0].") + kSpeciesStatFields[i], s.stats[i]);

  auto moves = s.moves;
  if (!moves.empty()) {
    std::stable_sort(moves.begin(), moves.end(), [](const auto& a, const auto& b) { return a.level < b.level; });
    auto levels = studio::Json::array();
    auto names = studio::Json::array();
    for (const auto& move : moves) {
      const int number = SpeciesChoice(s.choices[1], move.name);
      if (number <= 0 || move.level < 1 || move.level > 100)
        throw std::runtime_error(Tr("Choose a move and a level from 1 to 100 for every learnset entry."));
      levels.push(move.level);
      names.push(number);
    }
    while (levels.a.size() < 20) { levels.push(0); names.push(0); }
    row.set("waza.level", std::move(levels));
    row.set("waza.dataId", std::move(names));
  }

  auto kinds = studio::Json::array();
  auto parameters = studio::Json::array();
  auto targets = studio::Json::array();
  for (const auto& evolution : s.evolutions) {
    if (evolution.method < 0 || evolution.method >= int(std::size(kSpeciesEvolutionMethods)))
      throw std::runtime_error(Tr("Choose a valid evolution method."));
    const int target = SpeciesChoice(s.choices[0], evolution.target);
    if (target <= 0) throw std::runtime_error(Tr("Choose a target species for every evolution."));
    const int kind = kSpeciesEvolutionMethods[evolution.method];
    const int parameter = kind == 4 ? evolution.parameter : kind == 7 ? SpeciesChoice(s.choices[3], evolution.item) : 0;
    if (parameter < 0 || (kind == 4 && (parameter < 2 || parameter > 100)))
      throw std::runtime_error(Tr("Choose a level or stone for the evolution."));
    kinds.push(kind);
    parameters.push(parameter);
    targets.push(target);
  }
  while (kinds.a.size() < 5) { kinds.push(0); parameters.push(0); targets.push(0); }
  row.set("sinka.kind", std::move(kinds));
  row.set("sinka.buff", std::move(parameters));
  row.set("sinka.pokemonDataId", std::move(targets));

  for (size_t i = 0; i < s.assets.size(); ++i) {
    if (s.assets[i].empty()) continue;
    CopySpeciesAsset(PathOf(s.assets[i]), folder / PathOf(kSpeciesAssets[i].path), i == 2);
    row.set(kSpeciesAssets[i].field, kSpeciesAssets[i].path);
  }
  if (s.useConversion) {
    if (!m.valid || m.process || m.previewQueued || m.importFitDirty || m.bytes > 614400 || m.mesh.empty() || m.base.extension() != ".fsys" ||
        !m.swaps.empty() || std::any_of(m.donors.begin(), m.donors.end(), [](const auto& donor) { return !donor.empty(); }))
      throw std::runtime_error(Tr("Convert a mesh using a disc base before attaching it."));
    row.set("model", "models/species.pkx");
    if (trial) {
      fs::create_directories(folder / "models");
      fs::copy_file(m.work / "preview.pkx", folder / "models/species.pkx");
    }
  }

  auto manifest = studio::Json::object();
  manifest.set("id", trial ? "editor_trial" : id);
  manifest.set("name", s.name);
  manifest.set("version", "1.0");
  manifest.set("game", game_.textureGameId);
  manifest.set("applies", "new_playthrough");
  WriteSpeciesJson(folder / "mod.json", manifest);

  auto data = studio::Json::object();
  data.set("add", studio::Json::object()).set("pokemon", studio::Json::object()).set(s.name, std::move(row));
  WriteSpeciesJson(folder / "data" / (trial ? "model.json" : "species.json"), data);

  if (s.useConversion && !trial) {
    fs::path backup;
    if (!SaveModelRecipe(folder, m.work, Utf8(m.base), "species", backup))
      throw std::runtime_error(Tr("Could not write the local rebuild recipe."));
    std::error_code ec;
    fs::remove(backup, ec);
  }
}

void App::SpeciesScript(const std::string& arg) {
  auto& s = species_;
  if (arg == "open") {
    toolRequest_ = 0;
    modelEdit_.page = 3;
    if(!s.saved && s.editFile.empty()) s.useConversion = modelEdit_.valid && !modelEdit_.mesh.empty() && modelEdit_.base.extension() == ".fsys";
    return;
  }
  if (arg == "reset") {
    std::lock_guard<std::mutex> lock(pickMutex_);
    s = {};
    return;
  }
  if (arg == "save" || arg == "battle" || arg == "encounter") { s.action = arg; return; }
  const auto eq = arg.find('=');
  if (eq == std::string::npos) return;
  const auto key = arg.substr(0, eq);
  const auto value = arg.substr(eq + 1);
  if (key == "pack") { s.package = value; s.action = key; return; }
  if (key == "step") { s.step = std::clamp(std::atoi(value.c_str()), 0, 5); return; }
  if (key == "edit" || key == "reopen") { s.editRequest = key == "edit" ? ":" + value : value; return; }
  if (key == "testencounter" && SpeciesEncounterScript(key, value)) return;
  if (s.saved && s.editFile.empty()) return;
  if (SpeciesEncounterScript(key, value)) return;
  if (key == "clear" && value == "moves") { s.moves.clear(); return; }
  if (key == "clear" && value == "evolutions") { s.evolutions.clear(); return; }
  int number = std::atoi(value.c_str());
  if (key == "name") s.name = value;
  else if (key == "id" && s.editFile.empty()) s.id = value;
  else if (key == "base" && !s.editNumber) s.base = value;
  else if (key == "category") s.category = value;
  else if (key == "description") s.description = value;
  else if (key == "height") s.height = std::clamp(number, 1, 65535);
  else if (key == "weight") s.weight = std::clamp(number, 1, 65535);
  else if (key == "type1") s.type1 = number;
  else if (key == "type2") s.type2 = number;
  else if (key == "ability1") s.abilities[0] = value;
  else if (key == "ability2") s.abilities[1] = value;
  else if (key == "attach") { s.useConversion = value == "on"; s.removeModel = s.editNumber && value == "original"; }
  else if (key == "icon") s.assets[0] = value;
  else if (key == "portrait") s.assets[1] = value;
  else if (key == "cry") { s.removedAssets[2] = value == "original"; s.assets[2] = s.removedAssets[2] ? "" : value; }
  else if (key == "move" && s.moves.size() < 20) {
    const auto split = value.find(',');
    if (split != std::string::npos) s.moves.push_back({number, value.substr(split + 1)});
  } else if (key == "evolution" && s.evolutions.size() < 5) {
    std::istringstream in(value);
    std::string method, parameter, target;
    if (std::getline(in, method, ',') && std::getline(in, parameter, ',') && std::getline(in, target))
      s.evolutions.push_back({number, std::atoi(parameter.c_str()), target, parameter});
  } else for (size_t i = 0; i < s.stats.size(); ++i) {
    if (key == kSpeciesStatFields[i]) s.stats[i] = std::clamp(number, 1, 255);
  }
}

void App::DrawSpecies() {
  auto& s = species_;
  auto& m = modelEdit_;
  const std::string disc = DiscPath();
  const int frame = ImGui::GetFrameCount();
  const bool opening = frame > lastSpeciesDraw_ + 1;
  lastSpeciesDraw_ = frame;
  const bool discChanged = s.catalogDisc != disc;
  if (game_.editorSpeciesChoices && discChanged && !disc.empty() && !bg_.busy && !modTools_.Busy()) {
    s.choices = game_.editorSpeciesChoices(disc, s.spotRows);
    s.catalogDisc = disc;
  }
  if (game_.loadPackCatalog && !disc.empty() && s.catalogDisc == disc && (opening || discChanged))
    s.spotPacks = game_.loadPackCatalog(game_.settingsFolder / "extra_assets", true);
  if (!s.editRequest.empty() && s.catalogDisc == disc && !s.choices[0].empty()) {
    const auto request = std::exchange(s.editRequest, {});
    const auto split = request.find(':');
    try {
      if (split == std::string::npos) throw std::runtime_error(Tr("Choose a mod and a Pokémon to reopen."));
      OpenSpeciesEdit(request.substr(0, split), request.substr(split + 1));
    } catch (const std::exception& ex) {
      s.message = ex.what();
      Log("species: " + s.message);
    }
  }
  const bool editing = !s.editFile.empty();
  const bool locked = s.saved && !editing;
  {
    std::lock_guard<std::mutex> lock(pickMutex_);
    for (size_t i = 0; i < s.assets.size(); ++i) {
      if (!locked && !s.picked[i].empty()) { s.assets[i] = std::move(s.picked[i]); s.removedAssets[i] = false; }
      s.picked[i].clear();
    }
  }
  const std::string id = s.id.empty() ? SpeciesSlug(s.name) : s.id;
  if(s.originalFields.empty()) s.originalFields=SpeciesFormState(s);
  const bool dirty=SpeciesFormState(s)!=s.originalFields;
  if(dirty && editing && s.saved) {
    s.saved=false;
    s.message=Tr("Save changes before packing this version.");
  }
  const auto destination = s.editRoot.empty() ? game_.modsFolder / PathOf(id) : s.editRoot;
  const bool canAttach = m.valid && !m.process && !m.previewQueued && !m.importFitDirty && m.bytes <= 614400 && !m.mesh.empty() &&
                         m.base.extension() == ".fsys" && m.swaps.empty() &&
                         std::none_of(m.donors.begin(), m.donors.end(), [](const auto& donor) { return !donor.empty(); });
  const bool canSave = !locked && !id.empty() && !disc.empty() && !game_.playerFilesReadOnly;
  if (s.action == "save" || (editorSave_ && canSave)) {
    s.action.clear();
    fs::path stage;
    try {
      if (!canSave || !em::ValidModId(id) || id == "." || id == ".." ||
          !engine::modcheck::UnsafeNameReason(id).empty())
        throw std::runtime_error(Tr("Choose a disc, a species name and a valid mod folder name."));
      if (modTools_.Busy()) throw std::runtime_error(Tr("Wait for the mod checker to finish."));
      if (s.editRoot.empty() && std::any_of(found_.begin(), found_.end(), [&](const auto& mod) { return Lower(mod.manifest.id) == Lower(id); }))
        throw std::runtime_error(Tr("A mod already uses that folder name."));
      fs::create_directories(game_.modsFolder);
      const auto mods = fs::canonical(game_.modsFolder);
      const auto dest = s.editRoot.empty() ? mods / PathOf(id) : s.editRoot;
      auto verifySource = [&] {
        if (dest.parent_path() != mods || SnapshotSpecies(dest) != s.editSnapshot ||
            ReadSpeciesFile(dest / s.editFile) != s.editSource || ReadSpeciesFile(dest / "mod.json") != s.editManifest)
          throw std::runtime_error(Tr("The mod changed on disk. Reopen it before saving."));
      };
      if (!s.editRoot.empty()) verifySource();
      else if (fs::symlink_status(dest).type() != fs::file_type::not_found)
        throw std::runtime_error(Tr("A mod already uses that folder name."));
      const auto scratch = mods.parent_path() / ("species_build_" + std::to_string(SDL_GetPerformanceCounter()));
      if (!fs::create_directory(scratch)) throw std::runtime_error(Tr("Could not create a staging folder."));
      stage = scratch;
      const auto project = stage / dest.filename();
      if (!s.editRoot.empty()) fs::copy(dest, project, fs::copy_options::recursive);
      WriteSpeciesProject(project, false);
      WriteSpeciesEncounters(project);
      const auto report = engine::modcheck::CheckMod({project, game_.modRules, mods});
      if (report.Count(engine::modcheck::Severity::Problem)) {
        Log("species: " + report.Format());
        throw std::runtime_error(Tr("The mod checker found a problem. See the launcher log."));
      }
      fs::path backup;
      if (!s.editRoot.empty()) {
        verifySource();
        const auto backups = mods.parent_path() / "species_backups";
        fs::create_directories(backups);
        if (fs::canonical(backups) != backups) throw std::runtime_error(Tr("Choose a backup folder without links."));
        backup = backups / (id + "-" + std::to_string(SDL_GetPerformanceCounter()));
        fs::rename(dest, backup);
      } else if (fs::symlink_status(dest).type() != fs::file_type::not_found) {
        throw std::runtime_error(Tr("A mod already uses that folder name."));
      }
      try {
        fs::rename(project, dest);
      } catch (...) {
        if (!backup.empty()) {
          std::error_code restore;
          fs::rename(backup, dest, restore);
          if (restore) Log("species: " + Fmt(Tr("Original mod kept at %s"), Utf8(backup).c_str()));
        }
        throw;
      }
      std::error_code ec;
      fs::remove_all(stage, ec);
      stage.clear();
      s.id = id;
      s.saved = true;
      s.savedPreview = m.previewGeneration;
      s.savedMesh = Utf8(m.importSource.empty() ? m.mesh.filename() : m.importSource.filename());
      s.step = 5;
      const auto notice = backup.empty() ? Fmt(Tr("Saved %s"), Utf8(dest).c_str())
          : Fmt(Tr("Saved %s. Original kept in %s"), Utf8(dest).c_str(), Utf8(backup).c_str());
      if (editing) {
        const bool converted = s.useConversion;
        const auto key = s.editKey;
        OpenSpeciesEdit(s.editNumber ? std::string{} : id, key);
        s.step = 5;
        s.saved = true;
        if (converted) {
          s.savedPreview = m.previewGeneration;
          s.savedMesh = Utf8(m.importSource.empty() ? m.mesh.filename() : m.importSource.filename());
        }
      }
      s.originalFields=SpeciesFormState(s);
      s.message = notice;
      Log("species: " + s.message);
      ReloadMods();
      m.indexed = false;
    } catch (const std::exception& ex) {
      std::error_code ec;
      if (!stage.empty()) fs::remove_all(stage, ec);
      s.message = ex.what();
      Log("species: " + s.message);
    }
  }
  if (s.action == "battle") {
    s.action.clear();
    if (game_.editorScenario && !disc.empty()) StartTrial(true, false, "species");
  }
  if (s.action == "encounter") {
    s.action.clear();
    if (game_.editorScenario && !disc.empty()) StartTrial(true, false, "encounter");
  }
  if (s.action == "pack") {
    s.action.clear();
    if (s.saved) modTools_.PackTo(s.id, s.package);
  }

  const char* steps[] = {Tr("Identity"), Tr("Typing and stats"), Tr("Moves and evolutions"), Tr("Appearance and cry"), Tr("Encounters"), Tr("Review and save")};
  const bool wide = ImGui::GetContentRegionAvail().x >= 880 * scale_;
  if (!ImGui::BeginTable("##species", wide ? 3 : 2, ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_Resizable,
                         {0, ImGui::GetContentRegionAvail().y})) return;
  ImGui::TableSetupColumn("##steps", ImGuiTableColumnFlags_WidthFixed,
                          std::min(220 * scale_, ImGui::GetContentRegionAvail().x * .32f));
  ImGui::TableSetupColumn("##details", ImGuiTableColumnFlags_WidthStretch, wide ? 51 : 80);
  if (wide) ImGui::TableSetupColumn("##overview", ImGuiTableColumnFlags_WidthStretch, 29);
  ImGui::TableNextRow();
  ImGui::TableNextColumn();
  ImGui::BeginChild("##speciesSteps", {0, 0}, ImGuiChildFlags_Borders | ImGuiChildFlags_NavFlattened);
  ImGui::SeparatorText(editing?Tr("Edit Pokémon"):Tr("Create Pokémon"));
  auto switchTo = [&](std::string target) {
    if(dirty && !s.saved) s.pendingSpecies=std::move(target);
    else if(target=="new") { std::lock_guard<std::mutex> lock(pickMutex_); s={}; }
    else s.editRequest=std::move(target);
  };
  ImGui::BeginDisabled(disc.empty() || s.choices[0].empty());
  if (ImGui::Button(Tr("Open Pokémon…"))) ImGui::OpenPopup("##openSpecies");
  ImGui::EndDisabled();
  if (ImGui::BeginPopup("##openSpecies")) {
    static std::string search;
    static std::vector<SpeciesEntry> local;
    if (ImGui::IsWindowAppearing()) { search.clear(); local = LocalSpecies(game_.modsFolder, found_, SpeciesTarget()); }
    ImGui::SetNextItemWidth(300 * scale_);
    ImGui::InputTextWithHint("##speciesFind", Tr("Search Pokémon or mods"), &search);
    const auto query = Lower(search);
    if (ImGui::BeginChild("##openSpeciesList", {360 * scale_, 330 * scale_}, ImGuiChildFlags_NavFlattened)) {
      if (!local.empty()) ImGui::SeparatorText(Tr("Local mods"));
      for (const auto& entry : local) {
        const auto label = entry.key + " (" + entry.mod + ")";
        if (!query.empty() && Lower(label).find(query) == std::string::npos) continue;
        ImGui::PushID(Utf8(entry.file).c_str());
        if (ImGui::Selectable(label.c_str())) { switchTo(entry.mod + ":" + entry.key); ImGui::CloseCurrentPopup(); }
        ImGui::PopID();
      }
      ImGui::SeparatorText(Tr("Pokémon on the disc"));
      for (const auto& [number, name] : s.choices[0]) {
        const auto key = "#" + std::to_string(number);
        if (!query.empty() && Lower(name).find(query) == std::string::npos && key.find(query) == std::string::npos) continue;
        ImGui::PushID(number);
        if (ImGui::Selectable(name.c_str())) { switchTo(":" + key); ImGui::CloseCurrentPopup(); }
        ImGui::PopID();
      }
    }
    ImGui::EndChild();
    ImGui::EndPopup();
  }
  for (int i = 0; i < int(std::size(steps)); ++i)
    if (ImGui::Selectable(steps[i], s.step == i, 0, {0, ImGui::GetFrameHeight()})) s.step = i;
  ImGui::Spacing();
  if (!s.name.empty()) ImGui::TextWrapped("%s", s.name.c_str());
  if(locked && ImGui::Button(Tr("Edit saved Pokémon"))) s.editRequest=s.id+":"+s.name;
  if(dirty && !s.saved) ImGui::TextColored({1.f,.79f,.42f,1.f},"%s",Tr("Unsaved changes"));
  if ((s.saved || editing) && ImGui::Button(Tr("Create another Pokémon"))) switchTo("new");
  if(!s.pendingSpecies.empty()) ImGui::OpenPopup(Tr("Discard unsaved changes?"));
  if(ImGui::BeginPopupModal(Tr("Discard unsaved changes?"),nullptr,ImGuiWindowFlags_AlwaysAutoResize)) {
    ImGui::TextUnformatted(Tr("Switching Pokémon will discard your current changes."));
    if(ImGui::Button(Tr("Keep editing"))) { s.pendingSpecies.clear(); ImGui::CloseCurrentPopup(); }
    ImGui::SameLine();
    if(ImGui::Button(Tr("Discard changes"))) {
      auto next=std::exchange(s.pendingSpecies,{});
      if(next=="new") { std::lock_guard<std::mutex> lock(pickMutex_); s={}; }
      else s.editRequest=next;
      ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
  }
  ImGui::EndChild();
  ImGui::TableNextColumn();
  ImGui::BeginChild("##speciesDetails", {0, 0}, ImGuiChildFlags_Borders | ImGuiChildFlags_NavFlattened);
  ImGui::SeparatorText(steps[s.step]);
  ImGui::BeginDisabled(locked && s.step != 4 && s.step != 5);
  auto field = [&](const char* label, std::string& value) {
    ImGui::SetNextItemWidth(std::min(320 * scale_, ImGui::GetContentRegionAvail().x * .66f));
    pad::InputText(label, &value);
  };
  auto integer = [&](const char* label, int& value, int low, int high) {
    ImGui::SetNextItemWidth(120 * scale_);
    if (ImGui::InputInt(label, &value)) value = std::clamp(value, low, high);
  };
  if (s.step == 0) {
    ImGui::BeginDisabled(s.editNumber && !s.editTextIds[0]);
    field(Tr("Pokémon name"), s.name);
    ImGui::EndDisabled();
    ImGui::BeginDisabled(editing);
    field(Tr("Mod folder name"), s.id);
    ImGui::EndDisabled();
    if (s.id.empty() && !id.empty()) ImGui::TextDisabled("%s", id.c_str());
    ImGui::BeginDisabled(s.editNumber != 0);
    SpeciesChoiceCombo(Tr("Base species"), s.choices[0], s.base);
    ImGui::EndDisabled();
    ImGui::TextWrapped("%s", Tr("The base supplies the original model, pictures and cry until you add your own."));
    ImGui::BeginDisabled(s.editNumber && !s.editTextIds[1]);
    field(Tr("Pokédex category"), s.category);
    ImGui::EndDisabled();
    integer(Tr("Height (tenths of a metre)"), s.height, 1, 65535);
    integer(Tr("Weight (tenths of a kilogram)"), s.weight, 1, 65535);
    ImGui::TextUnformatted(Tr("Pokédex description"));
    if (s.editNumber && (!s.editTextIds[0] || !s.editTextIds[1] || !s.editTextIds[2]))
      ImGui::TextWrapped("%s", Tr("Some text is shared on the disc. Only this Pokémon's own messages can be edited here."));
    ImGui::BeginDisabled(s.editNumber && !s.editTextIds[2]);
    ImGui::InputTextMultiline("##description", &s.description, {std::min(550 * scale_, ImGui::GetContentRegionAvail().x), 85 * scale_});
    ImGui::EndDisabled();
  } else if (s.step == 1) {
    auto type = [&](const char* label, int& selected, bool optional) {
      const char* preview = selected < 0 || selected >= int(std::size(kSpeciesTypes)) ? Tr("None") : Tr(kSpeciesTypes[selected]);
      ImGui::SetNextItemWidth(185 * scale_);
      if (!ImGui::BeginCombo(label, preview)) return;
      if (optional && ImGui::Selectable(Tr("None"), selected < 0)) selected = -1;
      for (int i = 0; i < int(std::size(kSpeciesTypes)); ++i)
        if (*kSpeciesTypes[i] && ImGui::Selectable(Tr(kSpeciesTypes[i]), i == selected)) selected = i;
      ImGui::EndCombo();
    };
    type(Tr("Primary type"), s.type1, false);
    type(Tr("Secondary type"), s.type2, true);
    SpeciesChoiceCombo(Tr("Ability 1"), s.choices[2], s.abilities[0], true);
    SpeciesChoiceCombo(Tr("Ability 2"), s.choices[2], s.abilities[1], true);
    ImGui::SeparatorText(Tr("Base stats"));
    for (size_t i = 0; i < s.stats.size(); ++i) integer(Tr(kSpeciesStatLabels[i]), s.stats[i], 1, 255);
  } else if (s.step == 2) {
    ImGui::SeparatorText(Tr("Level-up moves"));
    if (s.moves.empty()) ImGui::TextDisabled("%s", Tr(editing ? "No level-up moves." : "Uses the base species' level-up moves."));
    for (size_t i = 0; i < s.moves.size(); ++i) {
      ImGui::PushID(int(i));
      auto& move = s.moves[i];
      integer(Tr("Level"), move.level, 1, 100);
      ImGui::SameLine();
      SpeciesChoiceCombo("##move", s.choices[1], move.name);
      ImGui::SameLine();
      const bool remove = ImGui::SmallButton(Tr("Remove"));
      ImGui::PopID();
      if (remove) { s.moves.erase(s.moves.begin() + i); break; }
    }
    ImGui::BeginDisabled(s.moves.size() >= 20);
    if (ImGui::Button(Tr("Add move"))) s.moves.push_back({1, "#33"});
    ImGui::EndDisabled();

    ImGui::SeparatorText(Tr("Evolutions"));
    for (size_t i = 0; i < s.evolutions.size(); ++i) {
      ImGui::PushID(int(i));
      auto& evolution = s.evolutions[i];
      ImGui::SetNextItemWidth(150 * scale_);
      if (evolution.method >= 1000) ImGui::TextDisabled(Tr("Original evolution method %d"), evolution.method - 1000);
      else ImGui::Combo(Tr("Method"), &evolution.method, kSpeciesEvolutionLabels, int(std::size(kSpeciesEvolutionLabels)));
      if (evolution.method == 0) integer(Tr("Level"), evolution.parameter, 2, 100);
      if (evolution.method == 2) SpeciesChoiceCombo(Tr("Stone"), s.choices[3], evolution.item);
      SpeciesChoiceCombo(Tr("Evolves into"), s.choices[0], evolution.target);
      ImGui::SameLine();
      const bool remove = ImGui::SmallButton(Tr("Remove"));
      ImGui::PopID();
      if (remove) { s.evolutions.erase(s.evolutions.begin() + i); break; }
    }
    ImGui::BeginDisabled(s.evolutions.size() >= 5);
    if (ImGui::Button(Tr("Add evolution"))) s.evolutions.push_back({0, 16, {}, {}});
    ImGui::EndDisabled();
  } else if (s.step == 3) {
    ImGui::SeparatorText(Tr("Battle model"));
    if (ImGui::Button(Tr("Import model..."))) SelectModelPage(1);
    ImGui::SameLine();
    ImGui::BeginDisabled(!canAttach && !s.useConversion);
    if (ImGui::Checkbox(Tr("Attach the converted model"), &s.useConversion)) s.removeModel = false;
    ImGui::EndDisabled();
    if (s.editNumber && !s.existingModel.empty() && !s.useConversion) {
      if (ImGui::SmallButton(s.removeModel ? Tr("Keep custom model") : Tr("Restore disc model"))) s.removeModel = !s.removeModel;
    }
    if (s.removeModel) ImGui::TextDisabled("%s", Tr("Uses the original disc model."));
    else if (!s.existingModel.empty() && !s.useConversion) ImGui::TextWrapped(Tr("Custom model: %s"), Utf8(PathOf(s.existingModel).filename()).c_str());
    else if (s.saved && s.useConversion) ImGui::TextWrapped("%s", s.savedMesh.c_str());
    else if (canAttach) ImGui::TextDisabled("%s", Utf8(m.importSource.empty() ? m.mesh.filename() : m.importSource.filename()).c_str());
    else ImGui::TextWrapped("%s", Tr("Convert a mesh with a disc base in Import to attach it here."));
    static const SDL_DialogFileFilter filters[] = {{"PNG image", "png"}, {"WAV sound", "wav"}};
    const SDL_DialogFileCallback callbacks[] = {
        [](void* user, const char* const* files, int) {
          auto* app = static_cast<App*>(user);
          if (files && files[0]) { std::lock_guard<std::mutex> lock(app->pickMutex_); app->species_.picked[0] = files[0]; }
        },
        [](void* user, const char* const* files, int) {
          auto* app = static_cast<App*>(user);
          if (files && files[0]) { std::lock_guard<std::mutex> lock(app->pickMutex_); app->species_.picked[1] = files[0]; }
        },
        [](void* user, const char* const* files, int) {
          auto* app = static_cast<App*>(user);
          if (files && files[0]) { std::lock_guard<std::mutex> lock(app->pickMutex_); app->species_.picked[2] = files[0]; }
        },
    };
    for (size_t i = 0; i < s.assets.size(); ++i) {
      ImGui::PushID(int(i));
      ImGui::SeparatorText(Tr(kSpeciesAssets[i].label));
      if (ImGui::Button(i == 2 ? Tr("Choose WAV...") : Tr("Choose PNG...")))
        ShowOpenDialog(callbacks[i], this, window_, &filters[i == 2 ? 1 : 0], 1, nullptr, false);
      if (!s.assets[i].empty() || (!s.removedAssets[i] && !s.existingAssets[i].empty())) {
        ImGui::SameLine();
        if (ImGui::SmallButton(Tr("Remove"))) { s.assets[i].clear(); s.removedAssets[i] = true; }
      }
      if ((s.removedAssets[i] && !s.existingAssets[i].empty()) ||
          (!s.assets[i].empty() && !s.existingAssets[i].empty())) {
        ImGui::SameLine();
        if (ImGui::SmallButton(Tr("Undo change"))) { s.assets[i].clear(); s.removedAssets[i] = false; }
      }
      if (!s.assets[i].empty()) ImGui::TextWrapped(Tr("Selected: %s"), Utf8(PathOf(s.assets[i]).filename()).c_str());
      else if (!s.existingAssets[i].empty() && !s.removedAssets[i]) {
        ImGui::TextDisabled("%s", i == 2 ? Tr("Custom cry") : Tr("Custom image"));
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", s.existingAssets[i].c_str());
      } else ImGui::TextDisabled("%s", i == 2 ? Tr("Original cry") : Tr("Original image"));
      ImGui::PopID();
    }
  } else if (s.step == 4) {
    DrawSpeciesEncounters();
  } else {
    ImGui::TextWrapped("%s", s.name.empty() ? Tr("Enter a Pokémon name to continue.") : s.name.c_str());
    if (!id.empty()) ImGui::TextDisabled("%s", Utf8(destination).c_str());
    ImGui::TextWrapped("%s", Tr("Enable the mod when starting a new playthrough. You can use the species in trainer teams and encounter data."));
    if (s.useConversion) ImGui::TextWrapped("%s", Tr("The package rebuilds the attached model from the player's own disc."));
    ImGui::BeginDisabled(!canSave);
    if (ImGui::Button(Tr(!editing ? "Save new mod" : s.editRoot.empty() ? "Save override mod" : "Save changes"))) s.action = "save";
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(!game_.editorScenario || trial_ || disc.empty() || s.name.empty());
    if (ImGui::Button(Tr("Test in battle"))) s.action = "battle";
    ImGui::EndDisabled();
    if (s.saved) {
      ImGui::SameLine();
      ImGui::BeginDisabled(modTools_.Busy());
      if (ImGui::Button(Tr("Pack for sharing..."))) modTools_.StartPack(s.id);
      ImGui::EndDisabled();
    }
  }
  ImGui::EndDisabled();
  ImGui::Spacing();
  if (s.step > 0 && ImGui::Button(Tr("Previous"))) --s.step;
  if (s.step > 0 && s.step < 5) ImGui::SameLine();
  if (s.step < 5 && ImGui::Button(Tr("Next"))) ++s.step;
  if (disc.empty() || s.choices[0].empty()) ImGui::TextWrapped("%s", Tr("Choose a readable XD disc to load the Pokémon, moves, abilities and stones."));
  if (!s.message.empty()) ImGui::TextWrapped("%s", s.message.c_str());
  ImGui::EndChild();
  if (wide) {
    ImGui::TableNextColumn();
    ImGui::BeginChild("##speciesCard", {0, 0}, ImGuiChildFlags_Borders | ImGuiChildFlags_NavFlattened);
    ImGui::SeparatorText(Tr("Species preview"));
    ImGui::PushFont(fonts_.heading);
    ImGui::TextWrapped("%s", s.name.empty() ? Tr("New Pokémon") : s.name.c_str());
    ImGui::PopFont();
    if (!s.category.empty()) ImGui::TextDisabled("%s", s.category.c_str());
    auto validType = [](int type) {
      return type >= 0 && type < int(std::size(kSpeciesTypes)) && *kSpeciesTypes[type];
    };
    if (validType(s.type1)) {
      ImGui::TextColored({.54f, .81f, .96f, 1.f}, "%s", Tr(kSpeciesTypes[s.type1]));
      if (validType(s.type2) && s.type2 != s.type1) {
        ImGui::SameLine();
        ImGui::TextColored({.54f, .81f, .96f, 1.f}, "%s", Tr(kSpeciesTypes[s.type2]));
      }
    }
    if (s.saved && s.useConversion && (s.savedPreview != m.previewGeneration || !canAttach)) {
      ImGui::TextWrapped(Tr("Saved model from %s"), s.savedMesh.c_str());
      ImGui::TextWrapped("%s", Tr("Test in battle uses the saved version."));
    } else if ((s.useConversion || (!s.removeModel && !s.existingModel.empty() && s.savedPreview && s.savedPreview == m.previewGeneration)) && canAttach && m.sheet) {
      const float width = ImGui::GetContentRegionAvail().x;
      const float size = std::min(width, 190 * scale_);
      const int frame = int(SDL_GetTicks() * 16 / uint64_t(std::max(750.f, m.duration * (1000.f / 60.f))) % 16);
      const float x = (frame % 4) * .25f, y = (frame / 4) * .25f;
      ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (width - size) * .5f);
      ImGui::Image(TexId(m.sheet), {size, size}, {x, y}, {x + .25f, y + .25f});
    } else if (!s.removeModel && !s.existingModel.empty()) {
      ImGui::TextWrapped(Tr("Custom model: %s"), Utf8(PathOf(s.existingModel).filename()).c_str());
      ImGui::TextWrapped("%s", Tr("Use Test in battle on the review step to see the saved model in game."));
    } else {
      const int base = SpeciesChoice(s.choices[0], s.base);
      for (const auto& [id, name] : s.choices[0]) if (id == base) {
        ImGui::TextDisabled(Tr("Base model: %s"), name.c_str());
        break;
      }
      if (s.useConversion) ImGui::TextWrapped("%s", Tr("Build the converted model preview to attach it."));
    }
    ImGui::SeparatorText(Tr("Base stats"));
    const char* names[] = {Tr("HP"), Tr("Attack"), Tr("Defense"), Tr("Sp. Atk"), Tr("Sp. Def"), Tr("Speed")};
    int total = 0;
    if (ImGui::BeginTable("##speciesStatBars", 3, ImGuiTableFlags_SizingStretchProp)) {
      ImGui::TableSetupColumn("##stat", ImGuiTableColumnFlags_WidthFixed, 58 * scale_);
      ImGui::TableSetupColumn("##bar", ImGuiTableColumnFlags_WidthStretch);
      ImGui::TableSetupColumn("##value", ImGuiTableColumnFlags_WidthFixed, 26 * scale_);
      for (size_t i = 0; i < s.stats.size(); ++i) {
        total += s.stats[i];
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::TextUnformatted(names[i]);
        ImGui::TableNextColumn();
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (ImGui::GetTextLineHeight() - 5 * scale_) * .5f);
        ImGui::ProgressBar(s.stats[i] / 255.f, {-1, 5 * scale_}, "");
        ImGui::TableNextColumn();
        ImGui::Text("%d", s.stats[i]);
      }
      ImGui::EndTable();
    }
    ImGui::TextDisabled(Tr("Base stat total: %d"), total);
    ImGui::Separator();
    if (s.moves.empty()) ImGui::TextUnformatted(Tr(editing ? "No level-up moves" : "Uses the base species' moves"));
    else ImGui::Text(Tr("Level-up moves: %d"), int(s.moves.size()));
    ImGui::Text(Tr("Evolutions: %d"), int(s.evolutions.size()));
    int customAssets = 0;
    for (size_t i = 0; i < s.assets.size(); ++i)
      customAssets += !s.assets[i].empty() || (!s.removedAssets[i] && !s.existingAssets[i].empty());
    ImGui::TextDisabled(Tr("Custom pictures and sounds: %d / 3"), int(customAssets));
    ImGui::Text(Tr("Encounter assignments: %d"), int(s.encounters.size()));
    if (s.saved) ImGui::TextColored({.52f,.87f,.72f,1.f},"%s",Tr("Mod saved"));
    ImGui::EndChild();
  }
  ImGui::EndTable();
}
