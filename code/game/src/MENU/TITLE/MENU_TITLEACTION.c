/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Game side of the title screens: boot and legal, title, press any button, the support screen of the third start, main
 *         menu with its whoosh, new game or continue, six choice and paired choices. G_MenuTitleAction answers one solved action of a screen and
 *         G_MenuTitleTick steps the sweep by the time of each engine tick.
 */
#include "COMMON/SHARED_GAMESLOT.H"
#include "PORT/BOOT_SEQUENCE.H"
#include "PORT/MENU_SEAM.H"
#include "PORT/MENU_SOUND.H"
#include "TRIALS/TRIALS_FLOW.H"
#include "TRIALS/TRIALS_MATCH.H"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "audio/s_events.h"
#include "motech/status.h"
#include "sys/sys_frame.h"
#include "ui/screens/support_state.h"
#include "ui/screens/title_state.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"

/* The pages the main menu leaves to. */
enum {
    PAGE_OPTIONS = 20001,
    PAGE_MULTIPLAYER = 20018,
    PAGE_TRIALS = 20020,
    PAGE_HONORS = 20053
};

/* The session mode of the title, where the mode 20 fade of the legal page lands. */
enum { TITLE_MODE = 8 };

/* The voice of the whoosh cue, or zero when none sounds. */
static uint32_t whoosh_voice;

/* Whether the sweep over the main menu leads to the desktop, else to the title. */
static bool quits;

/* Whether that sweep has run its exit. Its black stands until the title mode resets the cover. */
static bool left;

/* Whether the mode 20 fade in flight is the one of the legal Continue, which lands on the press page. */
static bool landing;

extern void Frontend_EnsureStatsProfile(void);
extern void Frontend_ResetPlayedLevels(void);
extern int Frontend_HasPlayedLevels(void);
extern int Frontend_BeginTitleFade(void);
extern int Frontend_BeginModeFade(int target);
extern int Frontend_ModeFadeLanded(int target);
extern int Frontend_EndTitleFade(void);
extern int Frontend_StartAttractDemo(void);

/**
 * Sweeps the main menu to black toward an exit and sounds the whoosh.
 * @param to_desktop True to quit the game, false for the title.
 * @return MOTECH_OK, or the status of the cue when it could not start. A failed cue stops the sweep.
 */
static int title_sweep(bool to_desktop) {
    if (!menu_sweep_start(MENU_COVER_MAIN, MENU_SWEEP_MATCH)) {
        return MOTECH_OK;
    }
    quits = to_desktop;
    left = false;
    const int status = G_MenuWhoosh(&whoosh_voice);
    if (status != MOTECH_OK) {
        menu_sweep_reset(MENU_COVER_MAIN);
        return status;
    }
    return UI_ScreenRefresh(TITLE_OWNER_MAIN);
}

/**
 * Answers an action on the boot and legal page: the mode 20 fade takes the legal page to black and the title fades in.
 * The press page and the backdrop open on the tick the mode changes (G_MenuTitleTick).
 * @param action The solved action.
 * @return MOTECH_OK.
 */
static int title_boot(const MwuiAction *action) {
    if (action->kind != MWUI_ACT_ACTIVATE && action->kind != MWUI_ACT_BACK) {
        return MOTECH_OK;
    }
    if (landing || !Frontend_BeginModeFade(TITLE_MODE)) {
        return MOTECH_OK;
    }
    landing = true;
    return MOTECH_OK;
}

/**
 * Puts the main menu in the place of the title, or before it the support screen while that waits: the backdrop closes at once,
 * with no fade and no black, and the glass unfolds from the bare rock with its open cue.
 * @return MOTECH_OK or the status of the screen change.
 */
static int title_enter_menu(void) {
    if (UI_ScreenTop(UI_LAYER_HUD) == TITLE_OWNER_BACKDROP) {
        const int status = UI_ScreenClose(TITLE_OWNER_BACKDROP);
        if (status != MOTECH_OK) {
            return status;
        }
    }
    return UI_ScreenCut(Support_Waits() ? TITLE_OWNER_SUPPORT : TITLE_OWNER_MAIN, UI_CUT_OPENING);
}

/**
 * Answers an action on the press any button page: the main menu unfolds in its place, with the open cue. A press
 * while the session changes mode is not taken.
 * @param action The solved action.
 * @return MOTECH_OK or the status of the screen change.
 */
static int title_press(const MwuiAction *action) {
    if (action->kind != MWUI_ACT_ACTIVATE) {
        return MOTECH_OK;
    }
    if (landing || !Frontend_EndTitleFade()) {
        return MOTECH_OK;
    }
    G_BootPress();
    return title_enter_menu();
}

/**
 * Leaves the support screen for good: its glass folds away and the main menu unfolds after it.
 * @return MOTECH_OK or the first failing status. A refused main menu leaves the screen open.
 */
