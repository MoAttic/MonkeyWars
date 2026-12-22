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



struct Rules;
#include "GAME/PLAYER_RULES.H"

struct Scores;
struct Scores {
    char pad[0x1c];
    short score[8];
};
struct Scores;

struct Root;
struct Root {
    char pad[0x20];
    void *players;
#line 42
};

struct Stats;
typedef struct Stats Stats;

struct CacheResourceBlockView;

extern float g_playerMatchCountdownDigitLimit;

extern float g_playerTargetFacingPositiveWrapThreshold;

struct HudGlobals;
struct HudGlobals {
    u8 fade;
    u8 reserved;
    u8 state;
};


struct SubActor;
struct SubActor {
    char pad0[4];
    s16 score; /* +0x04: Player_CheckScoreLimit tests it against the score limit */
    char pad6[0x8F - 6];
    u8 waitingRequest;
    u8 waitState;
};


struct PlayerProfileView;
struct PlayerProfileView {
    char pad0[146];
    u8 reservedByte;
    u8 difficulty;
};
struct PlayerProfileView;


struct Rules;


struct Round;
typedef struct Round Round;

extern float g_playerTargetFacingBodyYawThreshold;




extern float g_playerTargetFacingYawPeriod;

struct WorldWeaponsUpdateWorldPlayers;
struct WorldWeaponsUpdateWorldPlayers {
    char pad0[0x20];
    void *players;
#line 148
    char pad24[0x40 - 0x24];
    s32 spin;
};


struct Receiver;
struct Receiver {
    char pad[0x5A4];
    s32 index;
    s32 amount;
};


extern float g_playerMatchCountdownDigitOffsets[2];

struct CPlayerDamageOverTime_t;
struct CPlayerDamageOverTime_t {
    char pad0[0x4];
    f32 m_FramesRemaining;
    char pad4[0x8 - 0x4 - sizeof(f32)];
    void *m_pDamageSource;
#line 171
#line 172
    f32 m_TotalDamage;
    char padC[0x10 - 0xC - sizeof(f32)];
    f32 m_DamageIssued;
    char pad10[0x14 - 0x10 - sizeof(f32)];
    s32 m_bIsInflator;
};

struct SubActor;
typedef struct SubActor SubActor;



struct Body;
struct Character;
struct Controller;
struct Ctrl;
struct Mode;
struct Model;
struct Mount;
struct Profile;
struct Record;
struct PlayerProfileStatusView;
struct Rider;
struct Settings;
struct Shared_Body;
struct Shared_Hud;
struct Shared_Model;
struct Shared_Profile;
struct Shared_StateInfo;
struct Shared_Voice;
struct StateInfo;
struct TeamInfo;

struct PlayerWorldActorTables;
struct PlayerWorldActorTables {
    char pad0[0x20];
    void *players;
#line 211
};


struct LevelActor;
extern void Playerai_UpdateMountedMovement(SharedPlayer *player,struct LevelActor *body);

struct ViewState;
struct ViewState {
    u8 bytes[668];
    f32 width;
    f32 height;
};






struct CPlayerDamageOverTime_t;
typedef struct CPlayerDamageOverTime_t CPlayerDamageOverTime;

struct Game;
struct Game {
    s32 state;
    char pad4[0x24 - 0x4];
    Rules rules;
};


struct FadeEmitterView;
typedef struct FadeEmitterView FadeEmitterView;

struct SubActor;

struct Receiver;
typedef struct Receiver Receiver;



extern float g_playerTargetFacingNegativeWrapThreshold;





extern float g_playerMatchCountdownCenterXScale;





struct HudGlobals;
typedef struct HudGlobals HudGlobals;

struct FadeEmitterView;
struct FadeEmitterView {
    char pad0[0x128];
    Triple position;
};

struct Body;
struct Character;
struct Controller;
struct Controls;
struct Ctrl;
struct Mode;
struct Model;
struct Mount;
struct Profile;
struct Record;
struct Rider;
struct Settings;
struct Shared_Body;
struct Shared_Hud;
struct Shared_Model;
struct Shared_Profile;
struct Shared_StateInfo;
struct Shared_Voice;
struct StateInfo;
struct TeamInfo;
struct FadeEmitterView;

struct Game;
typedef struct Game Game;


struct TransientPlayerDamagePacket;
struct TransientPlayerDamagePacket {
    void *source;
#line 374
    int amount;
};

struct WorldWeaponsUpdateWorldPlayers;
typedef struct WorldWeaponsUpdateWorldPlayers WorldWeaponsUpdateWorldPlayers;

struct Stats;
struct Stats {
    char pad0[0x3C];
    s16 kills[8];
};




extern float g_playerMatchCountdownSpriteScale;



struct Body;
struct Controller;
struct Controls;
struct Ctrl;
struct Desc;
struct Mode;
struct Model;
struct Mount;
struct Profile;
struct Record;
struct Rider;
struct Settings;
struct Shared_Body;
struct Shared_Hud;
struct Shared_Model;
struct Shared_Profile;
struct Shared_StateInfo;
struct Shared_Voice;
struct StateInfo;
struct TeamInfo;







struct TransientPlayerDamagePacket;
typedef struct TransientPlayerDamagePacket TransientPlayerDamagePacket;

struct ViewState;
typedef struct ViewState ViewState;

struct Root;
typedef struct Root Root;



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

struct PlayerWorldActorTables;
typedef struct PlayerWorldActorTables PlayerWorldActorTables;




extern float g_playerMatchCountdownFractionLimit;




struct Round;
struct Round {
    char pad0[0x20];
    void *players;
#line 578
};



struct SharedPlayer;

#line 587
typedef struct { u8 pad0[0x20]; void *head; } ForcePlayerList;
#line 588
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
