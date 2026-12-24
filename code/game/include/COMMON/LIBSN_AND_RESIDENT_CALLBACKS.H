#ifndef COMMON_LIBSN_AND_RESIDENT_CALLBACKS_H
#define COMMON_LIBSN_AND_RESIDENT_CALLBACKS_H
#include "TYPES.H"

extern void Libsn_WritePortByte(s32 address, s32 value);

struct Dest;
struct CDamageInfo_t;
struct LevelActor;
struct Shared_PoseContext;

extern void Turret_Advance(struct LevelActor *levelActor, struct Dest *behavior);
extern void Turret_DecreaseHealth(struct LevelActor *levelActor,
                                  struct Dest *behavior,
                                  struct CDamageInfo_t *damageInfo);
extern void Turret_CalcOrientMtx(struct LevelActor *levelActor, struct Dest *behavior);
extern void Turret_SpecialEffects(float (*boneMatrix)[4], struct Shared_PoseContext *poseEvent);

extern void PitchMatrix(void *matrixStorage, f32 pitchAngle);
#endif
