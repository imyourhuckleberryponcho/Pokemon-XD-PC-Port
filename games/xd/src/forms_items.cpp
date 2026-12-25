#include "xd_forms.h"
#include "xd_gen57.h"
#include "xd_real_windows.h"

#include <i18n.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <vector>

extern "C" {
void menuPocket2ClosePokemonMenu(int32_t slot);
int32_t menuPocket2OpenPokemonMenu(uint32_t item, int use);
void menuPocket2GetTemochiPokemon(int32_t slot, void** pokemon, void** fightPokemon);
uint8_t pokemonIsDarkPokemon(void* pokemon);
uint8_t pokemonBiosGetTamagoFlag(void* pokemon);
uint16_t pokemonBiosGetPokemonDataId(void* pokemon);
void pokemonBiosSetPokemonDataId(void* pokemon, uint16_t id);
void pokemonResetBasisStatus(void* pokemon);
char* pokemonBiosGetNicknamePtr(void* pokemon);
void msgctrlSetValue(int32_t id, uintptr_t value);
void menuPokemonUpdate(void);
void menuOffScreenSetPriority(int32_t p);
uintptr_t heroGetStatus(void* hero, int32_t id, uint16_t index);
void* pokemonDB_GetName(uint16_t id);
}

namespace {
using engine::i18n::Tr;

constexpr uint32_t kBank = 0x7D0u << 20;
constexpr uint32_t kTextChanged = kBank | 0xBF21;
constexpr uint32_t kMsgNoEffect = 0xC374;
constexpr uint32_t kMsgShadow = 0xC371;
constexpr const char* kModId = "form_items";

struct Target { const char* form; const char* choice; const char* partner; };

enum class Use : uint8_t { Key, Nectar, Held };
struct Item {
  const char* key; const char* name; const char* doc;
  Use use; int coupon;
  const char* species;
  std::vector<Target> targets;
  uint32_t needText;
};
const std::vector<Item>& Items() {
  static const std::vector<Item> items = {
      {"Gracidea", "GRACIDEA", "A flower that lets{00}Shaymin change its{00}Forme.", Use::Key, 5000, "Shaymin", {{"", "", ""}, {"Sky", "", ""}}, 0},
      {"Prison Bottle", "PRISON BOTTLE", "Unbinds Hoopa's true{00}power, or seals it{00}again.", Use::Key, 5000, "Hoopa", {{"", "", ""}, {"Unbound", "", ""}}, 0},
      {"Meteorite", "METEORITE", "Lets Deoxys take any{00}of its four Formes.", Use::Key, 5000, "Deoxys",
       {{"", "Normal", ""}, {"Attack", "Attack", ""}, {"Defense", "Defense", ""}, {"Speed", "Speed", ""}}, 0},
      {"DNA Splicers", "DNA SPLICERS", "Fuses Kyurem with{00}Reshiram or Zekrom{00}in the party.", Use::Key, 5000, "Kyurem",
       {{"", "", ""}, {"White", "", "Reshiram"}, {"Black", "", "Zekrom"}}, kBank | 0xBF22},
      {"N-Solarizer", "N-SOLARIZER", "Fuses Necrozma with{00}Solgaleo in the{00}party.", Use::Key, 5000, "Necrozma", {{"", "", ""}, {"Dusk Mane", "", "Solgaleo"}}, kBank | 0xBF23},
      {"N-Lunarizer", "N-LUNARIZER", "Fuses Necrozma with{00}Lunala in the party.", Use::Key, 5000, "Necrozma", {{"", "", ""}, {"Dawn Wings", "", "Lunala"}}, kBank | 0xBF24},
      {"Zygarde Cube", "ZYGARDE CUBE", "Changes Zygarde{00}between its 50% and{00}10% Forme.", Use::Key, 5000, "Zygarde", {{"", "", ""}, {"10 Percent", "", ""}}, 0},
      {"Red Nectar", "RED NECTAR", "Oricorio drinks it{00}and takes its{00}Baile Style.", Use::Nectar, 300, "Oricorio", {{"", "", ""}}, 0},
      {"Yellow Nectar", "YELLOW NECTAR", "Oricorio drinks it{00}and takes its{00}Pom-Pom Style.", Use::Nectar, 300, "Oricorio", {{"Pom-Pom", "", ""}}, 0},
      {"Pink Nectar", "PINK NECTAR", "Oricorio drinks it{00}and takes its{00}Pa'u Style.", Use::Nectar, 300, "Oricorio", {{"Pa'u", "", ""}}, 0},
      {"Purple Nectar", "PURPLE NECTAR", "Oricorio drinks it{00}and takes its{00}Sensu Style.", Use::Nectar, 300, "Oricorio", {{"Sensu", "", ""}}, 0},
      {"Griseous Orb", "GRISEOUS ORB", "Held by Giratina,{00}takes its Origin{00}Forme in battle.", Use::Held, 6000, "Giratina", {{"Origin", "", ""}}, 0},
      {"Shock Drive", "SHOCK DRIVE", "Held by Genesect,{00}makes Techno Blast{00}Electric.", Use::Held, 3000, "Genesect", {{"Shock", "", ""}}, 0},
      {"Burn Drive", "BURN DRIVE", "Held by Genesect,{00}makes Techno Blast{00}Fire.", Use::Held, 3000, "Genesect", {{"Burn", "", ""}}, 0},
      {"Chill Drive", "CHILL DRIVE", "Held by Genesect,{00}makes Techno Blast{00}Ice.", Use::Held, 3000, "Genesect", {{"Chill", "", ""}}, 0},
      {"Douse Drive", "DOUSE DRIVE", "Held by Genesect,{00}makes Techno Blast{00}Water.", Use::Held, 3000, "Genesect", {{"Douse", "", ""}}, 0},
  };
  return items;
}
struct MoveRule { const char* form; const char* from; const char* to; };
const MoveRule kMoveRules[] = {
    {"Hoopa (Unbound)", "Hyperspace Hole", "Hyperspace Fury"},
    {"Kyurem (White)", "Scary Face", "Fusion Flare"},
    {"Kyurem (White)", "Glaciate", "Ice Burn"},
    {"Kyurem (Black)", "Scary Face", "Fusion Bolt"},
    {"Kyurem (Black)", "Glaciate", "Freeze Shock"},
    {"Necrozma (Dusk Mane)", "", "Sunsteel Strike"},
    {"Necrozma (Dawn Wings)", "", "Moongeist Beam"},
};
constexpr uint16_t kScaryFace = 184, kConfusion = 93;

struct Row { uint32_t row = 0; const Target* target = nullptr; };
struct Loaded1 { const Item* item = nullptr; uint32_t id = 0; uint32_t base = 0; std::vector<Row> rows; };
std::vector<Loaded1> sItems;
struct LoadedMoves { uint32_t row = 0; uint16_t from = 0, to = 0; };
std::vector<LoadedMoves> sMoves;

const Loaded1* Find(uint32_t id) {
  if (id != 0) for (const Loaded1& i : sItems) if (i.id == id) return &i;
  return nullptr;
}

bool InParty(const char* species) {
  for (uint16_t i = 0; i < 6; i++) {
    void* p = reinterpret_cast<void*>(heroGetStatus(nullptr, 3, i));
    if (p == nullptr || pokemonBiosGetPokemonDataId(p) == 0 || pokemonBiosGetTamagoFlag(p) != 0) continue;
    if (xd::forms::SpeciesRow(species) == xd::forms::BaseOf(pokemonBiosGetPokemonDataId(p))) return true;
  }
  return false;
}

void ChangeRow(void* pokemon, uint32_t from, uint32_t to) {
  pokemonBiosSetPokemonDataId(pokemon, static_cast<uint16_t>(to));
  pokemonResetBasisStatus(pokemon);
  uint16_t forget = 0, teach = 0;
  for (const LoadedMoves& m : sMoves) {
    if (m.row == from) { if (m.from != 0) xd::forms::SwapMove(pokemon, m.to, m.from); else forget = m.to; }
  }
  for (const LoadedMoves& m : sMoves) {
    if (m.row == to) { if (m.from != 0) xd::forms::SwapMove(pokemon, m.from, m.to); else teach = m.to; }
  }
  if (forget != 0 || teach != 0) xd::forms::TeachFormMove(pokemon, forget, teach, kConfusion);
}

int32_t UseFormItem(uint16_t item, int* consume) {
  const Loaded1* it = Find(item);
  const int32_t slot = menuPocket2OpenPokemonMenu(item, 1);
  if (slot < 0 || it == nullptr) { menuPocket2ClosePokemonMenu(slot); return 1; }
  void* pokemon = nullptr; void* fp = nullptr;
  menuPocket2GetTemochiPokemon(slot, &pokemon, &fp);
  int32_t result = 1;
  const uint32_t row = pokemon != nullptr && pokemonBiosGetTamagoFlag(pokemon) == 0 ? pokemonBiosGetPokemonDataId(pokemon) : 0;
  const bool nectar = it->item->use == Use::Nectar;
  int cur = -1;
  for (size_t i = 0; i < it->rows.size(); i++) if (it->rows[i].row == row) cur = static_cast<int>(i);
  const bool mine = row != 0 && xd::forms::BaseOf(row) == it->base && (nectar ? cur < 0 : cur >= 0);
  uint32_t target = 0, refuse = 0;
  if (!mine) {
    refuse = kMsgNoEffect;
  } else if (pokemonIsDarkPokemon(pokemon) != 0) {
    refuse = kMsgShadow;
  } else if (nectar) {
    target = it->rows[0].row;
  } else if (it->item->needText != 0 && cur > 0) {
    target = it->base;
  } else {
    std::vector<const Row*> open;
    for (const Row& r : it->rows) if (r.target->partner[0] == 0 ? it->item->needText == 0 : InParty(r.target->partner)) open.push_back(&r);
    if (it->item->needText == 0 && open.size() == 2) {
      target = open[cur == 0 ? 1 : 0]->row;
    } else if (open.empty()) {
      refuse = it->item->needText;
    } else if (open.size() == 1) {
      target = open[0]->row;
    } else {
      std::vector<std::string> names;
      int start = 0;
      for (size_t i = 0; i < open.size(); i++) {
        const Target* t = open[i]->target;
        names.push_back(t->partner[0] != 0 ? xd::forms::GameWords(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(pokemonDB_GetName(static_cast<uint16_t>(xd::forms::SpeciesRow(t->partner))))))
                                           : Tr(t->choice));
        if (open[i]->row == row) start = static_cast<int>(i);
      }
      const int pick = xd::realwin::Choose(xd::realwin::Win::Menu, it->item->needText != 0 ? Tr("Fuse it with which Pokemon?") : Tr("Which Forme should it take?"), names, start, true);
      if (pick >= 0 && pick < static_cast<int>(open.size())) target = open[pick]->row;
      if (target == row) { target = 0; refuse = kMsgNoEffect; }
    }
  }
  if (refuse != 0) {
    xd::forms::SayField(refuse);
  } else if (target != 0) {
    ChangeRow(pokemon, row, target);
    menuPokemonUpdate();
    std::fprintf(stderr, "[forms] %s used: party slot %d, species row %u -> %u\n", it->item->key, static_cast<int>(slot) + 1, row, target);
    msgctrlSetValue(0x32, reinterpret_cast<uintptr_t>(pokemonBiosGetNicknamePtr(pokemon)));
    xd::forms::SayField(kTextChanged);
    *consume = nectar ? 1 : 0;
    result = nectar ? 2 : 0;
  }
  menuOffScreenSetPriority(0);
  menuPocket2ClosePokemonMenu(slot);
  return result;
}

