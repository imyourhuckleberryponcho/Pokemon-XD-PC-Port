#pragma once

#include <dolphin/types.h>

typedef struct PortXDParticleBankData {
    s32 commandCount;
    const void* commands;
    const void* textures;
    const void* forms;
    u32* references;
} PortXDParticleBankData;

#ifdef __cplusplus
extern "C" {
#endif
extern PortXDParticleBankData* PortXD_ParticleBanks;
extern s32 PortXD_ParticleBankCount;
extern s32 PortXD_ParticleBankHeap;
int PortXD_ReserveParticleBank(s32 bank);
#ifdef __cplusplus
}
#endif
