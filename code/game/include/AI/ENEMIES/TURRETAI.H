#ifndef AI_ENEMIES_TURRETAI_H
#define AI_ENEMIES_TURRETAI_H
#include "COMMON/CALLBACK_TYPES.H"
#include "COMMON/OBJ.H"
struct LevelActor;
struct Shared_PoseContext;
extern int Turret_Anim_ACTIVATE(struct LevelActor *levelActor, struct Dest *behavior);
extern void Turret_Construct(struct LevelActor *levelActor, struct Dest *behavior);
extern void Turret_SpecialEffects(float (*boneMatrix)[4], struct Shared_PoseContext *poseEvent);
extern CQuatern CVector3_GetDirectionRotation2(CVector3*dir);
extern f32 k_turretInitialSpeeds[2];
extern void *Turret_BuildPlaneRot(void *out, void *actor, struct Dest *rotation);
#endif
