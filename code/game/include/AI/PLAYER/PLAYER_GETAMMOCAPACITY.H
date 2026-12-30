#ifndef AI_PLAYER_PLAYER_GETAMMOCAPACITY_H
#define AI_PLAYER_PLAYER_GETAMMOCAPACITY_H
#include "TYPES.H"
#include "COMMON/PLAYER_POOL_AND_INODE_CACHE_VIEWS.H"
#include "COMMON/VECTOR3.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/SHAREDPLAYER.H"

int Playerai_BeginRoundEnd(char *forcePlayerList);
void Playerai_EndRound(void *roundContext);
void *Playerai_FindNearestLivePlayer(CPlayerPool *context,CVector3 position, void *excludedPlayer);
void *Playerai_FindNearestPlayer(void *world, CVector3 point);
void *Playerai_FindPlayerByController(char *object, void *controllerAddress);
f32 Playerai_GetDefinedActorHeight(LevelActor *actor);
void *Playerai_GetPlayerByIndex(void *world, u32 playerIndex);
s16 Playerai_GetWeaponAmmo(void *actor, s32 weaponId);
s16 Playerai_GetWeaponClassId(SharedPlayer *player, s32 weaponId);
void *Playerai_GetWeaponFireMode(SharedPlayer *aimPlayer, s32 weaponId);
void Playerai_ResetPlayerControllers(CPlayerPool *object);
struct SharedPlayer;
s32 Player_GetPlayerIndex(void *world, void *playerAddress);
int Playerai_IsHealthBelowThreshold(struct SharedPlayer *object, s32 unused1);
#endif
