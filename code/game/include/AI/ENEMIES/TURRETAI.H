#ifndef AI_ENEMIES_TURRETAI_H
#define AI_ENEMIES_TURRETAI_H
#include "COMMON/OBJ.H"
struct LevelActor;
struct Shared_PoseContext;
extern int Turret_Anim_ACTIVATE(struct LevelActor *owner);
extern void Turret_Construct(struct LevelActor *owner, struct Dest *record);
extern void Turret_SpecialEffects(void *actor, struct Shared_PoseContext *event);
extern CQuatern CVector3_GetDirectionRotation2(CVector3*dir);
extern f32 k_turretInitialSpeeds[2];
extern void *Turret_BuildPlaneRot(void *out, void *actor, struct RotationObject*rotation);
#endif
