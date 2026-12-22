#ifndef AI_ENEMIES_TURRETAI_H
#define AI_ENEMIES_TURRETAI_H
#include "COMMON/OBJ.H"
extern int Turret_Anim_ACTIVATE(struct Owner *owner);
struct LevelActor;
extern void Turret_Construct(struct LevelActor *owner, struct TurretSetupState *record);
extern void Turret_SpecialEffects(void *actor, ActorEffectEventView *event);
extern CQuatern CVector3_GetDirectionRotation2(CVector3*dir);
extern f32 k_turretInitialSpeeds[2];
extern s32 Turret_BuildPlaneRot(s32 out, s32 actor, struct RotationObject*rotation);
#endif
