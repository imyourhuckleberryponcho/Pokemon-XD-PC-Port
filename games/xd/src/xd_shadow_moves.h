#ifndef XD_SHADOW_MOVES_H
#define XD_SHADOW_MOVES_H

#include <cstdint>

namespace xd::shadowmoves {
constexpr uint32_t kMarkOffset = 0x17;
constexpr uint8_t kMark = 0xD5;
bool Added(int32_t move);
bool Is(int32_t move);
}

#endif
