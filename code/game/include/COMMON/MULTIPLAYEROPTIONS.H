#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_MULTIPLAYEROPTIONS_H
#define COMMON_MULTIPLAYEROPTIONS_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
struct SharedPlayer;

struct PlayerBodyMotionView;
struct PlayerBodyMotionView {
    char pad0[0x8];
    CVector3 position;
    char pad14[0xc];
    f32 verticalSpeed;
    char pad24[0x14];
    s32 inputFlags;
};

extern float g_movementHealthRegenerationSpeedScale;


struct BodyPlayerUpdateStandingState;
struct BodyPlayerUpdateStandingState {
    char pad0[8];
    s32 x;
    s32 y;
    s32 z;
    char pad14[0x18 - 0x14];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr surface;
#else
#line 31
    LinkedWorldFlagsView *surface;
#endif
#line 32
    char pad1C[0x20 - 0x1C];
    s32 stroke;
    char pad24[0x38 - 0x24];
    s32 flags;
    char pad3C[0x6C - 0x3C];
    f32 heading;
};

struct PlayerSequenceActorView;
struct PlayerSequenceActorView {
    char pad0[0x14];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr modelRecordIndexPointer;
#else
#line 43
    u16 * modelRecordIndexPointer;
#endif
#line 44
#if __SIZEOF_POINTER__ > 4
    char pad14[0x50 - 0x14 - sizeof(N64cGuestPtr)];
#else
#line 44
    char pad14[0x50 - 0x14 - sizeof(u16*)];
#endif
#line 45
    f32 scaleX;
    char pad50[0x54 - 0x50 - sizeof(f32)];
    f32 scaleY;
    char pad54[0x58 - 0x54 - sizeof(f32)];
    f32 scaleZ;
    char pad58[0x5DC - 0x58 - sizeof(f32)];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr view;
#else
#line 51
    void * view;
#endif
#line 52
#if __SIZEOF_POINTER__ > 4
    char pad5DC[0x664 - 0x5DC - sizeof(N64cGuestPtr)];
#else
#line 52
    char pad5DC[0x664 - 0x5DC - sizeof(void*)];
#endif
#line 53
    u32 stateFlags;
    char pad664[0x850 - 0x664 - sizeof(u32)];
    s32 sequenceEnabled;
};

struct BodyPlayerUpdateWadingState;
struct BodyPlayerUpdateWadingState {
    char pad0[8];
    s32 x;
    s32 y;
    s32 z;
    char pad14[0x18 - 0x14];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr surface;
#else
#line 65
    LinkedWorldFlagsView *surface;
#endif
#line 66
    char pad1C[0x20 - 0x1C];
    s32 stroke;
    char pad24[0x38 - 0x24];
    s32 flags;
};

struct BodyPlayerUpdateWadingState;
struct Character;
struct Controller;
struct Controls;
struct Ctrl;
struct Held;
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
struct View;

struct Body;
struct Character;
struct Controller;
struct Controls;
struct Ctrl;
struct Held;
struct Mode;
struct Model;
struct Mount;
struct Profile;
struct Record;
struct Rider;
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
struct View;
/* This transition uses the canonical player record; its original fields have identical offsets. */

struct PlayerRespawnBodyView;
struct PlayerRespawnBodyView {
    char pad0[0x1C];
    s32 motion[3];
};
struct PlayerRespawnBodyView;
struct Character;
struct Controller;
struct Controls;
struct Ctrl;
struct Held;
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

struct TargetLockAttackerView;
struct TargetLockAttackerView {
    char pad0[0x170];
    s8 targetProbeState;
    char pad170[0x4BD];
    s16 weaponId;
};


struct MovementDescriptor;
typedef struct MovementDescriptor MovementDescriptor;

struct Body;
struct Character;
struct Controller;
struct Controls;
struct Ctrl;
struct Held;
struct Mode;
struct Model;
struct Mount;
struct Profile;
struct Record;
struct Rider;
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
struct View;
/* Movement and transition share the canonical player record. */

