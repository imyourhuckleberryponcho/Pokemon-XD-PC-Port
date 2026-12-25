#pragma once

#include <cstdint>
#include <functional>
#include <string>

namespace xd::forms { struct Form; }
namespace xd::z {
using Resolver = std::function<bool(const std::string&, const std::string&, int64_t&)>;
void EndTurn();
void ResetActions();
bool LoadActions(const std::string& text, const Resolver& resolve, std::string& error);
const forms::Form* CustomForm(uint32_t row);
uint32_t Limit(uint16_t species, uint16_t item);
const forms::Form* StoneMega(uint32_t base, uint32_t item);
bool Enabled();
int ReplayChoice(void* fop);
bool RestoreChoice(void* fop, int action, int slot, int move);
uint16_t Burst(uint16_t species, uint16_t item);
}
