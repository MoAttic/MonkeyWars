/**
 * @module The game side of the pause bay and its two confirmations, and the router entry of the whole pause slice.
 *
 * G_MenuPauseAction receives each solved action of screens 1, 11, 14, 22, 23, 25, 31 and 32 and acts on the game: it
 * pauses and resumes the match clock, opens the pages, and releases the match under the pause screens when the player
 * confirms a quit or a skip.
 */
#include <stddef.h>

#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "COMMON/SCREEN.H"
#include "COMMON/MENU_MATCH_GLOBALS.H"
#include "COMMON/WORLD.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESERVED_SHARED_DECLARATIONS.H"
#include "TYPES.H"
#include "FRONTEND/FRONTEND_OPENGAMEPLAYFRONTEND.H"
#include "FRONTEND/SCREEN.H"
#include "SYSTEM/SOUND_CONTEXT_MUSIC_AND_VOICE_CONTROL.H"
#include "PORT/MUSIC_TRACKS.H"
#include "PORT/MENU_SEAM.H"
#include "motech/status.h"
#include "ui/screens/pause_ids.h"
#include "ui/ui_screen.h"

extern void Tsmos_RequestFrontendShutdown(void);
extern void Tsmos_ActivateControllerState(void);
extern void Tsmos_DeactivateControllerState(void);
extern void SoundElement_DisableMusicGainOverride(void);
extern void Control_SaveControllerSetup(void);
extern void Control_RestoreControllerSetup(void);
extern void Pools_ResetActorPools(void *, s32);
extern void Player_InitializePlayerPool(void *, s32, s32);
extern void Scene_LoadLevelResources(void *, s32, s32);
extern s32 Cache_GetResourceActivityState(void);
extern void Cache_SetResourceActivityState(unsigned int);
extern s32 ScenarioSetup_StartRandomCupStage(void);
extern void Stage_StartConfiguredMatch(void);

/** The level resource of the match, released when the match is torn down. */
enum { PAUSE_MATCH_LEVEL_RESOURCE = 36 };

/** The value the match status word takes once the match is torn down. */
enum { PAUSE_MATCH_TORN_DOWN = 8 };

/**
 * Shows the pause bay root over the paused match.
 * @return The status of UI_ScreenOpen.
 */
int G_PauseShowRoot(void) {
    g_gameSession.clockPaused = 1;
    return UI_ScreenOpen(PAUSE_SCREEN_ROOT);
}

/**
 * Opens the pause bay over the running match.
 * @return MOTECH_OK or the status of UI_ScreenOpen.
 */
int G_PauseOpen(void) {
    SoundElement_StopAudioExceptKey(-1);
    Control_SaveControllerSetup();
    Tsmos_ActivateControllerState();
    return G_PauseShowRoot();
}

/** Opens the pause bay when the match asks for its pause menu. */
void Frontend_OpenGameplayFrontend(void) {
    (void)G_PauseOpen();
}

/**
 * Releases the match under the pause screens: stops its objects, frees the match level resources and wakes the resource
 * cache when it sits idle.
 */
void G_PauseReleaseMatch(void) {
    s32 *pause = &g_frontendScreenStatus.status[7];
    const ptrdiff_t pause_at = (ptrdiff_t)offsetof(Shared_MenuData, pause);
    const ptrdiff_t object_at = (ptrdiff_t)offsetof(Shared_MenuData, object);

    Frontend_RequestScreenMode(0);
    *pause = 0;
    Pools_ResetActorPools((char *)pause - (pause_at - object_at), 0);
    Player_InitializePlayerPool((char *)pause - pause_at, 0, 0);
    Scene_LoadLevelResources(&g_world, PAUSE_MATCH_LEVEL_RESOURCE, 0);
    const s32 cache_idle = Cache_GetResourceActivityState() == 0;
    if (cache_idle) {
        Cache_SetResourceActivityState(1);
    }
    pause[-7] = PAUSE_MATCH_TORN_DOWN;
    SoundElement_DisableMusicGainOverride();
}

/**
 * Resumes the match and takes the pause bay down.
 * @return The status of UI_ScreenClose.
 */
static int pause_resume(void) {
    g_gameSession.clockPaused = 0;
    Tsmos_RequestFrontendShutdown();
    SoundElement_DisableMusicGainOverride();
    Tsmos_SetModeOneFlag(2);
    Control_RestoreControllerSetup();
    return UI_ScreenClose(PAUSE_SCREEN_ROOT);
}

/**
 * The screen a confirmed quit leaves for, by game mode.
 * @return The owner id of the exit screen.
 */
static int pause_exit_screen(void) {
    switch (g_gameSettings.controllerMode) {
    case 1:
        return PAUSE_EXIT_TRIAL_CATALOG;
    case 2:
        return PAUSE_EXIT_TRIAL_MAP;
    case 3:
    case 4:
        return PAUSE_EXIT_TRIAL_CATALOG;
    case 0:
    default:
        return Menu_ResolveMatchExitScreen(PAUSE_EXIT_MULTIPLAYER_SETUP);
    }
}

