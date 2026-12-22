#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include <stddef.h>
#include "COMMON/RESERVED_SHARED_DECLARATIONS.H"
#include "TYPES.H"
#include "COMMON/SCREEN.H"
#include "COMMON/MENU_MATCH_GLOBALS.H"
#include "COMMON/LONE/RESIDENT_CHOICE_SCREEN.H"
#include "COMMON/WORLD.H"

/* 8042E080_89.CPP */
/* Calls Tsmos_SetModeOneFlag with 2 and returns zero. */

s32 Frontend_ClearPage67ModeFlag(void) {
    Tsmos_SetModeOneFlag(2);
    return 0;
}

/* 8042E080_90.CPP */
/* Leaves the page 67 choice for the next match: it calls MarkMenuEventHandled, clears the pause word
   g_simpleObjectPauseState (0x180C past the match objects at g_frontendScreenStatus), stops those objects and the ones
   0x48 bytes before them, releases resource 0x24 of g_world_AchieveUpdateresultsscreen, restarts
   Cache_SetResourceActivityState when Cache_GetResourceActivityState reports it idle, restores the music gain through
   S_MusicFade and calls Stage_StartConfiguredMatch. Returns zero. */

extern void Pools_ResetActorPools(void *, s32);
extern void Player_InitializePlayerPool(void *, s32, s32);
extern void Scene_LoadLevelResources(void *, s32, s32);
extern s32 Cache_GetResourceActivityState(void);
extern void Cache_SetResourceActivityState(unsigned int);
#include "audio/s_events.h"
extern void Stage_StartConfiguredMatch(void);

s32 Frontend_FinishPage67Exit(void) {
    s32 *pause;
    {
        MarkMenuEventHandled();
        pause = &g_frontendScreenStatus.status[7];
        *pause = 0;
        Pools_ResetActorPools((char *)pause - (((ptrdiff_t)offsetof(Shared_MenuData, pause)) - ((ptrdiff_t)offsetof(Shared_MenuData, object))), 0);
        Player_InitializePlayerPool((char *)pause - ((ptrdiff_t)offsetof(Shared_MenuData, pause)), 0, 0);
        Scene_LoadLevelResources(&g_world, 36, 0);
        if (Cache_GetResourceActivityState() == 0) {
            Cache_SetResourceActivityState(1);
        }
        (void)S_MusicFade(1.0f, 0);
        Stage_StartConfiguredMatch();
    }
    return 0;
}