static int title_leave_support(void) {
    const int opened = UI_ScreenOpen(TITLE_OWNER_MAIN);
    if (opened != MOTECH_OK) {
        return opened;
    }
    Support_Done();
    return UI_ScreenClose(TITLE_OWNER_SUPPORT); /* it stands under the menu now, so nothing is drawn for it */
}

/**
 * Answers an action on the support screen. A link opens outside the game and leaves the screen up.
 * @param action The solved action.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for an unknown row, or the status of the screen change.
 */
static int title_support(const MwuiAction *action) {
    if (action->kind == MWUI_ACT_BACK) {
        return title_leave_support();
    }
    if (action->kind != MWUI_ACT_ACTIVATE) {
        return MOTECH_OK;
    }
    return action->id == SUPPORT_ID_CONTINUE ? title_leave_support() : Support_Follow(action->id);
}

/**
 * Takes the press of the title when the intro is skipped: the page after it unfolds in the place of the press page.
 * @return MOTECH_OK, MOTECH_ERR_CONTRACT when the session still changes mode, or the status of the screen change.
 */
int G_MenuTitleSkip(void) {
    return Frontend_EndTitleFade() ? title_enter_menu() : MOTECH_ERR_CONTRACT;
}

/**
 * Answers an action on the main menu. Under its cover every action is ignored.
 * @param action The solved action.
 * @return MOTECH_OK or the status of the screen change.
 */
static int title_menu(const MwuiAction *action) {
    if (menu_sweep_stage(MENU_COVER_MAIN) != MENU_SWEEP_IDLE) {
        return MOTECH_OK;
    }
    if (action->kind == MWUI_ACT_BACK) {
        return title_sweep(false);
    }
    if (action->kind != MWUI_ACT_ACTIVATE) {
        return MOTECH_OK;
    }
    switch (action->id) {
    case TITLE_ID_MAIN_TRIALS:
        return UI_ScreenOpen(PAGE_TRIALS);
    case TITLE_ID_MAIN_ARCADE:
        return UI_ScreenOpen(PAGE_MULTIPLAYER);
    case TITLE_ID_MAIN_HONORS:
        Frontend_EnsureStatsProfile();
        return UI_ScreenOpen(PAGE_HONORS);
    case TITLE_ID_MAIN_OPTIONS:
        return UI_ScreenOpen(PAGE_OPTIONS);
    case TITLE_ID_MAIN_QUIT:
        return title_sweep(true);
    default:
        return MOTECH_ERR_INVALID;
    }
}

/**
 * Leaves the new game page for the next page. The page opens again when the next one refuses.
 * @param open Opens the next page.
 * @return MOTECH_OK or the first failing status.
 */
static int title_leave_new_game(int (*open)(void)) {
    const int closed = UI_ScreenClose(TITLE_OWNER_NEW_GAME);
    if (closed != MOTECH_OK) {
        return closed;
    }
    const int opened = open();
    if (opened != MOTECH_OK) {
        const int restored = UI_ScreenOpen(TITLE_OWNER_NEW_GAME);
        return restored != MOTECH_OK ? restored : opened;
    }
    return MOTECH_OK;
}

/** Shows the main menu in the place of the new game page, which has closed. It lies under the page already, save after a match. */
static int title_open_main(void) {
    return UI_ScreenTop(UI_LAYER_MENU) == TITLE_OWNER_MAIN ? MOTECH_OK : UI_ScreenOpen(TITLE_OWNER_MAIN);
}

/** Tells whether the chosen Trial keeps a run on a map. The new game page shows only once there is one. */
static bool title_keeps_run(void) {
    return g_gameSettings.controllerMode == PLAY_MODE_TRIALS_GRAPH;
}

/**
 * Answers an action on the new game page. CONTINUE goes to the map with the characters the loaded players played last, NEW GAME
 * starts the trials over from character select: players who have finished any are asked first. For a Trials run CONTINUE goes on
 * with it and NEW RUN starts another in its place, which is asked first too. GO BACK leaves for the main menu.
 * @param action The solved action.
 * @return MOTECH_OK or the status of the screen change.
 */
static int title_new_game(const MwuiAction *action) {
    if (action->kind == MWUI_ACT_BACK) {
        return title_leave_new_game(title_open_main);
    }
    if (action->kind != MWUI_ACT_ACTIVATE) {
        return MOTECH_OK;
    }
    switch (action->id) {
    case TITLE_ID_NEW_GAME:
        if (title_keeps_run() || Frontend_HasPlayedLevels()) {
            return UI_ScreenOpen(TITLE_OWNER_PAIR);
        }
        return title_leave_new_game(G_MenuOpenCharacterSelect);
    case TITLE_ID_NEW_CONTINUE:
        return title_leave_new_game(title_keeps_run() ? TrialsFlow_Resume : G_MenuContinueTrials);
    case TITLE_ID_NEW_BACK:
        return title_leave_new_game(title_open_main);
    default:
        return MOTECH_ERR_INVALID;
    }
}

