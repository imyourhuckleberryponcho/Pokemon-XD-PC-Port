#include <imgui.h>
#include <port_imgui.h>
#include <settings.h>

#include "xd_ui.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

extern "C" {
uint8_t menuIsCheck(uint32_t id);
void* menuItemBiosGetPtr(int32_t menuID, uint32_t index);
void* fightOutPokemonGetPokemonPtr(void* fop);
uint16_t pokemon_GetPokemonWazaDataId(void* pokemon, uint32_t slot);
int16_t wazaDB_GetIryoku(uint16_t waza);
int32_t PortXD_MoveCategory(uint16_t waza);
void PortVideo_SetFrameDrawer(void (*draw)());
}

namespace {
constexpr int32_t kMenuMove = 0x39;
constexpr uint32_t kFirstName = 0x110;

struct ItemView {
  uint8_t flags, flags2, unk2, unk3;
  uint16_t image;
  int16_t x, y, w, h, spriteId;
  uint32_t msg, pad;
  void* hook;
  int16_t next, unk;
};

bool On() {
  static bool ready = false;
  static engine::settings::BoolSetting setting;
  if (!ready) {
    ready = true;
    setting = engine::settings::Global().Bool("gameplay.move_category_icons");
  }
  return setting.Valid() && setting.Get();
}

void* sFop = nullptr;

int KindOf(uint16_t waza) {
  if (waza == 0) return -1;
  if (wazaDB_GetIryoku(waza) <= 0) return 0;
  return PortXD_MoveCategory(waza) == 2 ? 2 : 1;
}

void Sign(ImDrawList* dl, int kind, float cx, float cy, float r) {
  const float s = xd::ui::Scale();
  const ImVec2 c = xd::ui::At(cx, cy);
  const float R = r * s;
  if (kind == 1) {
    ImVec2 pts[16];
    for (int i = 0; i < 16; i++) {
      const float a = 6.2831853f * static_cast<float>(i) / 16.f - 1.5708f;
      const float rr = (i % 2 == 0) ? R : R * 0.55f;
      pts[i] = ImVec2(c.x + std::cos(a) * rr, c.y + std::sin(a) * rr);
    }
    dl->AddConvexPolyFilled(pts, 16, IM_COL32(0xE8, 0x48, 0x18, 255));
    dl->AddPolyline(pts, 16, IM_COL32(0x58, 0x10, 0x08, 255), ImDrawFlags_Closed, 1.2f * s);
    dl->AddCircleFilled(c, R * 0.38f, IM_COL32(0xFF, 0xD8, 0x40, 255), 16);
  } else if (kind == 2) {
    dl->AddCircleFilled(c, R, IM_COL32(0x20, 0x58, 0xD0, 255), 24);
    dl->AddCircle(c, R, IM_COL32(0x08, 0x18, 0x58, 255), 24, 1.2f * s);
    dl->PathClear();
    for (int i = 0; i <= 24; i++) {
      const float t = static_cast<float>(i) / 24.f;
      const float a = t * 12.566f;
      const float rr = R * (0.12f + 0.62f * t);
      dl->PathLineTo(ImVec2(c.x + std::cos(a) * rr, c.y + std::sin(a) * rr));
    }
    dl->PathStroke(IM_COL32(0xD8, 0xEC, 0xFF, 255), 0, 1.6f * s);
  } else {
    dl->AddCircleFilled(c, R, IM_COL32(0xB8, 0xB8, 0xB8, 255), 24);
    dl->PathClear();
    dl->PathArcTo(c, R, 1.5708f, 4.7124f, 16);
    dl->PathFillConvex(IM_COL32(0x68, 0x68, 0x68, 255));
    dl->AddCircle(c, R, IM_COL32(0x30, 0x30, 0x30, 255), 24, 1.2f * s);
  }
}

}
extern "C" int PortXD_MoveWindowShift(void);
namespace {
void Draw() {
  if (sFop == nullptr || !On() || !menuIsCheck(kMenuMove)) return;
  void* pokemon = fightOutPokemonGetPokemonPtr(sFop);
  if (pokemon == nullptr) return;
  static const bool log = std::getenv("XD_MOVE_ICONS_LOG") != nullptr;
  ImDrawList* dl = port_imgui::Foreground();
  for (uint32_t k = 0; k < 4; k++) {
    const auto* it = static_cast<const ItemView*>(menuItemBiosGetPtr(kMenuMove, kFirstName + 2 * k));
    if (it == nullptr) continue;
    const int kind = KindOf(pokemon_GetPokemonWazaDataId(pokemon, k));
    if (log) std::fprintf(stderr, "[move icons] cell %u: item x %d y %d w %d h %d, kind %d\n", k, it->x, it->y, it->w, it->h, kind);
    if (kind < 0) continue;
    Sign(dl, kind, static_cast<float>(it->x + PortXD_MoveWindowShift()) + 165.f, static_cast<float>(it->y) + 8.5f, 9.5f);
  }
}

struct Register {
  Register() { PortVideo_SetFrameDrawer(&Draw); }
} sRegister;
}

extern "C" void PortXD_MoveIconsOpen(void* fop) { sFop = fop; }
extern "C" int PortXD_MoveIconsShown(void) { return On() ? 1 : 0; }
