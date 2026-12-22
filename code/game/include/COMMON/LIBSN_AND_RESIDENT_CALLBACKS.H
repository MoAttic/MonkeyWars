#ifndef COMMON_LIBSN_AND_RESIDENT_CALLBACKS_H
#define COMMON_LIBSN_AND_RESIDENT_CALLBACKS_H
#include "TYPES.H"

extern void Libsn_WritePortByte(s32 address, s32 value);

struct Obj;
struct Dest;
struct CDamageInfo_t;
struct LevelActor;
struct TurretRiderTargetView;
struct ActorEffectEventView;

extern void Turret_Advance(char *actor, struct Obj *state);
extern void Turret_DecreaseHealth(void *actor, struct Dest *state, struct CDamageInfo_t *damage);
extern void Turret_CalcOrientMtx(struct LevelActor *owner, struct TurretRiderTargetView *rider);
extern void Turret_SpecialEffects(void *actor, struct ActorEffectEventView *event);

extern void PitchMatrix(void *matrixStorage, f32 pitchAngle);
#endif
