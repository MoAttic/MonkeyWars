/**
 * @module The match start notice, screen 25, the Quickmatch origin of a match, and the menu sweeps inside a match session.
 *
 * Choosing OPTIONS on the pause bay sounds the same whoosh and sweeps the bay to black. The black last frame of the sweep stays
 * until the bay is gone and lifts just before the first step of the Options page, so its doors slide in over the rock in full view
 * and the match never shows between.
 *
 * Every entry to the notice (Quickmatch, Trials and Create Match) shows the same lines. Create Match and Trials show them in
 * the steel console of the setup pages, with the arena of the match in the lower bay. Accepting the notice sounds the
 * menu whoosh and wipes the notice and all below it to black with the cartridge's options image transition, its pictures held
 * as long as the original takes (menu_motion.h). The end of the wipe releases the setup scene, remembers whether Quickmatch built the match, and starts
 * the configured match. The screen stays black until the session leaves the mode of the menu, whose own fade in follows.
 */
#include "COMMON/ACCESS_S8_10F.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/MENU_INITIALIZEOPTIONSSCENE.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/NUMBERPADSCREEN.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "TYPES.H"
#include "audio/s_events.h"
#include "COMMON/GAME_SESSION.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/MENU_WHOOSH_SOUND.H"
#include "MENU/MENU_MODELS.H"
#include "motech/status.h"
#include "ui/screens/match_ids.h"
#include "ui/screens/pause_ids.h"
#include "ui/screens/title_state.h"
#include "ui/ui_fade.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"

extern void Stage_StartConfiguredMatch(void);
extern void CL_QuickMatch_ClearIntroOverlay(void);
extern void Setup_Release(void);

/** Set while the notice opens a Quickmatch match, which builds its match from the main menu with no setup scene open. */
static int s_quickmatch_start;

/** Set when the running match was started by Quickmatch, read once by the match exit and cleared by every match start. */
static int s_quickmatch_origin;

/** No session mode: the screen is not held black. */
enum { NO_MODE = -1 };

/** The session mode the wipe ended in, held black until the session leaves it. */
static int s_black_mode = NO_MODE;

/**
 * Marks that the next match start comes from Quickmatch, or clears the mark.
 * @param active Nonzero for Quickmatch.
 */
void Menu_SetQuickmatchOptionsTransition(int active) {
    s_quickmatch_start = active != 0;
}

/**
 * Whether the running match was started by Quickmatch. The pause menu and the results screen read it.
 * @return 1 for a Quickmatch match.
 */
int Menu_IsQuickmatchMatch(void) {
    return s_quickmatch_origin != 0;
}

/**
 * Resolves the screen a match exit opens. Every exit that would open the multiplayer setup (screen 20) goes through here.
 * A Quickmatch match returns to the main menu and clears its origin, any other match keeps its screen.
 * @param screen The screen the exit would open.
 * @return The screen to open.
 */
int Menu_ResolveMatchExitScreen(int screen) {
    if (screen == PAUSE_EXIT_MULTIPLAYER_SETUP && s_quickmatch_origin) {
        s_quickmatch_origin = 0;
        return PAUSE_EXIT_MAIN_MENU;
    }
    return screen;
}

int G_PauseNoticeKind(void) {
    if (s_quickmatch_start) {
        return PAUSE_NOTICE_BOX;
    }
    /* A trial has its arena, whatever Create Match chose last. */
    const bool gauntlet = g_gameSettings.controllerMode == 0 && Match_StateGet()->selection == 0;
    return gauntlet ? PAUSE_NOTICE_GAUNTLET : PAUSE_NOTICE_ARENA;
}

/**
 * Opens the match start notice.
 * @return The status of UI_ScreenOpen.
 */
int G_PauseOpenMatchStart(void) {
    return UI_ScreenOpen(PAUSE_SCREEN_START);
}

/** No page: the running wipe starts the match. */
enum { NO_PAGE = -1 };

/** The page the running wipe opens, NO_PAGE for the wipe over the match start notice. */
static int s_wipe_page = NO_PAGE;

/** Set while the screen a sweep covered still gives way, under the black last frame of the sweep, to the page it leads to. */
static bool s_uncovering;

/**
 * Sounds the menu whoosh and starts the wipe over what is shown.
 * @return MOTECH_OK, or the status of the refused cue, which starts nothing.
 */
