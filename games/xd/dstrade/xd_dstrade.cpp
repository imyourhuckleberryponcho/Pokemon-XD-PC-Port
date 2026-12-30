#include <xd_dstrade.h>

#include <colo_save.h>
#include <ds_pokemon.h>
#include <xd_colosseum.h>
#include <xd_save_write.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <map>

namespace xd::dstrade {

namespace {

using engine::ds::PlainMon;
using xd::legality::Rules;

inline const char* Arg(const std::string& s) { return s.c_str(); }
template <class T>
inline T Arg(T v) {
  return v;
}
template <class... A>
std::string Fmt(const char* tpl, const A&... a) {
  char buf[640];
  std::snprintf(buf, sizeof(buf), tpl, Arg(a)..., 0);
  return buf;
}

constexpr uint16_t kLastGen4 = 493, kLastGen5 = 649, kLastGen6 = 721, kLastGen7 = 807;
constexpr uint16_t LastSpecies(int generation) { return generation == 4 ? kLastGen4 : generation == 5 ? kLastGen5 : generation == 6 ? kLastGen6 : kLastGen7; }

constexpr uint8_t OtherAbility(uint8_t id) { return id == 76 ? 77 : id == 77 ? 76 : id; }

int Popcount(uint32_t v) {
  int n = 0;
  for (; v != 0; v &= v - 1) n++;
  return n;
}

int XdGender(uint32_t pid, uint8_t ratio) {
  if (ratio == 0xFF) return 2;
  if (ratio == 0xFE) return 1;
  if (ratio == 0) return 0;
  return (pid & 0xFF) < ratio ? 1 : 0;
}

struct PidWant {
  uint8_t nature = 0;
  int gender = 0;
  bool useGender = true;
  bool shiny = false;
  uint16_t tid = 0, sid = 0;
  uint8_t ratio = 0xFF;
};

bool PidFits(uint32_t pid, const PidWant& w) {
  if (pid % 25 != w.nature) return false;
  if (w.useGender && XdGender(pid, w.ratio) != w.gender) return false;
  return engine::ds::IsShiny(pid, w.tid, w.sid) == w.shiny;
}

bool FindPid(uint32_t pid, const PidWant& w, uint32_t& out) {
  if (PidFits(pid, w)) {
    out = pid;
    return true;
  }
  const uint32_t hi = pid >> 16, lo = pid & 0xFFFF;
  if (!w.shiny) {
    for (uint32_t d = 1; d < 0x10000; d++) {
      for (int sign = 0; sign < 2; sign++) {
        const uint32_t l = (sign == 0 ? lo + d : lo - d) & 0xFFFF;
        const uint32_t cand = hi << 16 | l;
        if (PidFits(cand, w)) {
          out = cand;
          return true;
        }
      }
    }
    return false;
  }
  for (uint32_t d = 0; d < 0x10000; d++) {
    const uint32_t h = (hi + d) & 0xFFFF;
    for (uint32_t k = 0; k < 8; k++) {
      const uint32_t l = (w.tid ^ w.sid ^ h) ^ k;
      const uint32_t cand = h << 16 | (l & 0xFFFF);
      if (PidFits(cand, w)) {
        out = cand;
        return true;
      }
    }
  }
  return false;
}

uint16_t XdMoveOf(uint16_t ds, const Rules& r) {
  if (ds == 0) return 0;
  const uint32_t id = ds <= 354 ? ds : static_cast<uint32_t>(ds) + 20;
  return id < r.moves.size() && r.moves[id].exists ? static_cast<uint16_t>(id) : 0;
}

bool HasKanaOrCjk(const std::u16string& s) {
  for (char16_t c : s) {
    if (c >= 0x3040) return true;
  }
  return false;
}

std::u16string FromUtf8Simple(const std::string& s) {
  std::u16string out;
  for (unsigned char c : s) out += static_cast<char16_t>(c);
  return out;
}

struct Foreign {
  std::string where;
  bool checksumOk = true, badEgg = false, egg = false;
  uint16_t species = 0, item = 0, tid = 0, sid = 0;
  uint32_t pid = 0, exp = 0;
  uint8_t friendship = 0, ability = 0, language = 0, form = 0, metLevel = 0, pokerus = 0, nature = 0;
  bool hiddenAbility = false, nicknamed = false, female = false, genderless = false, shiny = false, trainerFemale = false, trainedIvs = false;
  std::u16string nickname, trainer;
  std::array<uint8_t, 6> evs{}, ivs{};
  std::array<uint8_t, 5> contest{};
  uint8_t sheen = 0;
  std::array<uint16_t, 4> moves{};
  std::array<uint8_t, 4> pp{}, ppUps{};
  std::array<uint8_t, 12> ribbons{};
  std::array<uint8_t, 5> contestRanks{};
  int otherRibbons = 0;
  int ball = 0;
  uint8_t mark = 0;
  bool starOrDiamond = false;
  int partyLevel = 0;
};

Foreign ForeignOf(const engine::ds::SaveMon& sm, int generation) {
  const PlainMon& m = sm.mon;
  Foreign f;
  f.where = sm.where;
  f.checksumOk = m.checksumOk;
  f.badEgg = m.BadEggFlag();
  f.egg = m.IsEgg();
  f.species = m.Species();
  f.item = m.HeldItem();
  f.tid = m.TrainerId();
  f.sid = m.SecretId();
  f.pid = m.Pid();
  f.exp = m.Exp();
  f.friendship = m.Friendship();
  f.ability = m.Ability();
  f.hiddenAbility = generation == 5 && m.HiddenAbilityBit();
  f.language = m.Language();
  f.form = m.Form();
  f.metLevel = m.MetLevel();
  f.pokerus = m.Pokerus();
  f.nature = generation == 5 && m.NatureByte() < 25 ? m.NatureByte() : static_cast<uint8_t>(m.Pid() % 25);
  f.nicknamed = m.HasNickname();
  f.female = m.Female();
  f.genderless = m.Genderless();
  f.shiny = engine::ds::IsShiny(m.Pid(), m.TrainerId(), m.SecretId());
  f.trainerFemale = m.TrainerFemale();
  f.nickname = engine::ds::ReadText(m.b.data() + 0x48, 10, generation);
  f.trainer = engine::ds::ReadText(m.b.data() + 0x68, 7, generation);
  for (size_t i = 0; i < 6; i++) {
    f.evs[i] = m.b[0x18 + i];
    f.ivs[i] = static_cast<uint8_t>(m.Ivs() >> (5 * i) & 31);
  }
  for (size_t i = 0; i < 5; i++) f.contest[i] = m.b[0x1E + i];
  f.sheen = m.b[0x23];
  for (size_t i = 0; i < 4; i++) {
    f.moves[i] = m.Get16(0x28 + i * 2);
    f.pp[i] = m.b[0x30 + i];
    f.ppUps[i] = m.b[0x34 + i];
  }
  const uint32_t r2 = m.Get32(0x3C);
  for (size_t i = 0; i < 12; i++) f.ribbons[i] = static_cast<uint8_t>(r2 >> (20 + i) & 1u);
  for (size_t k = 0; k < 5; k++) {
    const uint32_t bits = r2 >> (4 * k) & 15u;
    f.contestRanks[k] = bits & 8 ? 4 : bits & 4 ? 3 : bits & 2 ? 2 : bits & 1 ? 1 : 0;
  }
  f.otherRibbons = Popcount(m.Get32(0x24)) + Popcount(m.Get32(0x60) & (generation == 4 ? 0xFFFFu : 0xFFFFFFFFu));
  f.ball = m.BallHgss() == 0 ? m.Ball() : 0;
  if (f.ball > 12) f.ball = 0;
  if (m.BallHgss() == 0 && m.Ball() == 0) f.ball = 4;
  const uint8_t dm = m.Markings();
  f.mark = static_cast<uint8_t>((dm & 1 ? 1 : 0) | (dm & 4 ? 2 : 0) | (dm & 2 ? 4 : 0) | (dm & 8 ? 8 : 0));
  f.starOrDiamond = (dm & 0x30) != 0;
  f.partyLevel = m.party ? m.PartyLevel() : 0;
  return f;
}

struct RibbonBit {
  uint8_t byte, bit;
};
constexpr RibbonBit kRibbon3ds[12] = {{0, 1}, {0xFF, 0}, {0xFF, 0}, {2, 2}, {0, 7}, {4, 1}, {4, 2}, {4, 3}, {2, 6}, {2, 7}, {3, 0}, {3, 1}};
constexpr uint8_t kContestMemories = 0x20, kBattleMemories = 0x40;

Foreign ForeignOf(const engine::n3ds::SaveMon& sm, int generation) {
  const engine::n3ds::Mon& m = sm.mon;
  const auto& b = m.b;
  Foreign f;
  f.where = sm.box < 0 ? "Party " + std::to_string(sm.index + 1) : "Box " + std::to_string(sm.box + 1) + ", place " + std::to_string(sm.index + 1);
  f.checksumOk = m.checksumOk;
  f.badEgg = m.Get16(0x04) != 0;
  const uint32_t iv = m.Get32(0x74);
  f.egg = (iv >> 30 & 1) != 0;
  f.nicknamed = (iv >> 31 & 1) != 0;
  f.species = m.Species();
  f.item = m.Get16(0x0A);
  f.tid = m.Get16(0x0C);
  f.sid = m.Get16(0x0E);
  f.pid = m.Get32(0x18);
  f.exp = m.Get32(0x10);
  f.friendship = b[0x93] == 0 ? b[0xCA] : b[0xA2];
  f.ability = b[0x14];
  f.hiddenAbility = (b[0x15] & 4) != 0;
  f.language = b[0xE3];
  f.form = static_cast<uint8_t>(b[0x1D] >> 3);
  f.female = (b[0x1D] & 2) != 0;
  f.genderless = (b[0x1D] & 4) != 0;
  f.metLevel = b[0xDD] & 0x7F;
  f.trainerFemale = (b[0xDD] & 0x80) != 0;
  f.pokerus = b[0x2B];
  f.nature = b[0x1C];
  f.shiny = engine::n3ds::IsShiny(f.pid, f.tid, f.sid);
  f.nickname = engine::n3ds::ReadText(b.data() + 0x40, engine::n3ds::kNameLetters);
  f.trainer = engine::n3ds::ReadText(b.data() + 0xB0, engine::n3ds::kNameLetters);
  for (size_t i = 0; i < 6; i++) {
    f.evs[i] = b[0x1E + i];
    f.ivs[i] = static_cast<uint8_t>(iv >> (5 * i) & 31);
  }
  f.trainedIvs = generation == 7 && (b[0xDE] & 0x3F) != 0;
  for (size_t i = 0; i < 5; i++) f.contest[i] = b[0x24 + i];
  f.sheen = b[0x29];
  for (size_t i = 0; i < 4; i++) {
    f.moves[i] = m.Get16(0x5A + i * 2);
    f.pp[i] = b[0x62 + i];
    f.ppUps[i] = b[0x66 + i];
  }
  int bits = 0;
  for (size_t i = 0; i < 7; i++) {
    uint8_t v = b[0x30 + i];
    if (i == 4) v = static_cast<uint8_t>(v & ~(kContestMemories | kBattleMemories));
    bits += Popcount(v);
  }
  int mine = 0;
  for (size_t i = 0; i < 12; i++) {
    if (kRibbon3ds[i].byte != 0xFF) f.ribbons[i] = static_cast<uint8_t>(b[0x30 + kRibbon3ds[i].byte] >> kRibbon3ds[i].bit & 1);
    mine += f.ribbons[i];
  }
  f.otherRibbons = bits - mine + b[0x38] + b[0x39];
  f.ball = b[0xDC] >= 1 && b[0xDC] <= 12 ? b[0xDC] : 0;
  uint8_t marks = b[0x2A];
  if (generation == 7) {
    marks = 0;
    for (int i = 0; i < 6; i++) marks = static_cast<uint8_t>(marks | ((m.Get16(0x16) >> (2 * i) & 3) != 0 ? 1 << i : 0));
  }
  f.mark = static_cast<uint8_t>((marks & 1 ? 1 : 0) | (marks & 4 ? 2 : 0) | (marks & 2 ? 4 : 0) | (marks & 8 ? 8 : 0));
  f.starOrDiamond = (marks & 0x30) != 0;
  f.partyLevel = m.party ? b[0xEC] : 0;
  return f;
}

struct Maker {
  const Target& t;
  const Rules& r;
  std::map<int, uint16_t> byNational;

