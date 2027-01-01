#include <aurora/imgui.h>
#include <dolphin/pad.h>
#include <imgui.h>
#include <port_imgui.h>
#include <port_menu.h>
#include <i18n.h>
#include <settings.h>

#include "memo_sprites.h"
#include "ui_kit2.h"
#include "xd_pokedex.h"
#include "xd_ui.h"

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

extern "C" {
int menuPcBoxPeekCursor(int* box, int* place, int* state, int* holding, int* quick, void** under);
int menuPcBoxPeekMore(int* stateNext, void** held);
int32_t pcboxCount(void);
void* savedataGetStatus(int32_t, int32_t);
void* pcboxGetPokemonBoxName(void* base, int8_t box);
uint8_t pokemonCheckValid(void* pokemon);
uint16_t pokemonBiosGetPokemonDataId(void* pokemon);
uint8_t pokemonBiosGetTamagoFlag(void* pokemon);
uint32_t menuFaceGetID(void* pokemon);
uint32_t menuFaceGetTexID(uint16_t face);
void PortVideo_SetFrameDrawer(void (*draw)());
void PortInput_SetPadObserver(void (*observer)(const PADStatus* status));
}
bool menuFaceBiosGetRareFlag(uint16_t face);

namespace {

constexpr int kSlots = 30, kPokemonBytes = 0xC4, kNameOffset = 0, kFirstPokemon = 0x14;

bool On() {
  static bool ready = false;
  static engine::settings::BoolSetting setting;
  if (!ready) {
    ready = true;
    setting = engine::settings::Global().Bool("gameplay.pc_box_grid");
  }
  return setting.Valid() && setting.Get();
}

std::string Tr(const char* s) { return engine::i18n::Tr(s); }

bool MainState(int* box = nullptr) {
  int b = 0, place = 0, state = 0, holding = 0, quick = 0, next = -1;
  void* under = nullptr;
  void* held = nullptr;
  if (menuPcBoxPeekCursor(&b, &place, &state, &holding, &quick, &under) == 0) return false;
  if (menuPcBoxPeekMore(&next, &held) == 0) return false;
  if (state != 2 || next != -1) return false;
  if (place >= 4 && place < 10) return false;
  if (box != nullptr) *box = b;
  return true;
}

struct BoxView {
  std::string name;
  uint16_t species[kSlots] = {};
  uint16_t face[kSlots] = {};
  bool egg[kSlots] = {};
  int used = 0;
};

std::string Utf8(const uint16_t* t, int max) {
  std::string out;
  for (int n = 0; t != nullptr && n < max; n++) {
    const uint16_t c = t[n];
    if (c == 0 || c >= 0xFF00 || c < 0x20) break;
    if (c < 0x80) out += static_cast<char>(c);
    else if (c < 0x800) out += static_cast<char>(0xC0 | c >> 6), out += static_cast<char>(0x80 | (c & 0x3F));
    else out += static_cast<char>(0xE0 | c >> 12), out += static_cast<char>(0x80 | (c >> 6 & 0x3F)), out += static_cast<char>(0x80 | (c & 0x3F));
  }
  return out;
}

BoxView ReadBox(int b) {
  BoxView v;
  void* base = savedataGetStatus(0, 3);
  uint8_t* rec = base != nullptr ? static_cast<uint8_t*>(pcboxGetPokemonBoxName(base, static_cast<int8_t>(b))) : nullptr;
  if (rec == nullptr) return v;
  v.name = Utf8(reinterpret_cast<const uint16_t*>(rec + kNameOffset), 9);
  for (int i = 0; i < kSlots; i++) {
    void* p = rec + kFirstPokemon + static_cast<size_t>(i) * kPokemonBytes;
    if (pokemonCheckValid(p) == 0) continue;
    v.species[i] = pokemonBiosGetPokemonDataId(p);
    v.face[i] = static_cast<uint16_t>(menuFaceGetID(p));
    v.egg[i] = pokemonBiosGetTamagoFlag(p) != 0;
    v.used++;
  }
  return v;
}

struct FaceTex {
  ImTextureID tex{};
  bool ok = false;
};
std::map<uint16_t, FaceTex> sFaces;

enum class Drawn { Yes, None, Later };
Drawn DrawFace(ImDrawList* dl, uint16_t face, float cx, float cy, float size, int* budget) {
  if (face == 0) return Drawn::None;
  auto it = sFaces.find(face);
  if (it == sFaces.end()) {
    if (*budget <= 0) return Drawn::Later;
    --*budget;
    FaceTex f;
    std::vector<uint8_t> all;
    int w = 0, h = 0;
    constexpr int kTile = 42;
    const uint32_t id = menuFaceGetTexID(face);
    if (id != 0 && xd::kit2::FacePicture(id, all, w, h) && w >= kTile && h >= kTile) {
      const int top = menuFaceBiosGetRareFlag(face) && h >= 2 * kTile ? kTile : 0;
      std::vector<uint8_t> part(static_cast<size_t>(kTile) * kTile * 4);
      for (int y = 0; y < kTile; y++) std::memcpy(&part[static_cast<size_t>(y) * kTile * 4], &all[(static_cast<size_t>(top + y) * w) * 4], kTile * 4);
      f.tex = aurora_imgui_add_texture(kTile, kTile, part.data());
      f.ok = true;
    }
    if (!f.ok) std::fprintf(stderr, "[pc grid] no picture for face row %u (texture %08X, %zu bytes, %d x %d)\n", face, id, all.size(), w, h);
    it = sFaces.emplace(face, f).first;
  }
  if (!it->second.ok) return Drawn::None;
  dl->AddImage(it->second.tex, xd::ui::At(cx - size / 2, cy - size / 2), xd::ui::At(cx + size / 2, cy + size / 2), ImVec2(.5f / 42.f, .5f / 42.f), ImVec2(41.5f / 42.f, 41.5f / 42.f));
  return Drawn::Yes;
}

struct Layout {
  int cols = 4, rows = 2;
  float x0 = 56.f, y0 = 96.f, cw = 124.f, ch = 140.f, gapX = 10.f, gapY = 10.f;
  float bar = 20.f, foot = 18.f, wallH = 100.f;
  bool small = false;
};

Layout LayoutFor(int n) {
  Layout l;
  l.cols = n <= 8 ? 4 : n <= 18 ? 6 : 8;
  l.rows = (n + l.cols - 1) / l.cols;
  l.small = l.cols > 4;
  l.gapX = l.cols == 4 ? 10.f : l.cols == 6 ? 8.f : 4.f;
  l.gapY = l.cols == 4 ? 10.f : 6.f;
  l.cw = (528.f - (l.cols - 1) * l.gapX) / static_cast<float>(l.cols);
  l.wallH = (l.cw - 2.f) * 5.f / 6.f;
  l.bar = l.cols == 4 ? 20.f : 13.f;
  l.foot = l.cols == 4 ? 18.f : l.cols == 6 ? 14.f : 0.f;
  l.ch = l.bar + l.wallH + l.foot;
  const float total = static_cast<float>(l.rows) * l.ch + static_cast<float>(l.rows - 1) * l.gapY;
  l.y0 = 92.f + std::max(0.f, (296.f - total) / 2.f);
  return l;
}

struct Page {
  int count = 8, cursor = 0, current = 0;
  bool told = false;
  std::vector<BoxView> boxes;
  bool chosen = false;
};
Page P;

struct Jump {
  int target = -1;
  int pressLeft = 0;
  int cool = 0;
  int idle = 0;
  int lastBox = -1;
  bool right = true;
} J;

void PageOpen(void*) {
  P = Page();
  P.count = std::max(1, static_cast<int>(pcboxCount()));
  P.current = 0;
  MainState(&P.current);
  P.cursor = std::min(P.current, P.count - 1);
  for (int b = 0; b < P.count; b++) P.boxes.push_back(ReadBox(b));
}

constexpr uint8_t kWhite[4] = {0xF4, 0xF4, 0xF4, 0xFF};
constexpr uint8_t kGoldC[4] = {0xFF, 0xD8, 0x68, 0xFF};

struct Count { int shown = 0, balls = 0, later = 0; };

void DrawBox(ImDrawList* dl, const Layout& l, int b, float x, float y, bool sel, int* budget, Count* count) {
  const BoxView& v = P.boxes[static_cast<size_t>(b)];
  const bool cur = b == P.current;
  const float wallY = y + l.bar, wallH = l.wallH;
  dl->AddRectFilled(xd::ui::At(x, y), xd::ui::At(x + l.cw, y + l.ch), IM_COL32(0, 0, 0, 255));
  const float wx = x + 1.f, ww = l.cw - 2.f;
  if (!xd::memo::Draw(dl, 0x325 + static_cast<uint32_t>(b % 8), wx, wallY, ww, wallH)) {
    dl->AddRectFilled(xd::ui::At(wx, wallY), xd::ui::At(wx + ww, wallY + wallH), IM_COL32(0x78, 0x5C, 0x44, 255));
  }
  const float px = ww / 6.f, py = wallH / 5.f, size = std::min(px, py) * 0.98f;
  for (int i = 0; i < kSlots; i++) {
    if (v.species[i] == 0) continue;
    const float cx = wx + px * (static_cast<float>(i % 6) + 0.5f), cy = wallY + py * (static_cast<float>(i / 6) + 0.5f);
    const Drawn face = DrawFace(dl, v.face[i], cx, cy, size, budget);
    if (face == Drawn::Yes) { count->shown++; continue; }
    if (face == Drawn::Later) { count->later++; continue; }
    if (!v.egg[i] && xd::pokedex::SmallPicture(dl, v.species[i], cx, cy, size, budget)) count->shown++;
    else count->balls++, xd::ui::BallMark(dl, cx, cy, std::max(4.f, size * 0.6f));
  }
  const float s = l.small ? 0.42f : 0.62f;
  std::string name = v.name.empty() ? Tr("BOX") + " " + std::to_string(b + 1) : v.name;
  xd::ui::TextC(dl, x, y + (l.small ? 0.5f : 1.5f), l.cw, name, cur ? kGoldC : kWhite, s, 1);
  if (l.foot > 0.f) {
    const bool full = v.used == kSlots;
    xd::ui::TextC(dl, x, y + l.ch - l.foot + 1.f, l.cw, std::to_string(v.used) + "/" + std::to_string(kSlots), full ? kGoldC : kWhite, 0.6f, 1);
  }
  dl->AddRect(xd::ui::At(x, y), xd::ui::At(x + l.cw, y + l.ch), cur ? IM_COL32(0xFF, 0xD8, 0x68, 255) : IM_COL32(0xB0, 0x30, 0x58, 255), 0.f, 0, 1.5f * xd::ui::Scale());
  if (sel) {
    dl->AddRect(xd::ui::At(x - 2.f, y - 2.f), xd::ui::At(x + l.cw + 2.f, y + l.ch + 2.f), IM_COL32_WHITE, 2.f, 0, 3.f * xd::ui::Scale());
    xd::ui::Cursor(dl, x + 1.f, y + l.bar * 0.5f + 1.f);
  }
}

void Pill(ImDrawList* dl, float x0, float y0, float x1, float y1) {
  const float s = xd::ui::Scale(), h = y1 - y0;
  dl->AddRectFilled(xd::ui::At(x0, y0), xd::ui::At(x1, y1), IM_COL32(0x7A, 0x23, 0x42, 255), h / 2.f * s);
  dl->AddRectFilled(xd::ui::At(x0 + 3.f, y0 + 3.f), xd::ui::At(x1 - 3.f, y1 - 3.f), IM_COL32(0, 0, 0, 255), (h / 2.f - 3.f) * s);
}

bool PageFrame(void*, const PortMenuInput* in) {
  ImDrawList* dl = port_imgui::Foreground();
  xd::ui::Dim(dl, 190);
  const Layout l = LayoutFor(P.count);
  const float s = xd::ui::Scale();
  dl->AddRectFilled(xd::ui::At(40.f, 56.f), xd::ui::At(600.f, 398.f), IM_COL32(0, 0, 0, 245), 14.f * s);
  dl->AddRect(xd::ui::At(40.f, 56.f), xd::ui::At(600.f, 398.f), IM_COL32(0x7A, 0x23, 0x42, 255), 14.f * s, 0, 3.f * s);
  Pill(dl, 52.f, 40.f, 262.f, 74.f);
  constexpr uint8_t kPink[4] = {0xFF, 0x70, 0xB0, 0xFF};
  xd::ui::Text(dl, 70.f, 46.f, Tr("Choose a box"), kPink, 0.95f, 170.f, 1);
  int budget = 24;
  Count count;
  for (int b = 0; b < P.count; b++) {
    const int c = b % l.cols, r = b / l.cols;
    DrawBox(dl, l, b, l.x0 + c * (l.cw + l.gapX), l.y0 + r * (l.ch + l.gapY), b == P.cursor, &budget, &count);
  }
  if (!P.told && count.later == 0 && budget > 0) {
    P.told = true;
    std::fprintf(stderr, "[pc grid] pictures shown: %d, Poke Balls: %d\n", count.shown, count.balls);
  }
  Pill(dl, 222.f, 410.f, 432.f, 452.f);
  xd::ui::Prompt(dl, 240.f, 433.f, {"A"}, Tr("GO TO BOX"));
  Pill(dl, 458.f, 410.f, 612.f, 452.f);
  xd::ui::Prompt(dl, 478.f, 433.f, {"B"}, Tr("BACK"));
  int dx = 0, dy = 0;
  if (in->repeat & PAD_BUTTON_LEFT) dx = -1;
  if (in->repeat & PAD_BUTTON_RIGHT) dx = 1;
  if (in->repeat & PAD_BUTTON_UP) dy = -1;
  if (in->repeat & PAD_BUTTON_DOWN) dy = 1;
  if (dx != 0) P.cursor = (P.cursor + dx + P.count) % P.count;
  if (dy != 0) {
    const int next = P.cursor + dy * l.cols;
    if (next >= 0 && next < P.count) P.cursor = next;
    else if (dy > 0) P.cursor = P.cursor % l.cols < P.count ? P.cursor % l.cols : 0;
    else {
      int last = ((P.count - 1) / l.cols) * l.cols + P.cursor % l.cols;
      if (last >= P.count) last -= l.cols;
      P.cursor = std::max(0, last);
    }
  }
  if (in->pressed & PAD_TRIGGER_L) P.cursor = (P.cursor + P.count - 1) % P.count;
  if (in->pressed & PAD_TRIGGER_R) P.cursor = (P.cursor + 1) % P.count;
  if (in->pressed & PAD_BUTTON_B) return false;
  if (in->pressed & PAD_BUTTON_A) {
    P.chosen = true;
    return false;
  }
  return true;
}

void PageClose(void*) {
  if (!P.chosen || P.cursor == P.current) return;
  const int n = P.count;
  const int fwd = (P.cursor - P.current + n) % n;
  J = Jump();
  J.target = P.cursor;
  J.right = fwd <= n - fwd;
  J.cool = 6;
  J.lastBox = P.current;
  std::fprintf(stderr, "[pc grid] box %d -> %d: %d presses of %s\n", P.current + 1, P.cursor + 1, J.right ? fwd : n - fwd, J.right ? "R" : "L");
}

void DrawHint() {
  if (!On() || PortMenu_Active() || J.target >= 0) return;
  if (!MainState()) return;
  ImDrawList* dl = port_imgui::Foreground();
  const float x0 = 12.f, y0 = 412.f, x1 = 214.f, y1 = 450.f;
  Pill(dl, x0, y0, x1, y1);
  xd::ui::Prompt(dl, x0 + 14.f, (y0 + y1) / 2.f, {"X"}, Tr("ALL BOXES"));
}

void PadSeen(const PADStatus* constStatus) {
  PADStatus* status = const_cast<PADStatus*>(constStatus);
  static bool xWas = false, swallow = false;
  const bool live = status[0].err == PAD_ERR_NONE;
  const bool xDown = live && (status[0].button & PAD_BUTTON_X) != 0;
  if (swallow) {
    if (xDown) status[0].button &= static_cast<uint16_t>(~PAD_BUTTON_X);
    else swallow = false;
  }
  if (!On()) { xWas = xDown; J = Jump(); return; }
  if (xDown && !xWas && !swallow && J.target < 0 && !PortMenu_Active() && !PortMenu_Pending() && MainState()) {
    status[0].button &= static_cast<uint16_t>(~PAD_BUTTON_X);
    swallow = true;
    PortMenuPage pg{"pc box grid", PageOpen, PageFrame, PageClose, nullptr};
    PortMenu_Open(&pg);
  }
  xWas = xDown;
  if (J.target >= 0 && live) {
    if (J.pressLeft > 0) {
      status[0].button |= J.right ? PAD_TRIGGER_R : PAD_TRIGGER_L;
      J.pressLeft--;
      return;
    }
    int box = 0;
    if (!MainState(&box)) {
      if (++J.idle > 600) J = Jump();
      return;
    }
    if (box == J.target) { std::fprintf(stderr, "[pc grid] arrived at box %d\n", box + 1); J = Jump(); return; }
    if (box != J.lastBox) { J.lastBox = box; J.cool = 22; J.idle = 0; }
    if (J.cool > 0) { J.cool--; return; }
    if (++J.idle > 4) { J = Jump(); return; }
    J.pressLeft = 2;
    J.cool = 12;
    status[0].button |= J.right ? PAD_TRIGGER_R : PAD_TRIGGER_L;
  }
}

struct Register {
  Register() {
    PortInput_SetPadObserver(&PadSeen);
    PortVideo_SetFrameDrawer(&DrawHint);
  }
} sRegister;

}
