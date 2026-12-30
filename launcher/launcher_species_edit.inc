namespace {
using SpeciesJson = studio::Json;

const SpeciesJson& SpeciesField(const SpeciesJson& row, const std::string& key) {
  static const SpeciesJson empty;
  const auto* field = row.find(key);
  return field ? *field : empty;
}

std::string ReadSpeciesFile(const fs::path& path) {
  if (fs::canonical(path) != path || !fs::is_regular_file(path) || fs::file_size(path) > 64 * 1024 * 1024)
    throw std::runtime_error(Tr("The Pokémon project contains an unreadable data file."));
  std::ifstream in(path, std::ios::binary);
  if (!in) throw std::runtime_error(Tr("Could not read the Pokémon project."));
  return {std::istreambuf_iterator<char>(in), {}};
}

struct SpeciesEntry {
  std::string mod, key, table;
  fs::path root, file;
};

std::vector<SpeciesEntry> LocalSpecies(const fs::path& modsFolder, const std::vector<em::ModFolder>& mods,
                                       const std::string& target) {
  std::vector<SpeciesEntry> entries;
  std::error_code ec;
  const auto modsRoot = fs::canonical(modsFolder, ec);
  if (ec) return entries;
  for (const auto& mod : mods) {
    if (mod.texturePack || !em::SupportsGame(mod.manifest, target)) continue;
    const auto folder = modsRoot / mod.folder.filename();
    if (fs::canonical(folder, ec) != folder || ec) continue;
    for (const auto& item : em::LayoutFiles(folder, target, "data")) {
      const auto relative = item.path.lexically_relative(folder);
      const auto generic = relative.generic_u8string();
      const std::string_view relativeName(reinterpret_cast<const char*>(generic.data()), generic.size());
      if (Lower(Utf8(item.path.extension())) != ".json" || !em::StripGameFolder(relativeName).starts_with("data/")) continue;
      try {
        const auto data = SpeciesJson::parse(ReadSpeciesFile(item.path));
        const auto& add = SpeciesField(data, "add");
        for (const auto& [table, rows] : add.o) {
          if (Lower(table) != "pokemon" && Lower(table) != "pokemon_data") continue;
          for (const auto& [key, row] : rows.o) if (row.kind == SpeciesJson::Obj)
            entries.push_back({mod.manifest.id, key, table, folder, relative});
        }
      } catch (const std::exception&) {
      }
    }
  }
  return entries;
}

using SpeciesSnapshot = std::map<fs::path, std::pair<uintmax_t, fs::file_time_type>>;
SpeciesSnapshot SnapshotSpecies(const fs::path& folder) {
  if (fs::canonical(folder) != folder)
    throw std::runtime_error(Tr("Choose a local mod folder without links."));
  SpeciesSnapshot snapshot;
  for (const auto& item : fs::recursive_directory_iterator(folder)) {
    const auto type = item.symlink_status().type();
    if (type != fs::file_type::regular && type != fs::file_type::directory)
      throw std::runtime_error(Tr("Choose a local mod folder without links."));
    snapshot.emplace(item.path().lexically_relative(folder),
                     std::make_pair(type == fs::file_type::regular ? item.file_size() : UINTMAX_MAX, item.last_write_time()));
  }
  return snapshot;
}

int SpeciesInt(const SpeciesJson& field, int fallback) {
  return field.kind == SpeciesJson::Int ? int(field.i) : fallback;
}

std::string SpeciesRef(const SpeciesJson& field) {
  return field.kind == SpeciesJson::Int ? "#" + std::to_string(field.i) : field.s;
}

void EraseSpeciesField(SpeciesJson& row, const std::string& key) {
  std::erase_if(row.o, [&](const auto& pair) { return pair.first == key; });
}

int SpeciesArrayIndex(const std::string& key, const std::string& field, int size) {
  const std::string prefix = field + "[";
  if (!key.starts_with(prefix) || !key.ends_with(']') || key.size() == prefix.size() + 1) return -1;
  int index = 0;
  for (size_t i = prefix.size(); i + 1 < key.size(); ++i) {
    if (key[i] < '0' || key[i] > '9') return -1;
    index = index * 10 + key[i] - '0';
    if (index >= size) return -1;
  }
  return index;
}

SpeciesJson SpeciesEffectiveArray(const SpeciesJson& source, const SpeciesJson& inherited,
                                 const std::string& field, size_t size) {
  auto result = SpeciesJson::array();
  result.a = SpeciesField(inherited, field).a;
  result.a.resize(size);
  const auto& local = SpeciesField(source, field);
  for (size_t i = 0; i < std::min(size, local.a.size()); ++i) result.a[i] = local.a[i];
  if (local.kind != SpeciesJson::Null && local.kind != SpeciesJson::Arr) result.a[0] = local;
  for (const auto& [key, value] : source.o) {
    const int index = SpeciesArrayIndex(key, field, int(size));
    if (index >= 0) result.a[index] = value;
  }
  return result;
}

constexpr const char* kSpeciesTextFields[] = {"name", "typeName", "doc"};

SpeciesJson SpeciesEditFields(const auto& s) {
  auto row = SpeciesJson::object();
  auto text = SpeciesJson::object();
  text.set("name", s.name);
  text.set("typeName", s.category);
  text.set("doc", s.description);
  row.set("text", std::move(text));
  row.set("height", s.height);
  row.set("weight", s.weight);
  auto types = SpeciesJson::array(), abilities = SpeciesJson::array();
  types.push(s.type1);
  types.push(s.type2 < 0 ? s.type1 : s.type2);
  for (const auto& ability : s.abilities) {
    const int id = SpeciesChoice(s.choices[2], ability);
    abilities.push(ability.empty() || ability == "#0" ? SpeciesJson(0) : id >= 0 ? SpeciesJson(id) : SpeciesJson(ability));
  }
  row.set("zokuseiDataId", std::move(types));
  row.set("tokuseiDataId", std::move(abilities));
  for (size_t i = 0; i < s.stats.size(); ++i) row.set(std::string("basisStatus[0].") + kSpeciesStatFields[i], s.stats[i]);
  auto levels = SpeciesJson::array(), moves = SpeciesJson::array();
  auto learnset = s.moves;
  std::stable_sort(learnset.begin(), learnset.end(), [](const auto& a, const auto& b) { return a.level < b.level; });
  for (const auto& move : learnset) {
    levels.push(move.level);
    const int id = SpeciesChoice(s.choices[1], move.name);
    moves.push(id >= 0 ? SpeciesJson(id) : SpeciesJson(move.name));
  }
  while (levels.a.size() < 20) { levels.push(0); moves.push(0); }
  row.set("waza.level", std::move(levels));
  row.set("waza.dataId", std::move(moves));
  auto methods = SpeciesJson::array(), parameters = SpeciesJson::array(), targets = SpeciesJson::array();
  for (const auto& evolution : s.evolutions) {
    const int m = evolution.method;
    const int kind = m >= 1000 ? m - 1000 : m >= 0 && m < int(std::size(kSpeciesEvolutionMethods)) ? kSpeciesEvolutionMethods[m] : 0;
    methods.push(kind);
    const int item = SpeciesChoice(s.choices[3], evolution.item);
    parameters.push(m == 2 && item >= 0 ? SpeciesJson(item) : m == 2 && !evolution.item.empty() ? SpeciesJson(evolution.item) : SpeciesJson(evolution.parameter));
    const int target = SpeciesChoice(s.choices[0], evolution.target);
    targets.push(target >= 0 ? SpeciesJson(target) : SpeciesJson(evolution.target));
  }
  while (methods.a.size() < 5) { methods.push(0); parameters.push(0); targets.push(0); }
  row.set("sinka.kind", std::move(methods));
  row.set("sinka.buff", std::move(parameters));
  row.set("sinka.pokemonDataId", std::move(targets));
  return row;
}
}

