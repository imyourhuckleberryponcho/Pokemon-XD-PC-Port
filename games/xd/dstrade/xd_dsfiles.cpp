#include <xd_dsfiles.h>

#include <atomic_file.h>

#include <cinttypes>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>
#include <system_error>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <cerrno>
#include <fcntl.h>
#include <unistd.h>
#endif

namespace xd::dsfiles {

namespace fs = std::filesystem;

namespace {

uint64_t Hash(const Bytes& b) {
  uint64_t h = 14695981039346656037ull;
  for (uint8_t v : b) h = (h ^ v) * 1099511628211ull;
  return h ^ b.size();
}

std::string Utf8(const fs::path& p) {
  const std::u8string u = p.u8string();
  return std::string(reinterpret_cast<const char*>(u.data()), u.size());
}
fs::path FromUtf8(const std::string& s) { return fs::path(std::u8string(reinterpret_cast<const char8_t*>(s.data()), s.size())); }

bool WriteNew(const fs::path& p, const Bytes& bytes, bool half = false) {
  const size_t size = half ? bytes.size() / 2 : bytes.size();
#if defined(_WIN32)
  HANDLE h = CreateFileW(p.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (h == INVALID_HANDLE_VALUE) return false;
  DWORD wrote = 0;
  bool ok = WriteFile(h, bytes.data(), static_cast<DWORD>(size), &wrote, nullptr) != 0 && wrote == size;
  ok = FlushFileBuffers(h) != 0 && ok;
  ok = CloseHandle(h) != 0 && ok;
#else
  const int fd = ::open(p.c_str(), O_WRONLY | O_CREAT | O_EXCL, 0644);
  if (fd < 0) return false;
  size_t at = 0;
  bool ok = true;
  while (ok && at < size) {
    const ssize_t n = ::write(fd, bytes.data() + at, size - at);
    if (n > 0) at += static_cast<size_t>(n);
    else if (n < 0 && errno == EINTR) continue;
    else ok = false;
  }
  ok = ::fsync(fd) == 0 && ok;
  ok = ::close(fd) == 0 && ok;
#endif
  return ok && !half;
}

bool NameNew(const fs::path& from, const fs::path& to, const Bytes& bytes) {
#if defined(_WIN32)
  (void)bytes;
  for (int attempt = 0; attempt < 8; attempt++) {
    if (MoveFileExW(from.c_str(), to.c_str(), MOVEFILE_WRITE_THROUGH)) return true;
    const DWORD e = GetLastError();
    if (e != ERROR_SHARING_VIOLATION && e != ERROR_LOCK_VIOLATION && e != ERROR_ACCESS_DENIED) break;
    Sleep(25);
  }
  return false;
#else
  if (::link(from.c_str(), to.c_str()) == 0) {
    ::unlink(from.c_str());
    return true;
  }
  if (errno == EEXIST) return false;
  if (!WriteNew(to, bytes)) return false;
  ::unlink(from.c_str());
  return true;
#endif
}

fs::path NotePath(const fs::path& cardRoot) { return cardRoot / "ds_trade_open.txt"; }

struct Note {
  fs::path dsNew, dsTemp, xdTemp, backup;
  uint64_t dsAfter = 0, xdBefore = 0, xdAfter = 0;
  std::string who;
};

Bytes NoteBytes(const Note& n) {
  char hashes[160];
  std::snprintf(hashes, sizeof(hashes), "ds_after=%016" PRIx64 "\nxd_before=%016" PRIx64 "\nxd_after=%016" PRIx64 "\n", n.dsAfter, n.xdBefore, n.xdAfter);
  std::string who = n.who;
  for (char& c : who) c = c == '\n' || c == '\r' ? ' ' : c;
  const std::string text = "A DS trade is being written. The launcher removes this file when it is done.\nds_new=" + Utf8(n.dsNew) + "\nds_temp=" + Utf8(n.dsTemp) +
                           "\nxd_temp=" + Utf8(n.xdTemp) + "\nbackup=" + Utf8(n.backup) + "\nwho=" + who + "\n" + hashes + "end\n";
  return Bytes(text.begin(), text.end());
}

bool ReadNote(const fs::path& p, Note& n) {
  std::ifstream in(p, std::ios::binary);
  std::map<std::string, std::string> v;
  std::string line;
  bool end = false;
  while (std::getline(in, line)) {
    if (line == "end") end = true;
    const size_t eq = line.find('=');
    if (eq != std::string::npos) v[line.substr(0, eq)] = line.substr(eq + 1);
  }
  n.dsNew = FromUtf8(v["ds_new"]);
  n.dsTemp = FromUtf8(v["ds_temp"]);
  n.xdTemp = FromUtf8(v["xd_temp"]);
  n.backup = FromUtf8(v["backup"]);
  n.who = v["who"];
  n.dsAfter = std::strtoull(v["ds_after"].c_str(), nullptr, 16);
  n.xdBefore = std::strtoull(v["xd_before"].c_str(), nullptr, 16);
  n.xdAfter = std::strtoull(v["xd_after"].c_str(), nullptr, 16);
  return end;
}

int TradedNumber(const std::string& stem, std::string& base) {
  base = stem;
  const size_t at = stem.rfind(".traded");
  if (at == std::string::npos || at == 0) return 0;
  const std::string rest = stem.substr(at + 7);
  int n = 1;
  if (!rest.empty()) {
    if (rest[0] != '-' || rest.size() < 2 || rest.size() > 6 || rest.find_first_not_of("0123456789", 1) != std::string::npos) return 0;
    n = std::atoi(rest.c_str() + 1);
  }
  base = stem.substr(0, at);
  return n;
}

void SplitName(const fs::path& dsFile, std::string& stem, std::string& extension) {
  stem = Utf8(dsFile.stem());
  extension = Utf8(dsFile.extension());
  if (extension.rfind(".traded", 0) == 0) {
    stem += extension;
    extension.clear();
  }
}

fs::path CopyName(const fs::path& dsFile, const std::string& base, int n) {
  std::string stem, extension;
  SplitName(dsFile, stem, extension);
  return dsFile.parent_path() / FromUtf8(base + ".traded" + (n <= 1 ? std::string() : "-" + std::to_string(n)) + extension);
}

}

bool ReadWhole(const fs::path& p, Bytes& out) {
  std::ifstream in(p, std::ios::binary);
  if (!in) return false;
  out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
  return !in.bad();
}

fs::path FreeName(const fs::path& dsFile) {
  std::string base, stem, extension;
  SplitName(dsFile, stem, extension);
  const int from = TradedNumber(stem, base);
  std::error_code ec;
  for (int n = from + 1; n < 100000; n++) {
    const fs::path p = CopyName(dsFile, base, n);
    if (!fs::exists(fs::symlink_status(p, ec))) return p;
  }
  return {};
}

fs::path EarlierCopy(const fs::path& dsFile) {
  std::string base, stem, extension;
  SplitName(dsFile, stem, extension);
  std::error_code ec;
  if (TradedNumber(stem, base) != 0) return {};
  fs::path last;
  for (int n = 1; n < 100000; n++) {
    const fs::path p = CopyName(dsFile, base, n);
    if (!fs::exists(p, ec)) break;
    last = p;
  }
  return last;
}

bool Commit(const Plan& plan, Done& done, std::string& error) {
  using T = Plan::Test;
  const fs::path note = NotePath(plan.cardRoot);
  std::error_code ec;
  const auto test = [&](const char* step) { return plan.test ? plan.test(step) : T::Go; };
  const auto same = [](const fs::path& p, const Bytes& want) {
    Bytes b;
    return ReadWhole(p, b) && b == want;
  };
  Note n;
  n.dsNew = FreeName(plan.dsFile);
  n.dsTemp = engine::files::WithSuffix(n.dsNew, ".part");
  n.xdTemp = engine::files::WithSuffix(plan.xdFile, ".ds.tmp");
  n.backup = plan.cardRoot / "save_backups" / ("ds_trade_" + plan.stamp);
  n.dsAfter = Hash(plan.dsAfter);
  n.xdBefore = Hash(plan.xdBefore);
  n.xdAfter = Hash(plan.xdAfter);
  n.who = plan.who;
  bool noted = false, named = false, xdTemp = false, dsTemp = false;
  const auto back = [&](const char* why) {
    error = why;
    if (dsTemp) fs::remove(n.dsTemp, ec);
    if (named && same(n.dsNew, plan.dsAfter)) fs::remove(n.dsNew, ec);
    if (xdTemp) fs::remove(n.xdTemp, ec);
    if (noted) fs::remove(note, ec);
    return false;
  };
  if (n.dsNew.empty() || plan.dsBefore == plan.dsAfter || plan.xdBefore == plan.xdAfter) return back("the trade could not be prepared.");
  if (!same(plan.dsFile, plan.dsBefore)) return back("the DS / 3DS save was changed or can't be read any more. Choose it again.");
  if (!same(plan.xdFile, plan.xdBefore)) return back("the XD save was changed or can't be read any more. Open the DS / 3DS trade again.");
  if (fs::exists(note, ec)) return back("an earlier trade is not finished yet. Open the DS / 3DS trade again.");

  T t = test("note");
  if (t == T::Stop) return false;
  noted = t == T::Go && WriteNew(note, NoteBytes(n));
  if (!noted) {
    if (t == T::Go) fs::remove(note, ec);
    return back("the folder of the XD save can't be written to (is the disk full?).");
  }

  t = test("xd temp");
  if (t == T::Stop) return false;
  fs::remove(n.xdTemp, ec);
  xdTemp = true;
  if (!WriteNew(n.xdTemp, plan.xdAfter, t == T::Fail)) return back("the new XD save could not be written (is the disk full?).");
  {
    Bytes b;
    if (!ReadWhole(n.xdTemp, b) || b != plan.xdAfter || (plan.xdGood && !plan.xdGood(b))) return back("the new XD save did not pass the program's own check.");
  }

  t = test("backup");
  if (t == T::Stop) return false;
  fs::create_directories(n.backup, ec);
  if (t == T::Fail || ec || !WriteNew(n.backup / plan.xdFile.filename(), plan.xdBefore) || !same(n.backup / plan.xdFile.filename(), plan.xdBefore)) {
    return back("the backup copy of the XD save could not be made.");
  }

  t = test("ds temp");
  if (t == T::Stop) return false;
  if (fs::exists(n.dsTemp, ec)) return back("the new DS / 3DS save could not be written: a file of that name is in the way.");
  dsTemp = true;
  if (!WriteNew(n.dsTemp, plan.dsAfter, t == T::Fail)) {
    return back("the new DS / 3DS save could not be written beside the one you chose. Is the disk full, or is the folder closed for writing? Copy the DS / 3DS save into another folder and choose it there.");
  }
  {
    Bytes b;
    if (!ReadWhole(n.dsTemp, b) || b != plan.dsAfter || (plan.dsGood && !plan.dsGood(b))) return back("the new DS / 3DS save did not pass the program's own check.");
  }

  if (!same(plan.dsFile, plan.dsBefore)) return back("the DS / 3DS save was changed or can't be read any more. Choose it again.");
  if (!same(plan.xdFile, plan.xdBefore)) return back("the XD save was changed or can't be read any more. Open the DS / 3DS trade again.");
  t = test("ds name");
  if (t == T::Stop) return false;
  if (t == T::Fail || !NameNew(n.dsTemp, n.dsNew, plan.dsAfter)) return back("the new DS / 3DS save could not get its name.");
  dsTemp = false;
  named = true;
  if (!same(n.dsNew, plan.dsAfter)) return back("the new DS / 3DS save did not pass the program's own check.");

  t = test("xd name");
  if (t == T::Stop) return false;
  std::error_code why;
  if (t == T::Fail || !engine::files::Replace(n.xdTemp, plan.xdFile, why)) return back("the XD save could not be replaced.");
  done.dsFile = n.dsNew;
  done.backup = n.backup;
  if (test("done") == T::Stop) return false;
  fs::remove(note, ec);
  return true;
}

Resolved Resolve(const fs::path& cardRoot, const fs::path& xdFile) {
  Resolved r;
  const fs::path file = NotePath(cardRoot);
  std::error_code ec;
  if (!fs::exists(file, ec)) return r;
  Note n;
  if (!ReadNote(file, n)) {
    fs::remove(file, ec);
    return r;
  }
  r.dsFile = n.dsNew;
  r.backup = n.backup;
  r.who = n.who;
  Bytes xd, ds;
  const bool haveXd = ReadWhole(xdFile, xd), haveDs = ReadWhole(n.dsNew, ds);
  const bool replaced = haveXd && Hash(xd) == n.xdAfter;
  const bool waiting = !replaced && (fs::exists(n.xdTemp, ec) || !fs::exists(n.backup, ec) || (haveXd && Hash(xd) == n.xdBefore));
  if (!waiting) {
    r.left = Left::Finished;
  } else if (!haveDs) {
    r.left = Left::TakenBack;
  } else if (Hash(ds) == n.dsAfter) {
    fs::remove(n.dsNew, ec);
    if (fs::exists(n.dsNew, ec)) {
      r.left = Left::Unclear;
      return r;
    }
    r.left = Left::TakenBack;
  } else {
    r.left = Left::Unclear;
  }
  if (n.dsTemp.extension() == ".part") fs::remove(n.dsTemp, ec);
  if (n.xdTemp.extension() == ".tmp") fs::remove(n.xdTemp, ec);
  fs::remove(file, ec);
  return r;
}

}
