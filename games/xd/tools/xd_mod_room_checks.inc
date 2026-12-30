namespace {

namespace fs = std::filesystem;
namespace em = engine::mods;
namespace er = engine::rooms;
using JsonValue = em::json::Value;

std::string RoomKey(std::string key) {
  for (char& c : key) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return key;
}

const JsonValue* RoomField(const JsonValue& object, const char* name) {
  const auto it = object.fields.find(name);
  return it == object.fields.end() ? nullptr : &it->second;
}

bool ReadRoomText(const fs::path& file, std::string& text) {
  std::error_code ec;
  if (!fs::is_regular_file(fs::symlink_status(file, ec)) || fs::file_size(file, ec) > 8 * 1024 * 1024 || ec) return false;
  std::ifstream in(file, std::ios::binary);
  if (!in) return false;
  text.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
  return !in.bad();
}

bool LocalRoomFile(const fs::path& root, const fs::path& file) {
  std::error_code ec;
  const auto base = fs::canonical(root, ec);
  const auto relative = file.lexically_relative(root);
  if (ec || relative.empty() || *relative.begin() == "..") return false;
  const auto resolved = fs::canonical(file, ec);
  return !ec && resolved == base / relative;
}

bool ReadRoomJson(const fs::path& file, const std::string& shown, std::string& text, mc::Report& report) {
  return ReadRoomText(file, text) && mc::CheckJsonLimits(shown, text, mc::SafetyLimits(), report);
}

bool LinkIdentifier(const std::string& id) {
  return !id.empty() && id.size() <= 48 && id.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-") == std::string::npos;
}

struct CheckedRecipe {
  std::string file, text;
  er::RoomRecipe recipe;
  bool valid = false, builder = false;
};

bool EntranceInsideCollision(const er::RoomRecipe& recipe, const er::RecipeEntrance& entrance) {
  return std::any_of(recipe.boxes.begin(), recipe.boxes.end(), [&](const er::RecipeBox& box) {
    return std::abs(entrance.x - box.cx) < box.hx && std::abs(entrance.z - box.cz) < box.hz &&
           box.y <= entrance.y && box.y + box.height > entrance.y + 0.25f;
  });
}

void CheckRoomGeometry(const CheckedRecipe& room, mc::Report& report) {
  const auto& shape = room.recipe.shape;
  if (!shape.given) return;
  for (size_t index = 0; index < shape.doors.size(); ++index) {
    const auto& door = shape.doors[index];
    float bestDistance = 1.5f, along = 0, wallLength = 0;
    for (size_t edge = 0; edge < shape.outline.size(); ++edge) {
      const auto& a = shape.outline[edge];
      const auto& b = shape.outline[(edge + 1) % shape.outline.size()];
      const float dx = b[0] - a[0], dz = b[1] - a[1];
      const float length = std::hypot(dx, dz);
      if (length == 0) continue;
      const float position = ((door.at[0] - a[0]) * dx + (door.at[1] - a[1]) * dz) / length;
      const float nearest = std::clamp(position, 0.f, length) / length;
      const float distance = std::hypot(door.at[0] - a[0] - nearest * dx, door.at[1] - a[1] - nearest * dz);
      if (distance >= bestDistance) continue;
      bestDistance = distance;
      along = position;
      wallLength = length;
    }
    const std::string label = "Door " + std::to_string(index + 1);
    if (wallLength == 0) {
      report.Problem("room-door-wall", room.file, 0, label + " is away from the floor outline. Place it on a wall.");
      continue;
    }
    if (along - door.width / 2 < shape.thickness || along + door.width / 2 > wallLength - shape.thickness)
      report.Problem("room-door-clearance", room.file, 0, label + " does not fit on this wall. Move it farther from the corner or reduce its width.");
  }
}

void CheckRoomSource(const fs::path& folder, const std::string& id, const CheckedRecipe& copy, mc::Report& report) {
  const std::string project = folder.filename().string();
  if (!LinkIdentifier(project) || !LinkIdentifier(id)) return;
  const auto record = folder.parent_path().parent_path() / "room_builder_links" / (project + "." + id + ".link");
  std::string recordText;
  if (!LocalRoomFile(folder.parent_path().parent_path(), record) || !ReadRoomText(record, recordText)) return;
  std::istringstream in(recordText);
  std::string source, stamp;
  int door = -1, back = -1;
  if (!(in >> source >> door >> back >> stamp) || !LinkIdentifier(source) || door < 0 || back < -1 || stamp.size() != 40) {
    report.Warn("room-source-record", copy.file, 0, "The local link record for room \"" + id + "\" is unreadable. Relink this room in Room Builder to restore updates.");
    return;
  }
  if (er::RoomSha1(reinterpret_cast<const uint8_t*>(copy.text.data()), copy.text.size()) != stamp) {
    report.Problem("room-source-conflict", copy.file, 0, "The linked copy of \"" + source + "\" was edited outside Room Builder. Restore the generated room recipe or relink the room before packing.");
    return;
  }
  const auto sourcePath = folder.parent_path() / source / "rooms" / source / "room.json";
  std::string sourceText;
  er::RoomRecipe original;
  std::vector<std::string> errors;
  mc::Report limits;
  if (!LocalRoomFile(folder.parent_path(), sourcePath) || !ReadRoomJson(sourcePath, {}, sourceText, limits) ||
      !er::ParseRecipe(sourceText, original, errors)) {
    report.Warn("room-source-missing", copy.file, 0, "The local source room \"" + source + "\" is missing or unreadable. This project can still use its saved copy. Restore the source or relink the room to receive updates.");
    return;
  }

  auto snapshot = copy.recipe;
  if (static_cast<size_t>(door) < snapshot.shape.doors.size() && static_cast<size_t>(door) < original.shape.doors.size() &&
      snapshot.entrances.size() >= original.entrances.size() && snapshot.shape.doors.size() == original.shape.doors.size()) {
    snapshot.name = original.name;
    snapshot.entrances.resize(original.entrances.size());
    for(size_t i=0;i<snapshot.shape.doors.size();++i) {
      auto& exit=snapshot.shape.doors[i];
      if(exit.to==project || exit.to.starts_with(project+"_room_")) {
        exit.to=original.shape.doors[i].to;
        exit.toEntrance=original.shape.doors[i].toEntrance;
      }
    }
    if (er::RecipeToJson(snapshot) == er::RecipeToJson(original)) return;
  }
  report.Warn("room-source-stale", copy.file, 0, "The project uses an older copy of \"" + source + "\". Open the source in Room Builder and save it again, or relink this room to bring in the latest version.");
}

void CheckRoomLayout(const mc::GameRules::Context& context, mc::Report& report, const std::string& target) {
  const fs::path& folder = context.folder;
  std::map<std::string, std::pair<std::string, std::string>> floors;
  std::set<std::string> builderFloors;
  const auto project = RoomKey(context.manifest.id);
  const bool builderManifest = context.manifest.id == context.manifest.name && context.manifest.version == "1.0" &&
      context.manifest.author.empty() && context.manifest.description.empty() &&
      context.manifest.games == std::vector<std::string>{"GXXE01"};
  const auto projectKey = [&](const std::string& key) { return key == project || key.rfind(project + "_room_", 0) == 0; };
  for (const auto& f : em::LayoutFiles(folder, target, "data", true)) {
    if (RoomKey(f.path.extension().string()) != ".json") continue;
    std::string text;
    mc::Report limits;
    if (!LocalRoomFile(folder, f.path) || !ReadRoomJson(f.path, f.rel, text, limits)) continue;
    JsonValue doc;
    em::json::Reader reader(text);
    if (!reader.Document(doc)) continue;
    const auto* add = RoomField(doc, "add");
    if (add == nullptr) continue;
    const std::string file = f.path.lexically_relative(folder).generic_string();
    for (const char* table : {"floors", "floordata"}) {
      const auto* rows = RoomField(*add, table);
      if (rows == nullptr) continue;
      for (const auto& [id, row] : rows->fields) {
        const auto key = RoomKey(id);
        const auto* copy = RoomField(row, "copy");
        if (!floors.emplace(key, std::make_pair(id, copy == nullptr ? std::string() : copy->text)).second) {
          report.Problem("room-floor-conflict", file, static_cast<int>(row.line),
                         "More than one floor is named \"" + id + "\". Give each room a unique floor name and update the links that use it.");
        }
        if (f.rel == "story_rooms.json" && copy != nullptr && copy->text == "M3_houseA_1F" && projectKey(key))
          builderFloors.insert(key);
      }
    }
  }

  std::map<std::string, CheckedRecipe> rooms;
  const auto roomFiles = em::LayoutFiles(folder, target, "rooms", true);
  std::set<std::string> roomPaths, usedParts;
  for (const auto& f : roomFiles) {
    if (LocalRoomFile(folder, f.path) && !mc::IsJunkPath(f.rel)) roomPaths.insert(RoomKey(f.rel));
  }
  for (const auto& f : roomFiles) {
    const fs::path relative(f.rel);
    if (RoomKey(relative.filename().string()) != "room.json" || relative.parent_path().has_parent_path()) continue;
    const std::string name = relative.parent_path().string();
    const std::string key = RoomKey(name);
    auto& room = rooms[key];
    room.file = f.path.lexically_relative(folder).generic_string();
    std::vector<std::string> errors;
    if (!LocalRoomFile(folder, f.path) || !ReadRoomJson(f.path, room.file, room.text, report)) {
      report.Problem("room-recipe-unreadable", room.file, 0, "This room recipe could not be read. Restore it from the Room Builder project.");
      continue;
    }
    room.valid = er::ParseRecipe(room.text, room.recipe, errors);
    for (const auto& error : errors)
      report.Problem("room-recipe-invalid", room.file, 0, error);
    if (!room.valid) continue;
    CheckRoomGeometry(room, report);
    room.builder = builderFloors.contains(key) ||
        (builderManifest && projectKey(key) && room.recipe.base == "M3_houseA_1F");
    if (room.builder && !floors.contains(key))
      report.Problem("room-floor-missing", room.file, 0, "Room \"" + name + "\" has no project floor declaration. Restore its entry in data/story_rooms.json.");
    if (room.builder && RoomKey(room.recipe.name) != key)
      report.Problem("room-name-conflict", room.file, 0, "The recipe name does not match room \"" + name + "\". Restore the room's name or open and save the project in Room Builder.");

    const auto checkPart = [&](const std::string& part) {
      if (part.empty()) return;
      const auto expected = RoomKey((relative.parent_path() / fs::path(part)).generic_string());
      usedParts.insert(expected);
      if (!roomPaths.contains(expected))
        report.Problem("room-part-missing", room.file, 0, "Room \"" + name + "\" needs \"" + part + "\". Restore the file inside this room's folder or re-import the model in Room Builder.");
    };
    for (const auto& piece : room.recipe.pieces) checkPart(piece.gltf);
    for (const auto* surfaces : {&room.recipe.shape.surfaces, &room.recipe.solids.surfaces}) {
      for (const auto& surface : *surfaces) {
        if (surface.from.starts_with("parts/") && surface.from.ends_with(".png")) checkPart(surface.from);
      }
    }
    checkPart(room.recipe.worldMap.markerModel);
    if (room.builder) CheckRoomSource(folder, name, room, report);
  }

  std::map<std::pair<std::string,std::string>,std::string> first;
  uintmax_t budget = 128u * 1024 * 1024;
  for (const auto& f : roomFiles) {
    const fs::path rel(f.rel);
    const auto room = RoomKey(rel.parent_path().parent_path().generic_string());
    const auto ext = RoomKey(rel.extension().string());
    if ((ext != ".png" && ext != ".glb") || rel.parent_path().filename() != "parts" ||
        !rooms.contains(room) || !rooms.at(room).valid || !rooms.at(room).builder ||
        !roomPaths.contains(RoomKey(f.rel))) continue;
    const auto shown = f.path.lexically_relative(folder).generic_string();
    if (!usedParts.contains(RoomKey(f.rel)))
      report.Note("room-part-unused", shown, 0, "No placement or surface in this room uses this import. Check scripts and backups before removing it.");
    std::error_code ec;
    const auto size = fs::file_size(f.path, ec);
    if (ec || !size || size > 16u * 1024 * 1024 || size > budget) continue;
    budget -= size;
    std::vector<uint8_t> bytes(static_cast<size_t>(size));
    if (!std::ifstream(f.path, std::ios::binary).read(reinterpret_cast<char*>(bytes.data()), size)) continue;
    const auto fingerprint = er::RoomSha1(bytes.data(), bytes.size());
    auto [it, unique] = first.emplace(std::make_pair(room, fingerprint), shown);
    if (!unique)
      report.Note("room-part-duplicate", shown, 0, "This import matches " + it->second + ". Check both references before consolidating them.");
  }

  for (const auto& key : builderFloors) {
    if (!rooms.contains(key))
      report.Problem("room-recipe-missing", "rooms/" + floors.at(key).first + "/room.json", 0,
                     "A project floor has no room recipe. Restore it from the saved project or remove its floor declaration and incoming links.");
  }

  for (const auto& [key, room] : rooms) {
    if (!room.valid) continue;
    const auto& doors = room.recipe.shape.given ? room.recipe.shape.doors : room.recipe.exits;
    for (size_t i = 0; i < doors.size(); ++i) {
      const auto& door = doors[i];
      const std::string destination = RoomKey(door.to);
      if (destination.empty() || destination == "world_map") continue;
      const std::string opening = "Exit " + std::to_string(i + 1) + " to \"" + door.to + "\"";
      if (!floors.contains(destination)) {
        const bool local = projectKey(destination) || rooms.contains(destination);
        if (local && room.builder)
          report.Problem("room-link-target", room.file, 0, opening + " has no project floor. Restore the destination floor or choose a new destination in Room Builder.");
        continue;
      }
      const auto found = rooms.find(destination);
      if (found == rooms.end() || !found->second.valid || !found->second.recipe.entrancesGiven) continue;
      const auto& targetRecipe = found->second.recipe;
      if (static_cast<size_t>(door.toEntrance) >= targetRecipe.entrances.size()) {
        report.Problem("room-link-entrance", room.file, 0, opening + " uses entrance " + std::to_string(door.toEntrance) +
                       ", which is missing. Relink this exit to a valid entrance in Room Builder.");
      } else if (EntranceInsideCollision(targetRecipe, targetRecipe.entrances[door.toEntrance])) {
        report.Warn("room-link-collision", room.file, 0, opening + " arrives inside a collision box at entrance " +
                    std::to_string(door.toEntrance) + ". Move the box or entrance in " + found->second.file + ".");
      }
    }
  }
}

void CheckRoomProject(const mc::GameRules::Context& context, mc::Report& report) {
  std::set<std::string> targets;
  for (const char* target : {"GXXE01", "GXXP01", "GXXJ01"}) {
    if (em::SupportsGame(context.manifest, target)) targets.insert(target);
  }
  for (const auto& target : context.manifest.games) {
    if (em::SameProgram("GXX", target) && target.find('#') != std::string::npos) targets.insert(target);
    if (em::GameCodeMatches(target, "GXXE01#xg")) targets.insert("GXXE01#xg");
  }
  std::map<std::string,size_t> unused;
  std::set<std::tuple<std::string, std::string, int, std::string>> seen;
  for (const auto& target : targets) {
    mc::Report findings;
    CheckRoomLayout(context, findings, target);
    for (auto& finding : findings.findings) {
      if(finding.code=="room-part-unused") ++unused[finding.file];
      if (seen.emplace(finding.code, finding.file, finding.line, finding.text).second)
        report.findings.push_back(std::move(finding));
    }
  }
  if(unused.empty() || report.Count(mc::Severity::Problem) || targets.size()!=1 ||
     !targets.contains("GXXE01") || !LocalRoomFile(context.folder, context.folder/"mod.json")) return;
  std::error_code ec;
  const auto& root=context.folder;
  for(fs::recursive_directory_iterator it(root,ec),end; !ec && it!=end;it.increment(ec)) {
    const auto& path=it->path();
    auto type=it->symlink_status(ec);
    if(ec || !LocalRoomFile(root,path)) return;
    const auto rel=path.lexically_relative(root);
    if(fs::is_directory(type)) {
      if(*rel.begin()!="rooms" && *rel.begin()!="data" && *rel.begin()!="objects") return;
      continue;
    }
    if(!fs::is_regular_file(type)) return;
    if(rel=="mod.json" || rel=="data/story_rooms.json") continue;
    if(rel.parent_path().empty() && rel.filename().string().starts_with("room.json.") && rel.extension()==".bak") {
      std::string backup;
      er::RoomRecipe saved;
      std::vector<std::string> errors;
      if(!ReadRoomText(path,backup) || !er::ParseRecipe(backup,saved,errors)) return;
      const auto references=RoomKey(er::RecipeToJson(saved));
      std::erase_if(unused,[&](const auto& entry){
        return references.find(RoomKey(fs::path(entry.first).filename().string()))!=std::string::npos;
      });
      continue;
    }
    if(rel.parent_path()=="objects" && rel.extension()==".json") {
      std::string content;
      if(!ReadRoomText(path,content) || content!="{\"replace_people\":true,\"people\":[]}\n") return;
      continue;
    }
    if(rel.parent_path().parent_path()=="rooms" && rel.filename()=="room.json") continue;
    if(rel.parent_path().parent_path().parent_path()=="rooms" && rel.parent_path().filename()=="parts" &&
       (rel.extension()==".png" || rel.extension()==".glb")) continue;
    return;
  }
  if(ec) return;
  for(const auto& [path,count]:unused) if(count==targets.size())
    report.Note("room-part-cleanup",path,0,"Unused import available for backup in asset cleanup.");
}

}
