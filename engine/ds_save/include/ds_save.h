#ifndef ENGINE_DS_SAVE_H
#define ENGINE_DS_SAVE_H

#include <ds_pokemon.h>

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace engine::ds {

enum class Game {
  Unknown,
  DiamondPearl,
  Platinum,
  HeartGoldSoulSilver,
  BlackWhite,
  Black2White2,
  Generation5,
};

const char* GameName(Game g);
int GenerationOf(Game g);

struct SaveMon {
  PlainMon mon;
  std::string where;
  int box = -1;
  int index = 0;
};

struct Save {
  Game game = Game::Unknown;
  int generation = 0;
  std::u16string trainerName;
  std::vector<SaveMon> mons;
  int boxCount = 0;
  std::vector<std::string> notes;
  bool blocksChecked = false;
};

bool ReadSave(const std::vector<uint8_t>& file, Save& out, std::string& error);

uint16_t Crc16(const uint8_t* data, size_t size);

struct BuildOptions {
  Game game = Game::DiamondPearl;
  std::u16string trainerName = u"TESTER";
  std::vector<PlainMon> party;
  std::vector<std::pair<int, PlainMon>> boxes;
  uint32_t counter = 5;
  bool oneCopy = false;
  bool boxesInOtherCopy = false;
  bool olderBoxesDiffer = false;
  std::vector<std::pair<int, PlainMon>> olderBoxes;
  bool damageNewestCopy = false;
  bool damageNewestBoxes = false;
  bool damageBothCopies = false;
};
std::vector<uint8_t> BuildSave(const BuildOptions& options);

}

#endif