  explicit Maker(const Target& target) : t(target), r(*target.rules) {
    for (size_t i = 1; i < r.species.size(); i++) {
      const auto& s = r.species[i];
      if (s.exists && s.formOf == 0 && s.national != 0 && !byNational.count(s.national)) byNational[s.national] = static_cast<uint16_t>(i);
    }
  }

  const char* Tr(const char* s) const { return t.tr ? t.tr(s) : s; }
  std::string NameOfSpecies(uint16_t x) const {
    std::string n = t.speciesName ? t.speciesName(x) : std::string();
    return n.empty() ? Fmt("Pokemon #%d", static_cast<int>(x)) : n;
  }

  uint16_t AlolanRowOf(uint16_t base) const {
    uint16_t row = 0;
    for (size_t i = 1; i < r.species.size(); i++) {
      if (!r.species[i].exists || r.species[i].formOf != base || r.species[i].formKind != 1) continue;
      if (row != 0) return 0;
      row = static_cast<uint16_t>(i);
    }
    return row;
  }

  Candidate Make(const Foreign& m, int generation) const;
};

Candidate Maker::Make(const Foreign& m, int generation) const {
  Candidate c;
  c.where = m.where;
  c.dsSpecies = m.species;
  const uint16_t nat = m.species;
  const auto unreadable = [](const std::u16string& t) { return std::any_of(t.begin(), t.end(), [](char16_t ch) { return ch < 0x20 || (ch >= 0xD800 && ch < 0xF900); }); };
  const std::u16string& dsName = m.nickname;
  const bool lostName = m.nicknamed && unreadable(dsName);
  const bool nicknamed = m.nicknamed && !lostName;
  c.nickname = nicknamed ? xd::save::ToUtf8(dsName) : std::string();
  c.gender = m.genderless ? ' ' : m.female ? 'f' : 'm';
  c.shiny = m.shiny;
  const auto fail = [&](const std::string& why) {
    c.problem = why;
    c.changes.clear();
    return c;
  };
  uint16_t x = 0;
  const auto it = byNational.find(nat);
  if (it != byNational.end()) x = it->second;
  c.species = x != 0 ? NameOfSpecies(x) : Fmt("Pokemon #%d", static_cast<int>(nat));
  if (m.egg) {
    c.species = Tr("Egg");
    c.level.clear();
  } else if (x != 0) {
    uint32_t guess = 1;
    for (int l = 1; l <= 100; l++) {
      uint32_t need = 0;
      if (xd::legality::ExpForLevel(r, r.species[x].growth, l, need) && need <= m.exp) guess = static_cast<uint32_t>(l);
    }
    c.level = std::to_string(guess);
  } else {
    c.level = m.partyLevel != 0 ? std::to_string(m.partyLevel) : std::string("?");
  }
  if (!m.checksumOk) return fail(Tr("its data is damaged (the record's own check failed)"));
  if (m.badEgg) return fail(Tr("it is marked as a bad egg"));
  if (m.egg) return fail(Tr("eggs can't be traded"));
  if (nat == 0 || nat > LastSpecies(generation)) return fail(Tr("this is not a Pokemon number the game knows"));
  if (x == 0) {
    if (nat >= 494) return fail(Tr("needs the Gen 5-7 Pokemon pack (Extra assets), turned on in this save's game"));
    if (nat >= 387) return fail(Tr("needs the Gen 4 Pokemon pack (Extra assets), turned on in this save's game"));
    return fail(Tr("Pokemon XD has no such Pokemon"));
  }
  if (m.form != 0) {
    const uint16_t alola = generation == 7 && m.form == 1 ? AlolanRowOf(x) : 0;
    if (alola == 0) return fail(Tr("XD can't show this form"));
    x = alola;
    c.species = NameOfSpecies(x);
    c.changes.push_back({ChangeKind::Fine, Tr("Form: its Alolan form is kept.")});
  }
  const xd::legality::SpeciesRules& sp = r.species[x];

  uint32_t exp = m.exp;
  int level = 1;
  uint32_t atLevel = 0;
  for (int l = 1; l <= 100; l++) {
    uint32_t need = 0;
    if (xd::legality::ExpForLevel(r, sp.growth, l, need) && need <= exp) level = l;
  }
  uint32_t top = 0;
  if (xd::legality::ExpForLevel(r, sp.growth, 100, top) && exp > top) {
    exp = top;
    c.changes.push_back({ChangeKind::Note, Fmt(Tr("Experience: more than XD's level 100 needs, it is set to level 100's."))});
  }
  (void)atLevel;
  c.level = std::to_string(level);
  if (m.partyLevel != 0 && m.partyLevel != level) {
    c.changes.push_back({ChangeKind::Note, Fmt(Tr("Level: worked out from its experience on XD's curve: level %d (the DS / 3DS game shows level %d)."), level,
                                                m.partyLevel)});
  }

  engine::colo::PokemonCore core;
  core.species = x;
  core.exp = exp;
  core.level = static_cast<uint8_t>(level);
  core.otId = static_cast<uint32_t>(m.sid) << 16 | m.tid;
  core.otGender = m.trainerFemale ? 1 : 0;
  if (m.trainer.empty() || unreadable(m.trainer)) return fail(Tr("its original trainer's name has letters that can't be read outside its own game"));
  if (m.trainer.size() > 10) return fail(Tr("its original trainer's name is too long for XD (10 letters at most)"));
  core.otName = m.trainer;
  core.friendship = m.friendship;
  core.metLevel = m.metLevel;
  core.pokerus = m.pokerus;
  if (nicknamed && !dsName.empty()) {
    core.nickname = dsName.substr(0, 10);
    if (dsName.size() > 10) c.changes.push_back({ChangeKind::Changed, Fmt(Tr("Nickname: XD has room for 10 letters, so it becomes \"%s\"."), xd::save::ToUtf8(core.nickname))});
    if (HasKanaOrCjk(dsName)) {
      c.changes.push_back({ChangeKind::Note, Tr("Nickname: it has Japanese letters; XD's English font may not show them.")});
    }
  } else {
    core.nickname = FromUtf8Simple(NameOfSpecies(x)).substr(0, 10);
    if (lostName) c.changes.push_back({ChangeKind::Changed, Tr("Nickname: its letters can't be read outside its own game, so it gets its species' name.")});
  }
  uint8_t area = 2, lang = 2;
  switch (m.language) {
  case 1: area = 1; lang = 1; break;
  case 3: area = 3; lang = 4; break;
  case 4: area = 3; lang = 5; break;
  case 5: area = 3; lang = 3; break;
  case 7: area = 3; lang = 6; break;
  default: break;
  }
  core.origin = {11, 3, area, lang};

  const int toXd[6] = {0, 1, 2, 5, 3, 4};
  for (int i = 0; i < 6; i++) {
    core.ivs[static_cast<size_t>(toXd[i])] = m.ivs[static_cast<size_t>(i)];
    core.evs[static_cast<size_t>(toXd[i])] = m.evs[static_cast<size_t>(i)];
  }
  if (m.trainedIvs) c.changes.push_back({ChangeKind::Changed, Tr("Strengths: XD has no Hyper Training, so the IVs are the ones it was born with.")});
  core.contest = m.contest;
  core.sheen = m.sheen;

  core.ribbons = m.ribbons;
  core.contestRanks = m.contestRanks;
  int kept = 0;
  for (uint8_t v : m.ribbons) kept += v;
  const int left = m.otherRibbons;
  if (left > 0) {
    c.changes.push_back({ChangeKind::Changed, Fmt(Tr("Ribbons: %d that XD doesn't know are left out; %d kept."), left, kept)});
  } else if (kept > 0) {
    c.changes.push_back({ChangeKind::Fine, Fmt(Tr("Ribbons: %d kept."), kept)});
  }

  if (m.ball == 0) c.changes.push_back({ChangeKind::Changed, Fmt(Tr("Poke Ball: its ball doesn't exist in XD, it shows as a Poke Ball."))});
  core.ball = static_cast<uint8_t>(m.ball == 0 ? 4 : m.ball);
  core.mark = m.mark;
  if (m.starOrDiamond) c.changes.push_back({ChangeKind::Changed, Tr("Markings: the star and the diamond are left out.")});

  if (m.item != 0) {
    c.changes.push_back({ChangeKind::Changed, Fmt(Tr("Held item (number %d): it stays behind, XD can't tell the DS / 3DS games' item numbers yet."),
                                                  static_cast<int>(m.item))});
  }

  PidWant want;
  if (m.nature >= 25) return fail(Tr("its data is damaged (the record's own check failed)"));
  want.nature = m.nature;
  want.gender = m.genderless ? 2 : m.female ? 1 : 0;
  want.shiny = c.shiny;
  want.tid = m.tid;
  want.sid = m.sid;
  want.ratio = sp.sexRatio;
  const bool canGender = (want.gender == 2) == (sp.sexRatio == 0xFF) && !(sp.sexRatio == 0xFE && want.gender != 1) && !(sp.sexRatio == 0 && want.gender != 0);
  want.useGender = canGender;
  uint32_t pid = m.pid;
  if (!FindPid(m.pid, want, pid)) {
    return fail(Tr("its nature, gender and shininess can't be kept in XD"));
  }
  const bool pidChanged = pid != m.pid;
  core.pid = pid;
  if (!canGender) {
    c.changes.push_back({ChangeKind::Changed, Tr("Gender: XD's rules for this Pokemon decide it, not the DS / 3DS game's.")});
  }
  if (pidChanged) {
    c.changes.push_back({ChangeKind::Changed, Tr("Personality value: adjusted a little so that its nature, gender and shininess stay the same in XD.")});
  }

  const uint8_t dsAbility = OtherAbility(m.ability);
  const bool dsHidden = m.hiddenAbility;
  bool xdHidden = false;
  {
    const auto aname = [&](uint16_t id) { return t.abilityName ? t.abilityName(id) : std::string(); };
    const std::string dsA = aname(dsAbility).empty() ? Fmt("#%d", static_cast<int>(dsAbility)) : aname(dsAbility);
    if (dsHidden) {
      if (sp.hiddenAbility != 0) {
        xdHidden = true;
        c.changes.push_back({ChangeKind::Fine, Fmt(Tr("Ability: %s (hidden ability): kept."), dsA)});
      } else {
        const std::string n = aname(sp.abilities[0]).empty() ? Fmt("#%d", static_cast<int>(sp.abilities[0])) : aname(sp.abilities[0]);
        c.changes.push_back({ChangeKind::Changed, Fmt(Tr("Ability: \"%s\" is a hidden ability XD doesn't have here. It becomes \"%s\", the Pokemon's normal ability."), dsA, n)});
      }
    } else if (dsAbility == sp.abilities[0] || sp.abilities[1] == 0) {
      core.secondAbility = false;
      if (dsAbility == sp.abilities[0]) c.changes.push_back({ChangeKind::Fine, Fmt(Tr("Ability: %s: kept."), dsA)});
      else {
        const std::string n = aname(sp.abilities[0]).empty() ? Fmt("#%d", static_cast<int>(sp.abilities[0])) : aname(sp.abilities[0]);
        c.changes.push_back({ChangeKind::Changed, Fmt(Tr("Ability: \"%s\" is not one of its abilities in XD. It becomes \"%s\"."), dsA, n)});
      }
    } else if (dsAbility == sp.abilities[1]) {
      core.secondAbility = true;
      c.changes.push_back({ChangeKind::Fine, Fmt(Tr("Ability: %s: kept."), dsA)});
    } else {
      core.secondAbility = (pid & 1) != 0;
      const uint8_t to = sp.abilities[core.secondAbility ? 1 : 0];
      const std::string n = aname(to).empty() ? Fmt("#%d", static_cast<int>(to)) : aname(to);
      c.changes.push_back({ChangeKind::Changed, Fmt(Tr("Ability: \"%s\" is not one of its abilities in XD. It becomes \"%s\"."), dsA, n)});
    }
  }

  {
    std::array<uint16_t, 4> dsMove{};
    std::array<uint16_t, 4> finalMove{};
    std::array<uint8_t, 4> ups{};
    std::array<uint8_t, 4> dsPp{};
    int missing = 0;
    for (size_t i = 0; i < 4; i++) {
      dsMove[i] = m.moves[i];
      dsPp[i] = m.pp[i];
      ups[i] = std::min<uint8_t>(m.ppUps[i], 3);
    }
    std::array<char, 4> replaced{};
    for (size_t i = 0; i < 4; i++) {
      if (dsMove[i] == 0) continue;
      finalMove[i] = XdMoveOf(dsMove[i], r);
      if (finalMove[i] == 0) missing++;
    }
    auto inSet = [&](uint16_t mv) {
      return std::find(finalMove.begin(), finalMove.end(), mv) != finalMove.end();
    };
    std::vector<std::string> keptNames;
    for (size_t i = 0; i < 4; i++) {
      if (dsMove[i] == 0) continue;
      if (finalMove[i] != 0) {
        keptNames.push_back(t.moveName ? t.moveName(finalMove[i]) : Fmt("#%d", static_cast<int>(finalMove[i])));
        continue;
      }
      uint16_t swap = 0;
      for (auto lm = sp.levelUp.rbegin(); lm != sp.levelUp.rend(); ++lm) {
        if (lm->level <= level && lm->move != 0 && lm->move < r.moves.size() && r.moves[lm->move].exists && !r.moves[lm->move].shadow &&
            !inSet(lm->move)) {
          swap = lm->move;
          break;
        }
      }
      const std::string what = Fmt(Tr("Move #%d (a move of a later generation)"), static_cast<int>(dsMove[i]));
      if (swap != 0) {
        finalMove[i] = swap;
        replaced[i] = 1;
        c.changes.push_back({ChangeKind::Changed, Fmt(Tr("%s isn't in XD: swapped for \"%s\", the last move it learns by level that XD has."), what,
                                                      t.moveName ? t.moveName(swap) : Fmt("#%d", static_cast<int>(swap)))});
      } else {
        c.changes.push_back({ChangeKind::Changed, Fmt(Tr("%s isn't in XD and nothing fits in its place: it is left out."), what)});
      }
    }
    if (!keptNames.empty()) {
      std::string list;
      for (const std::string& n : keptNames) list += (list.empty() ? "" : ", ") + n;
      c.changes.push_back({ChangeKind::Fine, Fmt(Tr("Moves %s: kept."), list)});
    }
    (void)missing;
    int n = 0;
    for (size_t i = 0; i < 4; i++) {
      if (finalMove[i] == 0) continue;
      const uint8_t base = r.moves[finalMove[i]].basePp;
      const uint8_t u = replaced[i] ? 0 : ups[i];
      const int maxPp = base + base * u / 5;
      const int pp = replaced[i] ? maxPp : std::min<int>(dsPp[i], maxPp);
      core.moves[static_cast<size_t>(n)] = {finalMove[i], static_cast<uint8_t>(pp), u};
      n++;
    }
    if (n == 0) return fail(Tr("none of its moves exist in XD"));
  }

  core.hp = 1;
  std::array<uint8_t, xd::save::kPokemonSize> rec{};
  engine::colo::PokemonCore tmp = core;
  xd::colosseum::XdFromCore(tmp, rec.data(), t.order);
  std::array<uint16_t, 6> stats{};
  if (!xd::legality::ExpectedStats(r, xd::save::ParsePokemon(rec.data(), t.order), stats)) return fail(Tr("its stats can't be worked out"));
  for (size_t i = 0; i < 6; i++) core.stats[i] = stats[i];
  core.hp = stats[0];
  xd::colosseum::XdFromCore(core, rec.data(), t.order);
  if (xdHidden) rec[0x1A] |= 0x80;
  c.xd = rec;

  {
    xd::legality::Context ctx;
    ctx.movesNotJudged = true;
    const auto res = xd::legality::Check(xd::save::ParsePokemon(rec.data(), t.order), r, xd::legality::Level::Legal, ctx);
    if (!res.Ok()) return fail(Fmt(Tr("the legality check says it could not exist in XD: %s"), res.Text(" ")));
  }

  c.changes.push_back({ChangeKind::Note, Tr("Where and when it was met: XD has none of the DS / 3DS games' places, so this is left out.")});
  const std::string nature = t.natureName ? t.natureName(static_cast<uint8_t>(pid % 25)) : std::string();
  c.kept = Fmt(Tr("species, level, nature (%s), strengths (IVs and EVs), shininess, nickname, original trainer and ID, friendship"),
               nature.empty() ? std::string("?") : nature);
  return c;
}

}

std::vector<Candidate> Candidates(const engine::ds::Save& save, const Target& target) {
  std::vector<Candidate> out;
  if (target.rules == nullptr) return out;
  const Maker maker(target);
  for (const engine::ds::SaveMon& sm : save.mons) out.push_back(maker.Make(ForeignOf(sm, save.generation), save.generation));
  return out;
}

std::vector<Candidate> Candidates(const engine::n3ds::Save& save, const Target& target) {
  std::vector<Candidate> out;
  if (target.rules == nullptr) return out;
  const Maker maker(target);
  for (const engine::n3ds::SaveMon& sm : save.mons) out.push_back(maker.Make(ForeignOf(sm, save.generation), save.generation));
  return out;
}

bool FirstFreePlace(const xd::save::Save& save, int& box, int& place) {
  for (int b = 0; b < xd::save::kBoxCount; b++) {
    for (int i = 0; i < xd::save::kBoxSlots; i++) {
      if (save.boxes[static_cast<size_t>(b)].slots[static_cast<size_t>(i)].IsEmpty()) {
        box = b + 1;
        place = i + 1;
        return true;
      }
    }
  }
  return false;
}

namespace {

constexpr int kFirstPackMove = 375;
constexpr uint16_t LastMove(int generation) { return generation == 4 ? 467 : generation == 5 ? 559 : 621; }
constexpr uint8_t LastAbility(int generation) { return generation == 4 ? 123 : generation == 5 ? 164 : 191; }

int PpThere(int move, int base, int generation) {
  static constexpr struct {
    uint16_t move;
    uint8_t since, pp;
  } kLess[] = {{105, 4, 10}, {37, 5, 10}, {80, 5, 10}, {200, 5, 10}, {26, 6, 10}, {136, 6, 10}, {248, 6, 10},
               {14, 6, 20}, {66, 6, 20}, {74, 6, 20}, {107, 6, 10}, {112, 6, 20}, {130, 6, 10}, {151, 6, 20}, {326, 6, 20}, {343, 6, 25}};
  for (const auto& l : kLess) {
    if (l.move == move && generation >= l.since) base = std::min<int>(base, l.pp);
  }
  return base;
}

int DsMoveOf(uint16_t xd, const Rules& r) {
  if (xd >= r.moves.size() || !r.moves[xd].exists || r.moves[xd].shadow) return 0;
  return xd <= 354 ? xd : xd >= kFirstPackMove ? xd - 20 : 0;
}

int DsItemOf(uint16_t xd) {
  if (xd >= 133 && xd <= 167) return xd + 16;
  if (xd >= 168 && xd <= 174) return xd + 33;
  if (xd >= 179 && xd <= 225) return xd + 34;
  return 0;
}

bool SameName(const std::u16string& a, const std::u16string& b) {
  const auto low = [](char16_t c) { return (c >= u'A' && c <= u'Z') || (c >= 0xC0 && c <= 0xDE && c != 0xD7) ? static_cast<char16_t>(c + 32) : c; };
  return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [&](char16_t x, char16_t y) { return low(x) == low(y); });
}

std::u16string TitleCase(const std::u16string& s) {
  std::u16string out = s;
  bool first = true;
  for (char16_t& c : out) {
    const bool capital = (c >= u'A' && c <= u'Z') || (c >= 0xC0 && c <= 0xDE && c != 0xD7);
    if (capital && !first) c = static_cast<char16_t>(c + 32);
    first = c == u' ' || c == u'-' || c == u'.';
  }
  return out;
}

std::u16string FromUtf8(const std::string& s) {
  std::u16string out;
  for (size_t i = 0; i < s.size();) {
    const unsigned char c = static_cast<unsigned char>(s[i]);
    const size_t n = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
    uint32_t v = n == 1 ? c : n == 2 ? c & 0x1Fu : c & 0x0Fu;
    for (size_t k = 1; k < n && i + k < s.size(); k++) v = v << 6 | (static_cast<unsigned char>(s[i + k]) & 0x3Fu);
    out += n == 4 ? u'?' : static_cast<char16_t>(v);
    i += n;
  }
  return out;
}

std::u16string ForGeneration(std::u16string s, int generation, uint8_t language) {
  for (char16_t& c : s) {
    if (c == u'\'') c = u'\u2019';
    if (generation == 6 && language != 1 && c == u'\u2642') c = 0xE08E;
    if (generation == 6 && language != 1 && c == u'\u2640') c = 0xE08F;
    if (generation == 5 && language != 1 && c == u'\u2642') c = 0x246D;
    if (generation == 5 && language != 1 && c == u'\u2640') c = 0x246E;
  }
  return s;
}

struct Sender {
  const Target& t;
  const Rules& r;
  int gen;
  const engine::n3ds::Trainer* to = nullptr;