struct BodyPlayerUpdateFloatingState;
struct BodyPlayerUpdateFloatingState {
    char pad0[8];
    s32 x;
    s32 y;
    s32 z;
    char pad14[0x20 - 0x14];
    s32 stroke;
    char pad24[0x38 - 0x24];
    s32 flags;
};

struct BodyPlayerUpdateFloatingState;
struct Character;
struct Controller;
struct Controls;
struct Ctrl;
struct Held;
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
struct View;


struct PlayerGroundContactView;
struct PlayerGroundContactView {
    char pad0[0x30];
    f32 speedFactor;
    char pad30[0x52 - 0x30 - sizeof(f32)];
    u16 flags;
};

extern float g_playerDebugThrowHeadingOffset;

extern float g_playerFlyVerticalSpeedDecay;

struct Tuning;
struct Tuning {
    char pad0[0x22];
    s16 strokeSound;
};

struct PlayerWeaponsUpdatePlayerCamera;
typedef struct PlayerWeaponsUpdatePlayerCamera PlayerWeaponsUpdatePlayerCamera;

extern float g_playerFlyNegativeYawPeriod;


struct MovementDescriptor;
/* The definition kind selects the word-health or halfword-health payload. */
#include "COMMON/ACTOR_DEFINITION.H"
typedef struct ActorHealthDefinition {
    ActorDefinitionHeader header;
    s32 health;
} ActorHealthDefinition;
typedef struct PickupHealthDefinition {
    ActorDefinitionHeader header;
    s16 health;
} PickupHealthDefinition;
struct MovementDescriptor {
    ActorHealthDefinition body;
    f32 speed;
    u8 pad20[0x20];
    u8 secondaryLevel;
    u8 level;
};

struct PlayerWeaponsUpdatePlayerCamera;
struct PlayerWeaponsUpdatePlayerCamera {
    char pad0[0x5D0];
    s32 cameraMode;
    char pad5D4[0x5DC - 0x5D4];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr view;
#else
#line 268
    void *view;
#endif
#line 269
    char pad5E0[0x6AC - 0x5E0];
    s32 input;
    char pad6B0[0x708 - 0x6B0];
    f32 pitchBase;
    char pad70C[0x718 - 0x70C];
    f32 crouch;
    char pad71C[0x720 - 0x71C];
    f32 duck;
    f32 angles[3];
    f32 sway[3];
    f32 eye[3];
    char pad748[0x780 - 0x748];
    f32 eyeOffset;
    char pad784[0x7EC - 0x784];
    f32 zoom;
};

struct BodyWeaponsUpdatePlayerCamera;
struct BodyWeaponsUpdatePlayerCamera {
    char pad0[8];
    f32 x;
    f32 y;
    f32 z;
    s32 room;
    char pad18[0x5C - 0x18];
    Shared_Quad rotation;
    f32 heading;
};

struct PlayerRespawnBodyView;
typedef struct PlayerRespawnBodyView PlayerRespawnBodyView;


struct SharedMovement;
typedef struct SharedMovement SharedMovement;

extern float g_playerFlyYawInputScale[2];

struct PlayerFlyBodyView;
typedef struct PlayerFlyBodyView PlayerFlyBodyView;


struct Tuning;
typedef struct Tuning Tuning;


struct PlayerFlyModeView;
typedef struct PlayerFlyModeView PlayerFlyModeView;


extern float g_playerFlyStrafeSpeedDecay;

struct Shared_HudPlayer;
typedef struct Shared_HudPlayer Shared_HudPlayer;

struct PlayerViewSavedBytes;
struct PlayerViewSavedBytes {
    unsigned char padding_0[1312];
    u8 savedByte;
};

struct Desc;
typedef struct Desc Desc;



struct PlayerSequenceResourceView;
struct PlayerSequenceResourceView {
    char pad0[0x44];
    u32 resourceFlagBits;
    char pad44[0xFC - 0x44 - sizeof(u32)];
    f32 scaleX;
    char padFC[0x100 - 0xFC - sizeof(f32)];
    f32 scaleY;
    char pad100[0x104 - 0x100 - sizeof(f32)];
    f32 scaleZ;
};

