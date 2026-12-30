#ifndef ENGINE_N3DS_SAVE_H
#define ENGINE_N3DS_SAVE_H

#include <n3ds_pokemon.h>

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace engine::n3ds {

enum class Game { Unknown, XY, OmegaRubyAlphaSapphire, SunMoon, UltraSunUltraMoon };

const char* GameName(Game g);
int GenerationOf(Game g);
bool CanWrite(Game g);

struct SaveMon {
  Mon mon;
  int box = -1;
  int index = 0;
};

struct Trainer {
  std::u16string name;
  uint8_t game = 0, gender = 0, region = 0, country = 0, consoleRegion = 0, language = 0;
};

struct Save {
  Game game = Game::Unknown;
  int generation = 0;
  Trainer trainer;
  std::vector<SaveMon> mons;
  int boxCount = 0;
  bool blocksChecked = false;
  std::vector<std::string> notes;
};

bool IsSaveSize(size_t bytes);
bool ReadSave(const std::vector<uint8_t>& file, Save& out, std::string& error);

const char* WhatElse(const std::vector<uint8_t>& file);

struct Place {
  int box = 0, index = 0;
};
bool FindPlace(const std::vector<uint8_t>& file, Place& place, std::string& error);
bool AddToBoxes(const std::vector<uint8_t>& file, const Mon& mon, std::vector<uint8_t>& out, Place& place, std::string& error);
bool CheckAdded(const std::vector<uint8_t>& before, const std::vector<uint8_t>& after, const Mon& mon, const Place& place, std::string& error);

struct BuildOptions {
  Game game = Game::XY;
  Trainer trainer{u"TESTER", 24, 0, 1, 49, 1, 2};
  std::vector<Mon> party;
  std::vector<std::pair<int, Mon>> boxes;
  int damageBlock = -1;
};
std::vector<uint8_t> BuildSave(const BuildOptions& options);

}

#endif
