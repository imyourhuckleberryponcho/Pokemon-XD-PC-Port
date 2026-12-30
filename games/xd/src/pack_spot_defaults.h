#ifndef XD_PACK_SPOT_DEFAULTS_H
#define XD_PACK_SPOT_DEFAULTS_H

namespace xd::packspots {

struct SpotEntry { int nat; const char* form; };
struct SpotList {
  const char* table;
  SpotEntry gen[3][5];
  SpotEntry alola[3];
  int alolas;
};
inline constexpr SpotList kSpotLists[3] = {
    {"esabapokemondata_E1",
     {{{524, nullptr}, {529, nullptr}, {551, nullptr}, {610, nullptr}, {498, nullptr}},
      {{659, nullptr}, {667, nullptr}, {688, nullptr}, {696, nullptr}, {653, nullptr}},
      {{744, nullptr}, {749, nullptr}, {757, nullptr}, {782, nullptr}, {725, nullptr}}},
     {{0, "Geodude (Alola)"}, {0, "Diglett (Alola)"}, {0, "Sandshrew (Alola)"}},
     3},
    {"esabapokemondata_E2",
     {{{540, nullptr}, {548, nullptr}, {506, nullptr}, {636, nullptr}, {495, nullptr}},
      {{664, nullptr}, {661, nullptr}, {669, nullptr}, {705, nullptr}, {650, nullptr}},
      {{742, nullptr}, {753, nullptr}, {751, nullptr}, {759, nullptr}, {722, nullptr}}},
     {{0, "Vulpix (Alola)"}, {0, "Meowth (Alola)"}, {0, nullptr}},
     2},
    {"esabapokemondata_E3",
     {{{527, nullptr}, {532, nullptr}, {595, nullptr}, {633, nullptr}, {501, nullptr}},
      {{679, nullptr}, {708, nullptr}, {703, nullptr}, {714, nullptr}, {656, nullptr}},
      {{739, nullptr}, {755, nullptr}, {767, nullptr}, {778, nullptr}, {728, nullptr}}},
     {{0, "Rattata (Alola)"}, {0, "Grimer (Alola)"}, {0, nullptr}},
     2},
};

}

#endif