/**
 * Answers an action on the paired choices: Reset clears the played levels and opens the character select in place of the new
 * game page under it, or starts a new run there. The kept run stays until the new one begins past character select. Keep goes back
 * to that page.
 * @param action The solved action.
 * @return MOTECH_OK or the status of the screen change.
 */
static int title_pair(const MwuiAction *action) {
    if (action->kind == MWUI_ACT_BACK) {
        return UI_ScreenClose(TITLE_OWNER_PAIR);
    }
    if (action->kind != MWUI_ACT_ACTIVATE) {
        return MOTECH_OK;
    }
    switch (action->id) {
    case TITLE_ID_PAIR_RESET: {
        const bool run = title_keeps_run();
        if (!run) {
            Frontend_ResetPlayedLevels();
        }
        const int closed = UI_ScreenClose(TITLE_OWNER_PAIR);
        if (closed != MOTECH_OK) {
            return closed;
        }
        return title_leave_new_game(run ? TrialsFlow_NewRun : G_MenuOpenCharacterSelect);
    }
    case TITLE_ID_PAIR_KEEP:
        return UI_ScreenClose(TITLE_OWNER_PAIR);
    default:
        return MOTECH_ERR_INVALID;
    }
}

/**
 * Answers one solved action of a title screen.
 * @param owner Screen owner of the title slice.
 * @param action Solved menu action from UI_ScreenInput.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a null action or an id the screen does not own, MOTECH_ERR_NOT_FOUND for an
 *         owner outside the slice, or the status of the screen change.
 */
int G_MenuTitleAction(int owner, const MwuiAction *action) {
    if (!action) {
        return MOTECH_ERR_INVALID;
    }
    switch (owner) {
    case TITLE_OWNER_BOOT:
        return title_boot(action);
    case TITLE_OWNER_BACKDROP:
        return MOTECH_OK;
    case TITLE_OWNER_PRESS:
        return title_press(action);
    case TITLE_OWNER_SUPPORT:
        return title_support(action);
    case TITLE_OWNER_MAIN:
        return title_menu(action);
    case TITLE_OWNER_NEW_GAME:
        return title_new_game(action);
    case TITLE_OWNER_PAIR:
        return title_pair(action);
    default:
        return MOTECH_ERR_NOT_FOUND;
    }
}

/**
 * Runs the exit the sweep over the main menu led to. The way to the title starts the title fade and leaves the black up, which
 * stands until the title mode cuts to the press page. A fade or a mode change in flight refuses it before anything changed, and the
 * next step offers it again.
 */
static void title_exit(void) {
    if (quits) {
        Sys_FrameRequestQuit();
        left = true;
        return;
    }
    left = Frontend_BeginTitleFade() != 0;
    if (left) {
        whoosh_voice = 0;
    }
}

/**
 * Steps the sweep over the main menu: the exit once it has held its black and, for Quit, the cue has ended, so closing the game
 * does not cut it.
 * @param seconds Length of the step.
 */
static void title_tick_sweep(double seconds) {
    if (left || menu_sweep_step(MENU_COVER_MAIN, seconds) != MENU_SWEEP_OVER) {
        return;
    }
    const bool sounding = whoosh_voice != 0 && S_EventState(whoosh_voice) != 0;
    if (!quits || !sounding) {
        title_exit();
    }
}

/**
 * Waits for the mode 20 fade the legal Continue started. The tick the session has changed mode and its fade in runs, the
 * title backdrop opens behind the black, beside the press page the title mode cut to.
 * @return MOTECH_OK or the status of the refused screen change.
 */
static int title_tick_landing(void) {
    if (!landing || !Frontend_ModeFadeLanded(TITLE_MODE)) {
        return MOTECH_OK;
    }
    landing = false;
    return UI_ScreenTop(UI_LAYER_HUD) == TITLE_OWNER_BACKDROP ? MOTECH_OK : UI_ScreenOpen(TITLE_OWNER_BACKDROP);
}

/**
 * Steps the press prompt while the press page is the top of the menu layer. A page left idle for the whole wait starts the demo.
 * Off the page the prompt and the wait start over.
 * @param seconds Length of the step.
 */
static void title_tick_prompt(double seconds) {
    if (UI_ScreenTop(UI_LAYER_MENU) != TITLE_OWNER_PRESS) {
        TitlePrompt_Reset();
        return;
    }
    TitlePrompt_Step(seconds);
    /* A demo refused by a mode change in flight is offered again on the next step. */
    if (TitlePrompt_Idle() && Frontend_StartAttractDemo()) {
        TitlePrompt_Reset();
    }
}

/**
 * Steps the title once an engine tick: the sweep over the main menu, the landing of the mode 20 fade and the press prompt.
 */
void G_MenuTitleTick(double seconds) {
    title_tick_sweep(seconds);
    const int status = title_tick_landing();
    if (status == MOTECH_OK) {
        title_tick_prompt(seconds);
    }
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "title tick failed: status %d\n", status);
        abort();
    }
}
