#include "launcher_modtools.h"

#include <i18n.h>

#include <algorithm>
#include <chrono>
#include <cstdarg>
#include <cstdio>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace launcher::modtools {

namespace em = engine::mods;
namespace mc = engine::modcheck;
namespace fs = std::filesystem;
using engine::i18n::Tr;

namespace {

std::string Fmt(const char* fmt, ...) {
  char buf[2048];
  va_list args;
  va_start(args, fmt);
  std::vsnprintf(buf, sizeof buf, fmt, args);
  va_end(args);
  return buf;
}

std::string Lower(std::string s) {
  for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return s;
}

std::string Mega(uint64_t bytes) {
  char text[32];
  if (bytes < 1000000) std::snprintf(text, sizeof text, "%.0f KB", static_cast<double>(bytes) / 1e3);
  else std::snprintf(text, sizeof text, "%.1f MB", static_cast<double>(bytes) / 1e6);
  return text;
}

std::string WhereText(const mc::Finding& f) {
  std::string w = f.file.empty() ? std::string(Tr("the mod")) : f.file;
  if (f.line > 0) w += Fmt(Tr(" line %d"), f.line);
  return w + ": " + f.text;
}

int sFindingRow = 0;

bool FindingRow(const std::string& text, ImVec4 color, float width, bool selected = false) {
  ImGui::PushID(sFindingRow++);
  const ImVec2 size = ImGui::CalcTextSize(text.c_str(), nullptr, false, width);
  const ImVec2 at = ImGui::GetCursorScreenPos();
  const bool activated = ImGui::Selectable("##finding", selected, 0, ImVec2(0, size.y));
  ImGui::GetWindowDrawList()->AddText(ImGui::GetFont(), ImGui::GetFontSize(), at, ImGui::ColorConvertFloat4ToU32(color), text.c_str(),
                                      nullptr, width);
  ImGui::PopID();
  return activated;
}

fs::path RoomFindingFolder(const fs::path& root, const mc::Finding& f) {
  if (f.code.rfind("room-", 0) != 0 || f.file.empty()) return {};
  std::error_code ec;
  const fs::path project = fs::canonical(root, ec);
  if (ec) return {};
  const fs::path folder = fs::weakly_canonical((project / fs::path(f.file)).parent_path(), ec);
  if (ec) return {};
  const fs::path relative = folder.lexically_relative(project);
  if (relative.empty() || *relative.begin() == "..") return {};
  return fs::is_directory(folder, ec) ? folder : project;
}

bool PlainEntry(const fs::path& path, fs::file_type type) {
  std::error_code ec;
  if (fs::symlink_status(path, ec).type() != type || ec) return false;
#ifdef _WIN32
  const DWORD attributes = GetFileAttributesW(path.c_str());
  if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_REPARSE_POINT)) return false;
#endif
  return true;
}

bool MissingEntry(const fs::path& path) {
  std::error_code ec;
  return fs::symlink_status(path, ec).type() == fs::file_type::not_found &&
      (!ec || ec == std::errc::no_such_file_or_directory);
}

bool ImportPath(const fs::path& path) {
  if (path.empty() || path.has_root_path()) return false;
  std::vector<fs::path> parts;
  for (const auto& part : path) {
    if (part.empty() || part == "." || part == ".." || !mc::UnsafeNameReason(part.string()).empty()) return false;
    parts.push_back(part);
  }
  if (parts.size() != 4 || parts[0] != "rooms" || parts[2] != "parts") return false;
  const auto ext = Lower(parts.back().extension().string());
  return ext == ".png" || ext == ".glb";
}

bool PlainDirectories(fs::path base, const fs::path& relative, bool create = false) {
  if (!PlainEntry(base, fs::file_type::directory)) return false;
  for (const auto& part : relative) {
    base /= part;
    if (create && MissingEntry(base)) {
      std::error_code ec;
      fs::create_directory(base, ec);
      if (ec) return false;
    }
    if (!PlainEntry(base, fs::file_type::directory)) return false;
  }
  return true;
}

