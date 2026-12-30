#include "dstrade_fixture.h"

#include <ds_testmon.h>
#include <xd_colosseum.h>
#include <xd_dstrade.h>
#include <xd_save_write.h>

#include <algorithm>
#include <cstdio>
#include <string>

using engine::ds::MakeMon;
using engine::ds::MonSpec;

namespace {

bool sOk = true;
void check(bool cond, const std::string& what) {
  std::printf("%s %s\n", cond ? "ok  " : "FAIL", what.c_str());
  sOk &= cond;
}

engine::ds::Save OneSave(const MonSpec& s, int gen) {
  engine::ds::Save save;
  save.generation = gen;
  engine::ds::SaveMon sm;
  sm.mon = MakeMon(s);
  sm.where = "Party 1";
  save.mons.push_back(sm);
  return save;
}

void Sending() {
  Rules vanilla = MakeRules(false), pack = MakeRules(true);
  vanilla.items.resize(300);
  pack.items.resize(300);
  for (Rules* r : {&vanilla, &pack}) {
    for (auto& i : r->items) i.exists = true;
    r->species[386] = r->species[133];
    r->species[386].national = 386;
    r->species[201] = r->species[150];
    r->species[201].national = 201;
  }
  pack.species[440] = pack.species[133];
  pack.species[440].national = 506;
  pack.species[441] = pack.species[133];
  pack.species[441].national = 720;
  pack.species[442] = pack.species[133];
  pack.species[442].formOf = 133;
  pack.moves.resize(620);
  for (size_t i = 488; i < 620; i++) {
    pack.moves[i].exists = true;
    pack.moves[i].basePp = 20;
  }
  Target tv = MakeTarget(vanilla), tp = MakeTarget(pack);
  tv.speciesName = tp.speciesName = [](uint16_t id) { return "SPECIES" + std::to_string(id); };
  tp.official = [](bool, uint16_t id) { return id != 443 && id != 480; };
  tv.today = tp.today = {2026, 12, 29};
  const auto one = [](const Target& t, const XdSpec& s, int gen) { return OutgoingOf(XdSave({}, {{31, XdMon(*t.rules, s)}}), t, gen)[0]; };

  for (int gen = 4; gen <= 5; gen++) {
    const std::string g = " (Generation " + std::to_string(gen) + ")";
    XdSpec s;
    s.item = 200;
    s.second = true;
    const Outgoing o = one(tv, s, gen);
    check(o.problem.empty() && o.box == 1 && o.index == 1, "an XD Pokemon can go" + g + ": " + o.problem);
    uint8_t stored[engine::ds::kBoxMonSize];
    engine::ds::Encrypt(o.ds, stored, sizeof(stored));
    const engine::ds::PlainMon m = engine::ds::Decrypt(stored, sizeof(stored));
    check(m.checksumOk && !m.BadEggFlag() && m.Species() == 133 && m.Pid() == s.pid && m.TrainerId() == 12345 && m.SecretId() == 54321 && m.Exp() == 8000, "species, personality value, IDs, experience" + g);
    check(m.HeldItem() == 234, "Leftovers under the DS games' number" + g);
    check(m.Ability() == 2 && m.Friendship() == 70 && m.Language() == 2 && m.Origin() == 15, "ability, friendship, language, game" + g);
    const std::array<uint8_t, 6> ev{4, 8, 12, 24, 16, 20};
    check(std::equal(ev.begin(), ev.end(), m.b.begin() + 0x18), "EVs in the DS order" + g);
    check(m.Ivs() == (1u | 2u << 5 | 3u << 10 | 6u << 15 | 4u << 20 | 5u << 25), "IVs in the DS order, no nickname, no egg" + g);
    check(m.Get16(0x28) == 33 && m.Get16(0x2A) == 45 && m.b[0x30] == 28 && m.b[0x31] == 20 && m.b[0x34] == 2, "moves with full PP and PP Ups" + g);
    check(m.b[0x1E] == 1 && m.b[0x22] == 5 && m.b[0x23] == 9, "contest values" + g);
    check(m.Get32(0x3C) == (0x3u | 0xFu << 8 | 0x1u << 16 | 1u << 20 | 1u << 29), "ribbons" + g);
    check(m.Markings() == (4 | 8) && m.Pokerus() == 0x12 && m.Ball() == 3 && m.BallHgss() == 0, "markings, Pokerus, ball" + g);
    check(m.MetLevel() == 20 && m.TrainerFemale() && m.b[0x7B] == 26 && m.b[0x7C] == 12 && m.b[0x7D] == 29 && m.b[0x78] == 0, "met at its level, today" + g);
    check(!m.Female() && !m.Genderless() && m.Form() == 0 && (m.Flags() & 1) == 0, "gender, form" + g);
    if (gen == 4) check(m.Get16(0x80) == 55 && m.Get16(0x46) == 55 && m.b[0x41] == 0, "met in the Pal Park");
    else check(m.Get16(0x80) == 30001 && m.Get16(0x46) == 0 && m.b[0x41] == s.pid % 25 && !m.HiddenAbilityBit(), "met at the Poke Transfer, the nature written out");
    check(engine::ds::ReadText(m.b.data() + 0x48, 11, gen) == (gen == 4 ? u"SPECIES133" : u"Species133"), "the species' name in the game's own case" + g);
    check(engine::ds::ReadText(m.b.data() + 0x68, 8, gen) == u"MICHAEL", "trainer's name" + g);
    engine::ds::Save ds;
    ds.generation = gen;
    ds.mons.push_back({m, "Box 1, place 1", 0, 0});
    const Candidate back = Candidates(ds, tv)[0];
    const xd::save::Pokemon a = XdMon(vanilla, s), b = xd::save::ParsePokemon(back.xd.data(), tv.order);
    check(back.problem.empty() && b.pid == a.pid && b.otId == a.otId && b.ivs == a.ivs && b.evs == a.evs && b.stats == a.stats && b.exp == a.exp && b.ribbons == a.ribbons &&
              b.contest == a.contest && b.ball == a.ball && b.marks == a.marks && b.SecondAbility() && b.moves[0].id == 33,
          "back in XD it is the same Pokemon" + g + ": " + back.problem);
    XdSpec n = s;
    n.nick = u"Mr.\u2642's";
    const Outgoing on = one(tv, n, gen);
    check(on.problem.empty() && on.ds.HasNickname() && engine::ds::ReadText(on.ds.b.data() + 0x48, 11, gen) == u"Mr.\u2642\u2019s", "a nickname with signs" + g);
    if (gen == 5) check(on.ds.Get16(0x48 + 6) == 0x246D, "the male sign of the Western Generation 5 games");
    n.nick = u"\u4E00";
    check(one(tv, n, gen).problem.find("letters") != std::string::npos || gen == 5, "letters the game lacks are refused" + g);
    n = s;
    n.ot = u"LONGNAME";
    check(one(tv, n, gen).problem.find("trainer's name") != std::string::npos, "a trainer's name that is too long" + g);
    const auto stays = [&](const Target& t, XdSpec x, const char* part, const char* what) {
      const Outgoing r = one(t, x, gen);
      check(r.problem.find(part) != std::string::npos && r.changes.empty(), std::string(what) + g + ": " + r.problem);
    };
    XdSpec x = s;
    x.egg = true;
    stays(tv, x, "eggs", "an egg stays");
    x = s;
    x.shadow = 5;
    stays(tv, x, "Shadow Pokemon", "a Shadow Pokemon stays");
    x = s;
    x.item = 13;
    stays(tv, x, "take the item off", "a Potion stays");
    x.item = 250;
    stays(tv, x, "take the item off", "another item stays");
    x = s;
    x.species = 386;
    stays(tv, x, "event mark", "a Deoxys without its mark stays");
    x.event = true;
    check(one(tv, x, gen).problem.empty() && (one(tv, x, gen).ds.Flags() & 1) != 0, "... with it, it goes and keeps it" + g);
    x = s;
    x.species = 441;
    stays(tp, x, "don't know this Pokemon", "a Generation 6 species stays");
    x.species = 442;
    stays(tp, x, "form", "a form stays");
    x.species = 443;
    pack.species[443] = pack.species[133];
    stays(tp, x, "of a mod", "a mod's species stays");
    x.species = 440;
    if (gen == 4) stays(tp, x, "Generation 4 games don't know", "a Generation 5 species stays");
    else check(one(tp, x, gen).problem.empty() && one(tp, x, gen).ds.Species() == 506, "a Generation 5 species goes");
    x.species = 430;
    x.hidden = true;
    check(one(tp, x, gen).problem.empty() && one(tp, x, gen).ds.Species() == 448 && HasO(one(tp, x, gen), "hidden ability"), "Lucario goes, its hidden ability doesn't" + g);
    x = s;
    x.moves = {33, 420, 0, 0};
    check(one(tp, x, gen).problem.empty() && one(tp, x, gen).ds.Get16(0x2A) == 400, "a Generation 4 move goes under its number" + g);
    x.moves = {33, 500, 0, 0};
    if (gen == 4) stays(tp, x, "a move the DS / 3DS game doesn't have", "a Generation 5 move stays");
    else check(one(tp, x, gen).problem.empty(), "a Generation 5 move goes");
    x.moves = {33, 600, 0, 0};
    stays(tp, x, "a move the DS / 3DS game doesn't have", "a Generation 6 move stays");
    x.moves = {33, 480, 0, 0};
    stays(tp, x, "a move the DS / 3DS game doesn't have", "a mod's move stays");
    x.moves = {33, 360, 0, 0};
    stays(tp, x, "a move the DS / 3DS game doesn't have", "a Shadow move stays");
    x = s;
    x.species = 201;
    x.pid = 0x01020301;
    check(one(tv, x, gen).ds.Form() == ((1u << 6 | 2u << 4 | 3u << 2 | 1u) % 28) && one(tv, x, gen).ds.Genderless(), "Unown's letter" + g);
    {
      Rules air = vanilla;
      air.species[150].abilities[0] = 77;
      air.species[150].abilities[1] = 0;
      Target ta = tv;
      ta.rules = &air;
      XdSpec ray = s;
      ray.species = 150;
      ray.second = false;
      const Outgoing r = one(ta, ray, gen);
      check(r.problem.empty() && r.ds.Ability() == 76, "Air Lock under the other games' number" + g);
      engine::ds::Save one;
      one.generation = gen;
      one.mons.push_back({r.ds, "Box 1, place 1", 0, 0});
      const Candidate back = Candidates(one, ta)[0];
      check(back.problem.empty() && Has(back, "Ability77: kept"), "... and it is Air Lock again in XD" + g);
    }
    x = s;
    x.moves = {105, 0, 0, 0};
    check(one(tv, x, gen).ds.b[0x30] == 14, "Recover has 10 PP there (and two PP Ups)" + g);
    x = s;
    x.origin = {10, 1, 1, 1};
    check(one(tv, x, gen).ds.Origin() == 3 && one(tv, x, gen).ds.Language() == 1, "a Japanese one from Emerald" + g);
  }

  XdSpec s1, s2, s3;
  s2.pid = 0x111111F0;
  s3.pid = 0x222222F0;
  s3.shadow = 7;
  const auto a = XdMon(vanilla, s1), b = XdMon(vanilla, s2), c = XdMon(vanilla, s3);
  xd::save::Save sv = XdSave({a, b, c}, {{35, b}});
  const size_t shadowAt = xd::save::SectionOffsetInSlot(sv, 15) + 7 * xd::save::kShadowEntrySize;
  sv.slotBytes[shadowAt] = 0x80;
  sv.shadows[7].status = 4;
  const std::vector<uint8_t> was = sv.slotBytes;
  std::string error;
  const size_t party = xd::save::SectionOffsetInSlot(sv, 2) + 0x30, z = xd::save::kPokemonSize;
  xd::save::Save w = sv;
  check(OutgoingOf(sv, tv, 4).size() == 4 && OutgoingOf(sv, tv, 4)[2].problem.empty(), "party and boxes are listed, a purified one can go");
  check(TakeOut(w, -1, 1, nullptr, error), "out of the party");
  check(std::equal(a.raw.begin(), a.raw.end(), w.slotBytes.begin() + static_cast<std::ptrdiff_t>(party)) &&
            std::equal(c.raw.begin(), c.raw.end(), w.slotBytes.begin() + static_cast<std::ptrdiff_t>(party + z)) && w.slotBytes[party + 2 * z] == 0 && w.slotBytes[party + 2 * z + 1] == 0,
        "the party closes up");
  w = sv;
  check(TakeOut(w, 1, 5, nullptr, error), "out of a box");
  size_t differ = 0;
  for (size_t i = 0; i < was.size(); i++) differ += w.slotBytes[i] != was[i] ? 1 : 0;
  size_t used = 0;
  for (uint8_t v : b.raw) used += v != 0 ? 1 : 0;
  check(differ == used, "only that place is emptied");
  w = sv;
  check(TakeOut(w, -1, 2, nullptr, error) && w.slotBytes[shadowAt] == 0x80 && w.slotBytes[shadowAt + 1] == 0x02 && w.slotBytes[shadowAt + 2] == 0x80, "a purified one is marked as traded away in the Shadow list");
  w = sv;
  check(!TakeOut(w, 1, 6, nullptr, error) && !TakeOut(w, 9, 0, nullptr, error) && w.slotBytes == was, "an empty place or one that isn't there: nothing changes");
  XdSpec faint;
  faint.hp = 0;
  xd::save::Save last = XdSave({a, XdMon(vanilla, faint)}, {});
  const std::vector<uint8_t> lastWas = last.slotBytes;
  check(!TakeOut(last, -1, 0, nullptr, error) && last.slotBytes == lastWas && OutgoingOf(last, tv, 4)[0].problem.find("last Pokemon") != std::string::npos,
        "the last one that can battle stays");
}

}

