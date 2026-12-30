#include "xd_zmoves.h"
#include "xd_forms.h"
#include "xd_gen_rules.h"
#include "xd_xg.h"
#include "online_battle.h"

#include "../../../engine/mods/json.h"
#include <sstream>

extern "C" {
int16_t wazaDB_GetIryoku(uint16_t);
void* pokemonDataBiosGetPtr(uint16_t);
uint16_t pokemonDataBiosGetNumPokemon(void*);
uint32_t heroItemCheckHaveItemDataId(void*, uint32_t);
}

namespace xd::z {
namespace {
struct Action {
  uint16_t species, item, source, target;
  int power;
  uint32_t limit;
};
std::vector<Action> actions;
std::map<uint32_t, forms::Form> targets;
std::map<std::string, uint32_t> limits;
struct Source { int type, result, power, status; };
std::map<int, Source> sources;
std::map<int, uint16_t> items;
constexpr int types[] = {0, 9, 10, 12, 11, 14, 1, 3, 4, 2, 13, 6, 5, 7, 15, 16, 8, 17};
struct Signature {
  int crystal, species, source, result;
  const char* form = nullptr;
};
constexpr Signature signatures[] = {
    {794,25,344,658}, {798,724,662,695}, {799,727,663,696}, {800,730,664,697},
    {801,785,717,698}, {801,786,717,698}, {801,787,717,698}, {801,788,717,698},
    {802,802,712,699}, {803,26,85,700,"Raichu (Alola)"}, {804,143,416,701},
    {805,133,387,702}, {806,151,94,703}, {835,25,85,719,"Cap"},
    {921,791,713,724}, {921,800,713,724,"Necrozma (Dusk Mane)"},
    {922,792,714,725}, {922,800,714,725,"Necrozma (Dawn Wings)"},
    {923,800,722,723,"Necrozma (Ultra)"}, {924,778,583,726}, {925,745,444,727}, {926,784,691,728}};
int Nat(uint16_t row) {
  void* data = pokemonDataBiosGetPtr(row);
  return data ? pokemonDataBiosGetNumPokemon(data) : 0;
}
uint16_t Item(int id) {
  const auto it = items.find(id);
  return it == items.end() ? 0 : it->second;
}
std::string Key(uint16_t row) {
  for (const auto& f : forms::All()) if (f.row == row) return f.key;
  return {};
}
bool Matches(const Signature& s, uint16_t row) {
  if (Nat(row) != s.species) return false;
  if (!s.form) return s.crystal != 794 || Key(row).find(" Cap)") == std::string::npos;
  return s.crystal == 835 ? Key(row).find(" Cap)") != std::string::npos : Key(row) == s.form;
}
std::vector<forms::Form> stoneMegas;
}

void ResetActions() {
  actions.clear();
  targets.clear();
  limits.clear();
  stoneMegas.clear();
}
const forms::Form* StoneMega(uint32_t base, uint32_t item) {
  if (stoneMegas.empty() || xg::On() || online::Active()) return nullptr;
  for (const auto& f : stoneMegas) if (item && f.stone == item && f.base == base) return &f;
  return nullptr;
}
const forms::Form* CustomForm(uint32_t row) {
  auto it = targets.find(row);
  return it == targets.end() ? nullptr : &it->second;
}
uint32_t Limit(uint16_t species, uint16_t item) {
  for (const auto& a : actions)
    if (!a.source && a.species == species && a.item == item) return a.limit;
  return 1;
}

bool LoadActions(const std::string& text, const Resolver& resolve, std::string& error) {
  using namespace engine::mods::json;
  Value root;
  Reader reader(text);
  if (!reader.Document(root)) { error = reader.Error(); return false; }
  if (root.kind != Value::Kind::Array || root.items.empty()) { error = "expected an array of actions"; return false; }
  auto next = actions;
  auto formsByRow = targets;
  auto names = limits;
  auto megas = stoneMegas;
  for (const auto& entry : root.items) {
    const auto& fields = entry.fields;
    auto fail = [&](const char* why) { error = "line " + std::to_string(entry.line) + ": " + why; return false; };
    auto name = [&](const char* key) {
      auto i = fields.find(key);
      return i != fields.end() && i->second.kind == Value::Kind::String ? i->second.text : std::string();
    };
    auto id = [&](const char* key, const char* category) -> uint16_t {
      int64_t n = 0;
      const auto s = name(key);
      return !s.empty() && resolve(category, s, n) && n > 0 && n <= 65535 ? static_cast<uint16_t>(n) : 0;
    };
    Action a{};
    a.species = id("species", "species");
    a.item = id("item", "item");
    if (!a.species || !a.item) return fail("unknown species or held item");
    for (const auto& pair : items) if (pair.second == a.item) return fail("use a separate item, not a built-in crystal");
    if (name("kind") == "mega") {
      a.target = id("result", "species");
      if (!a.target || fields.size() != 4) return fail("a mega entry has kind, species, item and result, nothing else");
      const uint32_t base = forms::BaseOf(a.species);
      const forms::Form* mega = nullptr;
      for (const auto& f : forms::All()) {
        if (f.kind == forms::Kind::Mega && f.base == base && f.stone == a.item) return fail("this stone already starts a Mega Evolution of that species");
        if (f.kind == forms::Kind::Mega && f.row == a.target) mega = &f;
      }
      if (!forms::Loaded()) return fail("Mega Evolution needs the Gen 5-7 pack");
      if (!mega || mega->base != base || a.species != base) return fail("result must be a Mega form of that species, and species its normal form");
      for (const auto& f : megas) if (f.base == base && f.stone == a.item) return fail("conflicting battle choices");
      forms::Form f = *mega;
      f.stone = a.item, f.move = 0, f.moveLevel = 0;
      megas.push_back(f);
      continue;
    }
    if (name("kind") == "upgrade") {
      a.source = id("move", "move");
      a.target = id("result", "move");
      if (!a.source || !a.target || a.source == a.target) return fail("expected two different known moves");
      if (fields.count("power")) {
        const auto& v = fields.at("power");
        if (v.kind != Value::Kind::Number || !(v.number >= 1 && v.number <= 255) || int(v.number) != v.number)
          return fail("power must be a whole number from 1 to 255");
        a.power = int(v.number);
      }
      if (fields.size() != 5 + fields.count("power")) return fail("unexpected upgrade field");
    } else if (name("kind") == "form") {
      a.target = id("result", "species");
      const auto group = name("limit");
      if (!a.target || group.empty() || fields.size() != 5) return fail("expected a result species and a named limit");
      if (!names.count(group)) {
        if (names.size() >= 31) return fail("too many separate form limits");
        names[group] = 2u << names.size();
      }
      a.limit = names.at(group);
      std::set<uint16_t> reachable{a.target};
      for (size_t old = 0; old < reachable.size();) {
        old = reachable.size();
        for (const auto& b : next) if (!b.source && reachable.count(b.species)) reachable.insert(b.target);
      }
      if (reachable.count(a.species)) return fail("battle form cycle");
      auto& form = formsByRow[a.target];
      const auto base = forms::BaseOf(a.species);
      if (form.row && form.base != base) return fail("conflicting form origins");
      form.row = a.target;
      form.base = base;
      form.key = name("result");
      form.kind = forms::Kind::Battle;
    } else return fail("kind must be upgrade, form or mega");
    for (const auto& b : next)
      if (a.item == b.item && a.species == b.species && (!a.source || !b.source || a.source == b.source))
        return fail("conflicting battle choices");
    next.push_back(a);
  }
  actions.swap(next);
  targets.swap(formsByRow);
  limits.swap(names);
  stoneMegas.swap(megas);
  return true;
}

void ResetPack() {
  items.clear();
  sources.clear();
}
void Read(const std::string& line, const std::map<std::string, uint32_t>& rows) {
  std::istringstream in(line.substr(6));
  int id;
  if (!(in >> id)) return;
  if (line[1] == 'i') {
    if (in.get() != '|') return;
    std::string key;
    std::getline(in, key);
    auto row = rows.find(key);
    if (row != rows.end() && row->second && row->second <= 65535) items[id] = static_cast<uint16_t>(row->second);
    return;
  }
  Source m{};
  if (!(in >> m.type >> m.result >> m.power >> m.status)) return;
  if (id < 1 || id > 748 || m.type < 0 || m.type > 17) return;
  if (m.result == 0 ? (m.power || m.status < 1 || m.status > 30) :
      (m.result < 642 || m.result > 677 || m.power < 1 || m.power > 255 || m.status)) return;
  sources[id] = m;
}
uint16_t CrystalRow(int id) { return Item(id); }
bool HasData() { return Item(797) && !sources.empty(); }
uint32_t RowsDigest() {
  if (!HasData()) return 0;
  uint32_t h = 2166136261u;
  auto mix = [&](int v) { for (int i = 0; i < 4; ++i) h = (h ^ (uint32_t(v) >> 8 * i & 0xFF)) * 16777619u; };
  for (const auto& [id, row] : items) mix(id), mix(row);
  for (const auto& [id, m] : sources) mix(id), mix(m.type), mix(m.result), mix(m.power), mix(m.status);
  return h ? h : 1;
}
bool Enabled() {
  return HasData() && rulegen::Gen() == 7 && !xg::On() && (!online::Active() || online::RoomZMoves());
}
bool FormEnabled() {
  return !targets.empty() && !xg::On() && !online::Active();
}
bool Ring() { return Enabled() && (online::Active() || heroItemCheckHaveItemDataId(nullptr, Item(797))); }
std::vector<uint16_t> Shop() {
  std::vector<uint16_t> result;
  if (!Enabled()) return result;
  if (!Ring()) result.push_back(Item(797));
  for (const auto& [id, row] : items) if (id != 797 && row) result.push_back(row);
  return result;
}
Upgrade Resolve(uint16_t species, uint16_t item, uint16_t move) {
  if (!item || !move || !Ring()) return {};
  if (!online::Active()) for (const auto& a : actions)
    if (a.species == species && a.item == item && a.source == move) return {a.target, a.power, 0, false, wazaDB_GetIryoku(a.target) == 0};
  auto it = sources.find(move);
  if (it == sources.end()) return {};
  const Source& m = it->second;
  for (int i = 0; i < 18; ++i) {
    if (Item(776 + i) != item || types[i] != m.type) continue;
    return {m.result ? static_cast<uint16_t>(m.result) : move, m.power, m.status};
  }
  for (const auto& s : signatures) {
    if (Item(s.crystal) == item && move == s.source + (s.source > 354 ? 20 : 0) && Matches(s, species))
      return {static_cast<uint16_t>(s.result + 20), 0, 0, true};
  }
  return {};
}
uint16_t Burst(uint16_t species, uint16_t item) {
  if (!item) return 0;
  if (FormEnabled()) {
    for (const auto& a : actions)
      if (!a.source && a.species == species && a.item == item) return a.target;
  }
  if (!Ring() || item != Item(923)) return 0;
  const auto key = Key(species);
  if (key != "Necrozma (Dusk Mane)" && key != "Necrozma (Dawn Wings)") return 0;
  for (const auto& f : forms::All()) if (f.key == "Necrozma (Ultra)") return static_cast<uint16_t>(f.row);
  return 0;
}
}
