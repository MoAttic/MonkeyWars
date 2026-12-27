/**
 * @module The game side of the pause bay and its two confirmations, and the router entry of the whole pause slice.
 *
 * G_MenuPauseAction receives each solved action of screens 1, 14, 23, 25, 31 and 32 and acts on the game: it
 * pauses and resumes the match clock, opens the pages, and releases the match under the pause screens when the player
 * confirms a quit or a skip.
 */
#include <stddef.h>
#include <stdio.h>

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
#include "MENU/MENU_MODELS.H"
#include "MENU/PAUSELOADOUT.H"
#include "PORT/MUSIC_TRACKS.H"
#include "PORT/MENU_SEAM.H"
#include "PORT/GAME_AUDIO.H"
#include "PORT/GAME_FAIL.H"
#include "audio/s_events.h"
#include "motech/status.h"
#include "ui/screens/console_frame.h"
#include "ui/screens/pause_ids.h"
#include "ui/ui_screen.h"

extern void Control_SaveControllerSetup(void);
extern void Control_RestoreControllerSetup(void);
extern void Pools_ResetActorPools(void *, s32);
extern void Player_InitializePlayerPool(void *, s32, s32);
extern void Scene_LoadLevelResources(void *, s32, s32);
extern s32 Cache_GetResourceActivityState(void);
extern void Cache_SetResourceActivityState(unsigned int);
extern s32 ScenarioSetup_IsCupSelected(void);
extern s32 ScenarioSetup_StartRandomCupStage(void);
extern int Frontend_ShuffleQuickmatch(void);
extern void Stage_StartConfiguredMatch(void);

/** The level resource of the match, released when the match is torn down. */
enum { PAUSE_MATCH_LEVEL_RESOURCE = 36 };

/** The value the match status word takes once the match is torn down. */
enum { PAUSE_MATCH_TORN_DOWN = 8 };

/**
 * Stops the game when the audio layer refuses a call of the pause. A run whose audio device did not open is no refusal.
 * @param call What was asked.
 * @param status What it answered.
 */
static void pause_audio_check(const char *call, int status) {
    if (status != MOTECH_OK && status != MOTECH_ERR_CONTRACT) {
        G_Fatal("pause: %s failed with status %d", call, status);
    }
}

/**
 * Silences the match under the pause, or lets it sound again. The cartridge stops every effect and voice line when it builds
 * the pause menu. What ends a loop is an update of the match, which stands still, so a loop left alone would repeat until the
 * resume. The held sounds go on from their place, and the menu cues over them sound.
 * @param silent True to silence the match.
 */
static void pause_silence(bool silent) {
    pause_audio_check("S_SoundHold", S_SoundHold(silent));
    pause_audio_check("S_MusicFade", S_MusicFade(silent ? 0.0f : 1.0f, 0u));
}

bool G_MatchPaused(void) {
    return g_gameSession.clockPaused != 0;
}

/**
 * Runs the match clock again. The options pages take the pause's console off with it, and its bay lets the fighter go.
 */
static void pause_end(void) {
    g_gameSession.clockPaused = 0;
    ConsoleFrame_Set(nullptr);
    Menu_ShowPauseFighter(nullptr);
}

/**
 * Opens the pause bay over the running match. Every options page opened from it wears the steel console, with the turning
 * fighter and the loadout of the player who paused in its upper bay and the match in its lower one.
 * @param record The settings of the player who paused.
 * @return MOTECH_OK or the status of UI_ScreenOpen.
 */
int G_PauseOpen(const Shared_PlayerSettingsRecord *record) {
    ConsoleFrame frame = {.up = true};
    pause_silence(true);
    Control_SaveControllerSetup();
    g_gameSession.clockPaused = 1;
    frame.badges = UI_Options_GetPauseLoadout(record, frame.badge, CONSOLE_FRAME_BADGES);
    ConsoleFrame_Set(&frame);
    Menu_ShowPauseFighter(record);
    return UI_ScreenOpen(PAUSE_SCREEN_ROOT);
}

/**
 * Opens the pause bay when a player of the match asks for the pause menu.
 * @param record The settings of the player.
 */
void Frontend_OpenGameplayFrontend(const Shared_PlayerSettingsRecord *record) {
    (void)G_PauseOpen(record);
}

