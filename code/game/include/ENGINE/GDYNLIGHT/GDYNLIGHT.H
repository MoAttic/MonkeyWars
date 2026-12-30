#ifndef ENGINE_GDYNLIGHT_GDYNLIGHT_H
#define ENGINE_GDYNLIGHT_GDYNLIGHT_H
#include "TYPES.H"
#include "COMMON/OBJB.H"
#include "COMMON/VECTOR3.H"

void Gdynlight_AccumulateLightDirections(CDLight **lightList, CVector3 position, CVector3 *left, f32 *remainingIntensity);
void *Gdynlight_AllocateWorldLight(void *intrusiveList, s32 index);
void *Gdynlight_GetFirstLight(void *intrusiveList);
void *Gdynlight_GetNextLight(void *unused0, void *rangeNode);
#endif