struct PlayerSequenceResourceView;
typedef struct PlayerSequenceResourceView PlayerSequenceResourceView;

struct TargetLockAttackerView;
typedef struct TargetLockAttackerView TargetLockAttackerView;

struct PlayerGroundContactView;
typedef struct PlayerGroundContactView PlayerGroundContactView;

struct Desc;

extern float g_playerFlyPositiveYawPeriod;

extern float g_playerFlyLeftSpeedScale;

extern float g_movementHealthRegenerationSpeedThreshold;


struct TargetLockTargetView;
typedef struct TargetLockTargetView TargetLockTargetView;

extern float g_playerFlyForwardSpeedDecay;

extern float g_playerFlyRightSpeedScale;

struct Body;
struct Character;
struct Controller;
struct Controls;
struct Ctrl;
struct Held;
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
struct View;

struct Shared_HudOwner;
struct Shared_HudOwner {
    char pad0[0x4];
    s16 score;
    s16 count;
    char pad8[0x7C];
    char name[11];
    u8 active;
    char pad90[0x2];
    u8 team;
};
struct Shared_HudOwner;
struct Shared_HudPlayer;
struct Shared_HudPlayer {
    char pad0[0xE4];
    u16 kind;
    char padE6[0x4F2];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr owner;
#else
#line 412
    struct Shared_HudOwner *owner;
#endif
#line 413
    char pad5DC[0x8];
    s32 health;
    char pad5E8[0x2];
    s16 lives;
    char pad5EC[0xC];
    s16 ammo;
    char pad5FA[0x34];
    s16 weapon;
    char pad630[0x248];
    char effect[192];
    char strokes[916];
    char trails[116];
    char marks[236];
    char anim0[60];
    char anim1[60];
    char anim2[60];
    char anim3[16];
    f32 healthX;
    f32 healthY;
    char padEF8[0x24];
    s32 livesAnim;
    char padF20[0x4];
    s32 livesShown;
    char padF28[0x4];
    f32 livesX;
    f32 livesY;
    char padF34[0x20];
    s32 livesLast;
    char anim5[240];
    s32 scoreAnim;
    char pad104C[0x4];
    u32 scoreState;
    char pad1054[0x4];
    f32 scoreX;
    f32 scoreY;
    char pad1060[0x1C];
    f32 alpha;
    s32 scoreLast;
    s32 countAnim;
    char pad1088[0x4];
    u32 countState;
    char pad1090[0x4];
    f32 countX;
    f32 countY;
    char pad109C[0x20];
    s32 countLast;
    s32 squadAnim;
    char pad10C4[0x4];
    u32 squadState;
    char pad10CC[0x4];
    f32 squadX;
    f32 squadY;
    char pad10D8[0x20];
    s32 squadLast;
    char pad10FC[0x8];
    s32 flashState;
    char pad1108[0x28];
    f32 flashAlpha;
    s32 flashHealth;
    char pad1138[0x8];
    s32 iconState;
    char pad1144[0x28];
    f32 iconAlpha;
    s32 iconLast;
    char pad1174[0x8];
    s32 statusState;
    char pad1180[0x28];
    f32 statusAlpha;
    s32 statusLast;
    char pad11B0[0x1C];
    s32 scoreFrame;
    s32 squadFrame;
    s32 countFrame;
    f32 hurt;
    char pad11DC[0x8];
    f32 boost;
    char pad11E8[0x44];
    s32 fxFlags;
    f32 fxTime;
    char pad1234[0x4];
    s32 fxStage;
    char pad123C[0x84];
    f32 zoom;
    char pad12C4[0x8];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr names[8];
#else
#line 497
    struct Shared_HudPlayer *names[8];
#endif
#line 498
    char pad12EC[0x8];
    s32 nameFades[8];
    f32 nameWidths[8];
    s32 nameTail;
    s32 nameHead;
    s32 lifeCount;
    char pad1340[0x110];
    s32 hideLives;
};

