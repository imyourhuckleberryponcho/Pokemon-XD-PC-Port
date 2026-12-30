class BlenderImport {
public:
  BlenderImport() = default;
  BlenderImport(const BlenderImport&) = delete;
  BlenderImport& operator=(const BlenderImport&) = delete;
  ~BlenderImport() { Stop(); }

  bool Busy() const { return process_ != nullptr; }

  bool Start(const fs::path& source, const fs::path& settings, std::string& error) {
    error.clear();
    if (Busy()) {
      error = "Blender is already converting a model.";
      return false;
    }
    std::error_code ec;
    const auto input = fs::absolute(source, ec);
    if (ec || !fs::is_regular_file(input, ec)) {
      error = "Choose an existing model file.";
      return false;
    }
    std::string extension = Utf8(input.extension());
    for (char& c : extension) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (extension != ".blend" && extension != ".fbx" && extension != ".obj" &&
        extension != ".gltf" && extension != ".glb") {
      error = "Choose a Blender, FBX, OBJ, glTF or GLB model.";
      return false;
    }
    const auto blender = FindBlender();
    if (blender.empty()) {
      error = "Install Blender or set BLENDER_EXECUTABLE to its absolute executable path.";
      return false;
    }
    if (settings.empty()) {
      error = "The launcher settings folder is unavailable.";
      return false;
    }
    const auto cache = fs::absolute(settings / "blender-imports", ec);
    if (!ec) fs::create_directories(cache, ec);
    if (ec) {
      error = "Could not create the Blender import cache: " + ec.message();
      return false;
    }
    const auto stamp = std::chrono::system_clock::now().time_since_epoch().count();
    for (int i = 0; i < 100; ++i) {
      const auto candidate = cache / (std::to_string(stamp) + "-" + std::to_string(i));
      if (fs::create_directory(candidate, ec)) {
        folder_ = candidate;
        break;
      }
      if (ec) break;
    }
    if (folder_.empty()) {
      error = "Could not create a work folder for the Blender import.";
      return false;
    }
    static constexpr char script[] =
#include "launcher_blender_script.inc"
    ;
    const auto helper = folder_ / "blender_to_glb.py";
    std::ofstream file(helper, std::ios::binary);
    file.write(script, sizeof(script) - 1);
    file.close();
    if (!file) {
      error = "Could not write the Blender export helper.";
      Discard();
      return false;
    }
    output_ = folder_ / input.filename().replace_extension(".glb");
    sys::StartRequest request;
    request.program = blender;
    request.folder = blender.parent_path();
    request.arguments = {"--background", "--factory-startup", "--disable-autoexec", "--python-exit-code", "1",
                         "--python", Utf8(helper), "--", Utf8(input), Utf8(output_)};
    request.hidden = true;
    request.killTree = true;
    request.outputFile = folder_ / "blender.log";
    process_ = sys::StartProgram(request, error);
    if (!process_) Discard();
    return Busy();
  }

  bool Poll(fs::path& glb, std::string& error) {
    if (!Busy() || !sys::Ended(process_, 0)) return false;
    const int status = sys::ExitCode(process_);
    sys::Close(process_);
    process_ = nullptr;
    error.clear();
    glb.clear();
    const auto& output = output_;
    std::ifstream file(output, std::ios::binary);
    char magic[4]{};
    if (status == 0 && file.read(magic, sizeof(magic)) && std::string_view(magic, 4) == "glTF") {
      glb = output;
    } else {
      error = "Blender could not export this model. See " + Utf8(folder_ / "blender.log");
    }
    std::error_code ec;
    fs::remove(folder_ / "blender_to_glb.py", ec);
    folder_.clear();
    return true;
  }

  void Stop() {
    if (Busy()) {
      sys::Stop(process_);
      sys::Close(process_);
      process_ = nullptr;
    }
    Discard();
  }

private:
  static fs::path FindBlender() {
#ifndef __ANDROID__
    const auto executable = sys::ProgramName("blender");
    const auto usable = [](const fs::path& path) {
      std::error_code ec;
      return path.is_absolute() && fs::is_regular_file(path, ec);
    };
    auto override = sys::EnvPath("BLENDER_EXECUTABLE");
    if (usable(override)) return override;
#ifdef _WIN32
    auto programs = sys::EnvPath("ProgramW6432");
    if (programs.empty()) programs = sys::EnvPath("ProgramFiles");
    if (programs.is_absolute()) {
      std::error_code ec;
      fs::path found;
      for (fs::directory_iterator it(programs / "Blender Foundation", ec), end; !ec && it != end; it.increment(ec)) {
        if (Utf8(it->path().filename()).rfind("Blender ", 0) != 0) continue;
        const auto candidate = it->path() / executable;
        if (usable(candidate) && candidate > found) found = candidate;
      }
      if (!found.empty()) return found;
    }
    constexpr char separator = ';';
#else
#ifdef __APPLE__
    const fs::path bundled("/Applications/Blender.app/Contents/MacOS/Blender");
    if (usable(bundled)) return bundled;
#endif
    constexpr char separator = ':';
#endif
    const std::string path = Utf8(sys::EnvPath("PATH"));
    for (size_t start = 0, end; start < path.size(); start = end + 1) {
      end = path.find(separator, start);
      const auto directory = PathOf(path.substr(start, end - start));
      if (directory.is_absolute() && usable(directory / executable)) return directory / executable;
      if (end == std::string::npos) break;
    }
#endif
    return {};
  }

  void Discard() {
    if (folder_.empty()) return;
    std::error_code ec;
    fs::remove(folder_ / "blender_to_glb.py", ec);
    fs::remove(folder_ / "blender.log", ec);
    if(output_.parent_path()==folder_) fs::remove(output_, ec);
    fs::remove(folder_, ec);
    folder_.clear();
  }

  sys::Process* process_ = nullptr;
  fs::path folder_,output_;
};
