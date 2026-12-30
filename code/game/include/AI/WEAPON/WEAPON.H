#ifndef AI_WEAPON_WEAPON_H
#define AI_WEAPON_WEAPON_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/LEVEL_ACTOR.H"

struct LevelActor;
struct Dest;

void Weapon_AdvanceSpinAndTriggerMode(struct LevelActor *actor, struct Dest *attack);
void Weapon_ApproachSpinPhaseAndRelease(struct LevelActor *actor, struct Dest *fireState);
int Weapon_CheckSinglePlayerFirePermission(SharedPlayer *player);
void Weapon_EnterChargeStateWithCues(struct LevelActor *levelActor, struct Dest *fireState);
const char *Weapon_GetIndexedTableValue(int tableIndex);
void Weapon_InitializeChargeForWeaponFive(struct LevelActor *levelActor, struct Dest *fireState);
void Weapon_InitializeFireStateCallbacks(struct LevelActor *actor, struct Dest *fireState);
s32 Weapon_IsTriggerReleasedOrBlocked(LevelActor *actor, void *unusedFireState, SharedPlayer *actorView);
void Weapon_RequestReleaseOnEnabledEvent(struct LevelActor *a, struct Dest *b);
void Weapon_ResetControllerAndSpin(LevelActor *actor, struct Dest *fireState);
void Weapon_SetDelayAndRequestStateEight(LevelActor *actor, struct Dest *fireState);
void Weapon_UpdateAlternateTriggerCompletion(LevelActor *actor, struct Dest *fireState);
void Weapon_UpdateHeldAlternateFire(struct LevelActor *weaponActor, struct Dest *attack);
void Weapon_UpdateNormalFireAction(struct LevelActor *actor, struct Dest *attack);
void Weapon_UpdateSpecialFireAndAmmo(struct LevelActor *weaponActor, struct Dest *attack);
void Weapon_UpdateTriggerReleaseState(struct LevelActor *actor, struct Dest *attack);
#endif