static int wipe_start(MenuSweep sweep) {
    const S_EventSource source = {.gain = 1.0f, .pitch = 1.0f, .player = -1, .spatial = false};
    /* A run with no audio plugin answers MOTECH_ERR_CONTRACT and wipes in silence. */
    const int played = S_EventPlay(SOUND_MENU_WHOOSH, &source, nullptr);
    if (played != MOTECH_OK && played != MOTECH_ERR_CONTRACT) {
        return played;
    }
    MatchWipe_Start(sweep);
    const int cut = UI_ScreenCut(TITLE_OWNER_MATCH_WIPE, UI_CUT_SETTLED);
    if (cut != MOTECH_OK) {
        G_Fatal("the menu wipe could not open: status %d", cut);
    }
    return MOTECH_OK;
}

int G_PauseSweepTo(int page) {
    if (MatchWipe_Active() || s_uncovering) {
        return MOTECH_OK;
    }
    /* A notice's start is a trial's while a trial mode stands, as its arena view reads it. */
    const MenuSweep sweep = page != NO_PAGE                                              ? MENU_SWEEP_PAUSE
                            : !s_quickmatch_start && g_gameSettings.controllerMode != 0 ? MENU_SWEEP_TRIALS
                                                                                        : MENU_SWEEP_MATCH;
    const int status = wipe_start(sweep);
    if (status == MOTECH_OK) {
        s_wipe_page = page;
    }
    return status;
}

/**
 * Starts the configured match from the notice. The notice closes first, while the screens it stands on are whole, and the
 * match start closes those.
 * @return The status of UI_ScreenClose.
 */
static int pause_start_match(void) {
    const int closed = UI_ScreenClose(PAUSE_SCREEN_START);
    if (closed != MOTECH_OK) {
        return closed;
    }
    if (!s_quickmatch_start) {
        CL_QuickMatch_ClearIntroOverlay();
        Menu_CloseArenaView();
        Setup_Release();
    }
    s_quickmatch_origin = s_quickmatch_start;
    s_quickmatch_start = 0;
    Stage_StartConfiguredMatch();
    Control_SetControllerMode(1);
    return MOTECH_OK;
}

bool G_PauseStartBlack(void) {
    return s_black_mode != NO_MODE && (int)g_gameSession.mode == s_black_mode;
}

void G_PauseStartTick(void) {
    if (!G_PauseStartBlack()) {
        s_black_mode = NO_MODE;
    }
    int status;
    if (s_uncovering) {
        if (UI_SceneChanging(UI_LAYER_MENU)) {
            return;
        }
        s_uncovering = false;
        status = UI_ScreenClose(TITLE_OWNER_MATCH_WIPE);
        UI_SceneClear(UI_LAYER_COVER); /* the black goes at once. The menus step after this, so the first step of the doors is in view */
    } else if (!MatchWipe_Active()) {
        return;
    } else if (!MatchWipe_Step()) {
        status = UI_ScreenRefresh(TITLE_OWNER_MATCH_WIPE);
    } else if (s_wipe_page != NO_PAGE) {
        /* The black last frame stays over the layer while the bay gives way to the page. */
        status = UI_ScreenOpen(s_wipe_page);
        s_wipe_page = NO_PAGE;
        s_uncovering = status == MOTECH_OK;
    } else {
        /* The veil takes over from the solid last frame of the wipe before any screen under it closes. */
        s_black_mode = (int)g_gameSession.mode;
        UI_FadeBuilt(255);
        status = pause_start_match();
        if (status == MOTECH_OK) {
            status = UI_ScreenClose(TITLE_OWNER_MATCH_WIPE);
        }
    }
    if (status != MOTECH_OK) {
        G_Fatal("the menu wipe failed: status %d", status);
    }
}

/**
 * Acts on a row of the match start notice, screen 25. While the wipe runs every action is ignored.
 * @param action The solved action.
 * @return MOTECH_OK or the status of the screen it closed.
 */
int G_PauseStartAction(const MwuiAction *action) {
    if (MatchWipe_Active()) {
        return MOTECH_OK;
    }
    if (action->kind == MWUI_ACT_ACTIVATE && action->id == PAUSE_ROW_NOTICE_START) {
        return G_PauseSweepTo(NO_PAGE);
    }
    if (action->kind == MWUI_ACT_BACK) {
        s_quickmatch_start = 0;
        return UI_ScreenClose(PAUSE_SCREEN_START);
    }
    return MOTECH_OK;
}
