#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace xd::phases {

struct Phase {
  uint16_t hp = 0;
  std::string text;
  uint16_t item = 0;
  uint16_t moves[4] = {0, 0, 0, 0};
  int8_t raise[5] = {0, 0, 0, 0, 0};
  bool cure = true;
  bool shadow = false;
};

constexpr size_t kMaxPhases = 5;

std::string Arm(int slot, int member, const std::vector<Phase>& phases, bool memberIsShadow);
void ClearArmed(int slot);
void Built(int slot, int member, void* pokemon, const uint16_t moves[4]);
bool Active();
void BeforeHit();
void Checkpoint();
void Clear();

}
