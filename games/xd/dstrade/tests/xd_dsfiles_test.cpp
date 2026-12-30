#include <xd_dsfiles.h>

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <string>

namespace fs = std::filesystem;
using namespace xd::dsfiles;

static int sFailed = 0;
static void Check(bool ok, const std::string& what) {
  if (!ok) {
    std::printf("FAIL %s\n", what.c_str());
    sFailed++;
  }
}

static void Put(const fs::path& p, const Bytes& b) {
  fs::create_directories(p.parent_path());
  std::ofstream(p, std::ios::binary | std::ios::trunc).write(reinterpret_cast<const char*>(b.data()), static_cast<std::streamsize>(b.size()));
}
static Bytes Get(const fs::path& p) {
  Bytes b;
  ReadWhole(p, b);
  return b;
}
static std::map<std::string, Bytes> All(const fs::path& root) {
  std::map<std::string, Bytes> out;
  for (const auto& e : fs::recursive_directory_iterator(root)) {
    const std::u8string rel = fs::relative(e.path(), root).generic_u8string();
    if (e.is_regular_file()) out[std::string(rel.begin(), rel.end())] = Get(e.path());
  }
  return out;
}

static const char* kSteps[] = {"note", "xd temp", "backup", "ds temp", "ds name", "xd name", "done"};

struct World {
  fs::path root, ds, xd;
  Plan plan;
  World(const fs::path& at, const fs::path& dsName) : root(at) {
    fs::remove_all(root);
    ds = root / "ds" / dsName;
    xd = root / "card" / "USA" / "Card A" / "01.gci";
    plan.cardRoot = root / "card";
    plan.dsFile = ds;
    plan.xdFile = xd;
    plan.dsBefore = Bytes(5000, 1);
    plan.dsAfter = Bytes(5000, 2);
    plan.xdBefore = Bytes(3000, 3);
    plan.xdAfter = Bytes(3000, 4);
    plan.stamp = "now";
    plan.who = "EEVEE";
    plan.dsGood = [this](const Bytes& b) { return b == plan.dsAfter; };
    plan.xdGood = [this](const Bytes& b) { return b == plan.xdAfter; };
    Put(ds, plan.dsBefore);
    Put(xd, plan.xdBefore);
  }
  void At(const std::string& step, Plan::Test what) {
    plan.test = [step, what](const char* s) { return step == s ? what : Plan::Test::Go; };
  }
};