  const char* Tr(const char* s) const { return t.tr ? t.tr(s) : s; }
  std::string Named(const std::function<std::string(uint16_t)>& names, uint16_t id) const {
    const std::string n = names ? names(id) : std::string();
    return n.empty() ? Fmt("#%d", static_cast<int>(id)) : n;
  }
  std::string AbilityNamed(uint8_t id) const { return Named(t.abilityName, id); }

  Outgoing Make(const xd::save::Pokemon& p, const xd::save::ShadowEntry* shadow, int box, int index) const;
  void For3ds(Outgoing& o, const engine::colo::PokemonCore& c, const xd::legality::SpeciesRules& sp, uint8_t abilityNumber, const std::u16string& name, const std::u16string& trainer) const;
};

Outgoing Sender::Make(const xd::save::Pokemon& p, const xd::save::ShadowEntry* shadow, int box, int index) const {
  Outgoing o;
  o.box = box;
  o.index = index;
  o.xdSpecies = p.species;
  o.species = Named(t.speciesName, p.species);
  o.level = std::to_string(p.level);
  o.shiny = engine::ds::IsShiny(p.pid, p.OtTrainerId(), p.OtSecretId());
  const auto fail = [&](const std::string& why) {
    o.problem = why;
    o.changes.clear();
    return o;
  };
  const engine::colo::PokemonCore c = xd::colosseum::CoreFromXd(p.raw.data(), t.order);
  const bool known = p.species < r.species.size() && r.species[p.species].exists;
  const int gender = known ? XdGender(p.pid, r.species[p.species].sexRatio) : 2;
  o.gender = gender == 2 ? ' ' : gender == 1 ? 'f' : 'm';
  const std::u16string plainName = known && t.speciesName ? FromUtf8(t.speciesName(p.species)) : std::u16string();
  const bool nicknamed = !SameName(p.nickname, plainName);
  o.nickname = nicknamed ? xd::save::ToUtf8(p.nickname) : std::string();

  if (c.egg) return fail(Tr("eggs can't be traded"));
  if (c.invalid) return fail(Tr("it is marked as a bad egg"));
  if (p.shadowId != 0 && (shadow == nullptr || !shadow->Purified())) return fail(Tr("it is a Shadow Pokemon: purify it first"));
  if (!known) return fail(Tr("Pokemon XD doesn't know this species"));
  const auto& sp = r.species[p.species];
  if (sp.formOf != 0) return fail(Tr("the DS / 3DS games don't have this form"));
  if (p.species >= r.vanillaSpecies && !(t.official && t.official(false, p.species))) return fail(Tr("it is a Pokemon of a mod"));
  if (sp.national == 0) return fail(Tr("Pokemon XD doesn't know this species"));
  if (sp.national > LastSpecies(gen)) {
    return fail(gen == 4   ? Tr("the Generation 4 games don't know this Pokemon")
                : gen == 5 ? Tr("the Generation 5 games don't know this Pokemon")
                           : Tr("the Generation 6 games don't know this Pokemon"));
  }
  if ((sp.national == 151 || sp.national == 386) && c.eventFlag == 0) return fail(Tr("the games don't trade a Mew or Deoxys that lacks its event mark"));
  if (gen == 6 && c.heldItem != 0) return fail(Tr("it holds an item, and the Poke Transporter lets none through: take the item off in XD first"));
  const int item = DsItemOf(c.heldItem);
  if (c.heldItem != 0 && item == 0) return fail(Tr("it holds an item the DS games keep under another number or don't have: take the item off in XD first"));
  std::array<int, 4> moves{};
  int count = 0;
  for (const auto& m : c.moves) {
    if (m.id == 0) continue;
    const bool ofMod = m.id >= r.vanillaMoves && !(t.official && t.official(true, m.id));
    const int ds = ofMod ? 0 : DsMoveOf(m.id, r);
    if (ds == 0 || ds > LastMove(gen)) {
      return fail(Fmt(Tr("it knows \"%s\", a move the DS / 3DS game doesn't have: let it forget the move in XD first"), Named(t.moveName, m.id)));
    }
    moves[static_cast<size_t>(count++)] = ds;
  }
  if (count == 0) return fail(Tr("it has no moves"));
  {
    xd::legality::Context ctx;
    ctx.shadow = shadow;
    ctx.movesNotJudged = true;
    ctx.shinyShadowAllowed = true;
    const auto res = xd::legality::Check(p, r, xd::legality::Level::Safe, ctx);
    if (!res.Ok()) return fail(Fmt(Tr("its record is not in order: %s"), res.Text(" ")));
  }
  uint32_t top = 0;
  if (!xd::legality::ExpForLevel(r, sp.growth, 100, top) || c.exp > top) return fail(Tr("its experience is more than level 100 needs"));

  static constexpr uint8_t kLanguage[7] = {2, 1, 2, 5, 3, 4, 7};
  const uint8_t language = c.origin[3] < 7 ? kLanguage[c.origin[3]] : 2;
  std::u16string name = p.nickname;
  if (!nicknamed && gen >= 5) name = TitleCase(name);
  name = ForGeneration(name, gen, language);
  const std::u16string trainer = ForGeneration(p.otName, gen, language);
  if (name.empty() || name.size() > 10 || !engine::ds::CanWriteText(name, gen == 4 ? 4 : 5)) return fail(Tr("its name has letters the DS / 3DS game doesn't have: give it another nickname first"));
  if (trainer.empty() || trainer.size() > 7 || !engine::ds::CanWriteText(trainer, gen == 4 ? 4 : 5)) return fail(Tr("its original trainer's name doesn't fit in the DS / 3DS game"));

  PlainMon& m = o.ds;
  m.Set32(0x00, p.pid);
  m.Set16(0x08, sp.national);
  m.Set16(0x0A, static_cast<uint16_t>(item));
  m.Set16(0x0C, p.OtTrainerId());
  m.Set16(0x0E, p.OtSecretId());
  m.Set32(0x10, c.exp);
  m.b[0x14] = 70;
  const bool second = c.secondAbility && sp.abilities[1] != 0;
  const uint8_t ability = sp.abilities[second ? 1 : 0];
  if (ability == 0 || OtherAbility(ability) > LastAbility(gen)) {
    return fail(Fmt(Tr("its ability \"%s\" doesn't exist in the DS / 3DS game"), AbilityNamed(ability)));
  }
  m.b[0x15] = OtherAbility(ability);
  if (p.HiddenAbility() && sp.hiddenAbility != 0 && sp.hiddenAbility != ability) {
    o.changes.push_back({ChangeKind::Changed, Fmt(Tr("Ability: a Pokemon from Generation 3 never has a hidden ability there. \"%s\" becomes \"%s\", its normal one."),
                                                  AbilityNamed(sp.hiddenAbility), AbilityNamed(ability))});
  } else {
    o.changes.push_back({ChangeKind::Fine, Fmt(Tr("Ability: %s: kept."), AbilityNamed(ability))});
  }
  m.b[0x16] = static_cast<uint8_t>((c.mark & 1 ? 1 : 0) | (c.mark & 4 ? 2 : 0) | (c.mark & 2 ? 4 : 0) | (c.mark & 8 ? 8 : 0));
  m.b[0x17] = language;
  const int fromXd[6] = {0, 1, 2, 5, 3, 4};
  uint32_t iv = nicknamed ? 1u << 31 : 0;
  for (size_t i = 0; i < 6; i++) {
    const size_t x = static_cast<size_t>(fromXd[i]);
    m.b[0x18 + i] = static_cast<uint8_t>(std::min<int>(c.evs[x], 255));
    iv |= static_cast<uint32_t>(c.ivs[x] & 31) << (5 * i);
  }
  m.Set32(0x38, iv);
  for (size_t i = 0; i < 5; i++) m.b[0x1E + i] = c.contest[i];
  m.b[0x23] = c.sheen;
  std::string moveList;
  for (size_t i = 0, k = 0; i < 4; i++) {
    if (c.moves[i].id == 0) continue;
    const int ds = moves[k];
    const int base = PpThere(ds, r.moves[c.moves[i].id].basePp, gen);
    const int ups = std::min<int>(c.moves[i].ppUps, 3);
    m.Set16(0x28 + k * 2, static_cast<uint16_t>(ds));
    m.b[0x30 + k] = static_cast<uint8_t>(std::min(base + base * ups / 5, 255));
    m.b[0x34 + k] = static_cast<uint8_t>(ups);
    moveList += (moveList.empty() ? "" : ", ") + Named(t.moveName, c.moves[i].id);
    k++;
  }
  o.changes.push_back({ChangeKind::Fine, Fmt(Tr("Moves %s: kept."), moveList)});
  if (item != 0) o.changes.push_back({ChangeKind::Fine, Tr("Held item: it goes along.")});
  uint32_t ribbons = 0;
  int kept = 0;
  for (size_t i = 0; i < 5; i++) {
    const int rank = std::min<int>(c.contestRanks[i], 4);
    ribbons |= ((1u << rank) - 1) << (4 * i);
    kept += rank;
  }
  for (size_t i = 0; i < 12; i++) {
    if (c.ribbons[i] != 0) {
      ribbons |= 1u << (20 + i);
      kept++;
    }
  }
  m.Set32(0x3C, ribbons);
  if (kept > 0) o.changes.push_back({ChangeKind::Fine, Fmt(Tr("Ribbons: %d kept."), kept)});
  uint8_t form = 0;
  if (sp.national == 201) {
    const uint32_t v = p.pid;
    form = static_cast<uint8_t>(((v >> 18 & 0xC0) | (v >> 12 & 0x30) | (v >> 6 & 0xC) | (v & 3)) % 28);
  }
  m.b[0x40] = static_cast<uint8_t>((c.eventFlag != 0 ? 1 : 0) | (gender == 1 ? 2 : gender == 2 ? 4 : 0) | form << 3);
  if (gen != 6) {
    engine::ds::WriteText(m.b.data() + 0x48, 11, name, gen);
    engine::ds::WriteText(m.b.data() + 0x68, 8, trainer, gen);
  }
  switch (c.origin[0]) {
  case 8: m.b[0x5F] = 1; break;
  case 9: m.b[0x5F] = 2; break;
  case 10: m.b[0x5F] = 3; break;
  case 1: m.b[0x5F] = 4; break;
  case 2: m.b[0x5F] = 5; break;
  default: m.b[0x5F] = 15; break;
  }
  m.b[0x7B] = static_cast<uint8_t>(std::clamp(t.today[0] - 2000, 0, 99));
  m.b[0x7C] = static_cast<uint8_t>(std::clamp(t.today[1], 1, 12));
  m.b[0x7D] = static_cast<uint8_t>(std::clamp(t.today[2], 1, 31));
  if (gen == 4) {
    m.Set16(0x46, 55);
    m.Set16(0x80, 55);
  } else {
    m.b[0x41] = static_cast<uint8_t>(p.pid % 25);
    m.Set16(0x80, 30001);
  }
  m.b[0x82] = c.pokerus;
  m.b[0x83] = c.ball >= 1 && c.ball <= 12 ? c.ball : 4;
  int level = 1;
  for (int l = 1; l <= 100; l++) {
    uint32_t need = 0;
    if (xd::legality::ExpForLevel(r, sp.growth, l, need) && need <= c.exp) level = l;
  }
  m.b[0x84] = static_cast<uint8_t>(level | (c.otGender == 1 ? 0x80 : 0));

  if (gen == 6) For3ds(o, c, sp, second ? 2 : 1, name, trainer);
  o.changes.push_back({ChangeKind::Note, gen == 4 ? Tr("Where it was met: it shows the Pal Park and today's date, as every Pokemon from Generation 3 does there.")
                                                  : Tr("Where it was met: it shows the Poke Transfer and today's date, as every Pokemon from an older game does there.")});
  o.changes.push_back({ChangeKind::Note, Fmt(Tr("Friendship: back to %d, as in every trade."), gen == 6 ? static_cast<int>(o.n3ds.b[0xA2]) : 70)});
  const std::string nature = t.natureName ? t.natureName(static_cast<uint8_t>(p.pid % 25)) : std::string();
  o.kept = Fmt(Tr("species, level, nature (%s), gender, strengths (IVs and EVs), shininess, name, original trainer and ID, Poke Ball"),
               nature.empty() ? std::string("?") : nature);
  return o;
}

void Sender::For3ds(Outgoing& o, const engine::colo::PokemonCore& c, const xd::legality::SpeciesRules& sp, uint8_t abilityNumber, const std::u16string& name, const std::u16string& trainer) const {
  const PlainMon& d = o.ds;
  engine::n3ds::Mon& m = o.n3ds;
  const uint32_t pid = d.Pid();
  uint32_t there = pid;
  if (engine::n3ds::IsShiny(pid, d.TrainerId(), d.SecretId()) != engine::ds::IsShiny(pid, d.TrainerId(), d.SecretId())) there ^= 0x80000000u;
  m.Set32(0x00, pid);
  std::copy_n(d.b.begin() + 0x08, 2, m.b.begin() + 0x08);
  std::copy_n(d.b.begin() + 0x0C, 8, m.b.begin() + 0x0C);
  m.b[0x14] = d.b[0x15];
  m.b[0x15] = abilityNumber;
  m.Set32(0x18, there);
  m.b[0x1C] = static_cast<uint8_t>(pid % 25);
  m.b[0x1D] = d.b[0x40];
  bool capped = false;
  for (size_t i = 0; i < 6; i++) {
    capped = capped || d.b[0x18 + i] > 252;
    m.b[0x1E + i] = std::min<uint8_t>(d.b[0x18 + i], 252);
    m.b[0x24 + i] = d.b[0x1E + i];
  }
  if (capped) o.changes.push_back({ChangeKind::Changed, Tr("Effort values: the 3DS games allow 252 for one stat, the rest above that is lost.")});
  m.b[0x2A] = d.b[0x16];
  m.b[0x2B] = d.b[0x82];
  int contests = 0;
  for (uint8_t rank : c.contestRanks) contests += std::min<int>(rank, 4);
  for (size_t i = 0; i < 12; i++) {
    if (c.ribbons[i] != 0 && kRibbon3ds[i].byte != 0xFF) m.b[0x30 + kRibbon3ds[i].byte] |= static_cast<uint8_t>(1 << kRibbon3ds[i].bit);
  }
  const int battles = (c.ribbons[1] != 0 ? 1 : 0) + (c.ribbons[2] != 0 ? 1 : 0);
  m.b[0x38] = static_cast<uint8_t>(contests);
  m.b[0x39] = static_cast<uint8_t>(battles);
  if (contests > 0) m.b[0x34] |= kContestMemories;
  if (battles > 0) m.b[0x34] |= kBattleMemories;
  if (contests + battles > 0) o.changes.push_back({ChangeKind::Note, Tr("Contest and Battle Tower ribbons: the 3DS games show them as one Contest Memory and one Battle Memory Ribbon.")});
  engine::n3ds::WriteText(m.b.data() + 0x40, engine::n3ds::kNameLetters, name);
  std::copy_n(d.b.begin() + 0x28, 16, m.b.begin() + 0x5A);
  m.Set32(0x74, d.Ivs());
  const uint8_t friendship = static_cast<uint8_t>(sp.initFriend <= 255 ? sp.initFriend : 70);
  engine::n3ds::WriteText(m.b.data() + 0x78, engine::n3ds::kNameLetters, to->name);
  m.b[0x92] = to->gender;
  m.b[0x93] = 1;
  m.b[0x94] = to->region;
  m.b[0x95] = to->country;
  m.b[0xA2] = friendship;
  m.b[0xA4] = 1;
  m.b[0xA5] = 4;
  engine::n3ds::WriteText(m.b.data() + 0xB0, engine::n3ds::kNameLetters, trainer);
  m.b[0xCA] = friendship;
  std::copy_n(d.b.begin() + 0x7B, 3, m.b.begin() + 0xD4);
  m.Set16(0xDA, d.Get16(0x80));
  m.b[0xDC] = d.Ball();
  m.b[0xDD] = d.b[0x84];
  m.b[0xDF] = d.Origin();
  m.b[0xE0] = to->country;
  m.b[0xE1] = to->region;
  m.b[0xE2] = to->consoleRegion;
  m.b[0xE3] = d.Language();
}

bool Sensible(const engine::n3ds::Trainer& t) {
  const bool letters = !t.name.empty() && std::none_of(t.name.begin(), t.name.end(), [](char16_t c) { return c < 0x20 || (c >= 0xD800 && c < 0xE000); });
  return letters && t.game >= 24 && t.game <= 27 && t.gender <= 1 && t.consoleRegion <= 6 && t.consoleRegion != 3 && t.language >= 1 && t.language <= 8 && t.language != 6;
}

bool CanBattle(const xd::save::Pokemon& p) { return !p.IsEmpty() && !p.IsEgg() && (p.flags & 0x20) == 0 && p.hp > 0; }

}