struct ImportRoots {
  fs::path project, parent, backup;
};

ImportRoots CleanupRoots(const fs::path& modsFolder, const fs::path& folder, const std::string& id) {
  if (modsFolder.empty() || id.empty() ||
      id.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-") != std::string::npos) return {};
  std::error_code ec;
  const auto mods = fs::absolute(modsFolder, ec).lexically_normal();
  if (ec || Lower(mods.filename().string()) == "room_cleanup_backups" || !PlainEntry(mods, fs::file_type::directory)) return {};
  const auto project = fs::absolute(folder, ec).lexically_normal();
  if (ec || project.parent_path() != mods || !PlainEntry(project, fs::file_type::directory)) return {};
  const auto parent = fs::canonical(mods.parent_path(), ec);
  if (ec) return {};
  return {parent / mods.filename() / project.filename(), parent, fs::path("room_cleanup_backups") / mods.filename() / project.filename() / id};
}

std::error_code MoveImport(const fs::path& from, const fs::path& to) {
#ifdef _WIN32
  if (MoveFileW(from.c_str(), to.c_str())) return {};
  return {static_cast<int>(GetLastError()), std::system_category()};
#else
  std::error_code ec;
  fs::create_hard_link(from, to, ec);
  if (!ec && !fs::remove(from, ec) && !ec) ec = std::make_error_code(std::errc::no_such_file_or_directory);
  return ec;
#endif
}

}

Tools::~Tools() {
  if (thread_.joinable()) thread_.join();
}

void Tools::Init(const Host& host) { host_ = host; }

const em::ModFolder* Tools::Find(const std::string& id) const {
  if (host_.found == nullptr) return nullptr;
  for (const em::ModFolder& m : *host_.found) {
    if (Lower(m.manifest.id) == Lower(id)) return &m;
  }
  return nullptr;
}

std::string Tools::Verdict(const mc::Report& report) {
  const size_t problems = report.Count(mc::Severity::Problem), warnings = report.Count(mc::Severity::Warning),
               notes = report.Count(mc::Severity::Note);
  if (problems == 0 && warnings == 0) {
    return notes == 0 ? std::string(Tr("Nothing wrong found."))
                      : Fmt(Tr("Nothing wrong found (notes to read: %d)."), static_cast<int>(notes));
  }
  if (problems == 0) return Fmt(Tr("No problems, but there are warnings to read: %d."), static_cast<int>(warnings));
  return Fmt(Tr("Problems: %d, warnings: %d. The mod may not work, or may not be safe, as it is."), static_cast<int>(problems),
             static_cast<int>(warnings));
}

std::string Tools::DeepNote(const mc::Report& report, bool discGiven, const std::string& discWhy) {
  if (report.deepDone) {
    size_t found = 0;
    for (const mc::Finding& f : report.findings) found += f.code == "game-loader";
    return found == 0 ? std::string(Tr("Checked against your disc: the game's own loader read the mod and found nothing wrong (table and field names, number ranges)."))
                      : Fmt(Tr("Checked against your disc: the game's own loader read the mod and said %d things (below)."), static_cast<int>(found));
  }
  if (!discGiven) return Tr("Not checked against a disc: choose your disc on the Disc page and check again to test table and field names and number ranges.");
  return Fmt(Tr("The disc could not be used for the deeper check (%s). The other checks ran."), discWhy.c_str());
}

void Tools::StartCheck(const std::string& id) {
  const em::ModFolder* mod = Find(id);
  if (mod == nullptr || busy_.load()) return;
  Job job;
  job.kind = Kind::Check;
  job.id = mod->manifest.id;
  job.name = mod->manifest.name.empty() ? mod->manifest.id : mod->manifest.name;
  job.version = mod->manifest.version;
  job.folder = mod->folder;
  Start(job);
}

