#include "PORT/PTR_OPS.H"
#line 1
#include "COMMON/PARTICLE_LIGHTING.H"
#ifndef COMMON_OBJRECV5_H
#define COMMON_OBJRECV5_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/MULTIPLAYEROPTIONS.H"

extern float g_playerTargetFacingTurnThreshold;

extern float g_playerTargetFacingBodyYawPeriod;



#include "GAME/PLAYER_RULES.H"

struct CacheResourceBlockView;

extern float g_playerMatchCountdownDigitLimit;

extern float g_playerTargetFacingPositiveWrapThreshold;

struct HudGlobals;
struct HudGlobals {
    u8 fade;
    u8 reserved;
    u8 state;
};




extern float g_playerTargetFacingBodyYawThreshold;




extern float g_playerTargetFacingYawPeriod;



extern float g_playerMatchCountdownDigitOffsets[2];

struct Body;
struct Character;
struct Model;
struct Profile;
struct Shared_Body;
struct Shared_Model;
struct StateInfo;
struct TeamInfo;

struct LevelActor;
extern void Playerai_UpdateMountedMovement(SharedPlayer *player,struct LevelActor *body);









extern float g_playerTargetFacingNegativeWrapThreshold;










struct HudGlobals;
typedef struct HudGlobals HudGlobals;

struct Body;
struct Character;
struct Model;
struct Profile;
struct Shared_Body;
struct Shared_Model;
struct StateInfo;
struct TeamInfo;

struct TransientPlayerDamagePacket;
struct TransientPlayerDamagePacket {
    void *source;
#line 374
    int amount;
};




struct Body;
struct Model;
struct Profile;
struct Shared_Body;
struct Shared_Model;
struct StateInfo;
struct TeamInfo;







struct TransientPlayerDamagePacket;
typedef struct TransientPlayerDamagePacket TransientPlayerDamagePacket;

struct CPlayerPool_t;
extern s32 Playerai_FindHighestScoringPlayerIndex(struct CPlayerPool_t *game);

extern float g_playerMatchCountdownDigitScales[2];

extern float g_playerMatchCountdownTimeScale;

union PlayerResourceHandle;
typedef union PlayerResourceHandle PlayerResourceHandle;

union PlayerResourceHandle;
union PlayerResourceHandle {
    void *v0;
#line 477
    s32 v1;
};

struct CacheResourceBlockView;

extern float g_playerMatchCountdownFractionLimit;

struct SharedPlayer;



extern f32 g_playerRideViewAngleParameters[6];
extern Tuning g_playerRideMovementParameters[2];
extern CVector3 g_playerRideOffset;

extern char s_playersText[];

void Playerai_ClearPlayerResetFlags(char *);
void Playerai_ResetAllPlayerHealth(void *);
s32 Playerai_CountEligiblePlayers(char *);
extern s32 g_pickupSavedMusicPlaybackEnabled;

extern void Gobjinst_UpdateModelBounds(void *actorStorage, void *model);

extern void Playerai_AddReactionReserve(struct SharedPlayer *actor, f32 amount, void *source);

extern void Playerai_DrawCachedModelAndShadow(void *actorIn, s32 shadowMode);
extern s32 Gobjinst_BuildAnimatedPose(void *actorStorage, s32 resourceRequestMode);
struct WeaponMenuView;
#if defined(__has_include)
#endif
#endif
