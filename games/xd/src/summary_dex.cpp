#include <imgui.h>
#include <port_imgui.h>
#include <port_menu.h>
#include <i18n.h>

#include "xd_pokedex.h"
#include "xd_ui.h"

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

extern "C" {
void PortXD_RealStatusButton(void* window);
uint32_t windowGetKeyTrg(void);
uint8_t menuIsCheck(uint32_t id);
uint16_t pokemonBiosGetPokemonDataId(void* pokemon);
void* PortXD_SummaryPokemon(void);
void PortVideo_SetFrameDrawer(void (*draw)());
}

namespace {
constexpr uint32_t kSummaryMenu = 0x5E, kKeyY = 0x80;
std::atomic<bool> sRunning{false};

void DrawHint() {
  if (sRunning || PortMenu_Active() || PortMenu_Pending()) return;
  void* pokemon = PortXD_SummaryPokemon();
  if (pokemon == nullptr || !xd::pokedex::Enabled() || !menuIsCheck(kSummaryMenu)) return;
  ImDrawList* dl = port_imgui::Foreground();
  const float x0 = 492.f, y0 = 86.f, x1 = 628.f, y1 = 110.f;
  dl->AddRectFilled(xd::ui::At(x0, y0), xd::ui::At(x1, y1), IM_COL32(0, 0, 0, 255), 12.f * xd::ui::Scale());
  xd::ui::Prompt(dl, x0 + 6.f, (y0 + y1) / 2.f, {"Y"}, engine::i18n::Tr("POKeDEX"));
}

struct Register {
  Register() { PortVideo_SetFrameDrawer(&DrawHint); }
} sRegister;
}

extern "C" void menuPokemonStatusButton(void* window) {
  if (!sRunning && (windowGetKeyTrg() & kKeyY) != 0 && xd::pokedex::Enabled()) {
    void* pokemon = PortXD_SummaryPokemon();
    if (pokemon != nullptr) {
      sRunning = true;
      const uint16_t species = pokemonBiosGetPokemonDataId(pokemon);
      const bool shown = xd::pokedex::RunSpecies(species);
      sRunning = false;
      std::fprintf(stderr, "[summary dex] Y: species %u %s\n", static_cast<unsigned>(species), shown ? "shown" : "not shown (not met yet)");
      if (shown) return;
    }
  }
  PortXD_RealStatusButton(window);
}