void Tools::BeforeOn(const std::string& id) {
  const em::ModFolder* mod = Find(id);
  if (mod == nullptr || mod->texturePack || busy_.load()) {
    if (host_.turnOn) host_.turnOn(id);
    return;
  }
  if (cleanIds_.count(mod->manifest.id + "|" + mod->manifest.version)) {
    if (host_.turnOn) host_.turnOn(id);
    return;
  }
  Job job;
  job.kind = Kind::BeforeOn;
  job.id = mod->manifest.id;
  job.name = mod->manifest.name.empty() ? mod->manifest.id : mod->manifest.name;
  job.version = mod->manifest.version;
  job.folder = mod->folder;
  Start(job);
}

void Tools::StartPack(const std::string& id) {
  const em::ModFolder* mod = Find(id);
  if (mod == nullptr || busy_.load() || !host_.chooseZip) return;
  std::string name = mod->manifest.id + (mod->manifest.version.empty() ? "" : "-" + mod->manifest.version) + ".zip";
  const std::string modId = mod->manifest.id;
  host_.chooseZip(name, [this, modId](const std::string& path) { PackTo(modId, path); });
}

void Tools::PackTo(const std::string& id, const std::string& zipPath) {
  const em::ModFolder* mod = Find(id);
  if (mod == nullptr || zipPath.empty() || busy_.load()) return;
  Job job;
  job.kind = Kind::Pack;
  job.id = mod->manifest.id;
  job.name = mod->manifest.name.empty() ? mod->manifest.id : mod->manifest.name;
  job.version = mod->manifest.version;
  job.folder = mod->folder;
  job.zipPath = zipPath;
  Start(job);
}

void Tools::Start(const Job& job) {
  if (thread_.joinable()) thread_.join();
  busy_ = true;
  const char* action = "check ";
  if (job.kind == Kind::Pack) action = "pack ";
  if (job.kind == Kind::BeforeOn) action = "check before switching on ";
  if (job.kind == Kind::BackupImports) action = "back up imports for ";
  if (job.kind == Kind::RestoreImports) action = "restore imports for ";
  Log(std::string(action) + job.id);
  thread_ = std::thread([this, job] { Run(job); });
}

void Tools::Run(Job job) {
  Result result;
  result.job = job;
  mc::Options options;
  options.folder = job.folder;
  options.rules = host_.rules;
  options.modsFolder = host_.modsFolder;
  if (job.kind == Kind::BackupImports || job.kind == Kind::RestoreImports) RunImportAction(result, options);
  em::LoadOptions load;
  bool opened = false;
  const std::string disc = host_.discPath ? host_.discPath() : std::string();
  result.discGiven = !disc.empty();
  if (result.discGiven) {
    if (!host_.openDisc) {
      result.discWhy = Tr("this game has no deeper check");
    } else {
      for (int i = 0; i < 100 && host_.discBusy && host_.discBusy(); i++) std::this_thread::sleep_for(std::chrono::milliseconds(100));
      std::string error;
      if (host_.discBusy && host_.discBusy()) {
        result.discWhy = Tr("the launcher is still reading the disc; try again in a moment");
      } else if (host_.openDisc(disc, load, error)) {
        opened = true;
        options.deep = &load;
      } else {
        result.discWhy = error;
      }
    }
  }
  if (job.kind == Kind::Pack) {
    std::error_code ec;
    mc::PackOptions pack;
    pack.check = options;
    pack.outDir = (host_.scratchFolder.empty() ? fs::temp_directory_path(ec) : host_.scratchFolder) / ("pack_" + job.id);
    fs::remove_all(pack.outDir, ec);
    fs::create_directories(pack.outDir, ec);
    if (opened) pack.disc = &load.disc;
    result.pack = mc::PackMod(pack);
    result.report = result.pack.report;
    if (result.pack.ok) {
      const fs::path target = fs::path(job.zipPath);
      fs::create_directories(target.parent_path(), ec);
      fs::copy_file(result.pack.zip, target, fs::copy_options::overwrite_existing, ec);
      if (ec) {
        result.copyError = ec.message();
      } else {
        result.packed = true;
        result.finalZip = target;
        if (!result.pack.updateFile.empty()) {
          std::error_code ec2;
          fs::copy_file(result.pack.updateFile, target.parent_path() / result.pack.updateFile.filename(),
                        fs::copy_options::overwrite_existing, ec2);
        }
      }
    }
    fs::remove_all(pack.outDir, ec);
  } else {
    result.report = job.kind == Kind::BeforeOn ? mc::CheckBeforeOn(options) : mc::CheckMod(options);
  }
  if (opened && host_.closeDisc) host_.closeDisc();
  if (job.kind != Kind::BeforeOn) ReadImportChoices(result);
  {
    std::lock_guard<std::mutex> lock(mutex_);
    result_ = std::move(result);
  }
  serial_++;
  busy_ = false;
}

