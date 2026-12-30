#include "launcher_shortcut.h"

#include <cstdio>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#endif

namespace sc = launcher::shortcut;
static int sFailures = 0;
static void Check(bool ok, const char* what) {
  std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
  if (!ok) sFailures++;
}

static bool ReadExec(const std::string& value, std::vector<std::string>& parts) {
  std::string line;
  for (size_t i = 0; i < value.size(); i++) {
    if (value[i] != '\\') { line += value[i]; continue; }
    if (++i >= value.size()) return false;
    if (value[i] == '\\') line += '\\';
    else if (value[i] == 'n') line += '\n';
    else if (value[i] == 'r') line += '\r';
    else return false;
  }
  for (size_t i = 0; i < line.size();) {
    if (line[i] == ' ') { i++; continue; }
    if (line[i++] != '"') return false;
    std::string part;
    for (; i < line.size() && line[i] != '"'; i++) {
      if (line[i] == '\\') i++;
      if (i >= line.size()) return false;
      if (line[i] == '%') { if (i + 1 >= line.size() || line[i + 1] != '%') return false; i++; }
      part += line[i];
    }
    if (i++ >= line.size()) return false;
    parts.push_back(part);
  }
  return true;
}

int main() {
  const std::vector<std::string> plain = sc::PlayArguments("/games/xd.iso", "");
  Check(plain == std::vector<std::string>({"--no-launcher", "--disc", "/games/xd.iso"}), "the plain shortcut's arguments");
  const std::vector<std::string> data = sc::PlayArguments("/games/xd.iso", "/my data");
  Check(data.size() == 5 && data[3] == "--data-folder" && data[4] == "/my data", "a data folder of its own goes along");
  Check(sc::DesktopExec("/a b/Start.sh", plain) == "\"/a b/Start.sh\" \"--no-launcher\" \"--disc\" \"/games/xd.iso\"", "a plain Exec line");
  const std::string odd = "/games/100% \"best\" $HOME `x` back\\slash/P\xC3\xB3kemon.iso";
  std::vector<std::string> back;
  Check(ReadExec(sc::DesktopExec("/p/S.sh", sc::PlayArguments(odd, "")), back) && back.size() == 4 && back[0] == "/p/S.sh" && back[3] == odd,
        "an odd path comes back unchanged from a .desktop file");
#ifdef _WIN32
  const std::wstring args[] = {L"--disc", L"C:\\my games\\xd.iso", L"D:\\", L"say \"hi\"\\", L""};
  std::wstring line = L"x.exe";
  for (const std::wstring& a : args) line += L" " + sc::WindowsArgument(a);
  int n = 0;
  LPWSTR* got = CommandLineToArgvW(line.c_str(), &n);
  bool same = got != nullptr && n == 6;
  for (int i = 0; same && i < 5; i++) same = args[i] == got[i + 1];
  LocalFree(got);
  Check(same, "Windows reads the arguments back unchanged");
#endif
  std::printf("%s\n", sFailures == 0 ? "shortcut_test: all passed" : "shortcut_test: FAILED");
  return sFailures == 0 ? 0 : 1;
}