std::string App::SpeciesTarget() {
  std::lock_guard<std::mutex> lock(bg_.mutex);
  return bg_.haveVerdict ? em::MakeTarget(bg_.verdict.gameId, Lower(bg_.verdict.edition)) : game_.textureGameId;
}

static std::string SpeciesFormState(const auto& s) {
  std::ostringstream out;
  out << std::quoted(s.name) << std::quoted(s.id) << std::quoted(s.base)
      << std::quoted(s.category) << std::quoted(s.description)
      << s.type1 << ' ' << s.type2 << ' ' << s.height << ' ' << s.weight << ' ' << s.useConversion << s.removeModel;
  for (auto n : s.stats) out << ' ' << n;
  for (const auto& value : s.abilities) out << std::quoted(value);
  for (const auto& move : s.moves) out << 'm' << move.level << std::quoted(move.name);
  for (const auto& e : s.evolutions)
    out << 'e' << e.method << ' ' << e.parameter << std::quoted(e.target) << std::quoted(e.item);
  for (size_t i=0;i<s.assets.size();++i) out << 'a' << std::quoted(s.assets[i]) << s.removedAssets[i];
  for (const auto& e : s.encounters)
    out << 's' << std::quoted(e.group) << e.spot << ' ' << e.slot << ' ' << e.minimum << ' ' << e.maximum << ' ' << e.chance << ' ' << e.baitRate << std::quoted(e.species);
  return out.str();
}

