#ifndef XD_DSTRADE_H
#define XD_DSTRADE_H

#include <ds_save.h>
#include <n3ds_save.h>
#include <xd_legality.h>
#include <xd_save.h>

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace xd::dstrade {

struct Target {
  const xd::legality::Rules* rules = nullptr;
  xd::save::ByteOrder order = xd::save::ByteOrder::GameCube;
  std::function<const char*(const char*)> tr;
  std::function<std::string(uint16_t)> abilityName;
  std::function<std::string(uint8_t)> natureName;
  std::function<std::string(uint16_t)> speciesName;
  std::function<std::string(uint16_t)> moveName;
  std::function<bool(bool move, uint16_t id)> official;
  std::array<int, 3> today{2026, 1, 1};
};

enum class ChangeKind {
  Fine,
  Changed,
  Note,
};

struct Change {
  ChangeKind kind = ChangeKind::Note;
  std::string text;
};

struct Candidate {
  std::string where;
  uint16_t dsSpecies = 0;
  std::string species;
  std::string nickname;
  std::string level;
  char gender = ' ';
  bool shiny = false;
  std::string kept;
  std::vector<Change> changes;
  std::array<uint8_t, xd::save::kPokemonSize> xd{};
  std::string problem;
};

std::vector<Candidate> Candidates(const engine::ds::Save& save, const Target& target);
std::vector<Candidate> Candidates(const engine::n3ds::Save& save, const Target& target);

bool FirstFreePlace(const xd::save::Save& save, int& box, int& place);

struct Outgoing {
  int box = -1, index = 0;
  uint16_t xdSpecies = 0;
  std::string species, nickname, level;
  char gender = ' ';
  bool shiny = false;
  std::string kept;
  std::vector<Change> changes;
  engine::ds::PlainMon ds;
  engine::n3ds::Mon n3ds;
  std::string problem;
};

std::vector<Outgoing> OutgoingOf(const xd::save::Save& save, const Target& target, int generation);
std::vector<Outgoing> OutgoingOf(const xd::save::Save& save, const Target& target, const engine::n3ds::Trainer& arrivesWith);

bool TakeOut(xd::save::Save& save, int box, int index, const char* (*tr)(const char*), std::string& error);

}

#endif