namespace {
std::vector<Outgoing> AllOf(const xd::save::Save& save, const Sender& sender) {
  std::vector<Outgoing> out;
  for (int i = 0; i < xd::save::kPartySize; i++) {
    const auto& p = save.party[static_cast<size_t>(i)];
    if (p.IsEmpty()) continue;
    Outgoing o = sender.Make(p, save.ShadowOf(p), -1, i);
    bool others = false;
    for (int k = 0; k < xd::save::kPartySize; k++) others = others || (k != i && CanBattle(save.party[static_cast<size_t>(k)]));
    if (o.problem.empty() && !others) {
      o.problem = sender.Tr("it is the last Pokemon of the party that can battle");
      o.changes.clear();
    }
    out.push_back(std::move(o));
  }
  for (int b = 0; b < xd::save::kBoxCount; b++) {
    for (int i = 0; i < xd::save::kBoxSlots; i++) {
      const auto& p = save.boxes[static_cast<size_t>(b)].slots[static_cast<size_t>(i)];
      if (!p.IsEmpty()) out.push_back(sender.Make(p, save.ShadowOf(p), b, i));
    }
  }
  return out;
}
}

std::vector<Outgoing> OutgoingOf(const xd::save::Save& save, const Target& target, int generation) {
  if (target.rules == nullptr || (generation != 4 && generation != 5)) return {};
  return AllOf(save, Sender{target, *target.rules, generation});
}

