#ifndef ENGINE_ANIM_GASTATE_GASTATE_H
#define ENGINE_ANIM_GASTATE_GASTATE_H
#include "TYPES.H"
#include "COMMON/LOCALDECODERANGE.H"
#include "COMMON/VECTOR3.H"
#include "COMMON/LEVEL_ACTOR.H"

void Gastate_AdvanceRootMotion(Anim *animationChannel, CVector3 *translationDeltaOut, f32 *angleDeltaOut, LevelActor *rootMotionActor, f32 frameStep);
void Gastate_SwitchRequestedAnimation(Anim *anim, uintptr_t table, s32 key, s32 blend, s32 *switched, Anim *previous);
#endif