App::SpeciesEditor App::LoadSpeciesEdit(const std::string& mod, const std::string& species) {
  const auto& s = species_;
  const auto disc = DiscPath();
  if (disc.empty() || s.choices[0].empty() || !game_.editorSpeciesRow)
    throw std::runtime_error(Tr("Choose a readable XD disc before opening a Pokémon."));
  SpeciesEditor next;
  next.choices = s.choices;
  next.spotRows = s.spotRows;
  next.spotPacks = s.spotPacks;
  next.catalogDisc = next.editDisc = disc;
  next.editTarget = SpeciesTarget();
  SpeciesJson source, inherited;
  if (mod.empty()) {
    next.editNumber = SpeciesChoice(next.choices[0], species);
    if (next.editNumber <= 0) throw std::runtime_error(Tr("The Pokémon was not found on this disc."));
    next.base = next.editKey = "#" + std::to_string(next.editNumber);
    next.id = "pokemon-override-" + std::to_string(next.editNumber);
    next.editFile = "data/species.json";
    next.editTable = "pokemon";
    inherited = SpeciesJson::parse(game_.editorSpeciesRow(disc, next.editNumber));
    std::error_code ec;
    const auto folder = game_.modsFolder / PathOf(next.id);
    if (fs::exists(folder, ec)) {
      const auto mods = fs::canonical(game_.modsFolder);
      next.editRoot = mods / PathOf(next.id);
      next.editManifest = ReadSpeciesFile(next.editRoot / "mod.json");
      auto manifest = SpeciesJson::parse(next.editManifest);
      if (SpeciesField(manifest, "id").s != next.id || SpeciesField(manifest, "game").s != next.editTarget ||
          SpeciesInt(SpeciesField(manifest, "_species_override"), 0) != next.editNumber)
        throw std::runtime_error(Tr("Another mod already uses this override's folder name."));
      next.editSource = ReadSpeciesFile(next.editRoot / next.editFile);
      const auto data = SpeciesJson::parse(next.editSource);
      source = SpeciesField(SpeciesField(data, next.editTable), next.editKey);
      auto words = SpeciesField(inherited, "text");
      for (const char* field : kSpeciesTextFields) {
        const auto key = SpeciesField(SpeciesField(inherited, "_messageIds"), field).i;
        const auto& value = SpeciesField(SpeciesField(data, "text"), "#" + std::to_string(key));
        if (key && value.kind == SpeciesJson::Str) words.set(field, value);
      }
      source.set("text", std::move(words));
    }
  } else {
    const auto entries = LocalSpecies(game_.modsFolder, found_, SpeciesTarget());
    const auto matches = [&](const auto& entry) { return Lower(entry.mod) == Lower(mod) && Lower(entry.key) == Lower(species); };
    const auto entry = std::find_if(entries.begin(), entries.end(), matches);
    if (entry == entries.end() || std::count_if(entries.begin(), entries.end(), matches) != 1)
      throw std::runtime_error(Tr("Choose a Pokémon defined once in a local mod."));
    next.id = entry->mod;
    next.editFile = entry->file;
    next.editRoot = entry->root;
    for (const auto& local : entries)
      if (local.root == next.editRoot && Lower(local.key) != Lower(entry->key) &&
          std::count_if(entries.begin(), entries.end(), [&](const auto& other) {
            return other.root == local.root && Lower(other.key) == Lower(local.key);
          }) == 1) next.encounterSpecies.push_back(local.key);
    next.editKey = entry->key;
    next.editTable = entry->table;
    next.editSource = ReadSpeciesFile(next.editRoot / next.editFile);
    next.editManifest = ReadSpeciesFile(next.editRoot / "mod.json");
    const auto data = SpeciesJson::parse(next.editSource);
    source = SpeciesField(SpeciesField(SpeciesField(data, "add"), next.editTable), next.editKey);
    next.base = SpeciesRef(SpeciesField(source, "copy"));
    const int base = SpeciesChoice(next.choices[0], next.base);
    if (base > 0) inherited = SpeciesJson::parse(game_.editorSpeciesRow(disc, base));
  }
  if (!next.editRoot.empty()) next.editSnapshot = SnapshotSpecies(next.editRoot);
  auto value = [&](const std::string& field) -> const SpeciesJson& {
    if (const auto* present = source.find(field)) return *present;
    return SpeciesField(inherited, field);
  };
  const auto& text = next.editNumber ? value("text") : SpeciesField(source, "text");
  next.name = text.find("name") ? SpeciesField(text, "name").s : next.editNumber ? SpeciesField(value("text"), "name").s : next.editKey;
  next.category = text.find("typeName") ? SpeciesField(text, "typeName").s : SpeciesField(SpeciesField(inherited, "text"), "typeName").s;
  next.description = text.find("doc") ? SpeciesField(text, "doc").s : SpeciesField(SpeciesField(inherited, "text"), "doc").s;
  for (size_t i = 0; i < next.editTextIds.size(); ++i)
    next.editTextIds[i] = uint32_t(SpeciesField(SpeciesField(inherited, "_messageIds"), kSpeciesTextFields[i]).i);
  next.height = SpeciesInt(value("height"), next.height);
  next.weight = SpeciesInt(value("weight"), next.weight);
  const auto types = SpeciesEffectiveArray(source, inherited, "zokuseiDataId", 2);
  auto typeNumber = [&](size_t slot, int fallback) {
    const auto& type = types.a[slot];
    if (type.kind == SpeciesJson::Str) {
      const auto label = Lower(type.s);
      for (int i = 0; i < int(std::size(kSpeciesTypes)); ++i)
        if (Lower(kSpeciesTypes[i]) == label) return i;
    }
    return SpeciesInt(type, fallback);
  };
  next.type1 = typeNumber(0, next.type1);
  next.type2 = typeNumber(1, next.type1);
  if (next.type1 == next.type2) next.type2 = -1;
  const auto stats = SpeciesEffectiveArray(source, inherited, "basisStatus", 12);
  for (size_t i = 0; i < next.stats.size(); ++i) {
    const std::string field = std::string("basisStatus[0].") + kSpeciesStatFields[i];
    next.stats[i] = SpeciesInt(SpeciesField(source, field),
                               SpeciesInt(stats.a[i], SpeciesInt(SpeciesField(inherited, field), next.stats[i])));
  }
  const auto abilities = SpeciesEffectiveArray(source, inherited, "tokuseiDataId", 2);
  for (size_t i = 0; i < next.abilities.size(); ++i) next.abilities[i] = SpeciesRef(abilities.a[i]);
  next.moves.clear();
  const auto moves = SpeciesEffectiveArray(source, inherited, "waza.dataId", 20);
  const auto levels = SpeciesEffectiveArray(source, inherited, "waza.level", 20);
  for (size_t i = 0; i < 20; ++i) {
    const auto move = SpeciesRef(moves.a[i]);
    if (!move.empty() && move != "#0") next.moves.push_back({SpeciesInt(levels.a[i], 1), move});
  }
  const auto kinds = SpeciesEffectiveArray(source, inherited, "sinka.kind", 5);
  const auto parameters = SpeciesEffectiveArray(source, inherited, "sinka.buff", 5);
  const auto targets = SpeciesEffectiveArray(source, inherited, "sinka.pokemonDataId", 5);
  for (size_t i = 0; i < 5; ++i) {
    const int kind = SpeciesInt(kinds.a[i], 0);
    if (!kind) continue;
    const auto method = std::find(std::begin(kSpeciesEvolutionMethods), std::end(kSpeciesEvolutionMethods), kind);
    const auto& parameter = parameters.a[i];
    next.evolutions.push_back({method == std::end(kSpeciesEvolutionMethods) ? 1000 + kind : int(method - std::begin(kSpeciesEvolutionMethods)),
                               SpeciesInt(parameter, 0), SpeciesRef(targets.a[i]), SpeciesRef(parameter)});
  }
  for (size_t i = 0; i < next.existingAssets.size(); ++i) next.existingAssets[i] = SpeciesField(source, kSpeciesAssets[i].field).s;
  next.existingModel = SpeciesField(source, "model").s;
  next.editBaseline = SpeciesEditFields(next);
  if (!next.editRoot.empty()) ReadSpeciesEncounters(next.editRoot, next);
  next.originalFields = SpeciesFormState(next);
  return next;
}

