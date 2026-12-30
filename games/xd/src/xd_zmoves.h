#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace xd::forms { struct Form; }
namespace xd::z {
using Resolver = std::function<bool(const std::string&, const std::string&, int64_t&)>;
void EndTurn();
void ResetActions();
bool LoadActions(const std::string& text, const Resolver& resolve, std::string& error);
const forms::Form* CustomForm(uint32_t row);
const forms::Form* StoneMega(uint32_t base, uint32_t item);
bool FormEnabled();
uint32_t Limit(uint16_t species, uint16_t item);
struct Upgrade {
  uint16_t move = 0;
  int power = 0, bonus = 0;
  bool signature = false;
  bool statusResult = false;
};
void ResetPack();
void Read(const std::string& line, const std::map<std::string, uint32_t>& items);
bool Enabled();
uint16_t CrystalRow(int id);
bool HasData();
uint32_t RowsDigest();
uint32_t SpentWord();
int ReplayChoice(void* fop);
bool RestoreChoice(void* fop, int action, int slot, int move);
Upgrade Launch(void* fop, uint16_t move);
Upgrade ActiveMove(void* fop, uint16_t move);
Upgrade GuardMove(void* fop, uint16_t move);
bool FirstSignatureHit(void* fop, uint16_t move);
void BoostAtEnd(void* fop);
bool TakeEndBoost(void* fop);
void HealNext(void* fop);
bool TakeHealing(void* fop);
bool Ring();
std::vector<uint16_t> Shop();
Upgrade Resolve(uint16_t species, uint16_t item, uint16_t move);
uint16_t Burst(uint16_t species, uint16_t item);
}
