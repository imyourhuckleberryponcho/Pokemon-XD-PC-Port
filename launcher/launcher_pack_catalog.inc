namespace {

using launcher::PackGroup;
using launcher::PackSlot;
using namespace xd::packspots;

bool ReadPackTables(const std::filesystem::path& path, xd::pack::PackTables& tables) {
  std::string text, error;
  return xd::pack::ReadText(path, text) && xd::pack::ParseTables(text, tables, error);
}

uint32_t PackSpotField(const xd::pack::RowSpec& row, uint32_t offset, uint32_t width) {
  for (size_t i = 0; i + 2 < row.sets.size(); i += 3) {
    if (row.sets[i] == offset && row.sets[i + 1] == width) return row.sets[i + 2];
  }
  return 0;
}

void NormalizePackChances(std::vector<PackSlot>& slots) {
  int total = 0;
  for (const auto& slot : slots) total += slot.chance;
  if (total == 0) return;
  std::vector<std::pair<int, size_t>> remainders;
  int left = 100;
  for (size_t i = 0; i < slots.size(); ++i) {
    const int share = slots[i].chance * 100;
    slots[i].chance = share / total;
    remainders.emplace_back(share % total, i);
    left -= slots[i].chance;
  }
  std::stable_sort(remainders.begin(), remainders.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
  for (int i = 0; i < left; ++i) ++slots[remainders[i].second].chance;
}

void SortPackSpecies(PackGroup& group) {
  std::sort(group.species.begin(), group.species.end());
  group.species.erase(std::unique(group.species.begin(), group.species.end()), group.species.end());
}

std::vector<std::string> ReadAlolanForms(const std::filesystem::path& path) {
  std::vector<std::string> forms;
  std::ifstream text(path);
  std::string line;
  while (std::getline(text, line)) {
    if (!line.starts_with("form ")) continue;
    std::istringstream fields(line.substr(5));
    std::string name, base, kind;
    std::getline(fields, name, '|');
    std::getline(fields, base, '|');
    std::getline(fields, kind, '|');
    if (!kind.empty() && kind.back() == '\r') kind.pop_back();
    if (!name.empty() && kind == "alola") forms.push_back(std::move(name));
  }
  return forms;
}

}

std::vector<launcher::PackGroup> LoadPackCatalog(const std::filesystem::path& assets, bool gen57Wanted) {
  const auto pack4 = xd::packmatch::Gen4Folder(assets, gen57Wanted);
  if (ManifestNumber(pack4 / "gen4.json", "version") != xd::packmatch::kGen4PackVersion) return {};
  xd::pack::PackTables tables4, spotTables;
  std::string spotData;
  if (!ReadPackTables(pack4 / "tables.txt", tables4) ||
      !ReadPackTables(pack4 / "optional" / "spots_tables.txt", spotTables) ||
      !xd::pack::ReadText(pack4 / "optional" / "spots.json", spotData)) return {};

  PackGroup gen4;
  gen4.id = "gen4";
  gen4.label = Tr("Gen 4");
  std::map<uint32_t, std::string> byId;
  for (const auto& species : tables4.species) {
    if (species.key.empty()) continue;
    byId[species.id] = species.key;
    gen4.species.push_back(species.key);
  }
  for (size_t i = 0; i < gen4.spots.size(); ++i) {
    for (const auto& row : spotTables.rows) {
      if (row.table != kSpotLists[i].table || row.row < 3 || row.row > 7 || row.count != 1) continue;
      PackSlot slot;
      slot.id = "#" + std::to_string(row.row - 3);
      const auto species = byId.find(PackSpotField(row, 2, 2));
      if (species != byId.end()) slot.defaultSpecies = species->second;
      slot.minimum = static_cast<int>(PackSpotField(row, 0, 1));
      slot.maximum = static_cast<int>(PackSpotField(row, 1, 1));
      slot.chance = static_cast<int>(PackSpotField(row, 4, 4));
      slot.baitRate = PackSpotField(row, 8, 4);
      gen4.spots[i].push_back(std::move(slot));
    }
    auto& slots = gen4.spots[i];
    std::sort(slots.begin(), slots.end(), [](const auto& left, const auto& right) { return left.id < right.id; });
  }
  SortPackSpecies(gen4);
  if (gen4.species.empty() || std::all_of(gen4.spots.begin(), gen4.spots.end(), [](const auto& slots) { return slots.empty(); })) return {};

  const auto pack57 = assets / "usum_gen57";
  xd::pack::PackTables tables57;
  const bool haveLater = gen57Wanted &&
      xd::packmatch::StateOfAsset("gen57_pack", assets) == xd::packmatch::AssetState::Ready &&
      ReadPackTables(pack57 / "tables.txt", tables57) &&
      std::all_of(gen4.spots.begin(), gen4.spots.end(), [](const auto& slots) { return slots.size() >= 3; });

  std::vector<PackGroup> later;
  if (haveLater) {
    constexpr int boundaries[] = {494, 650, 722, 810};
    const char* labels[] = {Tr("Gen 5"), Tr("Gen 6"), Tr("Gen 7")};
    PackGroup alola;
    alola.id = "alola";
    alola.label = Tr("Alola");
    alola.species = ReadAlolanForms(pack57 / "forms.txt");
    SortPackSpecies(alola);
    const bool haveAlola = std::any_of(std::begin(kSpotLists), std::end(kSpotLists), [&alola](const auto& spot) {
      return std::any_of(spot.alola, spot.alola + spot.alolas, [&alola](const auto& entry) {
        return std::binary_search(alola.species.begin(), alola.species.end(), entry.form);
      });
    });
    constexpr int laterChances[] = {4, 4, 3, 2, 2};
    for (auto& slots : gen4.spots) {
      for (auto& slot : slots) slot.chance = laterChances[slot.id.back() - '0'];
    }
    const auto addSlots = [&gen4](PackGroup& group, size_t spot, const auto& names, const int* weights) {
      int missing = 0;
      for (size_t i = 0; i < names.size(); ++i) {
        if (names[i].empty()) {
          missing += weights[i];
          continue;
        }
        PackSlot slot;
        slot.id = "#" + std::to_string(i);
        slot.defaultSpecies = names[i];
        slot.minimum = 10;
        slot.maximum = gen4.spots[spot][2].maximum;
        slot.baitRate = gen4.spots[spot][std::min<size_t>(i, 2)].baitRate;
        slot.chance = weights[i];
        group.spots[spot].push_back(std::move(slot));
      }
      if (!group.spots[spot].empty()) group.spots[spot].front().chance += missing;
    };
    for (int g = 0; g < 3; ++g) {
      PackGroup group;
      group.id = "gen" + std::to_string(g + 5);
      group.label = labels[g];
      std::map<uint32_t, std::string> byDex;
      for (const auto& species : tables57.species) {
        if (species.dex < static_cast<unsigned>(boundaries[g]) || species.dex >= static_cast<unsigned>(boundaries[g + 1]) || species.key.empty()) continue;
        byDex[species.dex] = species.key;
        group.species.push_back(species.key);
      }
      if (group.species.empty()) continue;
      for (size_t spot = 0; spot < group.spots.size(); ++spot) {
        std::array<std::string, 5> names;
        for (size_t i = 0; i < names.size(); ++i) {
          const auto found = byDex.find(kSpotLists[spot].gen[g][i].nat);
          if (found != byDex.end()) names[i] = found->second;
        }
        addSlots(group, spot, names, laterChances);
      }
      SortPackSpecies(group);
      later.push_back(std::move(group));
    }
    if (haveAlola) {
      for (size_t spot = 0; spot < alola.spots.size(); ++spot) {
        const auto& list = kSpotLists[spot];
        const int three[] = {4, 3, 3}, two[] = {5, 5};
        std::vector<std::string> names(list.alolas);
        for (size_t i = 0; i < names.size(); ++i) {
          if (std::binary_search(alola.species.begin(), alola.species.end(), list.alola[i].form)) names[i] = list.alola[i].form;
        }
        addSlots(alola, spot, names, list.alolas == 3 ? three : two);
      }
      later.push_back(std::move(alola));
    }
  }

  std::vector<PackGroup> groups;
  groups.push_back(std::move(gen4));
  for (auto& group : later) groups.push_back(std::move(group));
  for (auto& group : groups) {
    for (auto& slots : group.spots) NormalizePackChances(slots);
  }
  return groups;
}
