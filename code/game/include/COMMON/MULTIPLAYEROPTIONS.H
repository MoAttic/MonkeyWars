#include "PORT/PTR_OPS.H"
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

extern float g_movementHealthRegenerationSpeedScale;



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

struct Body;
struct Character;
struct Controls;
struct Model;
struct Mount;
struct Profile;
struct Record;
struct Rider;
struct SharedPlayer;
struct Shared_Body;
struct Shared_Model;
struct Shared_Profile;
struct StateInfo;
struct TeamInfo;
/* This transition uses the canonical player record; its original fields have identical offsets. */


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



struct MovementDescriptor;
typedef struct MovementDescriptor MovementDescriptor;

struct Body;
struct Character;
struct Controls;
struct Model;
struct Mount;
struct Profile;
struct Record;
struct Rider;
struct SharedPlayer;
struct Shared_Body;
struct Shared_Model;
struct Shared_Profile;
struct StateInfo;
struct TeamInfo;
/* Movement and transition share the canonical player record. */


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


struct PlayerGroundContactView;
struct PlayerGroundContactView {
    char pad0[0x30];
    f32 speedFactor;
    char pad30[0x52 - 0x30 - sizeof(f32)];
    u16 flags;
};
/* The floor surface record of the level pack (surface pack section), the Shared_Surface layout: 84 bytes. */
_Static_assert(sizeof(struct PlayerGroundContactView) == 84, "player ground contact record");

extern float g_playerDebugThrowHeadingOffset;

extern float g_playerFlyVerticalSpeedDecay;

struct Tuning;
struct Tuning {
    f32 acceleration; /* +0x00 */
    f32 speedLimit; /* +0x04 */
    f32 speedDecay; /* +0x08 */
    f32 strafeAccelerationOrBoostSpeed; /* +0x0C */
    f32 strafeLimitOrBoostDecay; /* +0x10 */
    f32 strafeDecayOrLiftAcceleration; /* +0x14 */
    f32 boostSpeedOrLiftLimit; /* +0x18 */
    f32 boostDecayOrLiftImpulse; /* +0x1C */
    s16 reserved20; /* stored 0 in the movement tables */
    s16 strokeSound;
};
_Static_assert(offsetof(struct Tuning, boostDecayOrLiftImpulse) == 0x1C, "movement tuning record");
_Static_assert(offsetof(struct Tuning, strokeSound) == 0x22, "movement tuning record");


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
_Static_assert(sizeof(struct MovementDescriptor) == 68, "pack record");


struct SharedMovement;
typedef struct SharedMovement SharedMovement;

extern float g_playerFlyYawInputScale[2];


struct Tuning;
typedef struct Tuning Tuning;




extern float g_playerFlyStrafeSpeedDecay;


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
/* The player sequence resource of the character pack (character pack section): 264 bytes. */
_Static_assert(sizeof(struct PlayerSequenceResourceView) == 264, "player sequence resource record");

struct PlayerSequenceResourceView;
typedef struct PlayerSequenceResourceView PlayerSequenceResourceView;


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



extern float g_playerFlyPitchInputScale[2];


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

extern float g_playerFlyRiseAcceleration;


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

struct Body;
struct Character;
struct Controls;
struct ModelBlend;
struct Mount;
struct Profile;
struct Record;
struct Rider;
struct Shared_Body;
struct Shared_Model;
struct Shared_Profile;
struct StateInfo;
struct TeamInfo;

extern float g_playerFlyReverseSpeedScale;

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





struct TargetLockTargetView;
struct ActorDefinitionFlagsView;
struct TargetLockTargetView {
    char pad0[0x18];
    void *definition;
#line 645
    char pad18[0xE4];
    s32 renderFlags;
    char pad100[0x70];
    s32 health;
    char pad174[0x2C];
    s8 targetLockState;
    char pad1A4[0x437];
    void *view;
#line 653
};

extern float g_playerFlyStrafeAcceleration;

extern float g_playerFlyForwardSpeedScale;


struct SharedPlayer;




struct ModelBlend;
struct Object;


extern float g_playerFlyFallAcceleration;


#include "WEAPONS/AIM_TYPES.H"






extern const f32 g_playerAimSpringAcceleration;
extern const f32 g_playerAimSpringDamping;

typedef struct DraftAimPlayer { char pad0[0x248]; CVector3 specialAim; } DraftAimPlayer;
typedef struct DraftAimWeapon { char pad0[0x1C]; f32 angle; } DraftAimWeapon;
typedef struct AimGlobals { void *head; char pad4[0x1281]; u8 enabled; } AimGlobals;
#line 715
extern f32 Playerai_GetObjectOwnerHeight(struct SharedPlayer *);

extern f32 g_playerHeavyThrowShakeStrength;
extern f32 g_playerLightThrowShakeStrength;
extern void Gsky_StartScaledShake(char *, f32, f32, f32, f32, s32, CVector3);

extern s32 Frontend_GetScreenMode(void);
extern s32 Playerai_GetSelectedAmmoIcon(void *);
extern s32 OnScreen_StartMoverScript(void *,s32 *);
extern void OnScreen_DrawSpriteNumber(s32,f32,f32,f32,f32,s32,s32,s32, u32 rgba);
extern s32 g_playerAmmoFirstMoverScript[];
extern s32 g_playerAmmoSecondMoverScript[];
extern s32 g_playerAmmoThirdMoverScriptStandard[];
extern s32 g_playerAmmoThirdMoverScriptAlternate[];
#if defined(__has_include)
#endif
#endif
