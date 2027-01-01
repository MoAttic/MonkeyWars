/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Routes declarative UI menu actions by screen owner ID to the owning slice handler.
 */
#include "COMMON/FIXED_STEP.H"
#include "PORT/MENU_SEAM.H"
#include "PORT/PLAYER_FLOW.H"
#include "PORT/TRIAL_MATCHUP.H"
#include "../../FRONTEND/RESULTS/RESULTS_ACTION.h"
#include "MENU/MENU_MODELS.H"

#include <stdint.h>

#include "motech/status.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"
#include "sys/sys_thread.h"
#include "ui/screens/console_frame.h"
#include "ui/screens/content_screen.h"
#include "ui/screens/honors_screens.h"
#include "ui/screens/options_rows.h"
#include "ui/screens/pack_screen.h"
#include "ui/screens/pause_ids.h"
#include "ui/screens/select_state.h"
#include "ui/screens/title_state.h"
#include "ui/screens/trials_screens.h"

/** Screen owner of the main menu, whose opening clears the previous match. */
static constexpr int ROUTER_OWNER_MAIN_MENU = 3;

/** Takes every press on the match start and results wipes and answers none. */
static int wipe_action(int owner, const MwuiAction *action) {
    (void)owner;
    (void)action;
    return MOTECH_OK;
}

/** Hands an action to Content Options, which is one screen. */
static int content_action(int owner, const MwuiAction *action) {
    (void)owner;
    return G_MenuContentAction(action);
}

/** Hands an action to the page of a content pack, which is one screen. */
static int pack_action(int owner, const MwuiAction *action) {
    (void)owner;
    return PackScreen_Action(action);
}

/** Hands an action to the matchup of a Trial, which is one screen. */
static int matchup_action(int owner, const MwuiAction *action) {
    (void)owner;
    return G_PauseMatchupAction(action);
}

/** The slice that answers each screen, by the owners of screens.h. */
static const struct {
    int owner;
    int (*handle)(int owner, const MwuiAction *action);
} k_owners[] = {
    {0, G_MenuTitleAction}, {2, G_MenuTitleAction}, {3, G_MenuTitleAction}, {9, G_MenuTitleAction},
    {24, G_MenuTitleAction}, {33, G_MenuTitleAction}, {TITLE_OWNER_SUPPORT, G_MenuTitleAction},
    {20037, wipe_action}, {20038, wipe_action},
    {1, G_MenuPauseAction}, {14, G_MenuPauseAction}, {23, G_MenuPauseAction}, {25, G_MenuPauseAction},
    {31, G_MenuPauseAction}, {32, G_MenuPauseAction},
    {20001, G_MenuOptionsAction}, {20002, G_MenuOptionsAction}, {20005, G_MenuOptionsAction},
    {20028, G_MenuOptionsAction}, {20032, G_MenuOptionsAction}, {OPT_PAGE_CREDITS, G_MenuOptionsAction},
    {OPT_PAGE_N64_RESET, G_MenuOptionsAction},
    {CONTENT_SCREEN_OWNER, content_action},
    {PACK_SCREEN_OWNER, pack_action},
    {5, G_MenuPlayersAction}, {20003, G_MenuPlayersAction}, {20013, G_MenuPlayersAction},
    {20022, G_MenuPlayersAction}, {20023, G_MenuPlayersAction}, {20024, G_MenuPlayersAction},
    {7, G_MenuSelectAction}, {8, G_MenuSelectAction}, {12, G_MenuSelectAction},
    {20, G_MenuMatchAction}, {21, G_MenuMatchAction}, {20018, G_MenuMatchAction},
    {20048, G_MenuMatchAction},
    {HEADCOUNT_SCREEN, G_MenuPlayerFlowAction},
    {10, G_MenuTrialsAction}, {15, G_MenuTrialsAction}, {16, G_MenuTrialsAction}, {20020, G_MenuTrialsAction},
    {20021, G_MenuTrialsAction}, {20047, G_MenuTrialsAction}, {20057, G_MenuTrialsAction},
    {TRIALS_OWNER_MATCHUP, matchup_action},
    {UI_SELECT_OWNER_BAG, G_MenuTrialsAction},
    {HONORS_OWNER_HUB, G_MenuHonorsAction}, {HONORS_OWNER_AWARDS, G_MenuHonorsAction}, {HONORS_OWNER_CAREER, G_MenuHonorsAction},
    {17, G_MenuResultsAction}, {18, G_MenuResultsAction},
    {19, G_MenuPakAction},
};