std::optional<Tools::ImportStamp> Tools::StampImport(const fs::path& file) {
  if (!PlainEntry(file, fs::file_type::regular)) return std::nullopt;
  std::error_code ec;
  const auto size = fs::file_size(file, ec);
  if (ec) return std::nullopt;
  const auto modified = fs::last_write_time(file, ec);
  if (ec) return std::nullopt;
  return ImportStamp{size, modified};
}

void Tools::ReadImportChoices(Result& result) const {
  const auto roots = CleanupRoots(host_.modsFolder, result.job.folder, result.job.id);
  if (roots.project.empty() || !result.report.manifestOk || result.report.manifest.id != result.job.id) return;
  if (result.report.Count(mc::Severity::Problem) == 0) {
    for (const auto& finding : result.report.findings) {
      if (finding.code != "room-part-cleanup") continue;
      const fs::path relative(finding.file);
      if (!ImportPath(relative) || !PlainDirectories(roots.project, relative.parent_path())) continue;
      if (const auto stamp = StampImport(roots.project / relative)) result.movable.emplace(finding.file, *stamp);
    }
  }
  if (!PlainDirectories(roots.parent, roots.backup)) return;
  const auto backup = roots.parent / roots.backup;
  std::error_code ec;
  for (fs::recursive_directory_iterator it(backup, ec), end; !ec && it != end; it.increment(ec)) {
    if (it.depth() >= 3 || !PlainEntry(it->path(), fs::file_type::directory)) it.disable_recursion_pending();
    const auto relative = it->path().lexically_relative(backup);
    if (!ImportPath(relative)) continue;
    if (const auto stamp = StampImport(it->path())) result.backedUp.emplace(relative.generic_string(), *stamp);
  }
}

void Tools::RunImportAction(Result& result, const mc::Options& options) {
  const bool restore = result.job.kind == Kind::RestoreImports;
  result.report = mc::CheckMod(options);
  ReadImportChoices(result);
  const auto roots = CleanupRoots(host_.modsFolder, result.job.folder, result.job.id);
  const auto& available = restore ? result.backedUp : result.movable;
  const auto backup = roots.parent / roots.backup;
  const auto& from = restore ? backup : roots.project;
  const auto& to = restore ? roots.project : backup;
  const auto sourceReady = [&](const fs::path& path) {
    return restore ? PlainDirectories(roots.parent, roots.backup / path.parent_path())
                   : PlainDirectories(roots.project, path.parent_path());
  };
  const auto destinationReady = [&](const fs::path& path, bool create) {
    return restore ? PlainDirectories(roots.project, path.parent_path(), create)
                   : PlainDirectories(roots.parent, roots.backup / path.parent_path(), create);
  };
  for (const auto& [path, stamp] : result.job.imports) {
    const auto current = available.find(path);
    if (current == available.end() || current->second != stamp ||
        !sourceReady(path) || !destinationReady(path, true) || !MissingEntry(to / path)) {
      result.cleanupMessages.push_back(Fmt(Tr("No files moved. The import changed, is in use, or its destination is unavailable: %s"), path.c_str()));
      result.movable.clear();
      result.backedUp.clear();
      return;
    }
  }
  for (const auto& [path, stamp] : result.job.imports) {
    if (!sourceReady(path) || !destinationReady(path, false) || StampImport(from / path) != stamp || !MissingEntry(to / path)) {
      result.cleanupMessages.push_back(Fmt(Tr("Stopped because the import or destination changed: %s"), path.c_str()));
      break;
    }
    const auto error = MoveImport(from / path, to / path);
    if (error) {
      result.cleanupMessages.push_back(Fmt(Tr("Stopped at %s: %s"), path.c_str(), error.message().c_str()));
      break;
    }
    result.cleanupMessages.push_back(Fmt(restore ? Tr("Restored: %s") : Tr("Moved to backup: %s"), path.c_str()));
  }
  result.movable.clear();
  result.backedUp.clear();
}