int main(int argc, char** argv) {
  const fs::path base = argc > 1 ? fs::path(argv[1]) : fs::temp_directory_path() / "xd_dsfiles_test";
  fs::remove_all(base);
  const fs::path name(u8"Pok\u00E9 \u5fc3.sav");
  Done done;
  std::string error;

  {
    World w(base / "good", name);
    Check(Commit(w.plan, done, error), "a trade: " + error);
    Check(done.dsFile == w.ds.parent_path() / fs::path(u8"Pok\u00E9 \u5fc3.traded.sav"), "the first name");
    Check(Get(done.dsFile) == w.plan.dsAfter && Get(w.xd) == w.plan.xdAfter && Get(w.ds) == w.plan.dsBefore, "both sides are the new ones, the chosen file the old one");
    Check(Get(done.backup / w.xd.filename()) == w.plan.xdBefore, "the backup is the old XD save");
    Check(All(w.root).size() == 4, "no other file is left");
    Check(EarlierCopy(w.ds) == done.dsFile && EarlierCopy(done.dsFile).empty(), "the earlier copy is known");
    Check(Resolve(w.plan.cardRoot, w.xd).left == Left::Nothing, "nothing to finish");
    Plan p = w.plan;
    p.dsFile = done.dsFile;
    std::swap(p.dsBefore, p.dsAfter);
    std::swap(p.xdBefore, p.xdAfter);
    p.stamp = "then";
    p.dsGood = p.xdGood = nullptr;
    const fs::path first = done.dsFile;
    Check(Commit(p, done, error) && done.dsFile == w.ds.parent_path() / fs::path(u8"Pok\u00E9 \u5fc3.traded-2.sav") && Get(first) == w.plan.dsAfter, "the second name: " + error);
    w.plan.stamp = "last";
    Check(Commit(w.plan, done, error) && done.dsFile == w.ds.parent_path() / fs::path(u8"Pok\u00E9 \u5fc3.traded-3.sav"), "the third name: " + error);
    Check(Get(w.ds) == w.plan.dsBefore, "the chosen file is still the old one");
  }
  Check(FreeName(base / "a.b.traded-9.dsv").filename() == "a.b.traded-10.dsv", "counting on");
  Check(FreeName(base / "main").filename() == "main.traded" && FreeName(base / "main.traded").filename() == "main.traded-2" && FreeName(base / "main.traded-2").filename() == "main.traded-3",
        "a 3DS save's name has no ending");
  Put(base / "main.traded", {1});
  Check(FreeName(base / "main").filename() == "main.traded-2" && EarlierCopy(base / "main").filename() == "main.traded" && EarlierCopy(base / "main.traded").empty(), "... and its earlier copy is found");
  Check(FreeName(base / "x.traded-old.sav").filename() == "x.traded-old.traded.sav", "a name of the player's own");

  for (const fs::path& file : {name, fs::path("main")})
  for (const char* step : kSteps) {
    const std::string s = step;
    if (s != "done") {
      World w(base / "fail", file);
      const auto before = All(w.root);
      w.At(s, Plan::Test::Fail);
      Check(!Commit(w.plan, done, error) && !error.empty(), "fails at " + s);
      auto after = All(w.root);
      after.erase("card/save_backups/ds_trade_now/01.gci");
      Check(after == before, "all as before after failing at " + s);
      w.plan.test = nullptr;
      w.plan.stamp = "again";
      Check(Commit(w.plan, done, error), "and it works the next time (" + s + "): " + error);
    }
    {
      World w(base / "stop", file);
      const auto before = All(w.root);
      w.At(s, Plan::Test::Stop);
      Check(!Commit(w.plan, done, error), "stops at " + s);
      Check(Get(w.ds) == w.plan.dsBefore, "the chosen DS save is never touched (" + s + ")");
      const Bytes xdNow = Get(w.xd);
      const bool replaced = xdNow == w.plan.xdAfter;
      Check(replaced || xdNow == w.plan.xdBefore, "the XD save is whole (" + s + ")");
      Check(!replaced || Get(FreeName(w.ds).empty() ? w.ds : EarlierCopy(w.ds)) == w.plan.dsAfter, "the Pokemon is never in neither save (" + s + ")");
      const Resolved r = Resolve(w.plan.cardRoot, w.xd);
      Check(r.left == (s == "note" ? Left::Nothing : s == "done" ? Left::Finished : Left::TakenBack), "resolved after " + s + ": " + std::to_string(static_cast<int>(r.left)));
      auto after = All(w.root);
      after.erase("card/save_backups/ds_trade_now/01.gci");
      if (s != "done") Check(after == before, "all as before after stopping at " + s);
      else Check(Get(w.xd) == w.plan.xdAfter && Get(r.dsFile) == w.plan.dsAfter && r.who == "EEVEE" && after.size() == 3, "all done after stopping at " + s);
      Check(Resolve(w.plan.cardRoot, w.xd).left == Left::Nothing, "only once (" + s + ")");
    }
  }
  {
    World w(base / "played", name);
    w.At("xd name", Plan::Test::Stop);
    Commit(w.plan, done, error);
    Put(w.xd, Bytes(3000, 9));
    Check(!Commit(w.plan, done, error), "no other trade before it is put right");
    Check(Resolve(w.plan.cardRoot, w.xd).left == Left::TakenBack && EarlierCopy(w.ds).empty() && Get(w.xd) == Bytes(3000, 9), "played on: the copy goes, the save stays");
  }
  {
    World w(base / "played2", name);
    w.At("xd name", Plan::Test::Stop);
    Commit(w.plan, done, error);
    Put(EarlierCopy(w.ds), Bytes(5000, 9));
    Check(Resolve(w.plan.cardRoot, w.xd).left == Left::Unclear && Get(EarlierCopy(w.ds)) == Bytes(5000, 9), "a DS save that was used stays");
  }
  {
    World w(base / "played3", name);
    w.At("done", Plan::Test::Stop);
    Commit(w.plan, done, error);
    Put(w.xd, Bytes(3000, 9));
    Check(Resolve(w.plan.cardRoot, w.xd).left == Left::Finished && Get(EarlierCopy(w.ds)) == w.plan.dsAfter, "finished and played on: the new DS save stays");
  }
  {
    World w(base / "other", name);
    Put(w.ds, Bytes(5000, 7));
    Check(!Commit(w.plan, done, error) && error.find("DS save was changed") != std::string::npos, "a changed DS save");
    Put(w.ds, w.plan.dsBefore);
    Put(w.xd, Bytes(3000, 7));
    Check(!Commit(w.plan, done, error) && error.find("XD save was changed") != std::string::npos, "a changed XD save");
    Put(w.xd, w.plan.xdBefore);
    const auto before = All(w.root);
    w.plan.dsGood = [](const Bytes&) { return false; };
    Check(!Commit(w.plan, done, error), "the DS check says no");
    auto after = All(w.root);
    after.erase("card/save_backups/ds_trade_now/01.gci");
    Check(after == before, "all as before");
  }
  {
    World w(base / "closed", "x.sav");
    const std::string dir = (w.root / "ds").string();
#if defined(_WIN32)
    std::system(("icacls \"" + dir + "\" /deny *S-1-1-0:(WD,AD) >nul").c_str());
#else
    fs::permissions(dir, fs::perms::owner_read | fs::perms::owner_exec);
#endif
    const bool ok = Commit(w.plan, done, error);
#if defined(_WIN32)
    std::system(("icacls \"" + dir + "\" /remove:d *S-1-1-0 >nul").c_str());
#else
    fs::permissions(dir, fs::perms::owner_all);
#endif
    Check(!ok && error.find("closed for writing") != std::string::npos && Get(w.xd) == w.plan.xdBefore && EarlierCopy(w.ds).empty(), "a closed folder: " + error);
    Check(Commit(w.plan, done, error) || w.plan.stamp == "now", "(and after opening it)");
  }
  fs::remove_all(base);
  std::printf(sFailed == 0 ? "xd_dsfiles_test: ALL PASSED\n" : "xd_dsfiles_test: %d FAILED\n", sFailed);
  return sFailed == 0 ? 0 : 1;
}
