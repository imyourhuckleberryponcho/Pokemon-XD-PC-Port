#include "xd_ds_page.h"

#include <card_sources.h>
#include <atomic_file.h>
#include <ds_save.h>
#include <ds_write.h>
#include <gc_memcard.h>
#include <i18n.h>
#include <n3ds_save.h>
#include <playthrough.h>
#include <saveext.h>
#include <xd_colosseum.h>
#include <xd_dsfiles.h>
#include <xd_dstrade.h>
#include <xd_legality.h>
#include <xd_legality_disc.h>
#include <xd_legality_tables.h>
#include <xd_playthrough_files.h>
#include <xd_save.h>
#include <xd_save_write.h>
#include <xd_saveedit.h>

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <fstream>
#include <memory>
#include <mutex>
#include <set>

#ifndef _WIN32
#define localtime_s(tmOut, timeIn) localtime_r((timeIn), (tmOut))
#endif

namespace xd::dspage {

namespace fs = std::filesystem;
namespace mc = engine::memcard;
using engine::i18n::Tr;
using launcher::GameInfo;

namespace {

std::string Fmt(const char* format, ...) {
  char buf[4096];
  va_list args;
  va_start(args, format);
  std::vsnprintf(buf, sizeof(buf), format, args);
  va_end(args);
  return buf;
}

std::string Utf8(const fs::path& p) {
  const std::u8string u = p.u8string();
  return std::string(reinterpret_cast<const char*>(u.data()), u.size());
}

std::mutex sMutex;
std::shared_ptr<xd::legality::DiscRules> sRules;
std::string sRulesDisc;

std::shared_ptr<xd::legality::DiscRules> DiscRulesFor(const std::string& disc, std::string& error) {
  const std::lock_guard<std::mutex> lock(sMutex);
  if (sRules && sRulesDisc == disc) return sRules;
  if (disc.empty()) {
    error = Tr("Choose your Pokemon XD disc on the Disc page first: the trade takes its rules and names from it.");
    return nullptr;
  }
  auto r = std::make_shared<xd::legality::DiscRules>();
  std::string why;
  if (!xd::legality::LoadRulesFromDisc(disc, *r, why)) {
    error = Fmt(Tr("The disc can't be read: %s"), why.c_str());
    return nullptr;
  }
  sRules = r;
  sRulesDisc = disc;
  return sRules;
}

bool ReadBytes(const fs::path& p, std::vector<uint8_t>& out) {
  std::ifstream in(p, std::ios::binary);
  if (!in) return false;
  out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
  return true;
}
bool WriteBytes(const fs::path& p, const std::vector<uint8_t>& bytes) {
  std::ofstream out(p, std::ios::binary | std::ios::trunc);
  out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
  out.close();
  return static_cast<bool>(out);
}

struct XdSide {
  fs::path file;
  mc::CardFile card;
  xd::save::Save save;
  xd::save::ReadReport report;
  std::vector<uint8_t> data;
  std::vector<uint8_t> bytes;
};

bool LoadXd(const fs::path& cardRoot, XdSide& out, std::string& error) {
  std::error_code ec;
  for (const auto& e : fs::directory_iterator(cardRoot / "USA" / "Card A", ec)) {
    std::vector<uint8_t> bytes;
    mc::CardFile card;
    std::string why;
    if (!e.is_regular_file(ec) || e.path().extension() == ".tmp" || !ReadBytes(e.path(), bytes) || !mc::ReadGci(bytes, card, why)) continue;
    if (card.entry.fileName != "PokemonXD" || card.entry.gameCode != "GXXE" || card.data.size() < xd::save::kFileSize) continue;
    out.file = e.path();
    out.card = std::move(card);
    out.bytes = std::move(bytes);
    out.data.assign(out.card.data.begin(), out.card.data.begin() + static_cast<std::ptrdiff_t>(xd::save::kFileSize));
    if (!xd::save::ReadSave(out.data, out.save, out.report, why)) {
      error = Fmt(Tr("The Pokemon XD save can't be read: %s"), why.c_str());
      return false;
    }
    return true;
  }
  error = Tr("This save is empty: there is no Pokemon XD save to put Pokemon into yet. Play and save once first.");
  return false;
}

std::shared_ptr<xd::legality::TablesFile> TablesFor(const fs::path& cardRoot, const XdSide& xd, const std::string& disc, std::string& error) {
  const auto discRules = DiscRulesFor(disc, error);
  if (!discRules) return nullptr;
  auto discTables = std::make_shared<xd::legality::TablesFile>(xd::legality::TablesOf(*discRules, ""));
  namespace ep = engine::playthrough;
  const fs::path folder = cardRoot / L"playthroughs" / L"Card A";
  const std::string key = xd::saveedit::PlaythroughKey(xd.save.trainerOtId, xd.save.trainerName);
  ep::Setup setup;
  std::string why;
  const fs::path file = ep::FileFor(folder, key);
  std::error_code ec;
  if (!fs::exists(file, ec) || !ep::ReadFile(file, setup, why)) return discTables;
  const bool plain = setup.WorldMods().empty() && setup.randomizer.empty() && setup.addedRows.empty() &&
                     !(setup.rules.present && std::any_of(setup.rules.gens.begin(), setup.rules.gens.end(), [](int g) { return g != 3; }));
  std::vector<uint8_t> bytes;
  auto tf = std::make_shared<xd::legality::TablesFile>();
  ep::Setup plainEdition = setup;
  plainEdition.edition.clear();
  if (ReadBytes(folder / (key + ".tables"), bytes) && xd::legality::Parse(bytes, *tf, why) &&
      (tf->stamp == ep::TablesStamp(setup) || tf->stamp == ep::TablesStamp(plainEdition))) {
    if (tf->names && discTables->names) {
      tf->names = std::make_shared<xd::legality::TableNames>(*tf->names);
      auto fill = [](std::vector<std::string>& mine, const std::vector<std::string>& theirs) {
        if (mine.size() < theirs.size()) mine.resize(theirs.size());
        for (size_t i = 0; i < theirs.size(); i++) {
          if (mine[i].empty()) mine[i] = theirs[i];
        }
      };
      fill(tf->names->species, discTables->names->species);
      fill(tf->names->moves, discTables->names->moves);
      fill(tf->names->items, discTables->names->items);
      fill(tf->names->abilities, discTables->names->abilities);
      fill(tf->names->natures, discTables->names->natures);
    }
    return tf;
  }
  if (plain) return discTables;
  error = Tr("This playthrough plays with other lists than the original game's (mods, a randomizer or Pokemon of other generations). The game writes them next to the save while you play: start the game with this save once with this version, then bring Pokemon in.");
  return nullptr;
}

struct Other {
  std::vector<uint8_t> bytes;
  engine::ds::Save ds;
  engine::n3ds::Save n3ds;
  int generation = 0;
  bool Is3ds() const { return generation >= 6; }
  std::string Trainer() const { return xd::save::ToUtf8(Is3ds() ? n3ds.trainer.name : ds.trainerName); }
  const char* GameName() const { return Is3ds() ? engine::n3ds::GameName(n3ds.game) : engine::ds::GameName(ds.game); }
  const std::vector<std::string>& Notes() const { return Is3ds() ? n3ds.notes : ds.notes; }
};

bool LoadOther(const fs::path& file, Other& out, std::string& error) {
  if (!ReadBytes(file, out.bytes)) {
    error = Fmt(Tr("The file can't be read: %s"), Utf8(file).c_str());
    return false;
  }
  std::string why;
  if (engine::n3ds::IsSaveSize(out.bytes.size())) {
    if (!engine::n3ds::ReadSave(out.bytes, out.n3ds, why)) {
      error = Tr(why.c_str());
      return false;
    }
    out.generation = out.n3ds.generation;
    return true;
  }
  if (engine::ds::ReadSave(out.bytes, out.ds, why)) {
    out.generation = out.ds.generation;
    return true;
  }
  const bool dsSize = out.bytes.size() >= 0x80000 && out.bytes.size() <= 0x80400;
  if (const char* what = engine::n3ds::WhatElse(out.bytes)) {
    error = Tr(what);
  } else if (dsSize) {
    error = std::string(Tr(why.c_str())) + " " + Tr("If it is a backup made straight from a 3DS cartridge: those are encrypted and can't be read. Export the save with a save manager (Checkpoint, JKSM) and choose the file \"main\".");
  } else {
    error = Tr("This is not a save this page can read. A DS save (.sav, .dsv) has 512 KB (524,288 bytes); a 3DS save is the file \"main\" that a save manager (Checkpoint, JKSM) exports. Saves of Switch games, Pokemon Bank and Pokemon HOME don't work.");
  }
  return false;
}

xd::dstrade::Target TargetFor(const xd::legality::TablesFile& tf, xd::save::ByteOrder order) {
  xd::dstrade::Target t;
  t.rules = &tf.rules;
  t.order = order;
  t.tr = [](const char* s) { return Tr(s); };
  t.abilityName = [&tf](uint16_t id) { return tf.Ability(id); };
  t.natureName = [&tf](uint8_t id) { return tf.Nature(id); };
  t.speciesName = [&tf](uint16_t id) { return tf.Species(id); };
  t.moveName = [&tf](uint16_t id) { return tf.Move(id); };
  return t;
}

struct Added {
  std::set<std::pair<bool, uint16_t>> official;
};
Added AddedOf(const fs::path& cardRoot, const XdSide& xd) {
  Added a;
  engine::playthrough::Setup setup;
  std::string why;
  const fs::path file = engine::playthrough::FileFor(cardRoot / L"playthroughs" / L"Card A", xd::saveedit::PlaythroughKey(xd.save.trainerOtId, xd.save.trainerName));
  std::error_code ec;
  if (!fs::exists(file, ec) || !engine::playthrough::ReadFile(file, setup, why)) return a;
  for (const auto& r : setup.addedRows) {
    const bool move = r.table == "waza_data";
    if ((move || r.table == "pokemon_data") && r.label.rfind(move ? "move:base/" : "species:base/", 0) == 0) a.official.insert({move, static_cast<uint16_t>(r.id)});
  }
  return a;
}

void KeepPaired(const fs::path& cardRoot, const std::vector<uint8_t>& oldData, const std::vector<uint8_t>& newData) {
  const xd::playthrough::SaveId id = xd::playthrough::SaveIdOf(oldData);
  const fs::path folder = cardRoot / L"playthroughs" / L"Card A";
  std::error_code ec;
  if (id.found && fs::exists(engine::saveext::FileFor(folder, id.key), ec)) engine::saveext::Repair(folder, id.key, oldData, newData);
}

std::string PutRight(const fs::path& cardRoot, const XdSide& xd) {
  const xd::dsfiles::Resolved r = xd::dsfiles::Resolve(cardRoot, xd.file);
  const std::string file = Utf8(r.dsFile);
  switch (r.left) {
  case xd::dsfiles::Left::Nothing: return "";
  case xd::dsfiles::Left::TakenBack:
    return Fmt(Tr("The last trade was interrupted before it was done. It was taken back: %s is still in this save, and nothing is lost."), r.who.c_str());
  case xd::dsfiles::Left::Finished: {
    std::vector<uint8_t> bytes;
    mc::CardFile old;
    std::string why;
    if (ReadBytes(r.backup / xd.file.filename(), bytes) && mc::ReadGci(bytes, old, why) && old.data.size() >= xd::save::kFileSize) {
      old.data.resize(xd::save::kFileSize);
      KeepPaired(cardRoot, old.data, xd.data);
    }
    return Fmt(Tr("The last trade was interrupted at its very end, but it is done: %s is in %s. Use that file in the DS / 3DS game."), r.who.c_str(), file.c_str());
  }
  case xd::dsfiles::Left::Unclear:
    return Fmt(Tr("The last trade was interrupted. %s is still in this save, and a copy of it is in %s too. Don't use that file: delete it."), r.who.c_str(), file.c_str());
  }
  return "";
}

template <class T>
GameInfo::Saves::DsRow RowOf(const T& c) {
  GameInfo::Saves::DsRow row;
  row.species = c.species;
  row.nickname = c.nickname;
  row.level = c.level;
  row.gender = c.gender == ' ' ? std::string() : std::string(1, c.gender);
  row.shiny = c.shiny;
  row.problem = c.problem;
  row.kept = c.kept;
  for (const auto& ch : c.changes) {
    row.changes.push_back({ch.kind == xd::dstrade::ChangeKind::Fine ? 0 : ch.kind == xd::dstrade::ChangeKind::Changed ? 1 : 2, ch.text});
  }
  return row;
}

std::vector<xd::dstrade::Candidate> CandidatesOf(const Other& other, const xd::dstrade::Target& target) {
  return other.Is3ds() ? xd::dstrade::Candidates(other.n3ds, target) : xd::dstrade::Candidates(other.ds, target);
}

std::string Stamp() {
  std::time_t t = std::time(nullptr);
  std::tm tm{};
  localtime_s(&tm, &t);
  char buf[32];
  std::strftime(buf, sizeof(buf), "%Y-%m-%d_%H-%M-%S", &tm);
  return buf;
}

}

bool Open(const fs::path& cardRoot, const fs::path& file, const std::string& discPath, GameInfo::Saves::DsView& out, std::string& error) {
  XdSide xd;
  if (!LoadXd(cardRoot, xd, error)) {
    std::string e2;
    if (!DiscRulesFor(discPath, e2)) error = e2;
    return false;
  }
  const auto tables = TablesFor(cardRoot, xd, discPath, error);
  if (!tables) return false;
  const std::string interrupted = PutRight(cardRoot, xd);
  Other other;
  if (!LoadOther(file, other, error)) return false;
  out = GameInfo::Saves::DsView{};
  if (!interrupted.empty()) out.warnings.push_back(interrupted);
  out.who = other.Trainer();
  out.gameName = Fmt(Tr("Pokemon %s (Generation %d)"), other.GameName(), other.generation);
  const auto cands = CandidatesOf(other, TargetFor(*tables, xd.save.order));
  for (const xd::dstrade::Candidate& c : cands) {
    GameInfo::Saves::DsRow row = RowOf(c);
    row.where = c.where.compare(0, 5, "Party") == 0 ? Fmt(Tr("Party %s"), c.where.substr(6).c_str()) : c.where;
    if (c.where.compare(0, 3, "Box") == 0) {
      int b = 0, p = 0;
      std::sscanf(c.where.c_str(), "Box %d, place %d", &b, &p);
      row.where = Fmt(Tr("Box %d, place %d"), b, p);
    }
    out.rows.push_back(std::move(row));
  }
  for (const std::string& n : other.Notes()) out.notes.push_back(Tr(n.c_str()));
  int box = 0, place = 0;
  out.room = xd::dstrade::FirstFreePlace(xd.save, box, place);
  out.goesTo = out.room ? Fmt(Tr("this save, PC box %d, place %d (the first free place)."), box, place)
                        : std::string(Tr("nowhere: the PC boxes are full. Make room in the XD game first."));
  out.safeNote = Fmt(Tr("%s is only read: it never changes. A backup of this save is made first (save_backups\\ds_trade_<time>)."),
                     Utf8(file.filename()).c_str());
  return true;
}

GameInfo::Saves::TradeResult Bring(const fs::path& cardRoot, const fs::path& file, const std::string& discPath, int row) {
  GameInfo::Saves::TradeResult result;
  const auto fail = [&](const std::string& why) {
    result.ok = false;
    result.message = Fmt(Tr("Nothing was brought in: %s Nothing was written."), why.c_str());
    return result;
  };
  std::string error;
  XdSide xd;
  if (!LoadXd(cardRoot, xd, error)) return fail(error);
  const auto tables = TablesFor(cardRoot, xd, discPath, error);
  if (!tables) return fail(error);
  Other other;
  if (!LoadOther(file, other, error)) return fail(error);
  const auto cands = CandidatesOf(other, TargetFor(*tables, xd.save.order));
  if (row < 0 || row >= static_cast<int>(cands.size())) return fail(Tr("That Pokemon is not in the list."));
  const auto& c = cands[static_cast<size_t>(row)];
  if (!c.problem.empty()) return fail(Fmt(Tr("%s can't come: %s."), c.species.c_str(), c.problem.c_str()));
  std::vector<std::array<uint8_t, xd::save::kPokemonSize>> records{c.xd};
  if (!xd::colosseum::PlaceInBoxes(xd.save, records, error)) return fail(error);
  const std::vector<uint8_t> newData = xd::save::WriteSaveFile(xd.data, xd.save, xd.report, false, error);
  if (newData.empty()) return fail(Fmt(Tr("the new save could not be made (%s)."), error.c_str()));
  PutRight(cardRoot, xd);
  {
    xd::save::Save check;
    xd::save::ReadReport rep;
    std::string err;
    if (!xd::save::ReadSave(newData, check, rep, err) || check.slot == xd.save.slot) {
      return fail(Fmt(Tr("the new XD save did not pass the program's own check (%s)."), err.c_str()));
    }
    bool found = false;
    for (const auto& box : check.boxes) {
      for (const auto& p : box.slots) found = found || std::memcmp(p.raw.data(), c.xd.data(), xd::save::kPokemonSize) == 0;
    }
    if (!found) return fail(Tr("the new XD save does not hold the Pokemon."));
  }
  const fs::path backup = cardRoot / "save_backups" / ("ds_trade_" + Stamp());
  std::error_code ec;
  fs::create_directories(backup, ec);
  if (ec || !fs::copy_file(xd.file, backup / xd.file.filename(), ec)) {
    return fail(Fmt(Tr("the backup copy could not be made in %s (%s)."), Utf8(backup).c_str(), ec.message().c_str()));
  }
  mc::CardFile out = xd.card;
  std::memcpy(out.data.data(), newData.data(), xd::save::kFileSize);
  fs::path tmp = xd.file;
  tmp += ".ds.tmp";
  if (!WriteBytes(tmp, mc::MakeGci(out))) {
    fs::remove(tmp, ec);
    return fail(Tr("the new XD save could not be written."));
  }
  if (!engine::files::Replace(tmp, xd.file, ec)) {
    fs::remove(tmp, ec);
    return fail(Tr("the XD save could not be replaced."));
  }
  KeepPaired(cardRoot, xd.data, newData);
  result.ok = true;
  result.message = Fmt(Tr("%s was brought into the PC boxes of this save. The DS / 3DS save was only read. A backup of this save as it was: %s."),
                       c.species.c_str(), Utf8(backup).c_str());
  return result;
}

namespace {

struct SendSide {
  XdSide xd;
  std::shared_ptr<xd::legality::TablesFile> tables;
  Other other;
  std::vector<xd::dstrade::Outgoing> mons;
};

bool LoadSend(const fs::path& cardRoot, const fs::path& file, const std::string& discPath, SendSide& s, std::string& interrupted, std::string& error) {
  if (!LoadXd(cardRoot, s.xd, error)) return false;
  s.tables = TablesFor(cardRoot, s.xd, discPath, error);
  if (!s.tables) return false;
  interrupted = PutRight(cardRoot, s.xd);
  if (!LoadOther(file, s.other, error)) return false;
  xd::dstrade::Target t = TargetFor(*s.tables, s.xd.save.order);
  const Added added = AddedOf(cardRoot, s.xd);
  t.official = [added](bool move, uint16_t id) { return added.official.count({move, id}) != 0; };
  const std::time_t now = std::time(nullptr);
  std::tm tm{};
  localtime_s(&tm, &now);
  t.today = {tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday};
  if (!s.other.Is3ds()) s.mons = xd::dstrade::OutgoingOf(s.xd.save, t, s.other.generation);
  else if (engine::n3ds::CanWrite(s.other.n3ds.game)) s.mons = xd::dstrade::OutgoingOf(s.xd.save, t, s.other.n3ds.trainer);
  return true;
}

bool PlaceIn(const Other& other, int& box, int& index, std::string& error) {
  if (other.Is3ds()) {
    engine::n3ds::Place p;
    if (!engine::n3ds::FindPlace(other.bytes, p, error)) return false;
    box = p.box, index = p.index;
    return true;
  }
  engine::ds::Place p;
  if (!engine::ds::FindPlace(other.bytes, p, error)) return false;
  box = p.box, index = p.index;
  return true;
}

}

bool SendOpen(const fs::path& cardRoot, const fs::path& file, const std::string& discPath, GameInfo::Saves::DsView& out, std::string& error) {
  SendSide s;
  std::string interrupted;
  if (!LoadSend(cardRoot, file, discPath, s, interrupted, error)) return false;
  out = GameInfo::Saves::DsView{};
  if (!interrupted.empty()) out.warnings.push_back(interrupted);
  out.who = s.other.Trainer();
  out.gameName = Fmt(Tr("Pokemon %s (Generation %d)"), s.other.GameName(), s.other.generation);
  for (const auto& o : s.mons) {
    GameInfo::Saves::DsRow row = RowOf(o);
    row.where = o.box < 0 ? Fmt(Tr("Party %s"), std::to_string(o.index + 1).c_str()) : Fmt(Tr("Box %d, place %d"), o.box + 1, o.index + 1);
    out.rows.push_back(std::move(row));
  }
  for (const std::string& n : s.other.Notes()) out.notes.push_back(Tr(n.c_str()));
  int box = 0, index = 0;
  std::string why;
  out.room = PlaceIn(s.other, box, index, why);
  const std::string name = Utf8(file.filename());
  if (out.room) {
    out.goesTo = Fmt(Tr("a new file, %s: PC box %d, place %d (the first free place)."), Utf8(xd::dsfiles::FreeName(file).filename()).c_str(), box + 1, index + 1);
  } else {
    out.goesTo = Tr("nowhere.");
    out.warnings.push_back(Tr(why.c_str()));
  }
  out.safeNote = Fmt(Tr("%s never changes. The Pokemon leaves this XD save only after the new file is written and checked, and a backup of this save is made first "
                        "(save_backups\\ds_trade_<time>). The party, the Pokedex and everything else in the DS / 3DS save stay as they are."),
                     name.c_str());
  const fs::path earlier = xd::dsfiles::EarlierCopy(file);
  if (!earlier.empty()) {
    out.warnings.push_back(Fmt(Tr("You sent a Pokemon with %s before. It is in %s, not in %s. To have both Pokemon in one DS / 3DS save, choose %s instead."), name.c_str(),
                               Utf8(earlier.filename()).c_str(), name.c_str(), Utf8(earlier.filename()).c_str()));
  }
  return true;
}

GameInfo::Saves::TradeResult Send(const fs::path& cardRoot, const fs::path& file, const std::string& discPath, int row) {
  GameInfo::Saves::TradeResult result;
  const auto fail = [&](const std::string& why) {
    result.ok = false;
    result.message = Fmt(Tr("Nothing was sent: %s Your XD save and your DS / 3DS save are as they were."), why.c_str());
    return result;
  };
  std::string error, interrupted;
  SendSide s;
  if (!LoadSend(cardRoot, file, discPath, s, interrupted, error)) return fail(error);
  if (!interrupted.empty()) return fail(interrupted);
  if (int b = 0, i = 0; s.mons.empty() && !PlaceIn(s.other, b, i, error)) return fail(Tr(error.c_str()));
  if (row < 0 || row >= static_cast<int>(s.mons.size())) return fail(Tr("That Pokemon is not in the list."));
  const xd::dstrade::Outgoing& mon = s.mons[static_cast<size_t>(row)];
  if (!mon.problem.empty()) return fail(Fmt(Tr("%s can't go: %s."), mon.species.c_str(), mon.problem.c_str()));

  xd::dsfiles::Plan plan;
  engine::ds::Place dsPlace;
  engine::n3ds::Place n3dsPlace;
  const bool added = s.other.Is3ds() ? engine::n3ds::AddToBoxes(s.other.bytes, mon.n3ds, plan.dsAfter, n3dsPlace, error)
                                     : engine::ds::AddToBoxes(s.other.bytes, mon.ds, plan.dsAfter, dsPlace, error);
  if (!added) return fail(Tr(error.c_str()));
  const int box = s.other.Is3ds() ? n3dsPlace.box : dsPlace.box, index = s.other.Is3ds() ? n3dsPlace.index : dsPlace.index;

  if (!xd::dstrade::TakeOut(s.xd.save, mon.box, mon.index, Tr, error)) return fail(error);
  const std::vector<uint8_t> newData = xd::save::WriteSaveFile(s.xd.data, s.xd.save, s.xd.report, true, error);
  if (newData.empty()) return fail(Fmt(Tr("the new save could not be made (%s)."), error.c_str()));
  mc::CardFile card = s.xd.card;
  std::memcpy(card.data.data(), newData.data(), xd::save::kFileSize);
  const xd::save::Save was = s.xd.save;

  plan.cardRoot = cardRoot;
  plan.dsFile = file;
  plan.dsBefore = s.other.bytes;
  plan.xdFile = s.xd.file;
  plan.xdBefore = s.xd.bytes;
  plan.xdAfter = mc::MakeGci(card);
  plan.stamp = Stamp();
  plan.who = mon.species;
  plan.dsGood = [&](const std::vector<uint8_t>& b) {
    std::string why;
    return s.other.Is3ds() ? engine::n3ds::CheckAdded(s.other.bytes, b, mon.n3ds, n3dsPlace, why) : engine::ds::CheckAdded(s.other.bytes, b, mon.ds, dsPlace, why);
  };
  plan.xdGood = [&](const std::vector<uint8_t>& b) {
    mc::CardFile c;
    xd::save::Save now;
    xd::save::ReadReport rep;
    std::string why;
    if (!mc::ReadGci(b, c, why) || c.data.size() < xd::save::kFileSize) return false;
    c.data.resize(xd::save::kFileSize);
    if (!xd::save::ReadSave(c.data, now, rep, why) || now.slot == was.slot || now.trainerOtId != was.trainerOtId) return false;
    for (int i = 0, k = 0; i < xd::save::kPartySize; i++) {
      if (mon.box < 0 && i == mon.index) continue;
      if (now.party[static_cast<size_t>(k++)].raw != was.party[static_cast<size_t>(i)].raw) return false;
    }
    if (mon.box < 0 && !now.party[xd::save::kPartySize - 1].IsEmpty()) return false;
    for (int x = 0; x < xd::save::kBoxCount; x++) {
      for (int i = 0; i < xd::save::kBoxSlots; i++) {
        const auto& p = now.boxes[static_cast<size_t>(x)].slots[static_cast<size_t>(i)];
        if (x == mon.box && i == mon.index ? !p.IsEmpty() : p.raw != was.boxes[static_cast<size_t>(x)].slots[static_cast<size_t>(i)].raw) return false;
      }
    }
    return true;
  };
  xd::dsfiles::Done done;
  if (!xd::dsfiles::Commit(plan, done, error)) return fail(Tr(error.c_str()));
  KeepPaired(cardRoot, s.xd.data, newData);
  result.ok = true;
  result.file = done.dsFile;
  const std::string name = Utf8(done.dsFile.filename()), old = Utf8(file.filename());
  result.message = Fmt(Tr("%s left this save. It is in PC box %d, place %d of the new DS / 3DS save %s. From now on use %s in the DS / 3DS game: %s is unchanged and does not have the Pokemon. "
                          "The new file: %s. A backup of this XD save as it was: %s."),
                       mon.species.c_str(), box + 1, index + 1, name.c_str(), name.c_str(), old.c_str(), Utf8(done.dsFile).c_str(), Utf8(done.backup).c_str());
  if (s.other.Is3ds()) {
    result.message += std::string(" ") + Fmt(Tr("The 3DS game only knows a file called \"main\": make a new backup folder in your save manager, put a copy of %s into it, alone, name it \"main\" and restore that backup. Keep your old backup."), name.c_str());
  }
  return result;
}

}