/** Stops the match's objects, frees the match level resources and wakes the resource cache when it sits idle. */
static void pause_release_level(void) {
    Pools_ResetActorPools(g_gameSession.players, 0);
    Player_InitializePlayerPool(g_gameSession.menu, 0, 0);
    Scene_LoadLevelResources(&g_world, PAUSE_MATCH_LEVEL_RESOURCE, 0);
    const s32 cache_idle = Cache_GetResourceActivityState() == 0;
    if (cache_idle) {
        Cache_SetResourceActivityState(1);
    }
}

/** Releases the match under the pause screens and leaves it torn down, for a screen outside a match to follow. */
void G_PauseReleaseMatch(void) {
    pause_release_level();
    Frontend_RequestScreenMode(0);
    pause_end();
    g_gameSession.mode = PAUSE_MATCH_TORN_DOWN;
    pause_silence(false);
}

/**
 * Resumes the match and takes the pause bay down.
 * @return The status of UI_ScreenClose.
 */
static int pause_resume(void) {
    pause_end();
    pause_silence(false);
    G_FrontendSetModeOne(2);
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

/** Releases the match behind the black of the sweep and opens the exit screen in place of the pause screens. */
static int pause_arrive_outside(void) {
    const int exit_screen = pause_exit_screen();
    G_PauseReleaseMatch();
    const int closed = pause_close_all();
    return closed != MOTECH_OK ? closed : UI_ScreenOpen(exit_screen);
}

/**
 * Confirms the quit, the same for a Quickmatch as for every other match: the whoosh and its sweep, and the menu music in place
 * of the match's.
 * @return The status of the sweep.
 */
static int pause_confirm_quit(void) {
    const int swept = G_PauseSweep(MENU_GO_MATCH_QUIT, pause_arrive_outside);
    if (swept == MOTECH_OK) {
        G_MusicPlay(MUSIC_TRACK_MENU);
    }
    return swept;
}

/**
 * Goes on to the next match behind the black of the sweep. A Quickmatch with no cup seats a new shuffled match and a cup draws
 * its next stage: either starts over the released level, with no screen mode or session mode of a quit. Otherwise the match is
 * released and the multiplayer setup opens. A refused shuffle leaves the match paused under its confirmation.
 * @return The status of the screens it closed or opened.
 */
static int pause_arrive_next(void) {
    bool next;
    if (Menu_IsQuickmatchMatch() && !ScenarioSetup_IsCupSelected()) {
        if (!Frontend_ShuffleQuickmatch()) {
            (void)fprintf(stderr, "pause: no next Quickmatch could be seated\n");
            return MOTECH_OK;
        }
        next = true;
    } else {
        next = ScenarioSetup_StartRandomCupStage() != 0;
    }
    if (!next) {
        G_PauseReleaseMatch();
        const int closed = pause_close_all();
        return closed != MOTECH_OK ? closed : UI_ScreenOpen(PAUSE_EXIT_MULTIPLAYER_SETUP);
    }
    G_PauseHoldBlack();
    pause_end();
    pause_release_level();
    pause_silence(false);
    const int closed = pause_close_all();
    if (closed == MOTECH_OK) {
        Stage_StartConfiguredMatch();
    }
    return closed;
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
        case PAUSE_ROW_OPTIONS:
            /* The one Options page of the main menu, over the bay behind the menu whoosh: its Back closes it and shows the
             * bay again. */
            return G_PauseSweepTo(PAUSE_PAGE_OPTIONS);
        case PAUSE_ROW_SKIP:
            return UI_ScreenOpen(PAUSE_SCREEN_SKIP);
        case PAUSE_ROW_QUIT:
            return UI_ScreenOpen(PAUSE_SCREEN_QUIT);
        default:
            return MOTECH_OK;
        }
    }
    const bool declined = action->kind == MWUI_ACT_ACTIVATE && action->id == PAUSE_ROW_NO;
    if (declined || action->kind == MWUI_ACT_BACK) {
        return UI_ScreenClose(owner);
    }
    if (action->kind == MWUI_ACT_ACTIVATE && action->id == PAUSE_ROW_YES) {
        return owner == PAUSE_SCREEN_QUIT ? pause_confirm_quit() : G_PauseSweep(MENU_GO_MATCH_SKIP, pause_arrive_next);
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
    case PAUSE_SCREEN_MATCH:
        return G_PauseMatchAction(action);
    case PAUSE_SCREEN_RULES:
        return G_PauseRulesAction(action);
    case PAUSE_SCREEN_START:
        return G_PauseStartAction(action);
    default:
        return MOTECH_ERR_NOT_FOUND;
    }
}
