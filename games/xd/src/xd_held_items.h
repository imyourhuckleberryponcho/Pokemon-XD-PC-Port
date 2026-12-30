#ifndef XD_HELD_ITEMS_H
#define XD_HELD_ITEMS_H

#include <mods.h>

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace xd::helditems {

enum class Kind { None, LifeOrb, ToxicOrb, FlameOrb, ChoiceScarf, ChoiceSpecs,
                  AssaultVest, WideLens, ZoomLens, FocusSash, ExpertBelt, Eviolite, BlackSludge, MuscleBand, WiseGlasses, WeaknessPolicy, RockyHelmet, AirBalloon, BigRoot,
                  AbilityCapsule };
constexpr uint32_t kDeskTitle = 0xBF37;
constexpr const char* kModId = "held_battle_items";

void Prepare(std::vector<engine::mods::DataModFile>& files);
void PrepareLater(std::vector<engine::mods::DataModFile>& files);
void AfterLoad(const engine::mods::LoadResult& result);
bool Loaded();
uint32_t Id(Kind kind);
Kind Of(uint32_t item);
Kind ActiveFor(void* holder);
int32_t DrainHeal(void* holder, int32_t amount);
const std::vector<uint16_t>& CatalogIds();
const std::vector<uint16_t>& DeskItems();
uint32_t CapsuleForDesk();
int32_t (*CapsuleUse(uint32_t item))(uint16_t, int*);
void AppendCapsuleTexts(std::vector<std::pair<uint32_t, std::string>>& texts);

}
#endif