bool Tools::QueueImportAction(bool restore) {
  if (busy_.load()) return false;
  const auto& selection = restore ? selectedBackups_ : selectedImports_;
  if (selection.empty()) return false;
  Job job;
  {
    std::lock_guard<std::mutex> lock(mutex_);
    job = result_.job;
    job.imports.clear();
    const auto& available = restore ? result_.backedUp : result_.movable;
    for (const auto& path : selection) {
      const auto file = available.find(path);
      if (file == available.end()) return false;
      job.imports.insert(*file);
    }
  }
  job.kind = restore ? Kind::RestoreImports : Kind::BackupImports;
  Start(job);
  return true;
}

void Tools::Poll() {
  if (serial_.load() == seen_) return;
  seen_ = serial_.load();
  std::lock_guard<std::mutex> lock(mutex_);
  const Result& r = result_;
  selectedImports_.clear();
  selectedBackups_.clear();
  Log("done: " + r.job.id + ": " + Verdict(r.report) + (r.job.kind == Kind::Pack ? (r.packed ? " packed" : " not packed") : ""));
  for (const auto& message : r.cleanupMessages) Log(message);
  if (r.job.kind == Kind::BeforeOn) {
    const bool readable = r.report.Count(mc::Severity::Problem) + r.report.Count(mc::Severity::Warning) > 0 || r.report.Count(mc::Severity::Note, mc::Category::Safety) > 0;
    if (!readable) {
      cleanIds_.insert(r.job.id + "|" + r.job.version);
      if (host_.say) host_.say(Fmt(Tr("Checked \"%s\" before switching it on: nothing wrong found."), r.job.name.c_str()));
      if (host_.turnOn) host_.turnOn(r.job.id);
      return;
    }
  }
  openWindow_ = true;
}

Tools::Last Tools::LastResult() const {
  std::lock_guard<std::mutex> lock(mutex_);
  Last last;
  last.id = result_.job.id;
  last.verdict = Verdict(result_.report);
  last.problems = result_.report.Count(mc::Severity::Problem) > 0;
  last.packed = result_.packed;
  last.zip = result_.finalZip;
  return last;
}

bool Tools::WaitPending() const { return busy_.load() || openWindow_ || serial_.load() != seen_; }

void Tools::DoStep(const std::string& verb, const std::string& arg, bool& ok) {
  if (verb == "modcheck") {
    if (Lower(arg) == "close") answer_ = 2;
    else StartCheck(arg);
  } else if (verb == "modpack") {
    const size_t eq = arg.find('=');
    if (eq == std::string::npos) ok = false;
    else PackTo(arg.substr(0, eq), arg.substr(eq + 1));
  } else if (verb == "modon") {
    BeforeOn(arg);
  } else if (verb == "modtools") {
    const std::string what = Lower(arg);
    if (what == "on") answer_ = 1;
    else if (what == "close" || what == "keep") answer_ = 2;
    else if (what == "move-imports") ok = QueueImportAction(false);
    else if (what == "restore-imports") ok = QueueImportAction(true);
    else if (what.starts_with("select-import=") || what.starts_with("select-backup=")) {
      const bool restore = what.starts_with("select-backup=");
      const auto path = arg.substr(arg.find('=') + 1);
      std::lock_guard<std::mutex> lock(mutex_);
      const auto& available = restore ? result_.backedUp : result_.movable;
      ok = !busy_.load() && available.contains(path);
      if (ok) (restore ? selectedBackups_ : selectedImports_).insert(path);
    }
    else ok = false;
  } else {
    ok = false;
  }
}

