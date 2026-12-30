
#include <ds_save.h>
#include <ds_testmon.h>
#include <ds_write.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>

using namespace engine::ds;

static int sFailed = 0;
#define CHECK(c)                                                                  \
  do {                                                                            \
    if (!(c)) {                                                                   \
      std::printf("FAIL line %d: %s\n", __LINE__, #c);                            \
      sFailed++;                                                                  \
    }                                                                             \
  } while (0)

static MonSpec Spec(uint16_t species, uint32_t pid, int gen, bool party = false) {
  MonSpec s;
  s.species = species;
  s.pid = pid;
  s.generation = gen;
  s.party = party;
  s.nickname = u"Rocky";
  s.nicknamed = true;
  return s;
}

static void Records() {

  for (uint32_t shift = 0; shift < 24; shift++) {
    for (int party = 0; party < 2; party++) {
      MonSpec s = Spec(static_cast<uint16_t>(100 + shift), (shift << 13) | 0x1234, 4, party != 0);
      s.exp = 123456 + shift;
      s.moves = {1, 2, 3, 4};
      const PlainMon m = MakeMon(s);
      uint8_t stored[kPartyMonSize] = {};
      Encrypt(m, stored, party ? kPartyMonSize : kBoxMonSize);
      const PlainMon back = Decrypt(stored, party ? kPartyMonSize : kBoxMonSize);
      CHECK(back.checksumOk);
      CHECK(back.Species() == 100 + shift);
      CHECK(back.Exp() == 123456 + shift);
      CHECK(back.Get16(0x2E) == 4);
      CHECK(back.Pid() == m.Pid());
      if (party) CHECK(back.PartyLevel() == 5);
      CHECK(std::memcmp(back.b.data() + 8, m.b.data() + 8, 128) == 0);
    }
  }


  std::string letters = "ABCD";
  for (uint32_t number = 0; number < 24; number++, std::next_permutation(letters.begin(), letters.end())) {
    PlainMon m;
    m.Set32(0, number << 13);
    for (size_t i = 0; i < 128; i++) m.b[8 + i] = static_cast<uint8_t>('A' + i / 32);
    uint8_t stored[kBoxMonSize];
    Encrypt(m, stored, kBoxMonSize);
    uint32_t seed = static_cast<uint32_t>(stored[6] | stored[7] << 8);
    std::string found;
    for (size_t i = 0; i < 128; i += 2) {
      seed = seed * 0x41C64E6Du + 0x6073u;
      if (i % 32 == 0) found += static_cast<char>(stored[8 + i] ^ (seed >> 16 & 0xFF));
    }
    CHECK(found == letters);
    CHECK(Decrypt(stored, kBoxMonSize).b[8] == 'A' && Decrypt(stored, kBoxMonSize).b[8 + 127] == 'D');
  }

  MonSpec s = Spec(25, 0xABCDEF01, 4);
  uint8_t stored[kBoxMonSize];
  Encrypt(MakeMon(s), stored, kBoxMonSize);
  stored[50] ^= 1;
  CHECK(!Decrypt(stored, kBoxMonSize).checksumOk);

  CHECK(IsShiny(0x00010000, 1, 0));
  CHECK(!IsShiny(0x12345678, 12345, 54321));
}

static void Text() {
  uint8_t b[22];
  WriteText(b, 11, u"Pika-chu 12!", 4);
  CHECK(ReadText(b, 11, 4) == u"Pika-chu 12");

  const struct { char16_t c; uint16_t code; } kCodes[] = {{u'A', 0x12B}, {u'z', 0x15E}, {u'0', 0x121}, {u'\u00C0', 0x15F}, {u'\u00E9', 0x188}, {u'\u00FC', 0x19B},
      {u'\'', 0x1B3}, {u'.', 0x1AE}, {u'\u2642', 0x1BB}, {u'\u2640', 0x1BC}, {u'-', 0x1BE}, {u' ', 0x1DE}, {u'\u3042', 0x3}, {u'\u3093', 0x51},
      {u'\u30A2', 0x53}, {u'\u30F3', 0xA1}, {u'\u30FC', 0xF1}, {u'\uFF21', 0xAC}};
  for (const auto& k : kCodes) {
    WriteText(b, 1, std::u16string(1, k.c), 4);
    if ((b[0] | b[1] << 8) != k.code) std::printf("  letter %04X -> %04X, not %04X\n", k.c, b[0] | b[1] << 8, k.code);
    CHECK((b[0] | b[1] << 8) == k.code);
  }
  CHECK(CanWriteText(u"Mr. Mime \u00DF", 4) && !CanWriteText(u"\u4E00", 4) && CanWriteText(u"\u4E00", 5));
  WriteText(b, 11, u"Nidoran\u2642", 4);
  CHECK(ReadText(b, 11, 4) == u"Nidoran\u2642");
  WriteText(b, 11, u"\u3042\u30A2\u30F3", 4);
  CHECK(ReadText(b, 11, 4) == u"\u3042\u30A2\u30F3");
  WriteText(b, 11, u"Pika \u00E9", 5);
  CHECK(ReadText(b, 11, 5) == u"Pika \u00E9");
  WriteText(b, 11, u"\u30D4\u30AB\u30C1\u30E5\u30A6\u2640", 5);
  CHECK(ReadText(b, 11, 5) == u"\u30D4\u30AB\u30C1\u30E5\u30A6\u2640");

  b[0] = 0xFE;
  b[1] = 0x07;
  b[2] = 0xFF;
  b[3] = 0xFF;
  CHECK(ReadText(b, 2, 4) == u"?");
}

static void OneSave(Game game) {
  const int gen = GenerationOf(game);
  BuildOptions o;
  o.game = game;
  o.trainerName = u"LUKE";
  MonSpec a = Spec(448, 0x0BADF00D, gen, true);
  a.origin = game == Game::Black2White2 ? 22 : 21;
  MonSpec egg = Spec(175, 0x22222222, gen, true);
  egg.egg = true;
  o.party = {MakeMon(a), MakeMon(egg)};
  MonSpec b = Spec(25, 0x00010000 | 0x55, gen);
  b.tid = 1;
  b.sid = 0;
  b.pid = 0x00010001;
  b.nickname = u"\u30D4\u30AB";
  b.origin = a.origin;
  o.boxes.push_back({0, MakeMon(b)});
  o.boxes.push_back({30 * 2 + 7, MakeMon(Spec(150, 0x1111, gen))});
  const std::vector<uint8_t> file = BuildSave(o);
  CHECK(file.size() == 0x80000);
  Save s;
  std::string err;
  CHECK(ReadSave(file, s, err));
  CHECK(s.generation == gen);
  CHECK(s.game == game);
  CHECK(s.trainerName == u"LUKE");
  CHECK(s.mons.size() == 4);
  if (s.mons.size() == 4) {
    CHECK(s.mons[0].where == "Party 1" && s.mons[0].mon.Species() == 448 && s.mons[0].mon.checksumOk);
    CHECK(s.mons[1].mon.IsEgg());
    CHECK(s.mons[2].where == "Box 1, place 1" && s.mons[2].mon.Species() == 25);
    CHECK(IsShiny(s.mons[2].mon.Pid(), s.mons[2].mon.TrainerId(), s.mons[2].mon.SecretId()));
    CHECK(ReadText(s.mons[2].mon.b.data() + 0x48, 11, gen) == u"\u30D4\u30AB");
    CHECK(s.mons[3].where == "Box 3, place 8" && s.mons[3].mon.Species() == 150);
  }
  CHECK(s.blocksChecked);
}

static void Edge() {
  BuildOptions o;
  o.game = Game::Platinum;
  o.party = {MakeMon(Spec(25, 0x77, 4, true))};

  o.damageNewestCopy = true;
  Save s;
  std::string err;
  CHECK(ReadSave(BuildSave(o), s, err));
  CHECK(s.mons.size() == 1 && !s.notes.empty());

  o.damageBothCopies = true;
  CHECK(!ReadSave(BuildSave(o), s, err) && !err.empty());

  BuildOptions e;
  e.game = Game::DiamondPearl;
  CHECK(ReadSave(BuildSave(e), s, err) && s.mons.empty());

  CHECK(!ReadSave(std::vector<uint8_t>(100, 0), s, err));
  CHECK(!ReadSave(std::vector<uint8_t>(0x80000, 0), s, err));
  std::vector<uint8_t> noise(0x80000);
  uint32_t x = 1;
  for (auto& b : noise) {
    x = x * 1664525u + 1013904223u;
    b = static_cast<uint8_t>(x >> 24);
  }
  CHECK(!ReadSave(noise, s, err));

  BuildOptions f;
  f.game = Game::HeartGoldSoulSilver;
  f.party = {MakeMon(Spec(25, 0x99, 4, true))};
  std::vector<uint8_t> file = BuildSave(f);
  file.resize(file.size() + 122, 0x41);
  CHECK(ReadSave(file, s, err) && s.mons.size() == 1);
}


static const Game kGames[] = {Game::DiamondPearl, Game::Platinum, Game::HeartGoldSoulSilver, Game::BlackWhite, Game::Black2White2};

static std::vector<std::pair<int, PlainMon>> Fill(int from, int to, int gen) {
  std::vector<std::pair<int, PlainMon>> out;
  for (int i = from; i < to; i++) out.push_back({i, MakeMon(Spec(static_cast<uint16_t>(1 + i % 400), 0x5000u + static_cast<uint32_t>(i) * 77, gen))});
  return out;
}


static void Add(const std::vector<uint8_t>& file, int gen, int box, int index, int copies, const char* what) {
  const PlainMon mon = MakeMon(Spec(133, 0x00C0FFEE, gen));
  std::vector<uint8_t> out;
  Place p;
  std::string err;
  const bool ok = AddToBoxes(file, mon, out, p, err);
  if (!ok || p.box != box || p.index != index) std::printf("  %s: ok %d, box %d place %d: %s\n", what, ok, p.box, p.index, err.c_str());
  CHECK(ok && p.box == box && p.index == index);
  if (!ok) return;
  CHECK(out.size() == file.size());
  uint8_t stored[kBoxMonSize];
  Encrypt(mon, stored, kBoxMonSize);
  std::vector<size_t> at;
  for (size_t i = 0; i + kBoxMonSize <= out.size(); i++) {
    if (std::memcmp(out.data() + i, stored, kBoxMonSize) == 0) at.push_back(i);
  }
  CHECK(static_cast<int>(at.size()) == copies);
  size_t outside = 0;
  for (size_t i = 0; i < out.size(); i++) {
    if (out[i] == file[i]) continue;
    bool in = false;
    for (size_t a : at) in = in || (i >= a && i < a + kBoxMonSize);
    outside += in ? 0 : 1;
  }
  CHECK(outside <= at.size() * (gen == 4 ? 2u : 6u) && outside > 0);
  CHECK(CheckAdded(file, out, mon, p, err));

  std::vector<uint8_t> bad = out;
  int missed = 0;
  for (size_t i = 0; i < bad.size(); i = i + 9973 < bad.size() || i == bad.size() - 1 ? i + 9973 : bad.size() - 1) {
    bad[i] ^= 1;
    missed += CheckAdded(file, bad, mon, p, err) ? 1 : 0;
    bad[i] ^= 1;
  }
  CHECK(missed == 0);

  Place q = p;
  q.index = (q.index + 1) % 30;
  CHECK(!CheckAdded(file, out, mon, q, err));
  CHECK(!CheckAdded(file, out, MakeMon(Spec(134, 0x00C0FFEE, gen)), p, err));

  std::vector<uint8_t> two;
  Place p2;
  if (AddToBoxes(out, MakeMon(Spec(25, 0x1234567, gen)), two, p2, err)) CHECK(p2.box != p.box || p2.index != p.index);
}

static void Refused(const std::vector<uint8_t>& file, int gen, const char* what, const char* part) {
  std::vector<uint8_t> out;
  Place p;
  std::string err;
  const bool ok = AddToBoxes(file, MakeMon(Spec(133, 0x00C0FFEE, gen)), out, p, err);
  if (ok || err.find(part) == std::string::npos) std::printf("  %s: ok %d: %s\n", what, ok, err.c_str());
  CHECK(!ok && out.empty() && err.find(part) != std::string::npos);
  CHECK(!FindPlace(file, p, err));
}

static void Writing() {
  for (Game g : kGames) {
    const int gen = GenerationOf(g);
    const char* n = GameName(g);
    BuildOptions o;
    o.game = g;
    o.party = {MakeMon(Spec(448, 0x0BADF00D, gen, true))};
    Add(BuildSave(o), gen, 0, 0, 2, n);
    o.boxes = Fill(0, 30, gen);
    o.boxes.erase(o.boxes.begin() + 4);
    Add(BuildSave(o), gen, 0, 4, 2, n);
    o.boxes = Fill(0, 45, gen);
    std::vector<uint8_t> f = BuildSave(o);
    Add(f, gen, 1, 15, 2, n);
    f.resize(f.size() + 122, 0x41);
    Add(f, gen, 1, 15, 2, n);
    o.oneCopy = true;
    Add(BuildSave(o), gen, 1, 15, 1, n);
    o.oneCopy = false;
    o.counter = 0;
    Add(BuildSave(o), gen, 1, 15, 2, n);
    o.counter = 5;

    o.boxes = Fill(0, (gen == 4 ? 18 : 24) * 30, gen);
    Refused(BuildSave(o), gen, n, "no free place");
    o.boxes.pop_back();
    Add(BuildSave(o), gen, gen == 4 ? 17 : 23, 29, 2, n);

    o.boxes = Fill(0, 45, gen);
    o.damageBothCopies = true;
    Refused(BuildSave(o), gen, n, "checks");
    o.damageBothCopies = false;
    PlainMon bad = MakeMon(Spec(0, 0x99, gen));
    o.boxes.push_back({200, bad});
    Refused(BuildSave(o), gen, n, "damaged");
    if (gen == 4) {
      o.boxes = Fill(0, 45, gen);
      o.damageNewestBoxes = true;
      Refused(BuildSave(o), gen, n, "checks");
      Save s;
      std::string err;
      CHECK(ReadSave(BuildSave(o), s, err) && s.mons.size() == 46 && !s.notes.empty());
      o.damageNewestBoxes = false;

      o.olderBoxesDiffer = true;
      o.olderBoxes = Fill(0, 47, gen);
      Add(BuildSave(o), gen, 1, 17, 2, n);
    }
  }

  for (Game g : {Game::DiamondPearl, Game::Platinum}) {
    BuildOptions o;
    o.game = g;
    o.boxesInOtherCopy = true;
    o.boxes = Fill(0, 12, 4);
    o.olderBoxesDiffer = true;
    o.olderBoxes = Fill(3, 5, 4);
    const std::vector<uint8_t> f = BuildSave(o);
    Save s;
    std::string err;
    CHECK(ReadSave(f, s, err) && s.mons.size() == 12 && s.notes.empty());
    Add(f, 4, 0, 12, 2, "boxes in the other copy");
  }

  for (Game g : {Game::BlackWhite, Game::Black2White2}) {
    BuildOptions o;
    o.game = g;
    o.boxes = Fill(0, 8 * 30, 5);
    Add(BuildSave(o), 5, 8, 0, 2, "box 9 is open");
    o.boxes = Fill(0, 9 * 30, 5);
    o.boxes.erase(o.boxes.begin() + 3);
    Add(BuildSave(o), 5, 0, 3, 2, "a hole first");
  }
  Refused(std::vector<uint8_t>(0x80000, 0), 4, "zeros", "checks");
  Refused(std::vector<uint8_t>(100, 0), 4, "short", "checks");
}

int main() {
  Records();
  Text();
  for (Game g : {Game::DiamondPearl, Game::Platinum, Game::HeartGoldSoulSilver, Game::BlackWhite, Game::Black2White2}) OneSave(g);
  Edge();
  Writing();
  std::printf(sFailed == 0 ? "ds_save_test: ALL PASSED\n" : "ds_save_test: %d FAILED\n", sFailed);
  return sFailed == 0 ? 0 : 1;
}
