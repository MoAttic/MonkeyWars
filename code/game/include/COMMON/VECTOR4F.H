#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_VECTOR4F_H
#define COMMON_VECTOR4F_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/MTX.H"
#if defined(VERSION_EU) || defined(VERSION_EU_X)
#if defined(VERSION_EU_X)
#define RW_LOCALIZED_TEXT(fixed, eu_table, eu_x_table, language) ((eu_x_table)[language])
#else
#define RW_LOCALIZED_TEXT(fixed, eu_table, eu_x_table, language) ((eu_table)[language])
#endif
#else
#define RW_LOCALIZED_TEXT(fixed, eu_table, eu_x_table, language) (fixed)
#endif

#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/PLAYER_WHEELS.H"
/* SharedPlayer.hudMovers embeds the overlay movers, so their record must be complete here. */
#include "GFX/OVERLAY_SCRIPT_AND_TEXT_TABLE_VIEWS.H"

struct CompactOptionsPageView;
struct CompactOptionsPageView {
    char pad0[0xC];
    s32 flagWord;
};

struct Hook;
struct Hook {
    char pad[8];
    void *fn;
#line 45
};

struct Hook;
typedef struct Hook Hook;

struct SharedPlayer;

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
struct TurretRiderTargetView;
struct Settings;
struct SharedPlayer;
struct Shared_Body;
struct Shared_Hud;
struct Shared_Model;
struct Shared_Profile;
struct Shared_StateInfo;
struct Shared_Voice;
struct StateInfo;
struct TeamInfo;
/* A player: its body actor, its weapon actor and the player state. One field per meaning, no view. */
struct SharedPlayer {
    LevelActor actor;
    LevelActor weapon;
    s32 controlKind;
    s32 playerIndex;
    void *record;
    void *view;
    s32 slot;
    s32 health;
    s16 fraction;
    s16 runType;
    s32 currentItem;
    s32 pendingItem;
    s16 ammo[4];
    s16 actionEnabled;
    Shared_Slot slots[22];
    s16 selectedWeapon;
    s16 queuedAction;
    s16 lastAction;
    u32 trackEventBits;
    u8 eventCounters[2][6];
    s16 actionState;
    s16 previousActionState;
    s16 savedActionState;
    f32 stateTime;
    s32 savedStateTimer;
    s32 previousTimer;
    s32 stateTimer;
    f32 movementTimeScale;
    f32 shield;
    f32 secondEffectTime;
    f32 powerupCountdown;
    void *rangeNodes[3];
    u8 tuning[16];
    void *controller;
    f32 stick;
    f32 pitchInput;
    f32 strafe;
    f32 liftInput;
    s32 inputFlags;
    s32 actionFlags;
    s32 heldInput;
    f32 movementSpeed;
    f32 sideSpeed;
    f32 verticalSpeed;
    f32 lastVerticalSpeed;
    s32 onGround;
    f32 forwardBoostSpeed;
    f32 boostStrength;
    f32 boostCooldown;
    f32 strideSign;
    f32 jumpDelay;
    CVector3 movementPosition;
    f32 heightDelta;
    CVector3 previousTargetPosition;
    f32 lift;
    f32 viewPitch;
    f32 state70C;
    f32 state710;
    f32 state714;
    f32 crouch;
    s32 forceCrouch;
    f32 swim;
    f32 pitch;
    f32 kickPitch;
    f32 strideRoll;
    f32 sway[3];
    CVector3 weaponOffset;
    CVector3 velocity;
    f32 velocityScale;
    f32 bobStrength;
    f32 bobSpeed;
    CQuatern cameraOrientation;
    s16 requestedWeapon;
    CVector3 requestedPosition;
    f32 cameraHeightOffset;
    f32 movementRate;
    s32 icons;
    f32 controllerTimer;
    void *controllerOwner;
    s32 carried;
    CVector3 carriedPosition;
    CVector3 carriedVelocity;
    void *candidateTarget;
    s32 target;
    f32 targetTimer;
    CVector3 targetPosition;
    CQuatern aimRotation;
    s32 zoomed;
    f32 smoothedZoom;
    f32 targetZoom;
    s32 modelState;
    f32 modelDistance;
    void *effectModel;
    CVector3 effectPosition;
    void *mount;
    s32 mountKind;
    struct Triple mountOffset;
    f32 rideTime;
    f32 bump;
    s32 surfaced;
    s32 collisionState;
    s32 periodicTick;
    s32 sequenceBusy;
    f32 effectCountdown;
    s32 roundResetWordA;
    f32 roundEndWait;
    s32 animationId;
    s32 previousAnimationId;
    struct Shared_Effect effect;
    CBarrel weaponWheel;
    s32 weaponLocked;
    s32 pendingWeapon;
    TeamMenu teamWheel;
    CItemMenu toggleMenu;
    s32 selection;
    s32 choice;
    void *rumbleEffect; /* the rumble effect of the player, cleared when the weapon changes */
    s32 locked;
    s32 frozen;
    void *firstHandle;
    void *startupSoundNode;
    f32 soundTime;
    s32 squadFrame;
    s32 countFrame;
    f32 jumpCooldown;
    f32 timeScaleCountdown;
    f32 timeScale;
    f32 pendingTime;
    void *attachedEffect; /* the effect attached to the player, cleared on respawn */
    f32 glowDuration;
    f32 spin;
    s32 spinFrame;
    f32 zoom;
    CVector3 aimPosition;
    s32 zoomMode;
    s32 marker;
    s32 markerState;
    s32 projectileBase;
    s32 projectileIndex;
    void *projectiles[2];
    u32 fxFlags;
    f32 fxTime;
    f32 fxSpeed;
    s32 fxStage;
    u8 fxColor[3];
    f32 fxLevel;
    f32 rightAxisValue;
    void *effectLights[3];
    f32 reserve;
    struct SharedPlayer *killHistory[8];
    struct SharedPlayer *lastKiller;
    s32 deathReactionVariant;
    s32 materialEffectActive;
    s32 killHistoryTimers[8];
    f32 nameWidths[8];
    s32 laps;
    s32 lapTimer;
    u8 messageHistory[5][21];
    s32 historyIndex;
    void *character;
    s32 weaponChanged;
    s32 secondaryChanged;
    s32 specialChanged;
    u8 specialState;
    s32 roundResetWordB;
    s32 toggleState;
    void *held;
    void *parent;
    s32 messageIndex;
    s32 extraUses; /* extra uses spent by the owner of a special effect */
    u8 effectPayload[100];
    s32 computerControlled;
    void *aiController;
    CVector3 aimPoint;
    CVector3 aim;
    CVector3 aimNormal;
    void *aimTarget;
    Matrix beams[2];
    Matrix lasers[2];
    Matrix dots[2];
    f32 markerTransform[16];
    Matrix aimMarkerViews[2];
    f32 turnAccumulator;
    CVector3 resetPosition;
    s32 score;
    u16 pendingBonus;
    void *previousPlayer;
    void *next;
    s32 scoreFrame;
    s32 impactTwistPending;
    struct SharedPlayer *lastCountRuleVictim;
    struct SharedPlayer *lastSquadVictim;
    s32 killHistoryTail;
    s32 killHistoryIndex;
    u16 forceMarkerCounter;
    s32 messageNext;
    s32 shots;
    CQuatern rotation;
    CVector3 smoothVelocity; /* eased velocity the camera and body follow */
    COverlay hudMovers[15]; /* on screen movers of the player HUD */
};