void App::OpenSpeciesEdit(const std::string& mod, const std::string& species) {
  auto next = LoadSpeciesEdit(mod, species);
  next.message = Fmt(Tr("Opened %s"), next.name.c_str());
  Log("species: " + next.message);
  {
    std::lock_guard<std::mutex> lock(pickMutex_);
    species_ = std::move(next);
  }
}

void App::WriteSpeciesEdit(const fs::path& folder, bool trial, const SpeciesEditor& s) {
  const auto& m = modelEdit_;
  if (s.editDisc != DiscPath()) throw std::runtime_error(Tr("Reopen the Pokémon using the current disc."));
  auto data = s.editSource.empty() ? SpeciesJson::object() : SpeciesJson::parse(s.editSource);
  const auto originalManifest = s.editManifest.empty() ? SpeciesJson::object() : SpeciesJson::parse(s.editManifest);
  auto manifest = originalManifest;
  if (s.editManifest.empty() || trial) {
    manifest = SpeciesJson::object();
    manifest.set("id", trial ? "editor_trial" : s.id);
    manifest.set("name", s.name);
    manifest.set("version", "1.0");
    manifest.set("game", s.editTarget);
    manifest.set("applies", "new_playthrough");
    if (s.editNumber) manifest.set("_species_override", s.editNumber);
  }
  auto& outer = s.editNumber ? data : *data.find("add");
  if (!outer.find(s.editTable)) outer.set(s.editTable, SpeciesJson::object());
  auto& table = *outer.find(s.editTable);
  if (!table.find(s.editKey)) table.set(s.editKey, SpeciesJson::object());
  auto row = *table.find(s.editKey);
  auto fields = SpeciesEditFields(s);
  auto words = SpeciesField(row, "text");
  auto discWords = SpeciesField(data, "text");
  if (words.kind != SpeciesJson::Obj) words = SpeciesJson::object();
  if (discWords.kind != SpeciesJson::Obj) discWords = SpeciesJson::object();
  for (size_t i = 0; i < std::size(kSpeciesTextFields); ++i) {
    const auto* key = kSpeciesTextFields[i];
    const auto& text = SpeciesField(SpeciesField(fields, "text"), key);
    if (text.s == SpeciesField(SpeciesField(s.editBaseline, "text"), key).s) continue;
    if (i == 0 && (text.s.empty() || text.s.size() > 48 || text.s.find_first_of("\r\n\t") != std::string::npos))
      throw std::runtime_error(Tr("Enter a species name of up to 48 UTF-8 bytes."));
    if (game_.modRules && game_.modRules->checkMessageText) {
      std::string why;
      if (!game_.modRules->checkMessageText(text.s, why)) throw std::runtime_error(why);
    }
    if (s.editNumber) {
      if (!s.editTextIds[i]) throw std::runtime_error(Tr("This message is shared by the disc and cannot be changed here."));
      discWords.set("#" + std::to_string(s.editTextIds[i]), text);
    } else {
      words.set(key, text);
    }
  }
  if (!s.editNumber && !words.o.empty()) row.set("text", std::move(words));
  if (!s.editNumber && SpeciesRef(SpeciesField(row, "copy")) != s.base) {
    const int base = SpeciesChoice(s.choices[0], s.base);
    if (base <= 0) throw std::runtime_error(Tr("Choose a base species from your disc."));
    row.set("copy", "#" + std::to_string(base));
  }
  auto changed = [&](const std::string& key) {
    return SpeciesField(fields, key).dump() != SpeciesField(s.editBaseline, key).dump();
  };
  const bool movesChanged = changed("waza.level") || changed("waza.dataId");
  const bool evolutionsChanged = changed("sinka.kind") || changed("sinka.buff") || changed("sinka.pokemonDataId");
  for (const auto& [key, field] : fields.o) {
    if (key == "text" || !(key.starts_with("waza.") ? movesChanged : key.starts_with("sinka.") ? evolutionsChanged : changed(key))) continue;
    if (field.kind == SpeciesJson::Arr && std::any_of(field.a.begin(), field.a.end(), [](const auto& entry) {
          return entry.kind == SpeciesJson::Str && entry.s.empty();
        })) throw std::runtime_error(Tr("Choose a value for every move and evolution entry."));
    if (field.kind == SpeciesJson::Arr) {
      std::erase_if(row.o, [&](const auto& pair) { return SpeciesArrayIndex(pair.first, key, int(field.a.size())) >= 0; });
    }
    row.set(key, field);
  }
  auto copyTrial = [&](const std::string& asset) {
    if (!trial || s.editRoot.empty() || asset.empty()) return;
    const auto rel = PathOf(asset);
    if (rel.is_absolute() || rel.has_root_name() || std::any_of(rel.begin(), rel.end(), [](const auto& part) {
          return part == ".." || part == ".";
        })) return;
    fs::path source;
    if (!em::ResolveLayoutFile(s.editRoot, s.editTarget, asset, source) ||
        !fs::is_regular_file(source) || fs::canonical(source) != source) return;
    fs::create_directories((folder / rel).parent_path());
    fs::copy_file(source, folder / rel, fs::copy_options::overwrite_existing);
  };
  for (size_t i = 0; i < s.assets.size(); ++i) {
    if (!trial && s.editNumber && (s.removedAssets[i] || !s.assets[i].empty())) {
      const auto& old = s.existingAssets[i];
      const auto prefix = std::string(i == 2 ? "sounds/" : i == 0 ? "textures/icons/" : "textures/faces/") + s.id + "-";
      const auto ext = i == 2 ? ".wav" : ".png";
      if (old.starts_with(prefix) && old.ends_with(ext) && old.find_first_not_of("0123456789", prefix.size()) == old.rfind('.'))
        fs::remove(folder / PathOf(old));
    }
    if (s.removedAssets[i]) EraseSpeciesField(row, kSpeciesAssets[i].field);
    if (!s.assets[i].empty()) {
      const std::string relative = std::string(i == 2 ? "sounds/" : i == 0 ? "textures/icons/" : "textures/faces/") +
                                   s.id + "-" + std::to_string(SDL_GetPerformanceCounter()) + (i == 2 ? ".wav" : ".png");
      CopySpeciesAsset(PathOf(s.assets[i]), folder / PathOf(relative), i == 2);
      row.set(kSpeciesAssets[i].field, relative);
    } else if (!s.removedAssets[i]) copyTrial(s.existingAssets[i]);
  }
  if (s.editNumber && !trial && (s.useConversion || s.removeModel) &&
      s.existingModel == "models/species.pkx" && SpeciesField(SpeciesField(manifest,"make"),"script").s == "make/model.luau") {
    if (!WizardSpeciesRecipe(folder)) throw std::runtime_error(Tr("This model uses an edited build script. Keep it or edit the script directly."));
    EraseSpeciesField(manifest, "make");
    fs::remove(folder / "make/model.luau");
    fs::remove(folder / "make/species.skin");
    WriteSpeciesJson(folder / "mod.json", manifest);
  }
  if (!trial && s.editManifest.empty()) WriteSpeciesJson(folder / "mod.json", manifest);
  if (s.removeModel) {
    EraseSpeciesField(row, "model");
  } else if (s.useConversion) {
    if (!m.valid || m.process || m.previewQueued || m.importFitDirty || m.bytes > 614400 ||
        m.mesh.empty() || m.base.extension() != ".fsys" || !m.swaps.empty() ||
        std::any_of(m.donors.begin(), m.donors.end(), [](const auto& donor) { return !donor.empty(); }))
      throw std::runtime_error(Tr("Convert a mesh using a disc base before attaching it."));
    if (!trial && !s.editNumber && s.existingModel == "models/species.pkx") {
      const auto local = LocalSpecies(game_.modsFolder, found_, SpeciesTarget());
      if (std::count_if(local.begin(), local.end(), [&](const auto& entry) { return entry.root == s.editRoot; }) != 1)
        throw std::runtime_error(Tr("This model recipe belongs to a mod with multiple Pokémon."));
    }
    row.set("model", "models/species.pkx");
    if (trial) {
      fs::create_directories(folder / "models");
      fs::copy_file(m.work / "preview.pkx", folder / "models/species.pkx");
    } else {
      fs::path backup;
      if (!SaveModelRecipe(folder, m.work, Utf8(m.base), "species", backup))
        throw std::runtime_error(Tr("Could not write the local rebuild recipe."));
    }
  } else {
    copyTrial(s.existingModel);
    if (trial && s.existingModel == "models/species.pkx" && !fs::exists(folder / PathOf(s.existingModel))) {
      copyTrial("make/model.luau");
      copyTrial("make/species.skin");
      const auto& make = SpeciesField(originalManifest, "make");
      if (fs::exists(folder / "make/model.luau") && fs::exists(folder / "make/species.skin") &&
          SpeciesField(make, "script").s == "make/model.luau") manifest.set("make", make);
    }
  }
  if (trial) {
    data = SpeciesJson::object();
    auto trialTable = SpeciesJson::object();
    trialTable.set(s.editKey, std::move(row));
    if (s.editNumber) data.set(s.editTable, std::move(trialTable));
    else data.set("add", SpeciesJson::object()).set(s.editTable, std::move(trialTable));
  } else {
    table.set(s.editKey, std::move(row));
  }
  if (s.editNumber && !discWords.o.empty()) data.set("text", std::move(discWords));
  if (trial) WriteSpeciesJson(folder / "mod.json", manifest);
  WriteSpeciesJson(folder / (trial ? fs::path("data/model.json") : s.editFile), data);
}
