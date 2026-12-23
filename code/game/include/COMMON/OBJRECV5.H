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

struct Receiver;
struct Receiver {
    char pad[0x5A4];
    s32 index;
    s32 amount;
};


extern float g_playerMatchCountdownDigitOffsets[2];

struct Body;
struct Character;
struct Model;
struct Mount;
struct Profile;
struct Record;
struct PlayerProfileStatusView;
struct Rider;
struct Shared_Body;
struct Shared_Model;
struct Shared_Profile;
struct StateInfo;
struct TeamInfo;

struct LevelActor;
extern void Playerai_UpdateMountedMovement(SharedPlayer *player,struct LevelActor *body);

struct ViewState;
struct ViewState {
    u8 bytes[668];
    f32 width;
    f32 height;
};






struct Receiver;
typedef struct Receiver Receiver;



extern float g_playerTargetFacingNegativeWrapThreshold;





extern float g_playerMatchCountdownCenterXScale;





struct HudGlobals;
typedef struct HudGlobals HudGlobals;

struct Body;
struct Character;
struct Controls;
struct Model;
struct Mount;
struct Profile;
struct Record;
struct Rider;
struct Shared_Body;
struct Shared_Model;
struct Shared_Profile;
struct StateInfo;
struct TeamInfo;

struct TransientPlayerDamagePacket;
struct TransientPlayerDamagePacket {
    void *source;
#line 374
    int amount;
};

extern float g_playerMatchCountdownSpriteScale;



struct Body;
struct Controls;
struct Desc;
struct Model;
struct Mount;
struct Profile;
struct Record;
struct Rider;
struct Shared_Body;
struct Shared_Model;
struct Shared_Profile;
struct StateInfo;
struct TeamInfo;







struct TransientPlayerDamagePacket;
typedef struct TransientPlayerDamagePacket TransientPlayerDamagePacket;

struct ViewState;
typedef struct ViewState ViewState;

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


typedef struct { u8 pad0[8]; CVector3 position; u8 pad14[8]; CVector3 velocity; u8 pad28[0x14C]; CVector3 direction; } ForceBody;

extern char g_playerRideViewAngleParameters;
extern SharedMovement g_playerRideMovementParameters[2];
extern CVector3 g_playerRideOffset;

extern char s_playersText[];

void Playerai_ClearPlayerResetFlags(char *);
void Playerai_ResetAllPlayerHealth(void *);
s32 Playerai_CountEligiblePlayers(char *);
extern f32 g_fragTagRotatingBannerHalfWidth;
extern f32 g_fragTagRotatingBannerSize;
extern f32 g_fragTagRotatingViewCenterScale;
extern f32 g_fragTagRotatingViewIconOffset;
extern f32 g_fragTagChosenViewCenterScale;
extern f32 g_fragTagChosenViewIconOffset;
extern f32 g_fragTagChosenBannerHalfWidth;
extern f32 g_fragTagChosenBannerSize;
extern s32 g_pickupSavedMusicPlaybackEnabled;

extern void Gobjinst_UpdateModelBounds(void *actorStorage, void *model);

extern void Playerai_AddReactionReserve(void *actor, f32 amount, void *source);

extern void Playerai_DrawCachedModelAndShadow(void *actorIn, s32 shadowMode);
extern s32 Gobjinst_BuildAnimatedPose(void *actorStorage, s32 resourceRequestMode);
struct WeaponMenuView;
#if defined(__has_include)
#endif
#endif
