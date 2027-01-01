#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_VECTOR4F_H
#define COMMON_VECTOR4F_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/MTX.H"
#define RW_LOCALIZED_TEXT(fixed, eu_table, eu_x_table, language) (fixed)

#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/PLAYER_WHEELS.H"
/* SharedPlayer.hudMovers embeds the overlay movers, so their record must be complete here. */
#include "GFX/OVERLAY_SCRIPT_AND_TEXT_TABLE_VIEWS.H"


/* The places of the weapon wheel. */
enum { WEAPON_PLACES = 8 };

/* The rows of ammunition pools a player has: a pack weapon of the wheel draws on two at most, one for each mode. */
enum { WEAPON_POOL_ROWS = 2 * WEAPON_PLACES };

/* A pack weapon at one place of the wheel. */
typedef struct WeaponHeld {
    struct WeaponRecord *record; /* NULL for a place that never held one in this round */
    s16 number;
    s16 loaded; /* rounds before the next reload */
    u8 owned;
} WeaponHeld;

struct Pack_AmmoPool;

/* The rounds a player has of one ammunition pool of the packs. */
typedef struct PoolHeld {
    const struct Pack_AmmoPool *pool; /* NULL for a free row */
    s16 rounds;
} PoolHeld;

typedef struct PlayerDamageTimer {
    f32 m_DamagePerFrame;
    f32 m_FramesRemaining;
    void *m_pDamageSource;
    f32 m_TotalDamage;
    f32 m_DamageIssued;
    s32 m_bIsInflator;
} PlayerDamageTimer;

struct SharedPlayer;

