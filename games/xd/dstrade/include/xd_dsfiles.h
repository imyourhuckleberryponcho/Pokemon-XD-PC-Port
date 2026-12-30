#ifndef XD_DSFILES_H
#define XD_DSFILES_H

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace xd::dsfiles {

using Bytes = std::vector<uint8_t>;

struct Plan {
  std::filesystem::path cardRoot;
  std::filesystem::path dsFile;
  Bytes dsBefore, dsAfter;
  std::filesystem::path xdFile;
  Bytes xdBefore, xdAfter;
  std::string stamp;
  std::string who;
  std::function<bool(const Bytes&)> dsGood, xdGood;
  enum class Test { Go, Fail, Stop };
  std::function<Test(const char* step)> test;
};

struct Done {
  std::filesystem::path dsFile;
  std::filesystem::path backup;
};

bool Commit(const Plan& plan, Done& done, std::string& error);

std::filesystem::path FreeName(const std::filesystem::path& dsFile);
std::filesystem::path EarlierCopy(const std::filesystem::path& dsFile);

enum class Left {
  Nothing,
  TakenBack,
  Finished,
  Unclear,
};
struct Resolved {
  Left left = Left::Nothing;
  std::filesystem::path dsFile, backup;
  std::string who;
};
Resolved Resolve(const std::filesystem::path& cardRoot, const std::filesystem::path& xdFile);

bool ReadWhole(const std::filesystem::path& p, Bytes& out);

}

#endif