struct TurretRiderTargetView {
    char pad0[0x80];
    void *target;
#line 1529
    char pad84[0x18];
    f32 heading; /* 0x9C */
    char padA0[0x88];
    union {
        CVector3 position;
        struct {
            char pad128[8];
            CVector3 aim;
        };
    };
};

union func_80203908_S3_U124;
typedef union func_80203908_S3_U124 func_80203908_S3_U124;

union func_80203908_S3_U124;
union func_80203908_S3_U124 {
    f32 v0;
    s32 v1;
};

struct SliderTransitionView;
typedef struct SliderTransitionView SliderTransitionView;

struct SettingsE;
struct SettingsE {
    char pad0[0xD];
    u8 players;
};

struct SliderStepRecord;
struct SliderStepRecord {
    char pad0[0x54];
    s32 activeState;
};

struct Info;
typedef struct Info Info;

struct Info;
struct Info {
    unsigned char raw[20];
    f32 scale; /* 0x14: waypoint response scale */
};

struct Shared_Entity;
struct Shared_Variant;

struct PaddedFloatView;
typedef struct PaddedFloatView PaddedFloatView;

struct PaddedFloatView;
struct PaddedFloatView {
    char pad0[0x4];
    f32 value;
};

struct EffectSpawnModeView;

struct SliderStepRecord;
typedef struct SliderStepRecord SliderStepRecord;

struct ActorEffectEventView;
struct ActorEffectEventView {
    char pad0[0x4];
    s32 eventIndex;
    char pad4[0x8 - 0x4 - sizeof(s32)];
    void *actor;
#line 1709
};

#if defined(VERSION_EU) || defined(VERSION_EU_X)
#if defined(VERSION_EU_X)
#define RW_LOCALIZED_TEXT(fixed, eu_table, eu_x_table, language) ((eu_x_table)[language])
#else
#define RW_LOCALIZED_TEXT(fixed, eu_table, eu_x_table, language) ((eu_table)[language])
#endif
#else
#define RW_LOCALIZED_TEXT(fixed, eu_table, eu_x_table, language) (fixed)
#endif

struct ActorEffectEventView;
typedef struct ActorEffectEventView ActorEffectEventView;

struct SliderTransitionView;
struct SliderTransitionView {
    char pad0[0x58];
    s32 modeState;
};

struct SettingsE;
typedef struct SettingsE SettingsE;

struct NavigationTrack;

struct CompactOptionsPageView;
typedef struct CompactOptionsPageView CompactOptionsPageView;

struct EffectSpawnModeView;
typedef struct EffectSpawnModeView EffectSpawnModeView;

#if defined(__has_include)
#endif
#endif
