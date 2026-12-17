#ifndef COMMON_RESOURCELOADSTATE_H
#define COMMON_RESOURCELOADSTATE_H
#include "TYPES.H"
#include "COMMON/AIPROFILE.H"


extern float g_playerMovementForwardAnimationThreshold;

struct FragTagRespawnActorView;
typedef struct FragTagRespawnActorView FragTagRespawnActorView;

struct FragTagRespawnActorView;



struct PlayerRespawnHealthView;
typedef struct PlayerRespawnHealthView PlayerRespawnHealthView;







struct PlayerProfileStorage;



















extern float g_playerSurfaceAudioBaseLevel;




struct PlayerRespawnHealthView;






extern float g_playerSurfaceAudioHeightScale;



extern float g_playerMovementReverseAnimationThreshold;



struct PlayerProfileStorage;
typedef struct PlayerProfileStorage PlayerProfileStorage;


struct PlayerProfileStorage;

extern float g_playerSurfaceAudioHeightThreshold;


#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_weaponInfoByType[];
#else
#line 74
extern void *g_weaponInfoByType[];
#endif
#endif