struct PlayerSequenceActorView;
typedef struct PlayerSequenceActorView PlayerSequenceActorView;

extern float g_playerFlyPitchInputScale[2];


struct BodyPlayerUpdateStandingState;
struct Character;
struct Controller;
struct Controls;
struct Ctrl;
struct Held;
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
struct View;

extern float g_playerFlyRiseAcceleration;

struct View;

struct BodyWeaponsUpdatePlayerCamera;
typedef struct BodyWeaponsUpdatePlayerCamera BodyWeaponsUpdatePlayerCamera;

struct SharedMovement;
struct SharedMovement {
    f32 acceleration;
    f32 speedLimit;
    f32 speedDecay;
    f32 strafeAccelerationOrBoostSpeed;
    f32 strafeLimitOrBoostDecay;
    f32 strafeDecayOrLiftAcceleration;
    f32 boostSpeedOrLiftLimit;
    f32 boostDecayOrLiftImpulse;
    char pad20[0x2];
    s16 boostSoundId;
};

extern float g_playerDebugThrowDistance;

extern float g_hudPlayerMarkerHorizontalOffsets[];

struct BodyPlayerUpdateFloatingState;
typedef struct BodyPlayerUpdateFloatingState BodyPlayerUpdateFloatingState;

struct Body;
struct Character;
struct Controller;
struct Controls;
struct Ctrl;
struct Held;
struct Mode;
struct ModelBlend;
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
struct View;

extern float g_playerFlyReverseSpeedScale;

struct Body;
struct Character;
struct Controller;
struct Controls;
struct Ctrl;
struct Held;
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
struct View;

struct PlayerFlyModeView;
struct PlayerFlyModeView {
    char pad0[0x5DC];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr view;
#else
#line 616
    void *view;
#endif
#line 617
    char pad5E0[0x650 - 0x5E0];
    s16 action;
    char pad652[0x698 - 0x652];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr controller;
#else
#line 620
    void *controller;
#endif
#line 621
    char pad69C[0x6A4 - 0x69C];
    f32 forwardInput;
    f32 lateralInput;
    s32 motionFlags;
    s32 inputFlags;
    char pad6B4[0x6C0 - 0x6B4];
    f32 forwardSpeed;
    f32 lateralSpeed;
    char pad6C8[0x6E8 - 0x6C8];
    CVector3 previousPosition;
    char pad6F4[0x724 - 0x6F4];
    f32 pitch;
    s32 yawSway;
    s32 lean;
};




struct TargetLockTargetView;
struct ActorDefinitionFlagsView;
struct TargetLockTargetView {
    char pad0[0x18];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr definition;
#else
#line 644
    struct ActorDefinitionFlagsView * definition;
#endif
#line 645
    char pad18[0xE4];
    s32 renderFlags;
    char pad100[0x70];
    s32 health;
    char pad174[0x2C];
    s8 targetLockState;
    char pad1A4[0x437];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr view;
#else
#line 652
    void * view;
#endif
#line 653
};

extern float g_playerFlyStrafeAcceleration;

struct PlayerFlyBodyView;
struct PlayerFlyBodyView {
    char pad0[8];
    char position;
    char pad9[0x14 - 9];
    s32 model;
    char pad18[0x20 - 0x18];
    f32 verticalSpeed;
    char pad24[0x6C - 0x24];
    f32 yaw;
};

extern float g_playerFlyForwardSpeedScale;

struct PlayerViewSavedBytes;
typedef struct PlayerViewSavedBytes PlayerViewSavedBytes;


struct SharedPlayer;




struct PlayerBodyMotionView;
typedef struct PlayerBodyMotionView PlayerBodyMotionView;

struct BodyPlayerUpdateStandingState;
typedef struct BodyPlayerUpdateStandingState BodyPlayerUpdateStandingState;

struct BodyPlayerUpdateWadingState;
typedef struct BodyPlayerUpdateWadingState BodyPlayerUpdateWadingState;

struct ModelBlend;
struct Object;


extern float g_playerFlyFallAcceleration;


