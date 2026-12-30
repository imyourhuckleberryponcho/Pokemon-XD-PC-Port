#include "xd_forms.h"

#include <imgui.h>
#include <port_imgui.h>
#include <i18n.h>
#include "ui_kit2.h"

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

extern "C" void pokemonGetMezamerupower(void*, uint16_t*, uint16_t*);

extern "C" uint16_t PortXD_ShownMoveType(void* pokemon, uint16_t move, uint16_t type) {
    if (pokemon && move == 237 && type == 0) {
        pokemonGetMezamerupower(pokemon, nullptr, &type);
        if (std::getenv("XD_TRACE_MOVE_TYPE"))
            std::fprintf(stderr, "[summary] Hidden Power type %u\n", unsigned(type));
    }
    return type;
}

extern "C" {
void menuModelLoadPokemon(void* model, void* pokemon);
void menuModelTerm(void* model);
uint16_t pokemonBiosGetPokemonDataId(void* pokemon);
void PortVideo_SetFrameDrawer(void (*draw)());
void PortMenu_PictureRect(float* x, float* y, float* scale);
float PortXD_GameTextWidth(const char* text, float scale);
void PortXD_GameText(float x, float y, const char* text, uint8_t r, uint8_t g, uint8_t b, uint8_t a, float scale);
}

namespace {
std::atomic<bool> sAlolan{false};
std::atomic<void*> sShown{nullptr};

void Draw() {
  if (!sAlolan) return;
  float x0, y0, s;
  PortMenu_PictureRect(&x0, &y0, &s);
  ImDrawList* dl = port_imgui::Foreground();
  auto P = [&](float x, float y) { return ImVec2(x0 + x * s, y0 + y * s); };
  const char* text = engine::i18n::Tr("ALOLAN");
  const float scale = 0.62f;
  const float tw = PortXD_GameTextWidth(text, scale);
  const float x = 44.f, y = 282.f, w = tw + 26.f, h = std::max(18.f, w / 4.5f);
  xd::kit2::DrawPiece(dl, P(x, y), P(x + w, y + h), xd::kit2::Piece{0x17BF, 2, 41, 144, 32});
  PortXD_GameText(x + 13.f, y + 1.f, text, 255, 255, 255, 255, scale);
}
struct Register {
  Register() { PortVideo_SetFrameDrawer(&Draw); }
} sRegister;
}

extern "C" void PortXD_SummaryModelLoad(void* model, void* pokemon) {
  bool alolan = false;
  if (xd::forms::Loaded() && pokemon != nullptr) {
    const uint32_t row = pokemonBiosGetPokemonDataId(pokemon);
    for (const auto& f : xd::forms::All()) {
      if (f.kind == xd::forms::Kind::Alola && f.row == row) alolan = true;
    }
  }
  sAlolan = alolan;
  sShown = pokemon;
  menuModelLoadPokemon(model, pokemon);
}

extern "C" void PortXD_SummaryModelTerm(void* model) {
  sAlolan = false;
  sShown = nullptr;
  menuModelTerm(model);
}

extern "C" void* PortXD_SummaryPokemon(void) { return sShown.load(); }

extern "C" intptr_t pokemonGetStatus(void* pokemon, uint32_t, uint16_t, uint32_t);
extern "C" unsigned short PortXD_SummaryGiftSpecies(void* pokemon, unsigned short species) {
  const bool eeveeLine = (species >= 0x85 && species <= 0x88) || species == 0xC4 || species == 0xC5;
  if (!eeveeLine || pokemon == nullptr) return species;
  const unsigned place = static_cast<unsigned>(pokemonGetStatus(pokemon, 0, 0x71, 0)) & 0xFFFFu;
  return place == 0 || place == 0x259 ? species : 0;
}
