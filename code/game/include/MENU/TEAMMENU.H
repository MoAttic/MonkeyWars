#include "PORT/PTR_OPS.H"
#line 1
#ifndef MENU_TEAMMENU_H
#define MENU_TEAMMENU_H
#include "TYPES.H"
#include "COMMON/PLAYER_WHEELS.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"

extern float g_weaponWheelPositiveAnglePeriod;

extern float g_teamMenuFloatConstantDe;

extern float g_weaponWheelNegativeAnglePeriod;

struct Item;
typedef struct Item Item;

struct TeamMenuSlotView;
typedef struct TeamMenuSlotView TeamMenuSlotView;


struct Entry;
typedef struct Entry Entry;


struct TeamMenuIconView;
typedef struct TeamMenuIconView TeamMenuIconView;


struct Item;
struct Item {
    s32 slot;
    s32 weapon;
    CVector3 position;
    s32 icon;
    f32 width;
    f32 height;
};


struct Entry;
struct Entry {
    char pad0[0x1E];
    u16 team;
    s32 enabled;
};


struct TeamMenuIconView;
struct TeamMenuIconView {
    s32 slot;
    CVector3 position;
    s32 icon;
    f32 width;
    f32 height;
};

extern float g_barrelEffectSoundMaximumPitch;

extern float g_weaponWheelResetAngleStep;

struct Body;
struct Character;
struct Held;
struct Mode;
struct Model;
struct Mount;
struct Profile;
struct Record;
struct Rider;
struct Settings;
struct Shared_Body;
struct Shared_Model;
struct Shared_Profile;
struct StateInfo;
struct TeamInfo;

extern float g_barrelApproachClearance;

extern float g_teamWheelPlayerShieldDuration;






typedef struct StickInput { char pad00[0xC6]; s8 x, y; } StickInput;
typedef struct StickPlayer { char pad00[0x698]; void *input; } StickPlayer;
#line 239

extern char s_selectTeamText[];

extern void TeamSelect_InitWeaponChoices(CBarrel *barrel, s32 buttonAWheel, SharedPlayer *player);

#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