std::string Quote(const std::string& s) {
  std::string q = "\"";
  for (char c : s) { if (c == '"' || c == '\\') q += '\\'; q += c; }
  return q + '"';
}
std::string FormKey(const Item& i, const char* form) { return std::string(i.species) + " (" + form + ")"; }
}

namespace xd::forms {

void PrepareFormItems(std::vector<engine::mods::DataModFile>& files) {
  std::ifstream in(xd::gen57::PackFolder() / L"forms.txt");
  if (!in) return;
  std::set<std::string> forms;
  for (std::string line; std::getline(in, line);) if (line.rfind("form ", 0) == 0) forms.insert(line.substr(5, line.find('|') - 5));
  std::string data;
  for (const Item& i : Items()) {
    bool all = true;
    for (const Target& t : i.targets) all = all && (t.form[0] == 0 || forms.count(FormKey(i, t.form)) != 0);
    if (i.use == Use::Nectar) all = forms.count("Oricorio (Pom-Pom)") != 0;
    if (!all) continue;
    data += (data.empty() ? "" : ",\n") + Quote(i.key) + ": {";
    if (i.use == Use::Held) data += "\"copy\": \"#254\", \"price\": 100";
    else if (i.use == Use::Nectar) data += "\"copy\": \"#94\", \"price\": 100";
    else data += "\"copy\": \"#94\", \"price\": 100, \"kind\": 5, \"important\": 1, \"field_03\": 0";
    data += ", \"coupon\": " + std::to_string(i.coupon) + ", \"text\": {\"name\": " + Quote(Tr(i.name)) + ", \"doc\": " + Quote(Tr(i.doc)) + "}}";
  }
  if (data.empty()) return;
  files.push_back({kModId, "Form items", "form_items/items.json", "{\"add\": {\"items\": {" + data + "}}}", true});
}

void LoadFormItems(const engine::mods::LoadResult& result) {
  sItems.clear();
  sMoves.clear();
  if (!Loaded()) return;
  auto formRow = [](const std::string& key) { for (const Form& f : All()) if (f.key == key) return f.row; return 0u; };
  for (const auto& r : result.addedRows) {
    if (r.mod != kModId || r.table != "item_data_prime") continue;
    for (const Item& i : Items()) {
      if (r.key != i.key) continue;
      Loaded1 l;
      l.item = &i;
      l.id = r.id;
      l.base = SpeciesRow(i.species);
      bool ok = l.base != 0;
      for (const Target& t : i.targets) {
        l.rows.push_back({t.form[0] == 0 ? l.base : formRow(FormKey(i, t.form)), &t});
        ok = ok && l.rows.back().row != 0;
      }
      if (ok) sItems.push_back(std::move(l));
    }
  }
  auto moveRow = [&](const std::string& name) -> uint16_t {
    if (name.empty()) return 0;
    if (name == "Scary Face") return kScaryFace;
    for (const auto& r : result.addedRows) if (r.table == "waza_data" && r.mod == "gen57" && r.key == name) return static_cast<uint16_t>(r.id);
    return 0;
  };
  for (const MoveRule& m : kMoveRules) {
    const LoadedMoves l{formRow(m.form), moveRow(m.from), moveRow(m.to)};
    if (l.row != 0 && l.to != 0 && (l.from != 0 || m.from[0] == 0)) sMoves.push_back(l);
    else std::fprintf(stderr, "[forms] %s: the move change %s -> %s is not in this run\n", m.form, m.from, m.to);
  }
  if (sItems.empty()) return;
  std::fprintf(stderr, "[forms] form items:");
  for (const Loaded1& i : sItems) std::fprintf(stderr, " %s %u", i.item->key, i.id);
  std::fprintf(stderr, " (%zu move changes)\n", sMoves.size());
  for (const Loaded1& i : sItems) {
    std::fprintf(stderr, "[forms] form item %s: rows", i.item->key);
    for (const Row& r : i.rows) std::fprintf(stderr, " %u", r.row);
    std::fprintf(stderr, "\n");
  }
}

int32_t (*FormItemUse(uint32_t item))(uint16_t, int*) {
  const Loaded1* it = Find(item);
  return it != nullptr && it->item->use != Use::Held ? UseFormItem : nullptr;
}

std::vector<uint32_t> FormItemsFor(const std::set<uint16_t>& caught) {
  std::set<uint32_t> species;
  for (uint16_t c : caught) species.insert(BaseOf(c));
  std::vector<uint32_t> out;
  for (const Loaded1& i : sItems) if (species.count(i.base) != 0) out.push_back(i.id);
  return out;
}

uint32_t HeldFormRow(uint32_t base, uint32_t item) {
  const Loaded1* it = Find(item);
  return it != nullptr && it->item->use == Use::Held && it->base == base ? it->rows[0].row : 0;
}
bool IsHeldFormRow(uint32_t row) {
  for (const Loaded1& i : sItems) if (i.item->use == Use::Held && i.rows[0].row == row) return true;
  return false;
}
bool HeldOrbBoosts(uint32_t row, uint32_t item, uint32_t moveType) {
  const Loaded1* it = Find(item);
  return it != nullptr && std::string(it->item->key) == "Griseous Orb" && BaseOf(row) == it->base && (moveType == 7 || moveType == 16);
}
}