/**
 * Takes down both confirmations and the pause bay, whichever are open.
 * @return MOTECH_OK, or the first status that is not MOTECH_ERR_NOT_FOUND.
 */
static int pause_close_all(void) {
    static const int owners[] = {PAUSE_SCREEN_QUIT, PAUSE_SCREEN_SKIP, PAUSE_SCREEN_ROOT};
    for (size_t i = 0; i < sizeof owners / sizeof owners[0]; i++) {
        const int status = UI_ScreenClose(owners[i]);
        if (status != MOTECH_OK && status != MOTECH_ERR_NOT_FOUND) {
            return status;
        }
    }
    return MOTECH_OK;
}

/**
 * Confirms the quit: music to the menu track, the match released and the exit screen opened.
 * @return The status of the exit screen open.
 */
static int pause_confirm_quit(void) {
    const int exit_screen = pause_exit_screen();
    if (SoundElement_GetMusicPlaybackEnabled() != 0) {
        SoundElement_SetMusicPlaybackEnabled(MUSIC_TRACK_MENU);
    }
    Tsmos_DeactivateControllerState();
    G_PauseReleaseMatch();
    const int closed = pause_close_all();
    return closed != MOTECH_OK ? closed : UI_ScreenOpen(exit_screen);
}

/**
 * Confirms the skip map or shuffle: a new random match starts, or the multiplayer setup opens when none can.
 * @return The status of the screen it opened.
 */
static int pause_confirm_skip(void) {
    g_gameSession.clockPaused = 0;
    Tsmos_DeactivateControllerState();
    if (ScenarioSetup_StartRandomCupStage() != 0) {
        G_PauseReleaseMatch();
        Stage_StartConfiguredMatch();
        return pause_close_all();
    }
    G_PauseReleaseMatch();
    const int closed = pause_close_all();
    return closed != MOTECH_OK ? closed : UI_ScreenOpen(PAUSE_EXIT_MULTIPLAYER_SETUP);
}

/**
 * Acts on a row of the pause bay root or one of its confirmations, screens 1, 31 and 32.
 * @param owner The screen.
 * @param action The solved action.
 * @return MOTECH_OK or the status of the screen it opened or closed.
 */
int G_PauseRootAction(int owner, const MwuiAction *action) {
    if (owner == PAUSE_SCREEN_ROOT) {
        if (action->kind == MWUI_ACT_BACK) {
            return pause_resume();
        }
        if (action->kind != MWUI_ACT_ACTIVATE) {
            return MOTECH_OK;
        }
        switch (action->id) {
        case PAUSE_ROW_RESUME:
            return pause_resume();
        case PAUSE_ROW_OPTIONS: {
            g_gameSession.clockPaused = 0;
            Tsmos_DeactivateControllerState();
            const int closed = UI_ScreenClose(PAUSE_SCREEN_ROOT);
            return closed != MOTECH_OK ? closed : G_PauseTabOpen();
        }
        case PAUSE_ROW_SKIP:
            return UI_ScreenOpen(PAUSE_SCREEN_SKIP);
        case PAUSE_ROW_QUIT:
            return UI_ScreenOpen(PAUSE_SCREEN_QUIT);
        default:
            return MOTECH_OK;
        }
    }
    if (action->kind == MWUI_ACT_BACK || (action->kind == MWUI_ACT_ACTIVATE && action->id == PAUSE_ROW_NO)) {
        return UI_ScreenClose(owner);
    }
    if (action->kind == MWUI_ACT_ACTIVATE && action->id == PAUSE_ROW_YES) {
        return owner == PAUSE_SCREEN_QUIT ? pause_confirm_quit() : pause_confirm_skip();
    }
    return MOTECH_OK;
}

/**
 * Acts on one solved action of a pause slice screen.
 * @param owner The screen owner id.
 * @param action The solved action.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for no action, MOTECH_ERR_NOT_FOUND for a screen this slice does not own, or the
 *         status of the screen the action opened or closed.
 */
int G_MenuPauseAction(int owner, const MwuiAction *action) {
    if (!action) {
        return MOTECH_ERR_INVALID;
    }
    switch (owner) {
    case PAUSE_SCREEN_ROOT:
    case PAUSE_SCREEN_QUIT:
    case PAUSE_SCREEN_SKIP:
        return G_PauseRootAction(owner, action);
    case PAUSE_SCREEN_COMPACT:
        return G_PauseCompactAction(action);
    case PAUSE_SCREEN_MATCH:
        return G_PauseMatchAction(action);
    case PAUSE_SCREEN_TAB:
        return G_PauseTabAction(action);
    case PAUSE_SCREEN_RULES:
        return G_PauseRulesAction(action);
    case PAUSE_SCREEN_START:
        return G_PauseStartAction(action);
    default:
        return MOTECH_ERR_NOT_FOUND;
    }
}