std::vector<Outgoing> OutgoingOf(const xd::save::Save& save, const Target& target, const engine::n3ds::Trainer& arrivesWith) {
  if (target.rules == nullptr) return {};
  const Sender sender{target, *target.rules, 6, &arrivesWith};
  std::vector<Outgoing> out = AllOf(save, sender);
  if (!Sensible(arrivesWith)) {
    for (Outgoing& o : out) {
      o.problem = sender.Tr("the trainer data of the 3DS save can't be read");
      o.changes.clear();
    }
  }
  return out;
}

bool TakeOut(xd::save::Save& save, int box, int index, const char* (*tr)(const char*), std::string& error) {
  const auto say = [&](const char* s) { return std::string(tr != nullptr ? tr(s) : s); };
  const size_t hero = xd::save::SectionOffsetInSlot(save, 2), boxes = xd::save::SectionOffsetInSlot(save, 3), shadows = xd::save::SectionOffsetInSlot(save, 15);
  const bool party = box < 0;
  if (hero == 0 || boxes == 0 || shadows == 0 || index < 0 || index >= (party ? xd::save::kPartySize : xd::save::kBoxSlots) || box >= xd::save::kBoxCount) {
    error = say("That Pokemon is not in the list.");
    return false;
  }
  const size_t partyAt = hero + 0x30, size = xd::save::kPokemonSize;
  const size_t at = party ? partyAt + static_cast<size_t>(index) * size
                          : boxes + static_cast<size_t>(box) * (0x14 + xd::save::kBoxSlots * size) + 0x14 + static_cast<size_t>(index) * size;
  const auto& p = party ? save.party[static_cast<size_t>(index)] : save.boxes[static_cast<size_t>(box)].slots[static_cast<size_t>(index)];
  uint8_t* bytes = save.slotBytes.data();
  if (p.IsEmpty() || at + size > save.slotBytes.size() || std::memcmp(bytes + at, p.raw.data(), size) != 0) {
    error = say("That Pokemon is not in the list.");
    return false;
  }
  if (party) {
    bool others = false;
    for (int k = 0; k < xd::save::kPartySize; k++) others = others || (k != index && CanBattle(save.party[static_cast<size_t>(k)]));
    if (!others) {
      error = say("it is the last Pokemon of the party that can battle");
      return false;
    }
  }
  if (p.shadowId != 0 && p.shadowId < xd::save::kShadowEntries) {
    uint8_t* e = bytes + shadows + p.shadowId * xd::save::kShadowEntrySize;
    xd::save::Write32(e, (xd::save::Read32(e, save.order) & ~0x38000u) | (5u << 15 & 0x38000u), save.order);
    e[0x11] = 0;
  }
  if (party) {
    const size_t after = static_cast<size_t>(xd::save::kPartySize - 1 - index);
    std::memmove(bytes + at, bytes + at + size, after * size);
    std::memset(bytes + partyAt + static_cast<size_t>(xd::save::kPartySize - 1) * size, 0, size);
  } else {
    std::memset(bytes + at, 0, size);
  }
  return true;
}

}
