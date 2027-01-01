#include "levelup_moves.h"
#include "xd_gen4.h"
#include "xd_gen57.h"
#include "xd_gen_rules.h"
#include "xd_learnsets.h"
#include <algorithm>
#include <cstdio>
#include "mods.h"
#include <set>
#include <dolphin/types.h>
#include <game/pxdvs/app/pokemon/pokemonDB.hpp>
#include <game/relglobal.h>
#include <cstdint>

namespace {
std::set<unsigned> edited;
std::map<unsigned, std::vector<PokemonDataWaza>> tails;

std::vector<PokemonDataWaza>* Tail(const void* row) {
  if (tails.empty() || !row || !pokemon_data || !pokemon_data_number) return nullptr;
  const auto offset = reinterpret_cast<uintptr_t>(row) - reinterpret_cast<uintptr_t>(pokemon_data);
  const auto id = offset / sizeof(PokemonData);
  if (id >= *pokemon_data_number || offset % sizeof(PokemonData)) return nullptr;
  const auto it = tails.find(static_cast<unsigned>(id));
  return it == tails.end() ? nullptr : &it->second;
}
}

namespace xd::levelup {
void Install(const engine::mods::LoadResult& result) {
  tails.clear();
  edited.clear();
  for (const auto& c : result.dataChanges)
    if (c.table == "pokemon_data" && (c.field.starts_with("waza.level[") || c.field.starts_with("waza.dataId["))) edited.insert(c.entry);
  for (const auto& [id, moves] : result.levelMoveTails) {
    edited.insert(id);
    for (const auto& [level, move] : moves) tails[id].push_back({level, move});
  }
}

uint64_t OnlineDigest(uint64_t hash) {
  if (!pokemon_data || !pokemon_data_number) return hash;
  for (unsigned id : edited) {
    if (id >= *pokemon_data_number) continue;
    const auto slots = PortXD_LevelSlots(&pokemon_data[id]);
    hash = (hash ^ id) * 1099511628211ull;
    hash = (hash ^ slots) * 1099511628211ull;
    for (unsigned i = 0; i < slots; ++i) {
      const auto& w = Entry(id, i);
      hash = (hash ^ (unsigned(w.level) << 16 | w.dataId)) * 1099511628211ull;
    }
  }
  return hash ? hash : 1;
}

void Resize(unsigned species, unsigned size) {
  if (size <= 20) tails.erase(species);
  else tails[species].resize(size - 20);
}

PokemonDataWaza& Entry(unsigned species, unsigned index) {
  return index < 20 ? pokemon_data[species].waza[index] : tails.at(species).at(index - 20);
}
}

extern "C" {
PokemonDataWaza* PortXD_RealLevelPtr(PokemonData*, u16);
u16 PortXD_RealLevelMove(Pokemon*, u8, u8*);
u8 PortXD_RealLevelIndex(Pokemon*, u8);

unsigned PortXD_LevelSlots(const void* row) {
  const auto* tail = Tail(row);
  return tail ? 20 + static_cast<unsigned>(tail->size()) : 20;
}

PokemonDataWaza* pokemonDataBiosGetGetWazaPtr(PokemonData* row, u16 index) {
  if (index >= 20) {
    if (auto* tail = Tail(row)) return index < 20 + tail->size() ? &(*tail)[index - 20] : nullptr;
  }
  return PortXD_RealLevelPtr(row, index);
}

u16 pokemonGetOboeWazaDataId(Pokemon* p, u8 level, u8* cursor) {
  if (p && cursor && !tails.empty()) {
    const auto id = pokemon_GetPokemonDataId(p);
    if (auto it = tails.find(id); it != tails.end()) {
      for (; *cursor < 20 + it->second.size(); ++*cursor) {
        const auto& w = xd::levelup::Entry(id, *cursor);
        if (w.level == level) return w.dataId;
      }
      return 0;
    }
  }
  return PortXD_RealLevelMove(p, level, cursor);
}

u16 PortXD_EvoLevelMove(Pokemon* p, u8 level, u8* cursor) {
  if (p == nullptr || cursor == nullptr || xd::rulegen::LearnsetsLoaded() != 7) return pokemonGetOboeWazaDataId(p, level, cursor);
  const unsigned id = pokemon_GetPokemonDataId(p);
  if (!pokemon_data || !pokemon_data_number || id >= *pokemon_data_number) return pokemonGetOboeWazaDataId(p, level, cursor);
  const auto learns = [id](uint32_t move) {
    const unsigned slots = PortXD_LevelSlots(&pokemon_data[id]);
    for (unsigned i = 0; i < slots; ++i) {
      if (xd::levelup::Entry(id, i).dataId == move) return true;
    }
    return false;
  };
  const auto evo = xd::learnsets::EvolutionMovesOf(pokemon_data[id].numPokemon, {xd::gen4::Loaded(), xd::gen57::Loaded()}, learns);
  if (*cursor < evo.size()) {
    std::fprintf(stderr, "[rules] gen 7: species row %u evolved at level %u: its evolution move %u\n", id, level, evo[*cursor]);
    return static_cast<u16>(evo[*cursor]);
  }
  for (u8 own = static_cast<u8>(*cursor - evo.size());; ++own) {
    const u16 move = pokemonGetOboeWazaDataId(p, level, &own);
    *cursor = static_cast<u8>(own + evo.size());
    if (move == 0 || std::find(evo.begin(), evo.end(), move) == evo.end()) return move;
  }
}

u8 pokemonGetOboeWazaDataBanme(Pokemon* p, u8 level) {
  if (p && !tails.empty() && tails.count(pokemon_GetPokemonDataId(p))) {
    u8 cursor = 0;
    pokemonGetOboeWazaDataId(p, level, &cursor);
    return cursor;
  }
  return PortXD_RealLevelIndex(p, level);
}
}
