#ifndef WEAPONS_CHARGE_AND_LINKED_ACTOR_HANDLES_H
#define WEAPONS_CHARGE_AND_LINKED_ACTOR_HANDLES_H
#include "COMMON/CALLBACK_TYPES.H"
#include "WEAPONS/PLAYERRECAT1450V1.H"
extern void Weapon_ReleaseLinkedActorHandles(struct LevelActor *levelActor, struct Dest *behavior);
extern void Weapon_InitializeChargeForWeaponEight(struct LevelActor *levelActor, struct Dest *behavior);
#endif
