#ifndef WEAPONS_PITCH_TRANSLATION_AND_SPIN_ACTIONS_H
#define WEAPONS_PITCH_TRANSLATION_AND_SPIN_ACTIONS_H
#include "COMMON/CALLBACK_TYPES.H"
#include "WEAPONS/PLAYERRECAT1450V1.H"
#include "COMMON/STATERECAT10.H"
extern void Weapon_EmptyChargeStateHook(struct LevelActor *levelActor, struct Dest *behavior);
extern void Weapon_TranslateEventSixByPitch(float (*boneMatrix)[4], struct Shared_PoseContext *poseEvent);
extern void Weapon_EmptyAlternateFireHook(struct LevelActor *levelActor, struct Dest *behavior);
extern void Weapon_EaseSpinForActionFive(struct LevelActor *levelActor, struct Dest *behavior);
extern void Weapon_PlayStartupCue80C(struct LevelActor *levelActor, struct Dest *behavior);
#endif