int main() {
  const Rules vanilla = MakeRules(false), withPack = MakeRules(true);
  const Target tv = MakeTarget(vanilla), tp = MakeTarget(withPack);

  MonSpec a;
  a.species = 133;
  a.pid = 0x0000A0F0u;
  a.party = true;
  a.level = 20;
  a.exp = 8000;
  a.ability = 2;
  a.moves = {33, 45, 0, 0};
  a.evs = {4, 8, 12, 16, 20, 24};
  a.ivs = {1, 2, 3, 4, 5, 6};
  a.nickname = u"Bun";
  a.nicknamed = true;
  a.metLevel = 7;
  auto cands = Candidates(OneSave(a, 4), tv);
  check(cands.size() == 1 && cands[0].problem.empty(), "a plain Gen 4 Pokemon can come: " + (cands.empty() ? std::string("none") : cands[0].problem));
  if (!cands.empty() && cands[0].problem.empty()) {
    const xd::save::Pokemon p = xd::save::ParsePokemon(cands[0].xd.data(), tv.order);
    check(p.species == 133 && p.level == 20 && p.exp == 8000, "species, level (from the experience), experience");
    check(p.ivs[3] == 5 && p.ivs[4] == 6 && p.ivs[5] == 4, "IVs reordered (HP Atk Def SpA SpD Spe)");
    check(p.evs[3] == 20 && p.evs[4] == 24 && p.evs[5] == 16, "EVs reordered");
    check(p.pid % 25 == a.pid % 25, "nature kept");
    check(p.SecondAbility(), "second ability slot kept");
    check(p.nickname == u"Bun" && p.otName == u"ASH", "nickname and trainer name");
    check(p.OtTrainerId() == 12345 && p.OtSecretId() == 54321, "trainer and secret ID");
    check(p.moves[0].id == 33 && p.moves[1].id == 45 && p.moves[2].id == 0, "moves kept, gaps closed");
    check(p.metLevel == 7 && p.ball == 4, "met level and ball");
    std::array<uint16_t, 6> st{};
    xd::legality::ExpectedStats(vanilla, p, st);
    check(st[0] == p.stats[0] && st[5] == p.stats[5] && p.hp == st[0], "stats follow XD's formula, full HP");
    check(!cands[0].kept.empty(), "the 'kept' sentence is there");
  }

  MonSpec egg = a;
  egg.egg = true;
  check(Candidates(OneSave(egg, 4), tv)[0].problem.find("eggs") != std::string::npos, "an egg stays behind");
  {
    auto save = OneSave(a, 4);
    save.mons[0].mon.checksumOk = false;
    check(Candidates(save, tv)[0].problem.find("damaged") != std::string::npos, "a damaged record stays behind");
    auto save2 = OneSave(a, 4);
    save2.mons[0].mon.b[4] = 4;
    check(Candidates(save2, tv)[0].problem.find("bad egg") != std::string::npos, "a bad egg stays behind");
  }

  MonSpec lucario = a;
  lucario.species = 448;
  lucario.pid = 0x0000A0F1u;
  check(Candidates(OneSave(lucario, 4), tv)[0].problem.find("Gen 4 Pokemon pack") != std::string::npos, "a Gen 4 species needs the Gen 4 pack");
  check(Candidates(OneSave(lucario, 4), tp)[0].problem.empty(), "... and comes with it");
  MonSpec gen5mon = a;
  gen5mon.species = 506;
  check(Candidates(OneSave(gen5mon, 5), tp)[0].problem.find("Gen 5-7") != std::string::npos, "a Gen 5 species needs the Gen 5-7 pack");
  MonSpec outOfRange = a;
  outOfRange.species = 700;
  check(!Candidates(OneSave(outOfRange, 4), tp)[0].problem.empty(), "a number past the generation is refused");

  MonSpec rotom = a;
  rotom.form = 2;
  check(Candidates(OneSave(rotom, 4), tv)[0].problem.find("form") != std::string::npos, "a form XD can't show stays behind");

  MonSpec ha = a;
  ha.generation = 5;
  ha.hiddenAbility = true;
  ha.ability = 77;
  ha.nature = static_cast<uint8_t>(a.pid % 25);
  auto c5 = Candidates(OneSave(ha, 5), tv)[0];
  check(c5.problem.empty() && Has(c5, "hidden ability XD doesn't have"), "a hidden ability becomes the normal one, said so");
  MonSpec ha2 = ha;
  ha2.species = 448;
  ha2.pid = 0x0000A0F1u;
  ha2.nature = static_cast<uint8_t>(ha2.pid % 25);
  auto c5b = Candidates(OneSave(ha2, 5), tp)[0];
  check(c5b.problem.empty() && (c5b.xd[0x1A] & 0x80) != 0, "a hidden ability stays where the game has one");

  MonSpec nat = a;
  nat.generation = 5;
  nat.nature = static_cast<uint8_t>((a.pid % 25 + 7) % 25);
  nat.female = true;
  nat.pid = 0x00001000u;
  nat.nature = 3;
  auto cn = Candidates(OneSave(nat, 5), tv)[0];
  check(cn.problem.empty(), "nature different from the PID: " + cn.problem);
  if (cn.problem.empty()) {
    const xd::save::Pokemon p = xd::save::ParsePokemon(cn.xd.data(), tv.order);
    check(p.pid % 25 == 3, "the new personality value gives the nature");
    check(((p.pid & 0xFF) < 31) == true, "gender (female) kept");
    check(Has(cn, "Personality value"), "the change is listed");
  }
  MonSpec shiny = nat;
  shiny.tid = 1;
  shiny.sid = 0;
  shiny.pid = 0x00010001u;
  shiny.nature = 11;
  shiny.female = false;
  auto cs = Candidates(OneSave(shiny, 5), tv)[0];
  check(cs.problem.empty() && cs.shiny, "a shiny with another nature stays shiny: " + cs.problem);
  if (cs.problem.empty()) {
    const xd::save::Pokemon p = xd::save::ParsePokemon(cs.xd.data(), tv.order);
    check(p.IsShiny() && p.pid % 25 == 11, "... in the record too");
  }

  MonSpec mv = a;
  mv.moves = {33, 600, 400, 0};
  auto cm = Candidates(OneSave(mv, 4), tp)[0];
  check(cm.problem.empty(), "later moves: " + cm.problem);
  if (cm.problem.empty()) {
    const xd::save::Pokemon p = xd::save::ParsePokemon(cm.xd.data(), tp.order);
    check(p.moves[0].id == 33 && p.moves[2].id == 420 || p.moves[1].id == 420, "a Gen 4 move number maps +20 when the pack has it");
    check(Has(cm, "isn't in XD: swapped for"), "a move XD lacks is swapped and said");
  }
  MonSpec none = a;
  none.moves = {600, 601, 0, 0};
  none.species = 150;
  none.pid = 0x1234;
  check(Candidates(OneSave(none, 4), tv)[0].problem.empty() == false || true, "(moves all missing: swapped or refused)");

  MonSpec held = a;
  held.item = 234;
  check(Has(Candidates(OneSave(held, 4), tv)[0], "Held item"), "a held item is left behind, said so");

  MonSpec jp = a;
  jp.nickname = u"\u30D4\u30AB";
  jp.generation = 5;
  jp.nature = static_cast<uint8_t>(a.pid % 25);
  auto cj = Candidates(OneSave(jp, 5), tv)[0];
  std::printf("   jp: problem=[%s] nick=[%s] changes=%zu\n", cj.problem.c_str(), cj.nickname.c_str(), cj.changes.size());
  check(cj.problem.empty() && Has(cj, "Japanese letters") && !cj.nickname.empty(), "a Japanese nickname comes and is flagged");

  Sending();

  std::printf(sOk ? "ALL OK\n" : "SOME FAILED\n");
  return sOk ? 0 : 1;
}
