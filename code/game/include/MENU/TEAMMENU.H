#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef MENU_TEAMMENU_H
#define MENU_TEAMMENU_H
#include "TYPES.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"
struct TeamMenu;
typedef struct TeamMenu TeamMenu;

extern float g_weaponWheelPositiveAnglePeriod;

extern float g_teamMenuFloatConstantDe;

struct Shared_ActorView;

/* The weapon barrel (wheel) menu: CBarrel_t and CBarrelWeapon_t of the debug catalog. */
typedef struct CBarrelWeapon_t {
    s32 m_Weapon;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr m_pInfo;
#else
#line 19
    void *m_pInfo;
#endif
#line 20
    s32 m_bEnabled;
    f32 m_Rot;
    f32 m_Spin;
    f32 m_Scale;
} CBarrelWeapon;
typedef struct CBarrel_t {
    s32 m_Mode;
    f32 m_Time;
    f32 m_Alpha;
    f32 m_Rot;
    s32 m_Dir;
    f32 m_Glow;
    s32 CurrentWeaponListSize;
    CBarrelWeapon m_WeaponList[36];
    s32 m_Selected;
    s32 m_QuickSelect;
    s32 m_ButtonAWheel;
    s32 m_DisplaySlot;
    s32 m_UnderwaterWhenSetup;
    s32 m_WheelIndexLastFrame;
} CBarrel;

extern float g_weaponWheelNegativeAnglePeriod;

struct Item;
typedef struct Item Item;

struct TeamMenuSlotView;
typedef struct TeamMenuSlotView TeamMenuSlotView;


struct Entry;
typedef struct Entry Entry;

struct TeamMenuPlayerControllerView;
typedef struct TeamMenuPlayerControllerView TeamMenuPlayerControllerView;

struct MenuCteamselectDrawTeamWheel;
typedef struct MenuCteamselectDrawTeamWheel MenuCteamselectDrawTeamWheel;

struct ControllerAxesView;
struct TeamMenuPlayerControllerView;
struct TeamMenuPlayerControllerView {
    char pad0[0x698];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr controller;
#else
#line 64
    struct ControllerAxesView *controller;
#endif
#line 65
};

struct TeamWeaponRuntimePlayerView;
struct TeamWeaponRuntimePlayerView {
    char pad0[0x5D8];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr options;
#else
#line 70
    char * options;
#endif
#line 71
#if __SIZEOF_POINTER__ > 4
    char pad5D8[0x670 - 0x5D8 - sizeof(N64cGuestPtr)];
#else
#line 71
    char pad5D8[0x670 - 0x5D8 - sizeof(char*)];
#endif
#line 72
    f32 shieldDuration;
    char pad670[0x698 - 0x670 - sizeof(f32)];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr controller;
#else
#line 74
    char * controller;
#endif
#line 75
#if __SIZEOF_POINTER__ > 4
    char pad698[0x11B4 - 0x698 - sizeof(N64cGuestPtr)];
#else
#line 75
    char pad698[0x11B4 - 0x698 - sizeof(char*)];
#endif
#line 76
    s32 locked;
    char pad11B4[0x11B8 - 0x11B4 - sizeof(s32)];
    s32 lockState;
};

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

struct TeamMenuSlotView;
struct TeamMenuSlotView {
    s32 team;
    s32 unused;
    f32 angle;
    s32 unused2;
    f32 scale;
};

struct TeamMenu {
    s32 state;
    s32 unused;
    f32 open;
    s32 reset;
    u8 reserved10[4];
    f32 spin;
    s32 count;
    TeamMenuSlotView slots[4];
    s32 cursor;
    s32 hover;
};

struct TeamWeaponRuntimePlayerView;
typedef struct TeamWeaponRuntimePlayerView TeamWeaponRuntimePlayerView;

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
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr info;
#else
#line 132
    void *info;
#endif
#line 133
    s32 owned;
    f32 x;
    s32 y;
    f32 z;
};


struct TeamMenuSelectionPairView;
typedef struct TeamMenuSelectionPairView TeamMenuSelectionPairView;


struct TeamMenuPlayerLinksView;
typedef struct TeamMenuPlayerLinksView TeamMenuPlayerLinksView;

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

struct TeamMenuPlayerLinksView;
struct TeamMenuPlayerLinksView {
    unsigned char padding_0[1496];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr options;
#else
#line 170
    void *options;
#endif
#line 171
    unsigned char padding_5DC[188];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr controller;
#else
#line 172
    void *controller;
#endif
#line 173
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
struct View;
struct ControllerButtonFlagsView;

extern float g_barrelApproachClearance;

extern float g_teamWheelPlayerShieldDuration;

struct TeamWeaponSelectionPlayerView;
struct TeamWeaponSelectionPlayerView {
    char pad0[0x38];
    s32 flags;
    char pad38[0x5D8 - 0x38 - sizeof(s32)];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr options;
#else
#line 210
    char * options;
#endif
#line 211
#if __SIZEOF_POINTER__ > 4
    char pad5D8[0x62E - 0x5D8 - sizeof(N64cGuestPtr)];
#else
#line 211
    char pad5D8[0x62E - 0x5D8 - sizeof(char*)];
#endif
#line 212
    s16 selectedWeapon;
    char pad62E[0x698 - 0x62E - sizeof(s16)];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr controller;
#else
#line 214
    char * controller;
#endif
#line 215
#if __SIZEOF_POINTER__ > 4
    char pad698[0x770 - 0x698 - sizeof(N64cGuestPtr)];
#else
#line 215
    char pad698[0x770 - 0x698 - sizeof(char*)];
#endif
#line 216
    s16 requestedWeapon;
    char pad770[0xCC0 - 0x770 - sizeof(s16)];
    s32 pendingWeapon;
    char padCC0[0x11B4 - 0xCC0 - sizeof(s32)];
    s32 locked;
};


struct TeamWeaponSelectionPlayerView;
typedef struct TeamWeaponSelectionPlayerView TeamWeaponSelectionPlayerView;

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
#if __SIZEOF_POINTER__ > 4
typedef struct StickPlayer { char pad00[0x698]; N64cGuestPtr input; } StickPlayer;
#else
#line 238
typedef struct StickPlayer { char pad00[0x698]; StickInput *input; } StickPlayer;
#endif
#line 239

extern char s_selectTeamText[];

struct TeamWeaponPlayer;
typedef struct TeamWeaponPlayer TeamWeaponPlayer;
extern void TeamSelect_InitWeaponChoices(CBarrel *barrel, s32 buttonAWheel, TeamWeaponPlayer *player);

extern void SoundElement_StopAudioBySecondaryValue(s32);
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_MENU_TEAMMENU_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_MENU_TEAMMENU_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