#include "WEAPONS/AIM_TYPES.H"






extern const f32 g_playerAimSpringAcceleration;
extern const f32 g_playerAimSpringDamping;

typedef struct DraftAimPlayer {
    char pad0[8]; CVector3 position;
    char pad14[0x5C]; f32 height;
    char pad74[0x1D4]; CVector3 specialAim;
    char pad254[0x3DA]; s16 weapon;
#if __SIZEOF_POINTER__ > 4
    char pad630[0x10B0];
    N64cGuestPtr next;
#else
#line 711
    char pad630[0x10B0]; struct DraftAimPlayer *next;
#endif
#line 712
} DraftAimPlayer;
typedef struct DraftAimWeapon { char pad0[0x1C]; f32 angle; } DraftAimWeapon;
#if __SIZEOF_POINTER__ > 4
typedef struct AimGlobals { N64cGuestPtr head; char pad4[0x1281]; u8 enabled; } AimGlobals;
#else
#line 714
typedef struct AimGlobals { void *head; char pad4[0x1281]; u8 enabled; } AimGlobals;
#endif
#line 715
extern f32 Playerai_GetObjectOwnerHeight(void *);

typedef struct ThrowDefinition { s32 kind; } ThrowDefinition;
typedef struct ThrowState { u32 flags; s32 active; char pad08[0x2C]; s8 kind, timer; } ThrowState;
typedef struct ThrowActor {
#if __SIZEOF_POINTER__ > 4
    u8 category;
    char pad01[0x17];
    N64cGuestPtr definition;
#else
#line 720
    u8 category; char pad01[0x17]; ThrowDefinition *definition;
#endif
#line 721
    f32 vx, vy, vz; char pad28[0x148]; ThrowState state;
} ThrowActor;
typedef struct ThrowPlayer {
#if __SIZEOF_POINTER__ > 4
    char pad00[0x5DC];
    N64cGuestPtr effect;
#else
#line 724
    char pad00[0x5DC]; void *effect;
#endif
#line 725
    char pad5E0[0x84]; u32 flags;
    char pad668[0x58]; f32 speed;
#if __SIZEOF_POINTER__ > 4
    char pad6C4[0x148];
    N64cGuestPtr selected;
#else
#line 727
    char pad6C4[0x148]; ThrowActor *selected;
#endif
#line 728
} ThrowPlayer;
typedef struct ThrowPosition {
    char pad00[8]; CVector3 pos; char pad14[0x58]; f32 angle;
} ThrowPosition;
extern f32 g_playerHeavyThrowShakeStrength;
extern f32 g_playerLightThrowShakeStrength;
extern void Gsky_StartScaledShake(char *, f32, f32, f32, f32, s32, CVector3);

typedef struct PowerHudAnimation {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr object;
    s32 pad4, state;
    f32 padC, x, y;
#else
#line 737
    void *object; s32 pad4, state; f32 padC, x, y;
#endif
#line 738
    char pad18[0x20]; s32 last;
} PowerHudAnimation;
typedef struct PowerHudPlayer {
    char pad0[0x5F4]; s16 first, second, third;
    char pad5FA[0x34]; s16 weapon;
    char pad630[0x7FC]; PowerHudAnimation a,b,c;
    char padEE0[0x4D8]; s32 refreshA,refreshB,refreshC;
} PowerHudPlayer;
extern s32 Frontend_GetScreenMode(void);
extern s32 Playerai_GetSelectedAmmoIcon(void *);
extern s32 OnScreen_StartMoverScript(void *,s32 *);
extern void OnScreen_DrawSpriteNumber(s32,f32,f32,f32,f32,s32,s32,s32, u32 rgba);
extern s32 g_playerAmmoFirstMoverScript[];
extern s32 g_playerAmmoSecondMoverScript[];
extern s32 g_playerAmmoThirdMoverScriptStandard[];
extern s32 g_playerAmmoThirdMoverScriptAlternate[];
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_MULTIPLAYEROPTIONS_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_MULTIPLAYEROPTIONS_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
