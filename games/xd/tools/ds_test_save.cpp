#include <ds_save.h>
#include <ds_testmon.h>

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <sstream>
#include <string>

using namespace engine::ds;

static std::u16string Widen(const std::string& s) {
  std::u16string out;
  for (unsigned char c : s) out += static_cast<char16_t>(c);
  return out;
}

int main(int argc, char** argv) {
  if (argc < 3) {
    std::fprintf(stderr, "usage: ds_test_save <out.sav> <dp|pt|hgss|bw|b2w2> [place:species[,key=value...]]...\n");
    return 2;
  }
  const std::string g = argv[2];
  BuildOptions o;
  if (g == "dp") o.game = Game::DiamondPearl;
  else if (g == "pt") o.game = Game::Platinum;
  else if (g == "hgss") o.game = Game::HeartGoldSoulSilver;
  else if (g == "bw") o.game = Game::BlackWhite;
  else if (g == "b2w2") o.game = Game::Black2White2;
  else {
    std::fprintf(stderr, "unknown game %s\n", g.c_str());
    return 2;
  }
  const int gen = GenerationOf(o.game);
  uint32_t nextPid = 0x00012345;
  bool full = false, footer = false;
  for (int i = 3; i < argc; i++) {
    std::string arg = argv[i];
    const size_t colon = arg.rfind(':');
    if (colon == std::string::npos) {
      std::fprintf(stderr, "bad argument %s\n", arg.c_str());
      return 2;
    }
    const std::string place = arg.substr(0, colon);
    if (place == "opt") {
      const std::string opt = arg.substr(colon + 1);
      if (opt == "apart") o.boxesInOtherCopy = o.olderBoxesDiffer = true;
      else if (opt == "onecopy") o.oneCopy = true;
      else if (opt == "full") full = true;
      else if (opt == "footer") footer = true;
      else {
        std::fprintf(stderr, "unknown option %s\n", opt.c_str());
        return 2;
      }
      continue;
    }
    std::stringstream rest(arg.substr(colon + 1));
    std::string part;
    std::getline(rest, part, ',');
    MonSpec s;
    s.generation = gen;
    s.species = static_cast<uint16_t>(std::atoi(part.c_str()));
    s.pid = nextPid;
    nextPid += 0x1111;
    int level = 20;
    bool nature = false;
    std::string trainer;
    while (std::getline(rest, part, ',')) {
      const size_t eq = part.find('=');
      const std::string k = part.substr(0, eq), v = eq == std::string::npos ? "" : part.substr(eq + 1);
      if (k == "lvl") level = std::atoi(v.c_str());
      else if (k == "nick") { s.nickname = Widen(v); s.nicknamed = true; }
      else if (k == "jpnick") { s.nickname = u"\u30D4\u30AB\u30C1\u30E5\u30A6"; s.nicknamed = true; s.language = 1; }
      else if (k == "item") s.item = static_cast<uint16_t>(std::atoi(v.c_str()));
      else if (k == "ab") s.ability = static_cast<uint8_t>(std::atoi(v.c_str()));
      else if (k == "hidden") s.hiddenAbility = true;
      else if (k == "nature") { s.nature = static_cast<uint8_t>(std::atoi(v.c_str())); nature = true; }
      else if (k == "pid") s.pid = static_cast<uint32_t>(std::strtoul(v.c_str(), nullptr, 16));
      else if (k == "tid") s.tid = static_cast<uint16_t>(std::atoi(v.c_str()));
      else if (k == "sid") s.sid = static_cast<uint16_t>(std::atoi(v.c_str()));
      else if (k == "egg") s.egg = true;
      else if (k == "form") s.form = static_cast<uint8_t>(std::atoi(v.c_str()));
      else if (k == "lang") s.language = static_cast<uint8_t>(std::atoi(v.c_str()));
      else if (k == "ball") s.ball = static_cast<uint8_t>(std::atoi(v.c_str()));
      else if (k == "female") s.female = true;
      else if (k == "genderless") s.genderless = true;
      else if (k == "trainer") trainer = v;
      else if (k == "moves") {
        std::stringstream ms(v);
        std::string mv;
        size_t n = 0;
        s.moves = {};
        while (std::getline(ms, mv, '/') && n < 4) s.moves[n++] = static_cast<uint16_t>(std::atoi(mv.c_str()));
      } else {
        std::fprintf(stderr, "unknown key %s\n", k.c_str());
        return 2;
      }
    }
    if (!trainer.empty()) o.trainerName = Widen(trainer);
    s.exp = static_cast<uint32_t>(level) * level * level;
    s.level = static_cast<uint8_t>(level);
    if (gen == 5 && !nature) s.nature = static_cast<uint8_t>(s.pid % 25);
    if (!s.nicknamed) s.nickname = u"";
    s.origin = gen == 5 ? (o.game == Game::Black2White2 ? 22 : 21) : 10;
    if (place == "party") {
      s.party = true;
      o.party.push_back(MakeMon(s));
    } else if (place.compare(0, 4, "box:") == 0) {
      const int b = std::atoi(place.c_str() + 4);
      const size_t dot = place.find('.');
      const int p = dot == std::string::npos ? 1 : std::atoi(place.c_str() + dot + 1);
      o.boxes.push_back({(b - 1) * 30 + (p - 1), MakeMon(s)});
    } else {
      std::fprintf(stderr, "bad place %s\n", place.c_str());
      return 2;
    }
  }
  if (full) {
    std::vector<bool> taken(static_cast<size_t>(gen == 4 ? 18 : 24) * 30);
    for (const auto& b : o.boxes) taken[static_cast<size_t>(b.first)] = true;
    for (size_t i = 0; i < taken.size(); i++) {
      MonSpec s;
      s.generation = gen;
      s.species = 19;
      s.pid = 0x01000000u + static_cast<uint32_t>(i) * 101;
      s.nature = static_cast<uint8_t>(s.pid % 25);
      if (!taken[i]) o.boxes.push_back({static_cast<int>(i), MakeMon(s)});
    }
  }
  std::vector<uint8_t> file = BuildSave(o);
  if (footer) file.resize(file.size() + 122, 0x41);
  std::ofstream out(argv[1], std::ios::binary | std::ios::trunc);
  out.write(reinterpret_cast<const char*>(file.data()), static_cast<std::streamsize>(file.size()));
  return out ? 0 : 1;
}