void Tools::DrawImportChoices(const Result& result, const launcher::modupd::Ui& ui) {
  std::map<std::string, std::vector<std::string>> imports;
  for (const auto& finding : result.report.findings) {
    if (finding.code == "room-part-unused" || finding.code == "room-part-duplicate") imports[finding.file].push_back(finding.text);
  }
  for (const auto& [path, stamp] : result.movable) imports.try_emplace(path);
  if (imports.empty() && result.backedUp.empty() && result.cleanupMessages.empty()) return;
  for (const auto& message : result.cleanupMessages) ImGui::TextWrapped("%s", message.c_str());
  if (!ImGui::CollapsingHeader(Tr("Review unused and duplicate imports"),ImGuiTreeNodeFlags_DefaultOpen)) return;
  ImGui::TextWrapped("%s", Tr("Select imports to move to a backup outside the mods directory. Restore backed-up imports here."));
  ImGui::BeginDisabled(Busy());
  const auto toggle = [](const std::string& path, std::set<std::string>& selected, bool enabled) {
    ImGui::PushID(path.c_str());
    ImGui::BeginDisabled(!enabled);
    bool checked = selected.contains(path);
    if (ImGui::Checkbox("##picked", &checked)) {
      if (checked) selected.insert(path);
      else selected.erase(path);
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::TextWrapped("%s", path.c_str());
    ImGui::PopID();
  };
  if (ImGui::BeginChild("##cleanup", ImVec2(0, 170 * ui.scale), ImGuiChildFlags_Borders | ImGuiChildFlags_NavFlattened)) {
    if (!imports.empty()) ui.heading(Tr("Project imports"));
    for (const auto& [path, reasons] : imports) {
      const bool movable = result.movable.contains(path) && !result.backedUp.contains(path);
      toggle(path, selectedImports_, movable);
      for (const auto& reason : reasons) ui.dimText(reason);
      if (!movable) ui.dimText(Tr("Unavailable for cleanup"));
    }
    if (!result.backedUp.empty()) {
      ImGui::PushID("backups");
      ui.heading(Tr("Backed-up imports"));
      for (const auto& [path, stamp] : result.backedUp) toggle(path, selectedBackups_, true);
      ImGui::PopID();
    }
  }
  ImGui::EndChild();
  ImGui::BeginDisabled(selectedImports_.empty());
  if (ImGui::Button(Tr("Move selected to backup"))) QueueImportAction(false);
  ImGui::EndDisabled();
  ImGui::SameLine();
  ImGui::BeginDisabled(selectedBackups_.empty());
  if (ImGui::Button(Tr("Restore selected"))) QueueImportAction(true);
  ImGui::EndDisabled();
  ImGui::EndDisabled();
}

void Tools::Draw(const launcher::modupd::Ui& ui) {
  if (openWindow_) {
    ImGui::OpenPopup("###modtool");
    openWindow_ = false;
    windowOpen_ = true;
    selectedRoomFolder_.clear();
  }
  if (!windowOpen_) return;
  Result r;
  {
    std::lock_guard<std::mutex> lock(mutex_);
    r = result_;
  }
  const float wrap = 640 * ui.scale;
  const std::string title = (r.job.kind == Kind::Pack ? Fmt(Tr("Pack: %s"), r.job.name.c_str()) : Fmt(Tr("Check: %s"), r.job.name.c_str())) + "###modtool";
  ImGui::SetNextWindowSizeConstraints(ImVec2(wrap + 40 * ui.scale, 0), ImVec2(wrap + 40 * ui.scale, 900 * ui.scale));
  if (!ImGui::BeginPopupModal(title.c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
    windowOpen_ = false;
    return;
  }
  const bool closeScript = ui.closeNow ? ui.closeNow() : false;
  const mc::Report& report = r.report;
  if(selectedRoomFolder_.empty()) {
    for(const auto& finding:report.findings) if(finding.severity==mc::Severity::Problem) {
      selectedRoomFolder_=RoomFindingFolder(r.job.folder,finding);
      if(!selectedRoomFolder_.empty()) break;
    }
  }
  const bool problems = report.Count(mc::Severity::Problem) > 0;
  const bool isOn = r.job.kind == Kind::BeforeOn;
  bool closeIt = false, switchOn = false;

  ImGui::PushTextWrapPos(wrap);
  {
    const std::string tag = report.manifestOk ? em::GameTag(report.manifest) : std::string();
    std::string head = r.job.name + (r.job.version.empty() ? "" : " " + r.job.version) + (tag.empty() ? "" : "  [" + tag + "]");
    ui.heading(head.c_str());
  }
  if (r.job.kind == Kind::Pack) {
    if (r.packed) {
      ImGui::PushStyleColor(ImGuiCol_Text, ui.good);
      ImGui::TextWrapped("%s", Fmt(Tr("Packed. The zip is at %s (%s)."), r.finalZip.string().c_str(), Mega(r.pack.size).c_str()).c_str());
      ImGui::PopStyleColor();
      ui.dimText(Fmt(Tr("SHA-256: %s. %d files in it, %d left out as junk."), r.pack.sha256.c_str(), static_cast<int>(r.pack.included.size()),
                     static_cast<int>(r.pack.leftOut.size())));
      if (!r.pack.updateFile.empty()) ui.dimText(Fmt(Tr("The update file %s was written next to the zip."), r.pack.updateFile.filename().string().c_str()));
      ui.dimText(Tr("To sign an update file with your own key, use xd_mod_pack on the command line (see the sharing guide)."));
    } else {
      ImGui::PushStyleColor(ImGuiCol_Text, ui.bad);
      ImGui::TextWrapped("%s", r.copyError.empty() ? Tr("Nothing was packed. The mod has to be fixed first:")
                                                   : Fmt(Tr("The zip was made but could not be saved there (%s)."), r.copyError.c_str()).c_str());
      ImGui::PopStyleColor();
      if (!r.pack.error.empty()) ImGui::TextWrapped("%s", r.pack.error.c_str());
    }
    if (!r.pack.refused.empty()) {
      ui.heading(Tr("Left out of the zip, because it is the game's own data or yours"));
      for (const mc::Refusal& f : r.pack.refused) ImGui::TextWrapped("%s: %s", f.path.c_str(), f.reason.c_str());
    }
    for (const std::string& m : r.pack.messages) ui.dimText(m);
  } else {
    ImGui::PushStyleColor(ImGuiCol_Text, problems ? ui.bad : report.Count(mc::Severity::Warning) > 0 ? ui.warn : ui.good);
    ImGui::TextWrapped("%s", Verdict(report).c_str());
    ImGui::PopStyleColor();
  }
  ui.dimText(DeepNote(report, r.discGiven, r.discWhy));
  ImGui::PopTextWrapPos();

  if (!report.support.empty()) ui.dimText(Fmt(Tr("Works with: %s"), em::SupportText(report.support, false).c_str()));
  if (!isOn) DrawImportChoices(r, ui);

  const auto section = [&](mc::Category cat, mc::Severity sev, const char* heading, ImVec4 color) {
    std::vector<const mc::Finding*> list;
    for (const mc::Finding& f : report.findings) {
      if (f.category == cat && f.severity == sev && f.code != "room-part-cleanup") list.push_back(&f);
    }
    if (list.empty()) return;
    ui.heading(heading);
    std::stable_sort(list.begin(), list.end(), [](const mc::Finding* a, const mc::Finding* b) { return a->file < b->file; });
    for (const mc::Finding* f : list) {
      if (FindingRow(WhereText(*f), color, ImGui::GetContentRegionAvail().x - 6 * ui.scale))
        selectedRoomFolder_ = RoomFindingFolder(r.job.folder, *f);
    }
  };
  const bool anything = !report.findings.empty() || !report.permissions.empty();
  const bool cleanup=!r.movable.empty() || !r.backedUp.empty() || !r.cleanupMessages.empty();
  const float reportHeight=cleanup?std::clamp(ImGui::GetMainViewport()->WorkSize.y-555*ui.scale,100*ui.scale,245*ui.scale):360*ui.scale;
  if (anything && ImGui::BeginChild("##findings", ImVec2(wrap, std::min(reportHeight, 40 * ui.scale + 26 * ui.scale * (report.findings.size() + report.permissions.size() + 4))),
                                    ImGuiChildFlags_Borders | ImGuiChildFlags_NavFlattened)) {
    sFindingRow = 0;
    section(mc::Category::Safety, mc::Severity::Problem, Tr("Safety problems"), ui.bad);
    section(mc::Category::Safety, mc::Severity::Warning, Tr("Safety warnings"), ui.warn);
    section(mc::Category::Safety, mc::Severity::Note, Tr("Safety notes"), ui.dim);
    section(mc::Category::Mod, mc::Severity::Problem, Tr("Problems"), ui.bad);
    section(mc::Category::Mod, mc::Severity::Warning, Tr("Warnings"), ui.warn);
    section(mc::Category::Mod, mc::Severity::Note, Tr("Notes"), ui.dim);
    if (!report.permissions.empty()) {
      ui.heading(Tr("What this mod can do"));
      for (const mc::Permission& p : report.permissions) FindingRow("- " + p.text, ui.dim, ImGui::GetContentRegionAvail().x - 6 * ui.scale);
    }
  }
  if (anything) ImGui::EndChild();
  else ui.dimText(Tr("No findings at all."));
  if (report.findings.empty() && report.Count(mc::Severity::Problem, mc::Category::Safety) == 0 && r.job.kind != Kind::Pack) {
    ui.dimText(Tr("This lowers the risk; it cannot prove a mod is harmless. Only use mods from people you trust."));
  }
  ImGui::Spacing();
  if (isOn) {
    if (problems) {
      if (ui.primary(Tr("Keep it off"))) closeIt = true;
      ImGui::SetItemDefaultFocus();
      ImGui::SameLine();
      if (ImGui::Button(Tr("Switch it on anyway"))) switchOn = true;
    } else {
      if (ui.primary(Tr("Switch it on"))) switchOn = true;
      ImGui::SetItemDefaultFocus();
      ImGui::SameLine();
      if (ImGui::Button(Tr("Keep it off"))) closeIt = true;
    }
  } else {
    if (ui.primary(Tr("Close"))) closeIt = true;
    ImGui::SetItemDefaultFocus();
  }
  ImGui::SameLine();
  if (ImGui::Button(Tr("Copy the report"))) {
    std::string text = report.Format();
    if (r.job.kind == Kind::Pack) text += "\n" + r.pack.Format();
    ImGui::SetClipboardText(text.c_str());
  }
  if (!selectedRoomFolder_.empty() && host_.openFolder) {
    ImGui::SameLine();
    if (ImGui::Button(Tr("Show finding folder"))) host_.openFolder(selectedRoomFolder_);
  }
  if (r.job.kind == Kind::Pack && r.packed && host_.openFolder) {
    ImGui::SameLine();
    if (ImGui::Button(Tr("Show the zip"))) host_.openFolder(r.finalZip.parent_path());
  }
  if (ui.back()) closeIt = true;
  if (closeScript || answer_ == 2) closeIt = true;
  if (answer_ == 1 && isOn) switchOn = true;
  if (closeIt || switchOn) {
    answer_ = 0;
    ImGui::CloseCurrentPopup();
    windowOpen_ = false;
    if (isOn && switchOn) {
      if (!problems) cleanIds_.insert(r.job.id + "|" + r.job.version);
      Log("switching on after the check: " + r.job.id);
      if (host_.turnOn) host_.turnOn(r.job.id);
    } else if (isOn) {
      Log("kept off after the check: " + r.job.id);
    }
  }
  ImGui::EndPopup();
}

}
