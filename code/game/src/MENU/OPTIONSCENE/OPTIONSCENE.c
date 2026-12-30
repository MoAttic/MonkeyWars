#include "COMMON/MENU_OPTIONS_AND_RESULTS.H"
extern void Scene_SetSelection(void *, int, int);
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include <stddef.h>
#include "include_asm.h"
#include "COMMON/NUMBERPADSCREEN.H"
#include "TYPES.H"
#include "COMMON/GLOBALS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/GAME_SESSION.H"
#include "PORT/GAME_FAIL.H"

/* Tears down the match display: calls Cinema_ReleaseSequenceContext_FrontendHandletaboptionsshortcut, stops the objects at g_frontendScreenStatus and 0x48 bytes
   before it through Pools_ResetActorPools and Player_InitializePlayerPool, releases resource 0x24 of g_world_AchieveUpdateresultsscreen through
   Scene_LoadLevelResources, calls Cache_SetResourceActivityState with one when Cache_GetResourceActivityState reports nothing, then calls
   Cinema_ClearResponse_Optionscene, Cinema_SetLoopMode with zero and Cinema_ResetViewport. */

void Menu_ReleaseOptionsScene(void) {
    Cinema_ReleaseSequenceContext();
    Pools_ResetActorPools(g_gameSession.players, 0);
    Player_InitializePlayerPool(g_gameSession.menu, 0, 0);
    Scene_LoadLevelResources(&g_world, 36, 0);
    if (Cache_GetResourceActivityState() == 0) {
        Cache_SetResourceActivityState(1);
    }
    Cinema_ClearResponse();
    Cinema_SetLoopMode(0);
    Cinema_ResetViewport();
}

void Menu_SetOptionsSceneSelection(int key) {
 GameplayCamera *o = g_gameSession.players->active.head;
 float width = 45.0f;
 float height = g_cameraAspectRatios[1];
 Shared_MenuContext *state = ((Shared_MenuContext *)(g_cinemaSequenceState));
 int selection;
 if (o == NULL) G_Fatal("no camera flies the track %d", key); /* the bay would wait for its picture for ever */
 o->fovY = width; o->aspect = height;
 o->viewWidth = (f32)state->loopBounds[1]; o->viewHeight = (f32)state->loopBounds[2]; o->viewLeft = (f32)state->loopBounds[3]; o->viewTop = (f32)state->loopBounds[4];
 selection = Track_RequestTrackByKey(key);
 if (!Cache_GetResourceActivityState()) Cache_SetResourceActivityState(1);
 Scene_SetSelection(&g_world, -selection - 1, 0);
}

