#ifndef XD_FIELD_POKEMON_H
#define XD_FIELD_POKEMON_H

namespace xd::fieldmon {

inline constexpr int kSlots = 22;

int Show(int slot, int species, float x, float y, float z, float angle, bool moving, float height, bool shiny = false, bool running = false,
         float speed = 0.6f);
bool Sleep(int slot, bool on, bool zzz);
void ObserveFieldResource(unsigned char* data);
bool BeginResource(unsigned int group);
void EndResource(unsigned int group);
void Hide(int slot);
long long MemoryFree();
int Limit();
int Budget();
void Release(int slot);
void Clear();
bool InView(float x, float y, float z, float marginDegrees);

}

#endif