/**
 * Dispatches one declarative UI action to the slice that owns screen owner.
 * @param owner Screen owner identifier from screens.h.
 * @param action Solved menu action from UI_ScreenInput.
 * @return MOTECH_OK on handling or MOTECH_ERR_NOT_FOUND for an unmapped owner.
 */
int G_MenuAction(int owner, const MwuiAction *action) {
    if (!action) {
        return MOTECH_ERR_INVALID;
    }
    for (size_t i = 0; i < sizeof k_owners / sizeof k_owners[0]; i++) {
        if (k_owners[i].owner == owner) {
            return k_owners[i].handle(owner, action);
        }
    }
    return MOTECH_ERR_NOT_FOUND;
}

/**
 * Tells the scene whether a live match is behind the menu: while a match stands paused, whatever options page is open over the
 * pause, and while the top screen of the menu layer is one of the pause screens, which open only over a running match.
 */
static void router_note_world(void) {
    if (G_MatchPaused()) {
        UI_SceneSetWorld(true);
        return;
    }
    switch (UI_ScreenTop(UI_LAYER_MENU)) {
    case PAUSE_SCREEN_ROOT:
    case PAUSE_SCREEN_MATCH:
    case PAUSE_SCREEN_RULES:
    case PAUSE_SCREEN_QUIT:
    case PAUSE_SCREEN_SKIP:
        UI_SceneSetWorld(true);
        break;
    default:
        UI_SceneSetWorld(false);
        break;
    }
}

/**
 * Default hook invoked when a declarative screen opens.
 * @param owner Screen owner identifier.
 */
void G_MenuOpened(int owner) {
    if (owner == ROUTER_OWNER_MAIN_MENU) {
        G_MenuTitleEnter();
    }
    if (owner == OPT_PAGE_CREDITS) {
        Options_CreditsReset();
    }
    router_note_world();
}

/**
 * Steps every menu slice that runs on time. The game tick calls it once an engine tick.
 * @param seconds Length of the tick.
 */
void G_MenuFrameTick(double seconds) {
    static float arena_seconds;
    G_MenuTitleTick(seconds);
    G_PauseStartTick(seconds);
    G_ResultsFrameTick(seconds);
    if (UI_ScreenTop(UI_LAYER_MENU) == OPT_PAGE_CREDITS) {
        Options_CreditsStep(seconds);
    }
    Menu_StepTrialDrawer(seconds);
    if (Game_TimerStep(&arena_seconds, (float)seconds, (float)GAME_AUTHORED_SECONDS)) {
        Menu_StepArenaView();
    }
}

/** Frontend mode flag set by the screens that open and close the frontend. */
static int s_frontend_mode_one;

/**
 * Reports whether any frontend screen is open on the menu layer.
 * @return True while a menu screen is open.
 */
bool G_FrontendActive(void) {
    return UI_ScreenTop(UI_LAYER_MENU) >= 0;
}

/**
 * Reads the frontend mode flag.
 * @return The flag last stored by G_FrontendSetModeOne, 0 before the first store.
 */
int G_FrontendModeOne(void) {
    return s_frontend_mode_one;
}

/**
 * Stores the frontend mode flag.
 * @param flag New flag value.
 */
void G_FrontendSetModeOne(int flag) {
    s_frontend_mode_one = flag;
}

/** Closes every open screen on the menu layer, topmost first. */
void G_FrontendRequestClose(void) {
    int top = UI_ScreenTop(UI_LAYER_MENU);

    while (top >= 0) {
        if (UI_ScreenClose(top) != MOTECH_OK) {
            break;
        }
        top = UI_ScreenTop(UI_LAYER_MENU);
    }
}

/**
 * Default hook invoked when a declarative screen closes.
 * @param owner Screen owner identifier.
 */
void G_MenuClosed(int owner) {
    /* The Options page over the mission tree takes its console off with it. The pause keeps its own until it ends. */
    if (owner == PAUSE_PAGE_OPTIONS && !G_MatchPaused()) {
        ConsoleFrame_Set(nullptr);
    }
    if (owner == TRIALS_OWNER_CATALOG || owner == TRIALS_OWNER_OPTIONS) {
        G_TrialsMapClosed();
    }
    if (owner == TRIALS_OWNER_MATCHUP) {
        Matchup_Leave();
    }
    router_note_world();
}
