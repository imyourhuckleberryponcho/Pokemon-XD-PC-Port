#ifndef XD_MEGA_FX_H
#define XD_MEGA_FX_H

namespace xd::megafx {

bool Enabled();
void Begin(void* fop);
void UltraBurst(void* fop);
void ZPower(void* fop);
void SkipZ();
void Charge(void* fop, int primal);
void Burst(void* fop);
void Rise(void* fop);
void ShadowGather(void* fop);
void ShadowBall(void* fop);
void ShadowBurst(void* fop);
void SceneOver(void* fop);
void Reset();

}

#endif
