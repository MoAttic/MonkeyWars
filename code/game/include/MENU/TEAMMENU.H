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

struct MenuCteamselectDrawTeamWheel;
typedef struct MenuCteamselectDrawTeamWheel MenuCteamselectDrawTeamWheel;

struct ControllerAxesView;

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

struct TeamMenuSelectionPairView;
struct TeamMenuSelectionPairView {
    char pad0[0x6C];
    s32 cursor;
    char pad6C[0x70 - 0x6C - sizeof(s32)];
    s32 hover;
};

struct Entry34;
struct Entry34 {
    char pad0[0x1C];
    s32 weapon;
    void *info;
#line 133
    s32 owned;
    f32 x;
    s32 y;
    f32 z;
};


struct TeamMenuSelectionPairView;
typedef struct TeamMenuSelectionPairView TeamMenuSelectionPairView;


struct Entry;
struct Entry {
    char pad0[0x1E];
    u16 team;
    s32 enabled;
};

struct Entry34;
typedef struct Entry34 Entry34;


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
struct ControllerButtonFlagsView;

extern float g_barrelApproachClearance;

extern float g_teamWheelPlayerShieldDuration;





struct MenuCteamselectDrawTeamWheel;
struct MenuCteamselectDrawTeamWheel {
    s32 active;
    s32 unused;
    f32 open;
    char padC[0x10];
    TeamMenuSlotView slots[4];
    s32 cursor;
};

typedef struct StickInput { char pad00[0xC6]; s8 x, y; } StickInput;
typedef struct StickPlayer { char pad00[0x698]; void *input; } StickPlayer;
#line 239

extern char s_selectTeamText[];

extern void TeamSelect_InitWeaponChoices(CBarrel *barrel, s32 buttonAWheel, SharedPlayer *player);

#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
