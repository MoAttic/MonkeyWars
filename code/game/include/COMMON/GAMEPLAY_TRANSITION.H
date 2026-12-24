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



#include "COMMON/GAMEPLAY_SETTINGS.H"

typedef struct Shared_ModelView Shared_ModelView;
struct Shared_ModelView {
    s32 unused; /* +0x0: src/Playerai_HandlePlayerDeath_GameplaySettings.c */
    s32 flags; /* +0x4: src/Playerai_HandlePlayerDeath_GameplaySettings.c */
};


typedef struct Shared_HeightBonuses Shared_HeightBonuses;
struct Shared_HeightBonuses {
    f32 spawn; /* +0x0: src/Playerai_HandlePlayerDeath_GameplaySettings.c */
    f32 projectile; /* +0x4: src/Playerai_HandlePlayerDeath_GameplaySettings.c */
};
#if defined(__has_include)
#endif
#endif
