#ifndef WEAPONS_STARTUP_CUES_AND_SIDE_YAW_H
#define WEAPONS_STARTUP_CUES_AND_SIDE_YAW_H
#include "COMMON/CALLBACK_TYPES.H"
#include "WEAPONS/PLAYERRECAT1450V1.H"
extern void Weapon_ReleaseHandlesAndExitState39(struct LevelActor *levelActor, struct Dest *behavior);
extern void Weapon_ApplySideDependentYaw(float (*boneMatrix)[4], struct Shared_PoseContext *poseEvent);
extern void Weapon_ApplyScaledSideYaw(float (*boneMatrix)[4], struct Shared_PoseContext *poseEvent);
extern void Weapon_PlayStartupCue9E2(struct LevelActor *levelActor, struct Dest *behavior);
extern void Weapon_InitializeChargeAndStartupCues(struct LevelActor *levelActor, struct Dest *behavior);
#endif
