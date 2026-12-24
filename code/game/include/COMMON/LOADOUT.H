#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_LOADOUT_H
#define COMMON_LOADOUT_H
struct SharedPlayer;
#include "TYPES.H"
#include "COMMON/ACTIVE.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"

/* Returns the most ammunition of a class a player can hold, and 0 for class -1, no ammunition. */
extern int Player_GetAmmoCapacity(SharedPlayer *player, int ammoClass);


struct CacheResourceBlockView;





struct CacheResourceBlockView;




extern f32 Playerai_GetSequenceFade(SharedPlayer *rampState);



extern float g_playerOwnerHeightScale;



extern int Playerai_SetPositionAndFloor(void *player, void *newPosition);

extern void Playerai_UpdateHeldWeaponPose(void *player);



extern float g_playerNearestLiveDistanceLimit;




extern void Playerai_StopActiveEffect(Shared_Effect *effect);


extern void Playerai_SetAllPlayerTimeScales(char *object, f32 timeScale);



extern float g_playerUndefinedActorHeight;











extern float g_playerDefaultOwnerHeight;
#if defined(__has_include)
#endif
#endif
