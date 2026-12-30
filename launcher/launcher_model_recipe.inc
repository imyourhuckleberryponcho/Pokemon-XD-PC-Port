static std::string WizardModelScript(const std::string& archive, const std::string& name) {
  if (archive.size() < 10 || archive.size() >= 128 || archive.substr(0,4) != "pkx_" ||
      archive.substr(archive.size()-5) != ".fsys" ||
      archive.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-.") != std::string::npos)
    return {};
  return "-- Mod Tools model: " + name + "\nneed_make_api(6)\nlocal file = \"" + archive +
    "\"\nfor _, entry in ipairs(disc.entries(file)) do\n  if entry.type == 15 then\n"
    "    local base = disc.extract(file, entry.index)\n    out.write(\"models/" + name +
    ".pkx\", model.apply_skin(base, mod.read(\"make/" + name +
    ".skin\")))\n    return\n  end\nend\nfail(\"Missing base model\")\n";
}

static bool WizardSpeciesRecipe(const fs::path& folder) {
  const auto file = folder / "make/model.luau";
  if (!fs::is_regular_file(file) || fs::file_size(file) > 2048) return false;
  std::ifstream in(file, std::ios::binary);
  const std::string source(std::istreambuf_iterator<char>(in), {});
  const auto begin = source.find('"');
  if (begin == std::string::npos) return false;
  const auto end = source.find('"', begin+1);
  return source == WizardModelScript(source.substr(begin+1, end-begin-1), "species");
}

static bool SaveModelRecipe(const fs::path& folder, const fs::path& work, const std::string& archive,
                            const std::string& name, fs::path& backup) {
  const auto recipe = WizardModelScript(archive, name);
  if (recipe.empty()) return false;
  const auto dir = folder / "make";
  const auto script = dir / "model.luau", skin = dir / PathOf(name + ".skin"), manifest = folder / "mod.json";
  std::error_code ec;
  auto read = [](const auto& file) {
    std::ifstream in(file, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), {});
  };
  if (fs::is_symlink(fs::symlink_status(manifest, ec)) || fs::file_size(manifest, ec) > 1024*1024 || ec) return false;
  std::string json = read(manifest);
  engine::mods::json::Value root;
  if (!engine::mods::json::Reader(json).Document(root) || root.fields.empty()) return false;
  const bool update = root.fields.count("make") != 0;
  fs::create_directories(dir, ec);
  if (ec || fs::canonical(dir, ec) != folder / "make" || ec) return false;
  for (const auto& file : {script, skin}) {
    auto status = fs::symlink_status(file, ec);
    if (update ? !fs::is_regular_file(status) : status.type() != fs::file_type::not_found) return false;
  }
  if (update) {
    if (root.fields.at("make").fields["script"].text != "make/model.luau" ||
        fs::file_size(script, ec) != recipe.size() || ec || read(script) != recipe) return false;
  } else {
    json.insert(json.find('{')+1, R"("make":{"label":"Build local model","provides":"Pokemon model","script":"make/model.luau","make_api":6,"needs_game_disc":true,"required":true},)");
  }
  const auto token = std::to_string(SDL_GetPerformanceCounter());
  backup = folder.parent_path() / PathOf(Utf8(folder.filename()) + "-" + name + "-" + token + ".bak");
  const auto stage = dir / PathOf(name + ".tmp-" + token);
  fs::copy_file(work / "preview.skin", stage, ec);
  if (ec) return false;
  fs::copy_file(update ? skin : manifest, backup, ec);
  auto write = [](const auto& path, const std::string& s) {
    std::ofstream out(path, std::ios::binary);
    out << s;
    out.close();
    return bool(out);
  };
  if (!ec && !update) {
    const auto tmp = folder / PathOf("mod.tmp-" + token);
    if (fs::symlink_status(tmp, ec).type() != fs::file_type::not_found) return false;
    ec.clear();
    if (!write(tmp, json) || !write(script, recipe)) return false;
    fs::rename(stage, skin, ec);
    if (!ec) fs::rename(tmp, manifest, ec);
  } else if (!ec) fs::rename(stage, skin, ec);
  return !ec;
}
