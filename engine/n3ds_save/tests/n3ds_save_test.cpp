


#include <n3ds_save.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>

using namespace engine::n3ds;
using Bytes = std::vector<uint8_t>;

static int sFailed = 0;
#define CHECK(c)                                             \
  do {                                                       \
    if (!(c)) {                                              \
      std::printf("FAIL line %d: %s\n", __LINE__, #c);       \
      sFailed++;                                             \
    }                                                        \
  } while (0)


static uint32_t Le(const uint8_t* p, int n) {
  uint32_t v = 0;
  for (int i = n; i-- > 0;) v = v << 8 | p[i];
  return v;
}
static uint16_t CrcA(const uint8_t* p, size_t n) {
  uint32_t r = 0xFFFF;
  for (size_t bit = 0; bit < n * 8; bit++) {
    const uint32_t in = p[bit / 8] >> (7 - bit % 8) & 1, top = r >> 15 & 1;
    r = (r << 1 & 0xFFFF) ^ (in ^ top ? 0x1021 : 0);
  }
  return static_cast<uint16_t>(r);
}
static uint16_t CrcB(const uint8_t* p, size_t n) {
  uint32_t r = 0xFFFF;
  for (size_t bit = 0; bit < n * 8; bit++) {
    const uint32_t in = p[bit / 8] >> (bit % 8) & 1, top = r >> 15 & 1;
    r = (r << 1 & 0xFFFF) ^ (in ^ top ? 0x8005 : 0);
  }
  uint32_t turned = 0;
  for (int i = 0; i < 16; i++) turned |= (r >> i & 1) << (15 - i);
  return static_cast<uint16_t>(~turned);
}

static std::string Open(const uint8_t* rec) {
  const uint32_t key = Le(rec, 4);
  std::string d;
  uint32_t x = key, sum = 0;
  for (int i = 0; i < 112; i++) {
    x = x * 1103515245u + 24691u;
    const uint32_t w = Le(rec + 8 + 2 * i, 2) ^ x >> 16;
    d += static_cast<char>(w);
    d += static_cast<char>(w >> 8);
    sum += w;
  }
  if ((sum & 0xFFFF) != Le(rec + 6, 2)) return "";
  std::string order = "ABCD";
  for (uint32_t n = (key >> 13 & 31) % 24; n > 0; n--) std::next_permutation(order.begin(), order.end());
  std::string out;
  for (char c : std::string("ABCD")) out += d.substr(order.find(c) * 56, 56);
  return out;
}

struct Facts {
  Game game;
  size_t size, trainer, name, party, boxes;
  int boxCount, blocks;
  size_t knownAt, knownLength;
  int known;
};
static const Facts kFacts[4] = {
    {Game::XY, 0x65600, 0x14000, 0x14048, 0x14200, 0x22600, 31, 55, 0x1FE00, 0xC48, 48},
    {Game::OmegaRubyAlphaSapphire, 0x76000, 0x14000, 0x14048, 0x14200, 0x33000, 31, 58, 0x20E00, 0xC48, 48},
    {Game::SunMoon, 0x6BE00, 0x1200, 0x1238, 0x1400, 0x4E00, 32, 37, 0x6BA00, 0x200, 36},
    {Game::UltraSunUltraMoon, 0x6CC00, 0x1400, 0x1438, 0x1600, 0x5200, 32, 39, 0x6C000, 0x200, 36},
};
static bool ChecksFit(const Bytes& f, const Facts& t, int* wrong = nullptr) {
  size_t at = 0;
  const uint8_t* list = f.data() + t.size - 0x200;
  for (int i = 0; i < t.blocks; i++) {
    const uint8_t* e = list + 0x14 + 8 * i;
    const size_t length = Le(e, 4);
    const uint16_t crc = t.boxCount == 31 ? CrcA(f.data() + at, length) : CrcB(f.data() + at, length);
    if (Le(e + 4, 2) != static_cast<uint32_t>(i) || Le(e + 6, 2) != crc) {
      if (wrong != nullptr) *wrong = i;
      return false;
    }
    if (i == t.known && (at != t.knownAt || length != t.knownLength)) return false;
    at = (at + length + 511) & ~static_cast<size_t>(511);
  }
  return at == t.size - 0x200;
}

static Mon Made(uint32_t ec, uint16_t species, bool party = false) {
  Mon m;
  m.party = party;
  uint32_t v = ec ^ species;
  for (size_t i = 8; i < (party ? kPartyMonSize : kBoxMonSize); i++) {
    v = v * 1664525u + 1013904223u;
    m.b[i] = static_cast<uint8_t>(v >> 24);
  }
  m.Set32(0, ec);
  m.Set16(8, species);
  return m;
}

static void Records() {
  CHECK(CrcA(reinterpret_cast<const uint8_t*>("123456789"), 9) == 0x29B1);
  CHECK(CrcB(reinterpret_cast<const uint8_t*>("123456789"), 9) == 0xB4C8);
  std::map<uint32_t, int> seen;
  for (uint32_t n = 0; n < 32; n++) {
    const uint32_t ec = 0xA5001234u ^ n << 13;
    for (const bool party : {false, true}) {
      const Mon m = Made(ec, 25, party);
      uint8_t rec[kPartyMonSize];
      std::memset(rec, 0xEE, sizeof(rec));
      Encrypt(m, rec, party ? kPartyMonSize : kBoxMonSize);
      const std::string mine = Open(rec);
      CHECK(mine.size() == 224 && std::memcmp(mine.data(), m.b.data() + 8, 224) == 0);
      const Mon back = Decrypt(rec, party ? kPartyMonSize : kBoxMonSize);
      CHECK(back.checksumOk && back.EncryptionConstant() == ec && std::memcmp(back.b.data() + 8, m.b.data() + 8, (party ? kPartyMonSize : kBoxMonSize) - 8) == 0);
      if (!party) CHECK(rec[232] == 0xEE);
      rec[100] ^= 1;
      CHECK(!Decrypt(rec, kBoxMonSize).checksumOk);
    }
    seen[(ec >> 13 & 31) % 24]++;
  }
  CHECK(seen.size() == 24);
  uint8_t blank[kBoxMonSize] = {};
  CHECK(IsBlank(blank));
  Encrypt(Mon{}, blank, kBoxMonSize);
  CHECK(IsBlank(blank) && blank[12] != 0);
  blank[9] ^= 1;
  CHECK(!IsBlank(blank));

  uint8_t text[30];
  std::memset(text, 0xEE, sizeof(text));
  WriteText(text, 12, u"Nidoran\uE08F");
  CHECK(ReadText(text, 12) == u"Nidoran\u2640" && text[0] == 'N' && text[14] == 0x8F && text[15] == 0xE0 && text[25] == 0 && text[26] == 0xEE);
  WriteText(text, 12, u"ABCDEFGHIJKLMNOP");
  CHECK(ReadText(text, 12) == u"ABCDEFGHIJKL" && text[24] == 0);
  CHECK(IsShiny(0x0001000Eu, 0, 0) && !IsShiny(0x00010011u, 0, 0) && IsShiny(0x0001000Au, 1, 2));
}

static void Whole(const Facts& t) {
  BuildOptions o;
  o.game = t.game;
  o.trainer = {u"Serena", 25, 1, 7, 110, 2, 5};
  o.party = {Made(0x11112222, 133, true), Made(0x33334444, 25, true)};
  o.boxes = {{0, Made(0x55556666, 1)}, {31, Made(0x77778888, 700)}, {t.boxCount * 30 - 1, Made(0x9999AAAA, 151)}};
  const Bytes f = BuildSave(o);
  const std::string name = GameName(t.game);
  CHECK(f.size() == t.size && IsSaveSize(f.size()) && ChecksFit(f, t));
  Save s;
  std::string error;
  CHECK(ReadSave(f, s, error));
  CHECK(s.game == t.game && s.generation == (t.boxCount == 31 ? 6 : 7) && s.blocksChecked && s.notes.empty() && s.mons.size() == 5);
  CHECK(s.trainer.name == u"Serena" && s.trainer.game == 25 && s.trainer.gender == 1 && s.trainer.region == 7 && s.trainer.country == 110 && s.trainer.consoleRegion == 2 && s.trainer.language == 5);
  CHECK(f[t.trainer + 4] == 25 && f[t.name] == 'S' && f[t.name + 2] == 'e');
  CHECK(Open(f.data() + t.party + 260).size() == 224 && Le(f.data() + t.party + 260, 4) == 0x33334444 && f[t.party + 0x618] == 2);
  CHECK(Le(f.data() + t.boxes + 31 * 232, 4) == 0x77778888);
  if (s.mons.size() == 5) {
    CHECK(s.mons[0].box == -1 && s.mons[1].index == 1 && std::equal(s.mons[1].mon.b.begin() + 8, s.mons[1].mon.b.end(), o.party[1].b.begin() + 8));
    CHECK(s.mons[3].box == 1 && s.mons[3].index == 1 && s.mons[3].mon.Species() == 700 && s.mons[4].box == t.boxCount - 1 && s.mons[4].index == 29);
  }


  const Mon add = Made(0xCAFE0123, 6);
  Bytes g;
  Place p;
  if (!CanWrite(t.game)) {
    CHECK(t.boxCount == 32);
    CHECK(!FindPlace(f, p, error) && error.find("secret key") != std::string::npos);
    CHECK(!AddToBoxes(f, add, g, p, error) && g.empty() && !CheckAdded(f, f, add, {0, 1}, error));

    BuildOptions d = o;
    d.damageBlock = 36;
    CHECK(ReadSave(BuildSave(d), s, error) && s.blocksChecked);
    d.damageBlock = 35;
    CHECK(ReadSave(BuildSave(d), s, error) && !s.blocksChecked && s.notes.size() == 1);
  } else {
    CHECK(AddToBoxes(f, add, g, p, error) && error.empty() && p.box == 0 && p.index == 1);
    if (g.size() != f.size()) return;
    const size_t at = t.boxes + 232;
    int other = 0, crc = 0;
    for (size_t i = 0; i < f.size(); i++) {
      if (f[i] != g[i] && (i < at || i >= at + 232)) (i >= t.size - 0x200 + 0x14 ? crc : other)++;
    }
    CHECK(other == 0 && crc >= 1 && crc <= 2 && ChecksFit(g, t));
    const std::string mine = Open(g.data() + at);
    CHECK(mine.size() == 224 && std::memcmp(mine.data(), add.b.data() + 8, 224) == 0);
    CHECK(CheckAdded(f, g, add, p, error));
    CHECK(!CheckAdded(f, g, add, {0, 2}, error) && !CheckAdded(f, g, Made(0xCAFE0124, 6), p, error) && !CheckAdded(g, g, add, p, error) && !CheckAdded(f, f, add, p, error));
    for (size_t i : {size_t{5}, t.trainer + 4, t.party + 3, t.boxes + 5 * 232, t.size - 0x200, t.size - 1, at + 3}) {
      Bytes h = g;
      h[i] ^= 1;
      CHECK(!CheckAdded(f, h, add, p, error));
    }

    for (int b = 0; b < t.blocks; b++) {
      BuildOptions d = o;
      d.damageBlock = b;
      const Bytes bad = BuildSave(d);
      int wrong = -1;
      CHECK(!ChecksFit(bad, t, &wrong) && wrong == b);
      Bytes none;
      CHECK(!AddToBoxes(bad, add, none, p, error) && none.empty() && error.find("checks don't all fit") != std::string::npos);
    }

    BuildOptions d = o;
    Bytes bad = BuildSave(d);
    bad[t.boxes + 50] ^= 1;
    const uint16_t c = CrcA(bad.data() + t.boxes, 0x34AD0);
    int box = -1;
    ChecksFit(bad, t, &box);
    bad[t.size - 0x200 + 0x14 + 8 * static_cast<size_t>(box) + 6] = static_cast<uint8_t>(c);
    bad[t.size - 0x200 + 0x14 + 8 * static_cast<size_t>(box) + 7] = static_cast<uint8_t>(c >> 8);
    CHECK(ChecksFit(bad, t) && !AddToBoxes(bad, add, g, p, error) && error.find("damaged") != std::string::npos);
    CHECK(ReadSave(bad, s, error) && !s.mons[2].mon.checksumOk);

    const auto fill = [&](int count) {
      BuildOptions full;
      full.game = t.game;
      for (int i = 0; i < count; i++) full.boxes.push_back({i, Made(0x1000u + static_cast<uint32_t>(i) * 977, 19)});
      return full;
    };
    CHECK(!FindPlace(BuildSave(fill(930)), p, error) && error.find("no free place") != std::string::npos);
    CHECK(!FindPlace(BuildSave(fill(180)), p, error));
    CHECK(FindPlace(BuildSave(fill(181)), p, error) && p.box == 6 && p.index == 1);
    CHECK(FindPlace(BuildSave(fill(179)), p, error) && p.box == 5 && p.index == 29);
    CHECK(FindPlace(BuildSave(fill(929)), p, error) && p.box == 30 && p.index == 29);
    CHECK(FindPlace(BuildSave(fill(0)), p, error) && p.box == 0 && p.index == 0);
  }


  const auto refused = [&](Bytes h) {
    Save x;
    std::string why;
    Bytes out;
    Place q;
    return !ReadSave(h, x, why) && !why.empty() && !AddToBoxes(h, add, out, q, why) && out.empty();
  };
  CHECK(refused(Bytes(t.size, 0)) && refused(Bytes(t.size, 0xFF)));
  Bytes noise(t.size);
  uint32_t v = 7;
  for (uint8_t& b : noise) v = v * 1664525u + 1013904223u, b = static_cast<uint8_t>(v >> 24);
  CHECK(refused(noise));
  CHECK(refused(Bytes(f.begin(), f.end() - 1)) && refused(Bytes{}));
  for (size_t i : {size_t{0x10}, size_t{0x16}, size_t{0x18}, size_t{0x14 + 8 * 20 + 1}, size_t{0x17}}) {
    Bytes h = f;
    h[t.size - 0x200 + i] ^= 0x80;
    CHECK(refused(h));
  }

  Bytes h = f, out;
  h[t.size - 0x200 + 0x14] ^= 1;
  CHECK(ReadSave(h, s, error) && !s.blocksChecked && s.mons.size() == 5 && !AddToBoxes(h, add, out, p, error) && out.empty());
  h = f;
  std::copy(f.begin() + 0x200, f.end() - 0x200, h.begin());
  CHECK(ReadSave(h, s, error) && !s.blocksChecked && !AddToBoxes(h, add, out, p, error) && out.empty());
  CHECK(std::none_of(s.mons.begin(), s.mons.end(), [](const SaveMon& m) { return m.mon.checksumOk; }));
  std::printf("%s done\n", name.c_str());
}

static void Others() {
  const auto what = [](size_t size, const char* mark) {
    Bytes f(size, 0x11);
    if (mark != nullptr) std::memcpy(f.data() + 0x100, mark, 4);
    const char* w = WhatElse(f);
    return std::string(w != nullptr ? w : "");
  };
  CHECK(what(0x1000, "NCSD").find("dump of the 3DS game") != std::string::npos);
  CHECK(what(0x80000, "DISA").find("container") != std::string::npos && what(0x100000, "DISA").find("container") != std::string::npos);
  CHECK(what(0xACA48, nullptr).find("Bank") != std::string::npos);
  CHECK(what(0x1716B3, nullptr).find("Switch") != std::string::npos && what(0xE9828, nullptr).find("Switch") != std::string::npos);
  CHECK(what(0x100000, nullptr).find("encrypted") != std::string::npos);
  CHECK(what(0x80000, nullptr).empty() && what(100, nullptr).empty() && WhatElse({}) == nullptr);
}

int main() {
  Records();
  for (const Facts& t : kFacts) Whole(t);
  Others();
  std::printf(sFailed == 0 ? "ALL OK\n" : "%d FAILED\n", sFailed);
  return sFailed == 0 ? 0 : 1;
}
