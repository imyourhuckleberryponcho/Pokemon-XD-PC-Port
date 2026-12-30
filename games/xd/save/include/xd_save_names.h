#ifndef XD_SAVE_NAMES_H
#define XD_SAVE_NAMES_H

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace xd::save {

class GameNames {
public:
  GameNames();
  ~GameNames();
  bool Load(const std::string& discPath, std::string& error);
  bool LoadFromRunningGame(const void* tables, std::string& error);
  bool LoadFromRunningGame(std::string& error);
  bool Loaded() const;
  void SetLiveText(std::function<std::string(uint32_t)> fn);
  std::string Species(uint16_t id) const;
  struct SpeciesData {
    int height=0, weight=0;
    std::array<int, 2> types{}, abilities{};
    std::array<int, 6> stats{};
    std::array<std::array<int, 2>, 20> moves{};
    std::array<std::array<int, 3>, 5> evolutions{};
    std::array<uint32_t, 3> editableMessageIds{};
    std::array<std::string, 3> text;
  };
  bool SpeciesDetails(uint16_t id, SpeciesData& data) const;
  std::string Item(uint16_t id) const;
  std::string Move(uint16_t id) const;
  std::string Nature(uint8_t id) const;
  std::string Ability(uint16_t id) const;
  std::string AbilityText(uint16_t id) const;
  struct SpotRow { int species, minimum, maximum, chance; uint32_t baitRate; };
  std::vector<SpotRow> SpotRows(int spot) const;
  std::string Message(uint32_t key) const;

private:
  bool LoadImpl(const std::string& discPath, bool running, std::string& error);
  struct Impl;
  std::unique_ptr<Impl> impl_;
  std::function<std::string(uint32_t)> live_;
};

}

#endif
