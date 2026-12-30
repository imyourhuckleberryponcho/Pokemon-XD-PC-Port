namespace {
constexpr const char* kSpeciesSpotNames[] = {"Rock", "Oasis", "Cave"};
constexpr const char* kSpeciesSpotTables[] = {"esabapokemondata_E1", "esabapokemondata_E2", "esabapokemondata_E3"};
constexpr const char* kSpeciesSpotFile = "data/zz-encounters.json";
constexpr const char* kSpeciesPackSpotFile = "spot-overrides.json";
constexpr const char* kSpeciesPackGroups[] = {"gen4", "gen5", "gen6", "gen7", "alola"};

const PackGroup* SpeciesSpotPack(const auto& project, const std::string& group) {
  const auto found = std::find_if(project.spotPacks.begin(), project.spotPacks.end(),
                                 [&](const auto& pack) { return pack.id == group; });
  return found == project.spotPacks.end() ? nullptr : &*found;
}

struct SpeciesSpotRow {
  int slot, minimum, maximum, chance;
  uint32_t baitRate;
  std::string species;
};

std::vector<SpeciesSpotRow> SpeciesSpotRows(const auto& project, int spot, const std::string& group) {
  std::vector<SpeciesSpotRow> result;
  if (group.empty()) {
    for (const auto& row : project.spotRows[spot])
      result.push_back({static_cast<int>(result.size()), row.minimum, row.maximum, row.chance,
                        row.baitRate, "#" + std::to_string(row.species)});
  } else if (const auto* pack = SpeciesSpotPack(project, group)) {
    for (const auto& row : pack->spots[spot])
      result.push_back({std::stoi(row.id.substr(1)), row.minimum, row.maximum, row.chance,
                        row.baitRate, row.defaultSpecies});
  }
  return result;
}

const std::string* SpeciesSpotPackSpecies(const auto& project, const std::string& ref) {
  const auto key = Lower(ref);
  for (const auto& pack : project.spotPacks) {
    const auto found = std::find_if(pack.species.begin(), pack.species.end(),
                                    [&](const auto& item) { return Lower(item) == key; });
    if (found != pack.species.end()) return &*found;
  }
  return nullptr;
}

std::string SpeciesSpotCurrent(const auto& project) {
  return project.editKey.empty() ? project.name : project.editKey;
}

std::string SpeciesSpotRef(const auto& project, const std::string& ref) {
  return ref.empty() ? SpeciesSpotCurrent(project) : ref;
}

template <typename Project>
std::string SpeciesSpotLayout(const Project& project, int spot, const std::string& group, std::vector<int>& chances) {
  const auto rows = SpeciesSpotRows(project, spot, group);
  if (rows.empty()) return Tr("Choose an encounter slot from an installed Poké Spot pool.");
  std::vector<const typename Project::Encounter*> assignments(rows.size());
  for (const auto& entry : project.encounters) {
    if (entry.spot != spot || entry.group != group) continue;
    const auto row = std::find_if(rows.begin(), rows.end(), [&](const auto& candidate) { return candidate.slot == entry.slot; });
    if (row == rows.end()) {
      if (!group.empty()) continue;
      return Tr("Choose an encounter slot from an installed Poké Spot pool.");
    }
    const auto index = static_cast<size_t>(row - rows.begin());
    if (assignments[index]) return Tr("Only one Pokémon can be assigned to each slot.");
    if (entry.minimum < 1 || entry.maximum > 100 || entry.minimum > entry.maximum)
      return Tr("Set a level range from 1 to 100 with the minimum first.");
    if (entry.baitRate == 0 || entry.baitRate > UINT16_MAX)
      return Tr("Set a bait consumption rate from 1 to 65535 steps.");
    if (entry.chance < 1 || entry.chance > 100)
      return Tr("Set each encounter chance from 1% to 100%.");
    if (SpeciesSpotRef(project, entry.species).empty())
      return Tr("Give the Pokémon a name before assigning it to an encounter.");
    assignments[index] = &entry;
  }

  chances.resize(rows.size());
  int total = 0;
  int fixed = 0;
  int unassigned = 0;
  int weight = 0;
  std::set<std::string> species;
  for (size_t i = 0; i < rows.size(); ++i) {
    const auto* entry = assignments[i];
    const auto& row = rows[i];
    chances[i] = entry ? entry->chance : row.chance;
    total += chances[i];
    if (entry) fixed += entry->chance;
    else if (row.chance > 0) {
      ++unassigned;
      weight += row.chance;
    }
    if (chances[i] == 0) continue;
    const auto ref = entry ? SpeciesSpotRef(project, entry->species) : row.species;
    if (!species.insert(Lower(ref)).second)
      return Tr("Each Pokémon can appear only once in this Poké Spot pool.");
  }
  if (unassigned == 0 && fixed != 100)
    return Tr("Set the assigned encounter chances to a total of 100%.");
  if (fixed + unassigned > 100)
    return Tr("Leave at least 1% for every unassigned encounter.");
  if (total == 100) return {};

  const int room = 100 - fixed - unassigned;
  int remaining = room;
  std::vector<std::pair<int, size_t>> remainders;
  for (size_t i = 0; i < rows.size(); ++i) {
    if (assignments[i] || rows[i].chance == 0) continue;
    const int share = rows[i].chance * room;
    chances[i] = 1 + share / weight;
    remaining -= share / weight;
    remainders.emplace_back(share % weight, i);
  }
  std::stable_sort(remainders.begin(), remainders.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
  for (int i = 0; i < remaining; ++i) ++chances[remainders[i].second];
  return {};
}

int SpeciesSpotNumber(const std::string& value) {
  for (int i = 0; i < int(std::size(kSpeciesSpotNames)); ++i)
    if (Lower(value) == Lower(kSpeciesSpotNames[i]) || value == std::to_string(i + 1)) return i;
  return -1;
}

std::runtime_error SpeciesSpotReadError() {
  return std::runtime_error(Tr("The saved Poké Spot assignments could not be read."));
}

studio::Json LoadSpeciesSpotFile(const fs::path& file) {
  const auto status = fs::symlink_status(file);
  if (status.type() == fs::file_type::not_found) return studio::Json::object();
  if (!fs::is_regular_file(status) || fs::file_size(file) > 64 * 1024) throw SpeciesSpotReadError();
  std::ifstream in(file, std::ios::binary);
  if (!in) throw SpeciesSpotReadError();
  auto data = studio::Json::parse(std::string(std::istreambuf_iterator<char>(in), {}));
  if (data.kind != studio::Json::Obj) throw SpeciesSpotReadError();
  return data;
}

bool IsWizardSpeciesSpot(const studio::Json& table) {
  bool hasAssignment = false;
  for (const auto& [slot, row] : table.o) {
    if (row.kind != studio::Json::Obj || slot.size() < 2 || slot.front() != '#' ||
        slot.find_first_not_of("0123456789", 1) != std::string::npos) return false;
    if (row.find("id")) {
      if (row.o.size() != 4 || !row.find("minLevel") || !row.find("maxLevel") || !row.find("prob, rate")) return false;
      hasAssignment = true;
    } else if (row.o.size() != 1 || !row.find("prob, rate[0]")) {
      return false;
    }
  }
  return hasAssignment;
}

studio::Json SpeciesSpotPatch(const auto& entry, const std::string& species) {
  auto row = studio::Json::object();
  row.set("id", species);
  row.set("minLevel", entry.minimum);
  row.set("maxLevel", entry.maximum);
  auto& odds = row.set("prob, rate", studio::Json::array());
  odds.push(entry.chance);
  odds.push(entry.baitRate);
  return row;
}
}

bool App::SpeciesEncounterScript(const std::string& key, const std::string& value) {
  auto& s = species_;
  if (key != "encounter" && key != "testencounter" && key != "removeencounter") return false;
  if (key == "testencounter" && value == "first") {
    s.testSpot = s.testSlot = -1;
    s.testGroup.clear();
    s.action = "encounter";
    return true;
  }
  std::istringstream fields(value);
  std::string spot;
  std::string group;
  int slot = 0;
  if (std::getline(fields, spot, ',')) {
    fields >> std::ws;
    if (std::isalpha(static_cast<unsigned char>(fields.peek()))) {
      std::getline(fields, group, ',');
      group = Lower(group);
    }
  }
  const bool known = group.empty() || std::find(std::begin(kSpeciesPackGroups), std::end(kSpeciesPackGroups), group) != std::end(kSpeciesPackGroups);
  if (known && (fields >> slot) && slot > 0) {
    const int spotId = SpeciesSpotNumber(spot);
    if (spotId >= 0) {
      const auto matches = [&](const auto& row) { return row.spot == spotId && row.slot == slot - 1 && row.group == group; };
      if (key == "testencounter" && (fields >> std::ws).eof()) {
        s.testSpot = spotId;
        s.testSlot = slot - 1;
        s.testGroup = group;
        s.action = "encounter";
        return true;
      }
      if (key == "removeencounter" && (fields >> std::ws).eof()) {
        std::erase_if(s.encounters, matches);
        return true;
      }
      SpeciesEditor::Encounter entry;
      entry.spot = spotId;
      entry.slot = slot - 1;
      entry.group = group;
      int64_t rate = 0;
      char a, b, c, d;
      const auto rows = SpeciesSpotRows(s, spotId, group);
      const bool available = std::any_of(rows.begin(), rows.end(), [&](const auto& row) { return row.slot == entry.slot; });
      if (key == "encounter" && available && (fields >> a >> entry.minimum >> b >> entry.maximum >> c >> entry.chance >> d >> rate) &&
          a == ',' && b == ',' && c == ',' && d == ',' && rate >= 0 && rate <= UINT32_MAX) {
        entry.baitRate = static_cast<uint32_t>(rate);
        fields >> std::ws;
        bool valid = fields.eof();
        if (fields.peek() == ',') {
          fields.get();
          std::string ref;
          std::getline(fields >> std::ws, ref);
          ref.erase(ref.find_last_not_of(" \t\r\n") + 1);
          const int number = SpeciesChoice(s.choices[0], ref);
          const auto local = std::find_if(s.encounterSpecies.begin(), s.encounterSpecies.end(),
                                          [&](const auto& name) { return Lower(name) == Lower(ref); });
          if (number > 0) {
            entry.species = "#" + std::to_string(number);
            valid = true;
          } else if (local != s.encounterSpecies.end()) {
            entry.species = *local;
            valid = true;
          } else if (const auto* installed = group.empty() ? nullptr : SpeciesSpotPackSpecies(s, ref)) {
            entry.species = *installed;
            valid = true;
          } else {
            valid = !ref.empty() && Lower(ref) == Lower(SpeciesSpotCurrent(s));
          }
        }
        if (valid) {
          if (Lower(entry.species) == Lower(SpeciesSpotCurrent(s))) entry.species.clear();
          const auto old = std::find_if(s.encounters.begin(), s.encounters.end(), matches);
          if (old == s.encounters.end()) s.encounters.push_back(std::move(entry));
          else *old = std::move(entry);
          s.encounterSpot = spotId;
          s.encounterSlot = slot - 1;
          s.encounterGroup = group;
          return true;
        }
      }
    }
  }
  s.message = Tr("Use a spot name, optional pack group and slot number, plus minimum level, maximum level, chance, bait rate and optional Pokémon when assigning an encounter.");
  Log("species: " + s.message);
  return true;
}

void App::WriteSpeciesEncounters(const fs::path& folder) {
  const auto& s = species_;
  const auto file = folder / kSpeciesSpotFile;
  auto data = LoadSpeciesSpotFile(file);
  const bool removed = std::erase_if(data.o, [](const auto& pair) {
    return std::find(std::begin(kSpeciesSpotTables), std::end(kSpeciesSpotTables), pair.first) != std::end(kSpeciesSpotTables) &&
           IsWizardSpeciesSpot(pair.second);
  }) != 0;
  const bool standard = std::any_of(s.encounters.begin(), s.encounters.end(), [](const auto& entry) { return entry.group.empty(); });
  for (int spot = 0; spot < int(std::size(kSpeciesSpotTables)); ++spot) {
    if (std::none_of(s.encounters.begin(), s.encounters.end(), [&](const auto& entry) { return entry.spot == spot && entry.group.empty(); })) continue;
    if (data.find(kSpeciesSpotTables[spot]))
      throw std::runtime_error(Fmt(Tr("This mod already has a different assignment at the %s Poké Spot."), Tr(kSpeciesSpotNames[spot])));
    const auto& rows = s.spotRows[spot];
    std::vector<int> chances;
    const auto problem = SpeciesSpotLayout(s, spot, {}, chances);
    if (!problem.empty()) throw std::runtime_error(Fmt(Tr("%s Poké Spot. %s"), Tr(kSpeciesSpotNames[spot]), problem.c_str()));
    auto table = studio::Json::object();
    for (size_t i = 0; i < rows.size(); ++i) {
      const auto entry = std::find_if(s.encounters.begin(), s.encounters.end(), [&](const auto& e) {
        return e.spot == spot && e.slot == int(i) && e.group.empty();
      });
      auto row = studio::Json::object();
      if (entry != s.encounters.end()) {
        row = SpeciesSpotPatch(*entry, SpeciesSpotRef(s, entry->species));
      } else if (chances[i] != rows[i].chance) {
        row.set("prob, rate[0]", chances[i]);
      }
      if (!row.o.empty()) table.set("#" + std::to_string(i), std::move(row));
    }
    data.set(kSpeciesSpotTables[spot], std::move(table));
  }
  if (removed || standard) {
    if (data.o.empty()) fs::remove(file);
    else WriteSpeciesJson(file, data);
  }

  const auto packFile = folder / kSpeciesPackSpotFile;
  auto packs = LoadSpeciesSpotFile(packFile);
  const auto previous = packs.dump(0);
  for (int spot = 0; spot < int(std::size(kSpeciesSpotTables)); ++spot) {
    auto* groups = packs.find(kSpeciesSpotTables[spot]);
    if (groups && groups->kind != studio::Json::Obj) throw SpeciesSpotReadError();
    for (const char* group : kSpeciesPackGroups) {
      if (groups) std::erase_if(groups->o, [&](const auto& pair) {
        return pair.first == group && IsWizardSpeciesSpot(pair.second);
      });
      const auto belongs = [&](const auto& entry) { return entry.spot == spot && entry.group == group; };
      if (std::none_of(s.encounters.begin(), s.encounters.end(), belongs)) continue;
      auto table = studio::Json::object();
      if (const auto* pack = SpeciesSpotPack(s, group); pack && !pack->spots[spot].empty()) {
        std::vector<int> chances;
        const auto problem = SpeciesSpotLayout(s, spot, group, chances);
        if (!problem.empty())
          throw std::runtime_error(Fmt(Tr("%s Poké Spot. %s"), Tr(kSpeciesSpotNames[spot]), problem.c_str()));
      }
      for (const auto& entry : s.encounters) {
        if (belongs(entry)) table.set("#" + std::to_string(entry.slot), SpeciesSpotPatch(entry, SpeciesSpotRef(s, entry.species)));
      }
      if (!groups) groups = &packs.set(kSpeciesSpotTables[spot], studio::Json::object());
      if (groups->find(group))
        throw std::runtime_error(Fmt(Tr("This mod already has a different assignment at the %s Poké Spot."), Tr(kSpeciesSpotNames[spot])));
      groups->set(group, std::move(table));
    }
  }
  std::erase_if(packs.o, [](const auto& pair) { return pair.second.kind == studio::Json::Obj && pair.second.o.empty(); });
  if (packs.dump(0) != previous) {
    if (packs.o.empty()) fs::remove(packFile);
    else WriteSpeciesJson(packFile, packs);
  }
}

void App::ReadSpeciesEncounters(const fs::path& folder, SpeciesEditor& project) {
  const auto data = LoadSpeciesSpotFile(folder / kSpeciesSpotFile);
  const auto packs = LoadSpeciesSpotFile(folder / kSpeciesPackSpotFile);
  const auto current = Lower(SpeciesSpotCurrent(project));
  std::vector<SpeciesEditor::Encounter> entries;
  const auto readTable = [&](int spot, const studio::Json* table, const std::string& group) {
    if (!table || !IsWizardSpeciesSpot(*table)) return;
    for (const auto& [key, row] : table->o) {
      const auto* id = row.find("id");
      if (!id) continue;
      char* end = nullptr;
      const long slot = std::strtol(key.c_str() + 1, &end, 10);
      const auto* low = row.find("minLevel");
      const auto* high = row.find("maxLevel");
      const auto* odds = row.find("prob, rate");
      const auto valid = [](const studio::Json* v, int64_t max) {
        return v && v->kind == studio::Json::Int && v->i >= 1 && v->i <= max;
      };
      if (id->kind != studio::Json::Str || id->s.empty() || *end || slot < 0 || slot > 99 ||
          !valid(low, 100) || !valid(high, 100) || low->i > high->i ||
          !odds || odds->kind != studio::Json::Arr || odds->a.size() != 2 || !valid(&odds->a[0], 100) || !valid(&odds->a[1], UINT16_MAX))
        throw SpeciesSpotReadError();
      entries.push_back({spot, static_cast<int>(slot), static_cast<int>(low->i), static_cast<int>(high->i),
                         static_cast<int>(odds->a[0].i), static_cast<uint32_t>(odds->a[1].i),
                         Lower(id->s) == current ? std::string{} : id->s, group});
    }
  };
  for (int spot = 0; spot < int(std::size(kSpeciesSpotTables)); ++spot) {
    readTable(spot, data.find(kSpeciesSpotTables[spot]), {});
    const auto* groups = packs.find(kSpeciesSpotTables[spot]);
    if (!groups || groups->kind != studio::Json::Obj) continue;
    for (const char* group : kSpeciesPackGroups) readTable(spot, groups->find(group), group);
  }
  project.encounters = std::move(entries);
  if (!project.encounters.empty()) {
    project.encounterSpot = project.encounters.front().spot;
    project.encounterSlot = project.encounters.front().slot;
    project.encounterGroup = project.encounters.front().group;
  }
}

int App::WriteSpeciesEncounterTrial(const fs::path& folder, const SpeciesEditor::Encounter& entry) {
  const auto& s = species_;
  std::vector<int> chances;
  const auto problem = SpeciesSpotLayout(s, entry.spot, entry.group, chances);
  if (!problem.empty()) throw std::runtime_error(problem);

  const std::string ref = SpeciesSpotRef(s, entry.species);
  const int discSpecies = ref.starts_with('#') ? SpeciesChoice(s.choices[0], ref) : -1;
  if (entry.species.empty()) {
    WriteSpeciesProject(folder, true);
  } else if (discSpecies > 0 || (!entry.group.empty() && SpeciesSpotPackSpecies(s, ref))) {
    auto manifest = studio::Json::object();
    manifest.set("id", "editor_trial");
    manifest.set("name", "Poké Spot Trial");
    manifest.set("version", "1.0");
    manifest.set("game", SpeciesTarget());
    manifest.set("applies", "new_playthrough");
    WriteSpeciesJson(folder / "mod.json", manifest);
    WriteSpeciesJson(folder / "data/model.json", studio::Json::object());
  } else {
    WriteSpeciesEdit(folder, true, LoadSpeciesEdit(s.id, ref));
  }
  auto data = studio::Json::object();
  auto& table = data.set(kSpeciesSpotTables[entry.spot], studio::Json::object());
  auto& assignments = entry.group.empty() ? table : table.set(entry.group, studio::Json::object());
  assignments.set("#" + std::to_string(entry.slot), SpeciesSpotPatch(entry, ref));
  WriteSpeciesJson(folder / (entry.group.empty() ? kSpeciesSpotFile : kSpeciesPackSpotFile), data);
  if (discSpecies > 0) return discSpecies;
  return entry.group.empty() ? 415 : 0;
}

void App::DrawSpeciesEncounters() {
  auto& s = species_;
  const bool locked = s.saved && s.editFile.empty();
  ImGui::TextWrapped("%s", Tr("Select a pool and slot to choose its Pokémon. Unassigned encounters share the remaining chance within that pool."));
  const char* names[] = {Tr("Rock"), Tr("Oasis"), Tr("Cave")};
  ImGui::SetNextItemWidth(170 * scale_);
  if (ImGui::Combo(Tr("Poké Spot"), &s.encounterSpot, names, int(std::size(names)))) s.encounterSlot = -1;
  const auto* pack = SpeciesSpotPack(s, s.encounterGroup);
  const auto packLabel = [&](const PackGroup* item) { return item ? Tr(item->label.c_str()) : Tr("Standard"); };
  ImGui::SetNextItemWidth(170 * scale_);
  const char* poolLabel = !pack && !s.encounterGroup.empty() ? s.encounterGroup.c_str() : packLabel(pack);
  if (ImGui::BeginCombo(Tr("Encounter pool"), poolLabel)) {
    if (ImGui::Selectable(Tr("Standard"), s.encounterGroup.empty())) {
      s.encounterGroup.clear();
      s.encounterSlot = -1;
    }
    for (const char* group : kSpeciesPackGroups) {
      const auto* candidate = SpeciesSpotPack(s, group);
      const bool available = candidate && !candidate->spots[s.encounterSpot].empty();
      const bool saved = std::any_of(s.encounters.begin(), s.encounters.end(), [&](const auto& entry) {
        return entry.spot == s.encounterSpot && entry.group == group;
      });
      if (!available && !saved) continue;
      if (ImGui::Selectable(candidate ? packLabel(candidate) : group, s.encounterGroup == group)) {
        s.encounterGroup = group;
        s.encounterSlot = -1;
      }
    }
    ImGui::EndCombo();
  }
  const auto rows = SpeciesSpotRows(s, s.encounterSpot, s.encounterGroup);
  if (rows.empty()) {
    ImGui::TextWrapped("%s", s.encounterGroup.empty() ? Tr("Choose a readable XD disc to view this spot's encounter slots.") :
                                                      Tr("Install the matching Pokémon asset pack to view these slots."));
    if (!locked && !s.encounterGroup.empty() && ImGui::Button(Tr("Remove assignments in this pool"))) {
      std::erase_if(s.encounters, [&](const auto& entry) {
        return entry.spot == s.encounterSpot && entry.group == s.encounterGroup;
      });
    }
    return;
  }

  const auto belongs = [&](const auto& row) { return row.spot == s.encounterSpot && row.group == s.encounterGroup; };
  const auto matches = [&](const auto& row) { return belongs(row) && row.slot == s.encounterSlot; };
  const auto speciesName = [&](const std::string& ref) {
    if (ref.empty()) return s.name.empty() ? std::string(Tr("New Pokémon")) : s.name;
    for (const auto& [number, name] : s.choices[0]) if (ref == "#" + std::to_string(number)) return name;
    return ref;
  };
  if (pack) {
    const auto unavailable = [&](const auto& entry) {
      return belongs(entry) && std::none_of(rows.begin(), rows.end(), [&](const auto& row) { return row.slot == entry.slot; });
    };
    if (std::any_of(s.encounters.begin(), s.encounters.end(), unavailable)) {
      ImGui::TextWrapped("%s", Tr("Some saved slots are missing from this pack. Their assignments are kept but inactive."));
      if (!locked && ImGui::SmallButton(Tr("Remove inactive assignments in this pool"))) std::erase_if(s.encounters, unavailable);
    }
  }
  const bool hasAssignments = std::any_of(s.encounters.begin(), s.encounters.end(), belongs);
  std::vector<int> effective;
  const auto error = hasAssignments ? SpeciesSpotLayout(s, s.encounterSpot, s.encounterGroup, effective) : std::string{};
  const bool bars = ImGui::GetContentRegionAvail().x >= 440 * scale_;
  const float line = ImGui::GetTextLineHeight() + 2 * ImGui::GetStyle().CellPadding.y;
  if (ImGui::BeginTable("##discSpotRows", 4, ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg |
                        ImGuiTableFlags_BordersOuter | ImGuiTableFlags_NoSavedSettings,
                        {0, (1 + std::min(5.f, float(rows.size()))) * line + 5 * scale_})) {
    ImGui::TableSetupScrollFreeze(0, 1);
    ImGui::TableSetupColumn(Tr("Slot"), ImGuiTableColumnFlags_WidthFixed, 42 * scale_);
    ImGui::TableSetupColumn(Tr("Pokémon"), ImGuiTableColumnFlags_WidthStretch);
    ImGui::TableSetupColumn(Tr("Levels"), ImGuiTableColumnFlags_WidthFixed, 70 * scale_);
    ImGui::TableSetupColumn(Tr("Chance"), ImGuiTableColumnFlags_WidthFixed, (bars ? 130 : 65) * scale_);
    ImGui::TableHeadersRow();
    for (size_t i = 0; i < rows.size(); ++i) {
      const auto& row = rows[i];
      const auto assignment = std::find_if(s.encounters.begin(), s.encounters.end(),
                                           [&](const auto& entry) { return belongs(entry) && entry.slot == row.slot; });
      const bool assigned = assignment != s.encounters.end();
      const auto original = speciesName(row.species);
      const auto display = assigned ? speciesName(assignment->species) : original;
      const int chance = !effective.empty() && error.empty() ? effective[i] : assigned ? assignment->chance : row.chance;
      ImGui::TableNextRow();
      ImGui::TableNextColumn();
      ImGui::PushID(static_cast<int>(i));
      const auto slot = Fmt("%d", row.slot + 1);
      if (ImGui::Selectable(slot.c_str(), row.slot == s.encounterSlot, ImGuiSelectableFlags_SpanAllColumns))
        s.encounterSlot = row.slot;
      if (ImGui::IsItemHovered()) ImGui::SetTooltip(Tr("Default: %s, Lv. %d–%d (%d%%), %u steps per Poké Snack"),
                                                    original.c_str(), row.minimum, row.maximum, row.chance, row.baitRate);
      ImGui::TableNextColumn();
      if (assigned) ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(112, 211, 236, 255));
      ImGui::TextUnformatted(display.c_str());
      if (assigned) ImGui::PopStyleColor();
      ImGui::TableNextColumn();
      ImGui::Text("%d–%d", assigned ? assignment->minimum : row.minimum, assigned ? assignment->maximum : row.maximum);
      ImGui::TableNextColumn();
      const auto pos = ImGui::GetCursorScreenPos();
      ImGui::Text("%d%%", chance);
      if (bars) {
        const float y = pos.y + ImGui::GetTextLineHeight() * .5f;
        const float x = pos.x + 48 * scale_;
        const float w = 76 * scale_;
        auto* draw = ImGui::GetWindowDrawList();
        draw->AddLine({x, y}, {x + w, y}, ImGui::GetColorU32(ImGuiCol_FrameBg), 4 * scale_);
        if (chance > 0) draw->AddLine({x, y}, {x + w * std::min(chance, 100) / 100.f, y},
                                      ImGui::GetColorU32(ImGuiCol_PlotHistogram), 4 * scale_);
      }
      ImGui::PopID();
    }
    ImGui::EndTable();
  }
  if (!error.empty()) ImGui::TextWrapped("%s", error.c_str());
  const auto rowIt = std::find_if(rows.begin(), rows.end(), [&](const auto& row) { return row.slot == s.encounterSlot; });
  if (rowIt == rows.end()) return;

  auto selected = std::find_if(s.encounters.begin(), s.encounters.end(), matches);
  const auto& discRow = *rowIt;
  ImGui::BeginDisabled(locked);
  const std::string preview = selected == s.encounters.end() ? Tr("Choose...") : speciesName(selected->species);
  ImGui::SetNextItemWidth(std::min(300 * scale_, ImGui::GetContentRegionAvail().x * .65f));
  if (ImGui::BeginCombo(Tr("Replacement Pokémon"), preview.c_str())) {
    static std::string search;
    if (ImGui::IsWindowAppearing()) search.clear();
    ImGui::SetNextItemWidth(-1);
    ImGui::InputTextWithHint("##findSpotSpecies", Tr("Search Pokémon"), &search);
    const auto query = Lower(search);
    const auto choose = [&](const std::string& ref, const std::string& label) {
      if (!query.empty() && Lower(label).find(query) == std::string::npos && Lower(ref).find(query) == std::string::npos) return;
      ImGui::PushID(ref.c_str());
      if (ImGui::Selectable(label.c_str(), selected != s.encounters.end() && selected->species == ref)) {
        if (selected == s.encounters.end()) {
          const int chance = !effective.empty() && error.empty() ? effective[static_cast<size_t>(rowIt - rows.begin())] : discRow.chance;
          s.encounters.push_back({s.encounterSpot, s.encounterSlot, discRow.minimum, discRow.maximum,
                                  std::max(1, chance), std::max(1u, discRow.baitRate), ref, s.encounterGroup});
          selected = s.encounters.end() - 1;
        } else {
          selected->species = ref;
        }
      }
      ImGui::PopID();
    };
    choose({}, speciesName({}));
    for (const auto& ref : s.encounterSpecies) choose(ref, ref);
    ImGui::SeparatorText(Tr("Pokémon on the disc"));
    for (const auto& [number, name] : s.choices[0]) {
      auto ref = "#" + std::to_string(number);
      if (ref != SpeciesSpotCurrent(s)) choose(ref, name);
    }
    if (pack) {
      for (const auto& installed : s.spotPacks) {
        if (installed.species.empty()) continue;
        ImGui::SeparatorText(packLabel(&installed));
        for (const auto& ref : installed.species)
          if (ref != SpeciesSpotCurrent(s)) choose(ref, ref);
      }
    }
    ImGui::EndCombo();
  }
  if (selected == s.encounters.end()) {
    ImGui::EndDisabled();
    return;
  }

  auto& entry = *selected;
  auto level = [&](const char* label, int& value) {
    ImGui::SetNextItemWidth(100 * scale_);
    ImGui::InputInt(label, &value);
  };
  level(Tr("Minimum level"), entry.minimum);
  level(Tr("Maximum level"), entry.maximum);
  level(Tr("Chance in this pool (%)"), entry.chance);
  ImGui::SetNextItemWidth(100 * scale_);
  ImGui::InputScalar(Tr("Steps per Poké Snack"), ImGuiDataType_U32, &entry.baitRate);
  ImGui::EndDisabled();

  const char* blocked = !error.empty() ? error.c_str() : !game_.editorScenario ? Tr("Wild encounter testing is unavailable here.") :
      trial_ ? Tr("Stop the running test before starting another.") : nullptr;
  ImGui::BeginDisabled(blocked != nullptr);
  if (ImGui::Button(Tr("Test wild encounter"))) {
    s.testSpot = entry.spot;
    s.testSlot = entry.slot;
    s.testGroup = entry.group;
    s.action = "encounter";
  }
  ImGui::EndDisabled();
  if (blocked && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("%s", blocked);
  if (!locked) {
    ImGui::SameLine();
    if (ImGui::Button(Tr("Remove assignment"))) s.encounters.erase(selected);
  }
}
