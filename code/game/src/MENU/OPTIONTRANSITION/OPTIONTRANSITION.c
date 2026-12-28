/**
 * @module The match start notice, screen 25, the Quickmatch origin of a match, and the menu sweeps inside a match session.
 *
 * Every sweep holds its solid black for MENU_SWEEP_HOLD_SECONDS before the screen under it changes.
 *
 * Choosing OPTIONS on the pause bay sounds the same whoosh and sweeps the bay to black. The black of the sweep stays
 * until the bay is gone and lifts just before the first step of the Options page, so its doors slide in over the rock in full view
 * and the match never shows between. Leaving that page for the bay whooshes and sweeps the same way, while the pages under
 * Options change with no sweep. A confirmed quit and a confirmed skip sweep to black, whatever started the match.
 *
 * Every entry to the notice (Quickmatch, Trials and Create Match) shows the same lines. Create Match and Trials show them in
 * the steel console of the setup pages, with the arena of the match in the lower bay. A trial keeps its fighter in the upper one. Accepting the notice sounds the
 * menu whoosh and wipes the notice and all below it to black with the cartridge's options image transition, its pictures held
 * as long as the original takes (menu_motion.h). The box of a Quickmatch folds away under the wipe. The end of the wipe releases the setup scene, remembers whether Quickmatch built the match, and starts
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
#include "COMMON/GAME_SESSION.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/MENU_SOUND.H"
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

/** Set while the box of the notice folds away under the sweep that starts its match. */
static bool s_notice_leaves;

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
    /* A trial has its arena and its fighter, whatever Create Match chose last. */
    if (g_gameSettings.controllerMode != 0) {
        return PAUSE_NOTICE_TRIAL;
    }
    return Match_StateGet()->selection == 0 ? PAUSE_NOTICE_GAUNTLET : PAUSE_NOTICE_ARENA;
}

bool G_PauseNoticeLeaves(void) {
    return s_notice_leaves;
}

/**
 * Opens the match start notice.
 * @return The status of UI_ScreenOpen.
 */
int G_PauseOpenMatchStart(void) {
    s_notice_leaves = false;
    return UI_ScreenOpen(PAUSE_SCREEN_START);
}

/** What the running sweep does behind its black, nullptr while none runs. */
static PauseArrival *s_arrival;

/** The page a sweep opens or closes. */
static int s_page;

/** Set while the screen a sweep covered still gives way, under the black last frame of the sweep, to the one it leads to. */
static bool s_uncovering;

int G_PauseSweep(MenuGo go, PauseArrival *arrival) {
    if (MatchWipe_Active() || s_uncovering) {
        return MOTECH_OK;
    }
    const MenuTransition transition = menu_transition(go);
    const int played = G_MenuGoSound(go, nullptr);
    if (played != MOTECH_OK) {
        return played;
    }
    s_arrival = arrival;
    MatchWipe_Start(transition.sweep);
    const int cut = UI_ScreenCut(TITLE_OWNER_MATCH_WIPE, UI_CUT_SETTLED);
    if (cut != MOTECH_OK) {
        G_Fatal("the menu wipe could not open: status %d", cut);
    }
    return MOTECH_OK;
}

void G_PauseHoldBlack(void) {
    s_black_mode = (int)g_gameSession.mode;
    UI_FadeBuilt(255);
}

/** Opens the page a sweep leads to, over the screen it covered. */
static int arrive_at_page(void) {
    return UI_ScreenOpen(s_page);
}

/** Closes the page a sweep leaves, over the screen beneath it. */
static int arrive_behind_page(void) {
    return UI_ScreenClose(s_page);
}

/** Sweeps over a page change. A sweep already running keeps its own page. */
static int sweep_page(MenuGo go, int page, PauseArrival *arrival) {
    if (!MatchWipe_Active() && !s_uncovering) {
        s_page = page;
    }
    return G_PauseSweep(go, arrival);
}

int G_PauseSweepTo(int page) {
    return sweep_page(MENU_GO_PAUSE_OPTIONS, page, arrive_at_page);
}

int G_PauseSweepBack(int page) {
    return sweep_page(MENU_GO_PAUSE_RETURN, page, arrive_behind_page);
}

/**
 * Starts the configured match from the notice. The notice closes first, while the screens it stands on are whole, and the
 * match start closes those.
 * @return The status of UI_ScreenClose.
 */
static int pause_start_match(void) {
    G_PauseHoldBlack(); /* before any screen under the solid last frame closes */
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
    s_notice_leaves = false;
    Stage_StartConfiguredMatch();
    Control_SetControllerMode(1);
    return MOTECH_OK;
}

bool G_PauseStartBlack(void) {
    return s_black_mode != NO_MODE && (int)g_gameSession.mode == s_black_mode;
}

void G_PauseStartTick(double seconds) {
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
    } else if (!MatchWipe_Step(seconds)) {
        status = UI_ScreenRefresh(TITLE_OWNER_MATCH_WIPE);
    } else {
        PauseArrival *const arrival = s_arrival;
        s_arrival = nullptr;
        status = arrival();
        /* A match that starts takes the black over with the veil. Else the last frame stays until the menu below has changed. */
        if (status == MOTECH_OK && s_black_mode != NO_MODE) {
            status = UI_ScreenClose(TITLE_OWNER_MATCH_WIPE);
        } else {
            s_uncovering = status == MOTECH_OK;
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
        /* A notice's start is a trial's while a trial mode stands, as its arena view reads it. */
        const bool trial = !s_quickmatch_start && g_gameSettings.controllerMode != 0;
        const int swept = G_PauseSweep(trial ? MENU_GO_TRIAL_START : MENU_GO_MATCH_START, pause_start_match);
        if (swept != MOTECH_OK || !s_quickmatch_start) {
            return swept;
        }
        /* The whoosh is the sound of the box: it folds under the sweep, and the notice stays on top until the match starts. */
        s_notice_leaves = true;
        return UI_ScreenOpen(PAUSE_SCREEN_START);
    }
    if (action->kind == MWUI_ACT_BACK) {
        s_quickmatch_start = 0;
        return UI_ScreenClose(PAUSE_SCREEN_START);
    }
    return MOTECH_OK;
}
