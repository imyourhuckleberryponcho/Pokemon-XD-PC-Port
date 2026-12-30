#pragma once

#include <string>
#include <vector>

namespace launcher::shortcut {

inline std::string DesktopValue(const std::string& text) {
  std::string out;
  for (const char c : text) {
    if (c == '\\') out += "\\\\";
    else if (c == '\n') out += "\\n";
    else if (c == '\r') out += "\\r";
    else out += c;
  }
  return out;
}

inline std::string DesktopExec(const std::string& program, const std::vector<std::string>& arguments) {
  std::string line;
  const auto add = [&](const std::string& part) {
    line += line.empty() ? "\"" : " \"";
    for (const char c : part) {
      if (c == '"' || c == '`' || c == '$' || c == '\\') line += '\\';
      if (c == '%') line += '%';
      line += c;
    }
    line += '"';
  };
  add(program);
  for (const std::string& a : arguments) add(a);
  return DesktopValue(line);
}

inline std::wstring WindowsArgument(const std::wstring& arg) {
  std::wstring out = L"\"";
  size_t backslashes = 0;
  for (const wchar_t c : arg) {
    if (c == L'\\') {
      backslashes++;
      continue;
    }
    if (c == L'"') {
      out.append(backslashes * 2 + 1, L'\\');
    } else {
      out.append(backslashes, L'\\');
    }
    backslashes = 0;
    out.push_back(c);
  }
  out.append(backslashes * 2, L'\\');
  out.push_back(L'"');
  return out;
}

inline std::vector<std::string> PlayArguments(const std::string& disc, const std::string& dataFolder) {
  std::vector<std::string> out{"--no-launcher", "--disc", disc};
  if (!dataFolder.empty()) {
    out.push_back("--data-folder");
    out.push_back(dataFolder);
  }
  return out;
}

}
