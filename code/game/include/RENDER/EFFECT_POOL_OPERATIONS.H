#ifndef RENDER_EFFECT_POOL_OPERATIONS_H
#define RENDER_EFFECT_POOL_OPERATIONS_H
#include "COMMON/RESULTS.H"
extern void *GetChunkPayload(int *chunk, int *sizeOut);
extern void InitializeEffectSlot(struct EffectSlot *effectSlot);
extern void UpdateEffectPool(EffectSlotPool *world);
#endif