struct Body;
struct Character;
struct EffectSlot;
struct Mode;
struct Model;
struct Profile;
struct Settings;
struct SharedPlayer;
struct Shared_Body;
struct Shared_Model;
struct StateInfo;
struct TeamInfo;
/* A player: its body actor, its weapon actor and the player state. One field per meaning, no view. */
struct SharedPlayer {
    LevelActor actor;
    LevelActor weapon;
    s32 controlKind;
    s32 playerIndex;
    Shared_PlayerSettingsRecord *record;
    struct GameplayCamera *view;
    s32 slot;
    s32 health;
    s16 fraction;
    s16 runType;
    s32 currentItem;
    s32 pendingItem;
    s16 ammo[AMMO_CLASS_COUNT]; /* one count per ammunition class */
    Shared_Slot slots[22];
    WeaponHeld packs[WEAPON_PLACES]; /* the pack weapons, by place of the wheel */
    PoolHeld pools[WEAPON_POOL_ROWS]; /* the pools they draw on, one row for each at most */
    s16 selectedWeapon;
    s16 queuedAction;
    s16 lastAction;
    s16 requestedWeapon;
    u32 trackEventBits;
    u8 eventCounters[2][6];
    s16 actionState;
    s16 previousActionState;
    s16 savedActionState;
    s16 respawnFrames;
    f32 stateTime;
    s32 savedStateTimer;
    s32 previousTimer;
    s32 stateTimer;
    f32 movementTimeScale;
    f32 shield;
    f32 secondEffectTime;
    f32 powerupCountdown;
    /* The input record of the pad: Shared_Input overlays these members, so they stay together in this order. */
    struct {
        _Alignas(void *) u8 tuning[16]; /* the input record starts here */
        struct ControllerProfile *controller;
        f32 stick;
        f32 pitchInput;
        f32 strafe;
        f32 liftInput;
        s32 inputFlags;
        s32 actionFlags;
        s32 previousInput;
        s32 heldInput;
        s32 buttonState;
    };
    _Alignas(void *) f32 movementSpeed; /* the first field past the input record */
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
    CVector3 requestedPosition;
    f32 cameraHeightOffset;
    f32 eyeLag; /* how far the eye stands over its place, PORT/PLAYER_EYE.H */
    f32 eyeSpeed;
    f32 movementRate;
    s32 icons;
    void *controllerOwner;
    s32 carried;
    CVector3 carriedPosition;
    CVector3 carriedVelocity;
    f32 pendingTime;
    void *candidateTarget;
    s32 target;
    f32 targetTimer;
    CVector3 targetPosition;
    CQuatern aimRotation;
    s32 zoomed;
    f32 smoothedZoom;
    f32 targetZoom;
    f32 modelState; /* elapsed travel time */
    f32 modelDistance;
    void *effectModel;
    CVector3 effectPosition;
    f32 reserve;
    /* The mount a player rides and its kind. The cartridge reads both and stores only a zero mount, so they keep the zero of
     * the cleared player array. */
    LevelActor *mount;
    s32 mountKind;
    struct Triple mountOffset;
    f32 rideTime;
    f32 bump;
    f32 surfaced;
    s32 collisionState;
    float periodicSeconds; /* time into the period of the ammunition drain */
    s32 sequenceBusy;
    f32 effectCountdown;
    s32 roundResetWordA;
    f32 roundEndWait;
    s32 animationId;
    s32 previousAnimationId;
    struct Shared_Effect effect;
    f32 rightAxisValue;
    CBarrel weaponWheel;
    CItemMenu toggleMenu;
    s32 selection;
    s32 choice;
    void *rumbleEffect; /* the rumble effect of the player, cleared when the weapon changes */
    s32 locked;
    s32 frozen;
    u32 firstHandle; /* voice handle of the primary attached sound, 0 for none */
    u32 startupSoundNode; /* voice handle of the secondary attached sound, 0 for none */
    f32 soundTime;
    s32 squadFrame;
    s32 countFrame;
    f32 jumpCooldown;
    f32 timeScaleCountdown;
    f32 timeScale;
    void *attachedEffect; /* the effect attached to the player, cleared on respawn */
    f32 glowDuration;
    f32 spin;
    s32 spinFrame; /* the image the weapon in hand names for its surfaces, or WEAPON_IMAGE_CYCLE */
    s32 spinStep; /* images spinFrame turns by, thirty times a second */
    float spinSeconds; /* time into the period of that turn */
    bool spinStepped; /* the last update turned spinFrame */
    u32 spinBuild; /* g_gameFrameCounter of the frame that turned it last */
    f32 zoom;
    CVector3 aimPosition;
    s32 zoomMode;
    s32 marker;
    s32 markerState;
    s32 projectileBase;
    s32 projectileIndex;
    struct EffectSlot *projectiles[2];
    u32 fxFlags;
    f32 fxTime;
    f32 fxSpeed;
    s32 fxStage;
    f32 fxLevel;
    struct CDLight_t *effectLights[3];
    struct SharedPlayer *killHistory[8];
    struct SharedPlayer *lastKiller;
    s32 deathReactionVariant;
    s32 materialEffectActive;
    s32 killHistoryTimers[8];
    f32 nameWidths[8];
    s32 laps;
    s32 lapTimer;
    float lapSeconds; /* time into the next count of lapTimer for a fighter of the network */
    u8 messageHistory[5][21];
    u8 fxColor[3];
    s32 historyIndex;
    struct ActionState *character;
    s32 weaponChanged;
    s32 secondaryChanged;
    s32 specialChanged;
    s32 roundResetWordB;
    s32 toggleState;
    f32 controllerTimer;
    void *held;
    void *parent;
    s32 messageIndex;
    s32 extraUses; /* extra uses spent by the owner of a special effect */
    u8 effectPayload[100];
    u8 participant; /* its id, and what G_ParticipantSeat of game/g_participant.h gave it */
    u8 side;
    u8 skill;
    u8 specialState;
    struct Profile *profile;
    struct AiController *aiController;
    PlayerDamageTimer damageTimers[5];
    CVector3 aimPoint;
    CVector3 aim;
    CVector3 aimNormal;
    s32 computerControlled;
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
    u16 forceMarkerCounter;
    void *previousPlayer;
    void *next;
    s32 scoreFrame;
    s32 impactTwistPending;
    struct SharedPlayer *lastCountRuleVictim;
    struct SharedPlayer *lastSquadVictim;
    s32 killHistoryTail;
    s32 killHistoryIndex;
    s32 messageNext;
    CVector3 smoothVelocity; /* eased velocity the camera and body follow */
    COverlay hudMovers[15]; /* on screen movers of the player HUD */
    /* Seconds into the running thirtieth of each thing of this player that steps thirty times a second. */
    f32 blinkSeconds;
    f32 varySeconds;
    f32 markerSeconds;
    f32 fuelSeconds;
    f32 idleSeconds;
    f32 overlaySeconds;
};


union func_80203908_S3_U124;
typedef union func_80203908_S3_U124 func_80203908_S3_U124;

union func_80203908_S3_U124;
union func_80203908_S3_U124 {
    f32 v0;
    s32 v1;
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


#define RW_LOCALIZED_TEXT(fixed, eu_table, eu_x_table, language) (fixed)


struct NavigationTrack;



#if defined(__has_include)
#endif
#endif
