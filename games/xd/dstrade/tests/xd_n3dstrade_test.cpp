#include "dstrade_fixture.h"

namespace {

bool sOk = true;
void check(bool cond, const std::string& what) {
  std::printf("%s %s\n", cond ? "ok  " : "FAIL", what.c_str());
  sOk &= cond;
}

std::u16string TextAt(const engine::n3ds::Mon& m, size_t at) {
  std::u16string s;
  for (; m.Get16(at) != 0; at += 2) s += static_cast<char16_t>(m.Get16(at));
  return s;
}
void PutText(engine::n3ds::Mon& m, size_t at, const std::u16string& s) {
  for (size_t i = 0; i <= 12; i++) m.Set16(at + 2 * i, i < s.size() ? s[i] : 0);
}

engine::n3ds::Mon Theirs() {
  engine::n3ds::Mon m;
  m.Set32(0x00, 0xDEAD1234);
  m.Set16(0x08, 133);
  m.Set16(0x0C, 12345);
  m.Set16(0x0E, 54321);
  m.Set32(0x10, 8000);
  m.b[0x14] = 2;
  m.b[0x15] = 2;
  m.Set32(0x18, 0x0000A0F0);
  m.b[0x1C] = 7;
  const uint8_t evs[6] = {4, 8, 12, 24, 16, 20}, cnt[6] = {1, 2, 3, 4, 5, 9};
  std::copy(evs, evs + 6, m.b.begin() + 0x1E);
  std::copy(cnt, cnt + 6, m.b.begin() + 0x24);
  m.b[0x2B] = 0x12;
  PutText(m, 0x40, u"Bun");
  m.Set16(0x5A, 33);
  m.Set16(0x5C, 45);
  m.b[0x62] = 10;
  m.b[0x63] = 20;
  m.b[0x66] = 1;
  m.Set32(0x74, 1u | 2u << 5 | 3u << 10 | 6u << 15 | 4u << 20 | 5u << 25 | 1u << 31);
  PutText(m, 0x78, u"Holder");
  m.b[0x93] = 1;
  m.b[0xA2] = 111;
  PutText(m, 0xB0, u"Calem");
  m.b[0xCA] = 222;
  m.b[0xDC] = 3;
  m.b[0xDD] = 0x80 | 9;
  m.b[0xDF] = 24;
  m.b[0xE3] = 3;
  return m;
}

Candidate Bring(const engine::n3ds::Mon& m, const Target& t, int gen, bool ok = true) {
  engine::n3ds::Save s;
  s.generation = gen;
  s.mons.push_back({m, 2, 4});
  s.mons[0].mon.checksumOk = ok;
  return Candidates(s, t)[0];
}

void Bringing(const Target& tv, const Target& tp, const Rules& pack) {
  for (int gen = 6; gen <= 7; gen++) {
    const std::string g = " (Generation " + std::to_string(gen) + ")";
    engine::n3ds::Mon m = Theirs();
    if (gen == 6) {
      m.b[0x2A] = 4 | 8 | 16;
      m.b[0x16] = 0xFF;
    } else {
      m.Set16(0x16, 1 << 4 | 2 << 6 | 1 << 8);
      m.b[0x2A] = 0xFF;
    }
    m.b[0x30] = 0x02 | 0x80;
    m.b[0x33] = 0x02 | 0x10;
    m.b[0x34] = 0x20 | 0x02;
    m.b[0x38] = 5;
    const Candidate c = Bring(m, tv, gen);
    check(c.problem.empty(), "a plain one can come" + g + ": " + c.problem);
    const xd::save::Pokemon p = xd::save::ParsePokemon(c.xd.data(), tv.order);
    check(c.where == "Box 3, place 5" && c.gender == 'm' && !c.shiny && c.nickname == "Bun", "its row" + g);
    check(p.species == 133 && p.exp == 8000 && p.level == 20 && p.pid % 25 == 7 && (p.pid & 0xFF) >= 31 && !p.IsShiny(), "species, level, nature from its own byte, gender" + g);
    check(p.ivs == std::array<uint8_t, 6>{1, 2, 3, 4, 5, 6}, "IVs" + g);
    check(p.evs[0] == 4 && p.evs[1] == 8 && p.evs[2] == 12 && p.evs[3] == 16 && p.evs[4] == 20 && p.evs[5] == 24, "EVs" + g);
    check(p.nickname == u"Bun" && p.otName == u"Calem" && p.OtTrainerId() == 12345 && p.OtSecretId() == 54321, "names and IDs" + g);
    check(p.friendship == 111 && p.metLevel == 9 && p.ball == 3 && p.SecondAbility(), "friendship of who has it now, met level, ball, ability" + g);
    check(p.moves[0].id == 33 && p.moves[0].pp == 10 && p.moves[0].ppUps == 1 && p.moves[1].id == 45, "moves" + g);
    check(p.marks == (2 | 8) && Has(c, "star and the diamond"), "markings" + g);
    const auto got = xd::colosseum::CoreFromXd(c.xd.data(), tv.order).ribbons;
    std::remove_cv_t<decltype(got)> r{};
    r[0] = r[4] = r[5] = r[11] = 1;
    check(got == r && Has(c, "Ribbons: 6 that XD doesn't know are left out; 4 kept"), "ribbons" + g);
    m.b[0x93] = 0;
    check(xd::save::ParsePokemon(Bring(m, tv, gen).xd.data(), tv.order).friendship == 222, "friendship of its first trainer when that one has it" + g);

    const auto stays = [&](engine::n3ds::Mon x, const Target& t, const char* part, const char* what) {
      const Candidate k = Bring(x, t, gen);
      check(k.problem.find(part) != std::string::npos && k.changes.empty(), std::string(what) + g + ": " + k.problem);
    };
    engine::n3ds::Mon x = m;
    check(Bring(m, tv, gen, false).problem.find("damaged") != std::string::npos, "a damaged record stays" + g);
    x.Set16(0x04, 1);
    stays(x, tv, "bad egg", "a bad egg stays");
    x = m;
    x.Set32(0x74, x.Get32(0x74) | 1u << 30);
    stays(x, tv, "eggs", "an egg stays");
    x = m;
    x.Set16(0x08, 800);
    stays(x, tv, gen == 6 ? "not a Pokemon number" : "Gen 5-7 Pokemon pack", "No. 800");
    x.Set16(0x08, 720);
    stays(x, tv, "Gen 5-7 Pokemon pack", "a Generation 6 species needs the pack");
    check(Bring(x, tp, gen).problem.empty(), "... and comes with it" + g + ": " + Bring(x, tp, gen).problem);
    x = m;
    x.b[0x1D] = 2 << 3;
    stays(x, tp, "form", "another form stays");
    x.b[0x1D] = 1 << 3;
    if (gen == 6) {
      stays(x, tp, "form", "form 1 is no Alolan form in Generation 6");
    } else {
      const Candidate a = Bring(x, tp, gen);
      check(a.problem.empty() && xd::save::ParsePokemon(a.xd.data(), tp.order).species == 445 && Has(a, "Alolan"), "an Alolan form comes with the packs: " + a.problem);
      Rules two = pack;
      two.species[446] = two.species[445];
      Target tt = tp;
      tt.rules = &two;
      stays(x, tt, "form", "a form that can't be told stays");
      stays(x, tv, "form", "without the packs it stays");
    }
    x = m;
    PutText(x, 0xB0, u"ElevenLetrs");
    stays(x, tv, "too long", "a trainer's name of 11 letters");
    PutText(x, 0xB0, u"\uE801\uE802");
    stays(x, tv, "can't be read", "a trainer's name in letters of another font");
    x = m;
    PutText(x, 0x40, u"TwelveLetter");
    check(xd::save::ParsePokemon(Bring(x, tv, gen).xd.data(), tv.order).nickname == u"TwelveLett" && Has(Bring(x, tv, gen), "room for 10"), "a long nickname is shortened, said so" + g);
    PutText(x, 0x40, u"\uE801\uE802");
    check(xd::save::ParsePokemon(Bring(x, tv, gen).xd.data(), tv.order).nickname == u"Species133" && Has(Bring(x, tv, gen), "species' name"), "an unreadable nickname, said so" + g);
    x = m;
    x.b[0x1C] = 25;
    stays(x, tv, "damaged", "a nature that doesn't exist");
    x = m;
    x.Set32(0x18, 0x00010000u | ((12345u ^ 54321u ^ 1u ^ 12u) & 0xFFFF));
    const Candidate s = Bring(x, tv, gen);
    const xd::save::Pokemon sp = xd::save::ParsePokemon(s.xd.data(), tv.order);
    check(s.problem.empty() && s.shiny && sp.IsShiny() && sp.pid % 25 == 7 && (sp.pid & 0xFF) >= 31, "one that is shiny by the 3DS games' rule is shiny in XD" + g);
    x = m;
    x.b[0x15] = 4;
    x.b[0x14] = 200;
    check(Has(Bring(x, tv, gen), "hidden ability XD doesn't have"), "a hidden ability" + g);
    x = m;
    x.Set16(0x5C, 600);
    x.Set16(0x0A, 234);
    x.b[0xDC] = 25;
    x.b[0xDE] = 1;
    const Candidate h = Bring(x, tv, gen);
    check(h.problem.empty() && Has(h, "isn't in XD: swapped") && Has(h, "Held item") && Has(h, "ball doesn't exist") && Has(h, "Hyper Training") == (gen == 7), "a later move, an item, a later ball, trained IVs" + g);
  }
}

void Sending(const Target& tv, const Target& tp, const Rules& pack) {
  const engine::n3ds::Trainer to{u"Serena", 25, 1, 7, 110, 2, 5};
  const auto one = [&](const Target& t, const XdSpec& s) { return OutgoingOf(XdSave({}, {{31, XdMon(*t.rules, s)}}), t, to)[0]; };
  XdSpec s;
  s.second = true;
  s.origin = {11, 3, 3, 4};
  const Outgoing o = one(tv, s);
  check(o.problem.empty(), "an XD Pokemon can go: " + o.problem);
  uint8_t stored[232];
  engine::n3ds::Encrypt(o.n3ds, stored, sizeof(stored));
  const engine::n3ds::Mon m = engine::n3ds::Decrypt(stored, sizeof(stored));
  check(m.checksumOk && m.Get16(4) == 0 && m.Get32(0) == s.pid && m.Get32(0x18) == s.pid, "encryption constant = personality value");
  check(m.Get16(0x08) == 133 && m.Get16(0x0A) == 0 && m.Get16(0x0C) == 12345 && m.Get16(0x0E) == 54321 && m.Get32(0x10) == 8000, "species, no item, IDs, experience");
  check(m.b[0x14] == 2 && m.b[0x15] == 2 && m.b[0x1C] == s.pid % 25 && m.b[0x1D] == 0, "ability and its number, nature, male, no form");
  const std::array<uint8_t, 6> ev{4, 8, 12, 24, 16, 20}, cnt{1, 2, 3, 4, 5, 9};
  check(std::equal(ev.begin(), ev.end(), m.b.begin() + 0x1E) && std::equal(cnt.begin(), cnt.end(), m.b.begin() + 0x24), "EVs, contest values");
  check(m.b[0x2A] == (4 | 8) && m.b[0x2B] == 0x12, "markings, Pokerus");
  check(m.b[0x30] == 0x02 && m.b[0x31] == 0 && m.b[0x32] == 0x80 && m.b[0x33] == 0 && m.b[0x34] == 0x20 && m.b[0x38] == 7 && m.b[0x39] == 0, "ribbons, the contest ones as memories");
  check(TextAt(m, 0x40) == u"Species133" && TextAt(m, 0xB0) == u"MICHAEL" && TextAt(m, 0x78) == u"Serena", "the three names");
  check(m.Get16(0x5A) == 33 && m.Get16(0x5C) == 45 && m.Get16(0x5E) == 0 && m.b[0x62] == 28 && m.b[0x63] == 20 && m.b[0x66] == 2 && m.Get16(0x6A) == 0, "moves, full PP, no relearn moves");
  check(m.Get32(0x74) == (1u | 2u << 5 | 3u << 10 | 6u << 15 | 4u << 20 | 5u << 25), "IVs, no egg, no nickname");
  check(m.b[0x92] == 1 && m.b[0x93] == 1 && m.b[0x94] == 7 && m.b[0x95] == 110 && m.b[0xA2] == 70 && m.b[0xA3] == 0 && m.b[0xA4] == 1 && m.b[0xA5] == 4, "who has it now");
  check(m.b[0xCA] == 70 && m.b[0xD4] == 26 && m.b[0xD5] == 12 && m.b[0xD6] == 29 && m.b[0xD1] == 0 && m.Get16(0xDA) == 30001 && m.Get16(0xD8) == 0, "met at the Poke Transfer today");
  check(m.b[0xDC] == 3 && m.b[0xDD] == (0x80 | 20) && m.b[0xDE] == 0 && m.b[0xDF] == 15, "ball, level, trainer's gender, game");
  check(m.b[0xE0] == 110 && m.b[0xE1] == 7 && m.b[0xE2] == 2, "the console it is on");
  check(m.b[0xE3] == 3 || m.b[0xE3] == 5, "language " + std::to_string(m.b[0xE3]));
  const Outgoing asDs = OutgoingOf(XdSave({}, {{31, XdMon(*tv.rules, s)}}), tv, 5)[0];
  check(m.b[0xE3] == asDs.ds.Language(), "... the same as in the DS games");
  for (size_t i : {0x16, 0x17, 0x2C, 0x35, 0x36, 0x3A, 0x72, 0x73, 0xA6, 0xA7, 0xCB, 0xCC, 0xCD, 0xD0, 0xE4, 0xE7}) check(m.b[i] == 0, "byte " + std::to_string(i) + " is empty");

  {
    engine::n3ds::Save back;
    back.generation = 6;
    back.mons.push_back({m, 0, 0});
    const Candidate c = Candidates(back, tv)[0];
    const xd::save::Pokemon a = XdMon(*tv.rules, s), b = xd::save::ParsePokemon(c.xd.data(), tv.order);
    check(c.problem.empty() && b.pid == a.pid && b.otId == a.otId && b.ivs == a.ivs && b.evs == a.evs && b.stats == a.stats && b.exp == a.exp && b.ribbons == a.ribbons && b.ball == a.ball &&
              b.marks == a.marks && b.SecondAbility(),
          "back in XD it is the same Pokemon: " + c.problem);
  }
  {
    XdSpec x = s;
    x.pid = 0x00010000u | ((12345u ^ 54321u ^ 1u ^ 10u) & 0xFFFF);
    const Outgoing t = one(tv, x);
    check(t.problem.empty() && t.n3ds.Get32(0) == x.pid && t.n3ds.Get32(0x18) == (x.pid ^ 0x80000000u) && t.n3ds.b[0x1C] == x.pid % 25 && !engine::n3ds::IsShiny(t.n3ds.Get32(0x18), 12345, 54321),
          "one that would turn shiny doesn't");
    x.pid ^= 8;
    const Outgoing u = one(tv, x);
    check(u.shiny && u.n3ds.Get32(0x18) == x.pid && u.n3ds.Get32(0) == x.pid, "a shiny one stays as it is");
  }
  {
    XdSpec x = s;
    x.nick = u"Mr.\u2640's";
    check(TextAt(one(tv, x).n3ds, 0x40) == u"Mr.\uE08F\u2019s" && (one(tv, x).n3ds.Get32(0x74) >> 31) == 1, "a nickname with signs");
  }
  {
    xd::save::Pokemon p = XdMon(*tv.rules, s);
    engine::colo::PokemonCore c = xd::colosseum::CoreFromXd(p.raw.data(), tv.order);
    c.evs = {255, 252, 0, 0, 0, 0};
    c.ribbons[1] = 1;
    c.contestRanks = {};
    std::array<uint8_t, xd::save::kPokemonSize> rec{};
    c.stats = {};
    c.hp = 1;
    xd::colosseum::XdFromCore(c, rec.data(), tv.order);
    std::array<uint16_t, 6> st{};
    xd::legality::ExpectedStats(*tv.rules, xd::save::ParsePokemon(rec.data(), tv.order), st);
    c.stats = st;
    xd::colosseum::XdFromCore(c, rec.data(), tv.order);
    const Outgoing e = OutgoingOf(XdSave({}, {{0, xd::save::ParsePokemon(rec.data(), tv.order)}}), tv, to)[0];
    check(e.problem.empty() && e.n3ds.b[0x1E] == 252 && e.n3ds.b[0x1F] == 252 && HasO(e, "252"), "255 EVs become 252, said so: " + e.problem);
    check(e.n3ds.b[0x34] == 0x40 && e.n3ds.b[0x38] == 0 && e.n3ds.b[0x39] == 1, "the Winning Ribbon is a battle memory");
  }
  const auto stays = [&](const Target& t, const XdSpec& x, const char* part, const char* what) {
    const Outgoing r = one(t, x);
    check(r.problem.find(part) != std::string::npos && r.changes.empty(), std::string(what) + ": " + r.problem);
  };
  XdSpec x = s;
  x.egg = true;
  stays(tv, x, "eggs", "an egg stays");
  x = s;
  x.shadow = 5;
  stays(tv, x, "Shadow Pokemon", "a Shadow Pokemon stays");
  x = s;
  x.item = 200;
  stays(tv, x, "take the item off", "one with any held item stays (Leftovers)");
  x = s;
  x.species = 441;
  check(one(tp, x).problem.empty() && one(tp, x).n3ds.Species() == 720, "a Generation 6 species goes: " + one(tp, x).problem);
  x.species = 442;
  stays(tp, x, "Generation 6 games don't know", "a Generation 7 species stays");
  x.species = 445;
  stays(tp, x, "form", "an Alolan form stays");
  x.species = 443;
  stays(tp, x, "of a mod", "a mod's species stays");
  x = s;
  x.moves = {33, 641, 0, 0};
  check(one(tp, x).problem.empty() && one(tp, x).n3ds.Get16(0x5C) == 621, "the last Generation 6 move goes");
  x.moves = {33, 642, 0, 0};
  stays(tp, x, "a move the DS / 3DS game doesn't have", "a Generation 7 move stays");
  x.moves = {14, 0, 0, 0};
  check(one(tv, x).n3ds.b[0x62] == 28, "Swords Dance has 20 PP there (and two PP Ups)");
  Rules late = pack;
  late.species[133].abilities[1] = 192;
  Target tl = tp;
  tl.rules = &late;
  stays(tl, s, "doesn't exist in the DS / 3DS game", "a Generation 7 ability stays");
  const auto with = [&](engine::n3ds::Trainer t) { return OutgoingOf(XdSave({}, {{31, XdMon(*tv.rules, s)}}), tv, t)[0].problem; };
  check(with(to).empty(), "a sensible trainer");
  engine::n3ds::Trainer bad = to;
  bad.name.clear();
  check(!with(bad).empty(), "a trainer without a name");
  bad = to;
  bad.game = 30;
  check(!with(bad).empty(), "a game of another generation");
  bad = to;
  bad.consoleRegion = 3;
  check(!with(bad).empty(), "a console region that doesn't exist");
  bad = to;
  bad.language = 6;
  check(!with(bad).empty(), "a language that doesn't exist");
}

}

int main() {
  Rules vanilla = MakeRules(false), pack = MakeRules(true);
  for (Rules* r : {&vanilla, &pack}) {
    r->items.resize(300);
    for (auto& i : r->items) i.exists = true;
  }
  pack.moves.resize(760);
  for (size_t i = 488; i < 760; i++) {
    pack.moves[i].exists = true;
    pack.moves[i].basePp = 20;
  }
  pack.species[441] = pack.species[442] = pack.species[443] = pack.species[445] = pack.species[133];
  pack.species[441].national = 720;
  pack.species[442].national = 790;
  pack.species[443].national = 5;
  pack.species[445].formOf = 133;
  pack.species[445].formKind = 1;
  Target tv = MakeTarget(vanilla), tp = MakeTarget(pack);
  tv.today = tp.today = {2026, 12, 29};
  tp.official = [](bool, uint16_t id) { return id != 443; };
  Bringing(tv, tp, pack);
  tv.speciesName = tp.speciesName = [](uint16_t id) { return "SPECIES" + std::to_string(id); };
  Sending(tv, tp, pack);
  std::printf(sOk ? "ALL OK\n" : "SOME FAILED\n");
  return sOk ? 0 : 1;
}
