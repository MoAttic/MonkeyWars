#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_GAMEPLAY_TRANSITION_H
#define COMMON_GAMEPLAY_TRANSITION_H
#include "TYPES.H"
#include "COMMON/OBJRECAT18V6.H"

#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/LEVEL_ACTOR.H"

/* Player-transition records from origin/legacy shared headers. */

typedef struct Shared_ActionSlot { s8 kind; s8 category; } Shared_ActionSlot;

typedef struct Shared_ControlView Shared_ControlView;
struct Shared_ControlView {
    char pad0[0x80];
    s8 mode; /* +0x80: src/Playerai_HandlePlayerDeath_GameplaySettings.c */
    u8 playerId; /* 0x81 */
    u8 pad82;
    u8 selection; /* 0x83: menu option adjusted by CMenuProfile_AdjustControllerSelection */
    char pad84[0xA];
    u8 roundEnded; /* 0x8E */
    u8 transientFlag; /* +0x8F: src/Playerai_HandlePlayerDeath_GameplaySettings.c */
    s8 resetFlag; /* +0x90: src/Playerai_HandlePlayerDeath_GameplaySettings.c */
    char pad91[2];
    u8 difficulty; /* 0x93 */
    u8 germanActive; /* +0x94: src/Playerai_HandlePlayerDeath_GameplaySettings.c */
};

typedef struct Shared_ProjectileView Shared_ProjectileView;
struct Shared_ProjectileView {
    char pad0[0x14];
    void *source; /* +0x14: src/Playerai_HandlePlayerDeath_GameplaySettings.c */
    char pad18[0x184];
    u16 flags; /* +0x19C: src/Playerai_HandlePlayerDeath_GameplaySettings.c */
    char pad19E[0x32];
    s32 stateFlags; /* 0x1D0 */
};

typedef struct Shared_PlayerSettingsView Shared_PlayerSettingsView;
struct Shared_PlayerSettingsView {
    char pad0[0x80];
    s8 character; /* +0x80: src/Playerai_HandlePlayerDeath_GameplaySettings.c */
    char pad81[0x14];
    u8 active; /* +0x95: src/Playerai_HandlePlayerDeath_GameplaySettings.c */
    char pad96[0x46A];
    s32 effect; /* +0x500: src/Playerai_HandlePlayerDeath_GameplaySettings.c */
    char pad504[0xA0];
    s32 state; /* +0x5A4: src/Playerai_HandlePlayerDeath_GameplaySettings.c */
};

#include "COMMON/GAMEPLAY_SETTINGS.H"

typedef struct Shared_ModelView Shared_ModelView;
struct Shared_ModelView {
    s32 unused; /* +0x0: src/Playerai_HandlePlayerDeath_GameplaySettings.c */
    s32 flags; /* +0x4: src/Playerai_HandlePlayerDeath_GameplaySettings.c */
};

typedef struct Shared_SpecialObjectView Shared_SpecialObjectView;
struct Shared_SpecialObjectView {
    char pad0[0x170];
    char segment[100]; /* +0x170: src/Playerai_HandlePlayerDeath_GameplaySettings.c */
    s32 reset; /* +0x1D4: src/Playerai_HandlePlayerDeath_GameplaySettings.c */
};

typedef struct Shared_HeightBonuses Shared_HeightBonuses;
struct Shared_HeightBonuses {
    f32 spawn; /* +0x0: src/Playerai_HandlePlayerDeath_GameplaySettings.c */
    f32 projectile; /* +0x4: src/Playerai_HandlePlayerDeath_GameplaySettings.c */
};
#if defined(__has_include)
#endif
#endif
