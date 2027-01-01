#ifndef XD_LEARNSETS_H
#define XD_LEARNSETS_H

#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace xd::learnsets {

constexpr int kMaxEntries = 64;
constexpr int kLastSpecies = 493;

struct Raw {
  uint16_t national = 0;
  uint8_t evoLevel = 0;
  std::vector<std::pair<uint8_t, uint16_t>> entries;
};

struct Moves {
  bool gen4 = false;
  bool gen57 = false;
};
uint32_t GameMove(uint32_t nationalMove, const Moves& moves);

std::vector<std::pair<uint32_t, uint32_t>> Build(const Raw& raw, const Moves& moves);

template <class Learns> std::vector<uint32_t> EvolutionMovesOf(uint32_t national, const Moves& moves, Learns learns);
struct EvolutionMove {
  uint16_t national, move;
  uint16_t alone;
};
std::vector<EvolutionMove> EvolutionEntries(uint32_t national);

bool BuiltIn(int gen, std::vector<Raw>& out);
bool ParseFile(const std::string& text, const std::string& file, std::vector<Raw>& out, std::string& error);
bool ParseGen7(const std::string& text, std::vector<Raw>& out, std::string& error);
uint16_t GameRow(uint16_t national);
const char* Name(uint16_t national);

using Lists = std::map<uint32_t, std::vector<std::pair<uint32_t, uint32_t>>>;
Lists BuildAll(const std::vector<Raw>& raw, const Moves& moves);

template <class Learns> std::vector<uint32_t> EvolutionMovesOf(uint32_t national, const Moves& moves, Learns learns) {
  std::vector<uint32_t> out;
  for (const EvolutionMove& e : EvolutionEntries(national)) {
    const uint32_t move = GameMove(e.move, moves);
    if (move == 0 || !learns(move)) continue;
    out.push_back(move);
    if (e.alone != 0) break;
  }
  return out;
}

}
#endif
