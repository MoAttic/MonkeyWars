/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Game side of the title screens: boot and legal, title, press any button, main menu with its whoosh, new game or
 *         continue, six choice and paired choices. G_MenuTitleAction answers one solved action of a screen and
 *         G_MenuTitleTick steps the whoosh by the time of each game frame.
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
#include "ui/screens/title_state.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"

/* The pages the main menu leaves to. */
enum {
    PAGE_PLAYER_STATS = 16,
    PAGE_PAK = 19,
    PAGE_OPTIONS = 20001,
    PAGE_MULTIPLAYER = 20018,
    PAGE_TRIALS = 20020,
    PAGE_TRIAL_PLAYERS = 20045
};

/* The session mode of the title, where the mode 20 fade of the legal page lands. */
enum { TITLE_MODE = 8 };

/* The voice of the whoosh cue, or zero when none sounds. */
static uint32_t whoosh_voice;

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
 * Leaves one screen for another.
 * @param from Owner to close.
 * @param to Owner to open.
 * @return MOTECH_OK or the status of the screen that refused.
 */
static int title_go(int from, int to) {
    int status = UI_ScreenClose(from);
    if (status != MOTECH_OK) {
        return status;
    }
    return UI_ScreenOpen(to);
}

/**
 * Starts the whoosh sweep toward an exit and sounds its cue.
 * @param exit TITLE_EXIT_TITLE or TITLE_EXIT_QUIT.
 * @return MOTECH_OK, or the status of the cue when it could not start. A failed cue stops the sweep.
 */
static int title_sweep(TitleExit exit) {
    int status;

    if (!TitleWhoosh_Start(exit)) {
        return MOTECH_OK;
    }
    status = G_MenuGoSound(exit == TITLE_EXIT_QUIT ? MENU_GO_DESKTOP : MENU_GO_TITLE, &whoosh_voice);
    if (status != MOTECH_OK) {
        TitleWhoosh_Reset();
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
 * Puts the main menu in the place of the title: the backdrop closes at once, with no fade and no black, and the menu unfolds
 * from the bare rock with its open cue.
 * @return MOTECH_OK or the status of the screen change.
 */
static int title_enter_menu(void) {
    if (UI_ScreenTop(UI_LAYER_HUD) == TITLE_OWNER_BACKDROP) {
        const int status = UI_ScreenClose(TITLE_OWNER_BACKDROP);
        if (status != MOTECH_OK) {
            return status;
        }
    }
    return UI_ScreenCut(TITLE_OWNER_MAIN, UI_CUT_OPENING);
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
 * Takes the press of the title when the intro is skipped: the main menu unfolds in the place of the press page.
 * @return MOTECH_OK, MOTECH_ERR_CONTRACT when the session still changes mode, or the status of the screen change.
 */
int G_MenuTitleSkip(void) {
    return Frontend_EndTitleFade() ? title_enter_menu() : MOTECH_ERR_CONTRACT;
}

/**
 * Answers an action on the main menu. While the whoosh sweeps, every action is ignored.
 * @param action The solved action.
 * @return MOTECH_OK or the status of the screen change.
 */
static int title_menu(const MwuiAction *action) {
    if (TitleWhoosh_Phase() != TITLE_WHOOSH_IDLE) {
        return MOTECH_OK;
    }
    if (action->kind == MWUI_ACT_BACK) {
        return title_sweep(TITLE_EXIT_TITLE);
    }
    if (action->kind != MWUI_ACT_ACTIVATE) {
        return MOTECH_OK;
    }
    switch (action->id) {
    case TITLE_ID_MAIN_TRIALS:
        return UI_ScreenOpen(PAGE_TRIALS);
    case TITLE_ID_MAIN_ARCADE:
        return UI_ScreenOpen(PAGE_MULTIPLAYER);
    case TITLE_ID_MAIN_STATS:
        Frontend_EnsureStatsProfile();
        return UI_ScreenOpen(PAGE_PLAYER_STATS);
    case TITLE_ID_MAIN_OPTIONS:
        return UI_ScreenOpen(PAGE_OPTIONS);
    case TITLE_ID_MAIN_QUIT:
        return title_sweep(TITLE_EXIT_QUIT);
    default:
        return MOTECH_ERR_INVALID;
    }
}

/**
 * Leaves the new game page for the next page. The page opens again when the next one refuses.
 * @param open Opens the next page.
 * @return MOTECH_OK or the first failing status.
 */
static int title_start_trials(int (*open)(void)) {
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

/**
 * Answers an action on the new game page. CONTINUE goes to the map with the character the loaded player played last, NEW GAME
 * starts the trials over from character select: a player who has finished any is asked first. For a Trials run CONTINUE goes on
 * with it and NEW GAME starts another. GO BACK leaves for the players of the Trial.
 * @param action The solved action.
 * @return MOTECH_OK or the status of the screen change.
 */
static int title_new_game(const MwuiAction *action) {
    if (action->kind == MWUI_ACT_BACK) {
        return title_go(TITLE_OWNER_NEW_GAME, PAGE_TRIAL_PLAYERS);
    }
    if (action->kind != MWUI_ACT_ACTIVATE) {
        return MOTECH_OK;
    }
    const bool run = g_gameSettings.controllerMode == PLAY_MODE_TRIALS_GRAPH;
    switch (action->id) {
    case TITLE_ID_NEW_GAME:
        return !run && Frontend_HasPlayedLevels() ? UI_ScreenOpen(TITLE_OWNER_PAIR) : title_start_trials(G_MenuOpenCharacterSelect);
    case TITLE_ID_NEW_CONTINUE:
        return title_start_trials(run ? TrialsFlow_Resume : G_MenuContinueTrials);
    case TITLE_ID_NEW_BACK:
        return title_go(TITLE_OWNER_NEW_GAME, PAGE_TRIAL_PLAYERS);
    default:
        return MOTECH_ERR_INVALID;
    }
}

/**
 * Answers an action on the six choice: five rows open a Controller Pak page, the sixth goes back.
 * @param action The solved action.
 * @return MOTECH_OK or the status of the screen change.
 */
static int title_six(const MwuiAction *action) {
    if (action->kind == MWUI_ACT_BACK) {
        return UI_ScreenClose(TITLE_OWNER_SIX);
    }
    if (action->kind != MWUI_ACT_ACTIVATE) {
        return MOTECH_OK;
    }
    if (action->id < TITLE_ID_SIX_FIRST || action->id > TITLE_ID_SIX_FIRST + 5) {
        return MOTECH_ERR_INVALID;
    }
    if (action->id == TITLE_ID_SIX_FIRST + 5) {
        return UI_ScreenClose(TITLE_OWNER_SIX);
    }
    return title_go(TITLE_OWNER_SIX, PAGE_PAK);
}

/**
 * Answers an action on the paired choices: Reset clears the played levels and opens the character select in place of the new
 * game page under it, Keep goes back to that page.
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
        Frontend_ResetPlayedLevels();
        const int closed = UI_ScreenClose(TITLE_OWNER_PAIR);
        return closed != MOTECH_OK ? closed : title_start_trials(G_MenuOpenCharacterSelect);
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
    case TITLE_OWNER_MAIN:
        return title_menu(action);
    case TITLE_OWNER_NEW_GAME:
        return title_new_game(action);
    case TITLE_OWNER_SIX:
        return title_six(action);
    case TITLE_OWNER_PAIR:
        return title_pair(action);
    default:
        return MOTECH_ERR_NOT_FOUND;
    }
}

/**
 * Runs the exit the whoosh sweep waited for. Back starts the title fade and leaves the sweep done on its solid last frame,
 * which stands until the title mode cuts to the press page.
 * @param exit The exit that came due.
 * @return MOTECH_OK or the status of the main menu refresh.
 */
static int title_exit(TitleExit exit) {
    if (exit == TITLE_EXIT_QUIT) {
        Sys_FrameRequestQuit();
        return MOTECH_OK;
    }
    if (!Frontend_BeginTitleFade()) {
        /* A fade or a mode change in flight refused it before anything changed: hold and offer the exit again. */
        TitleWhoosh_Retry();
    } else {
        whoosh_voice = 0;
    }
    return UI_ScreenRefresh(TITLE_OWNER_MAIN);
}

/**
 * Steps the whoosh by a step of time: the exit once the sweep has covered the menu and held its black and, for Quit, the
 * cue has ended.
 * @param seconds Length of the step.
 * @return MOTECH_OK or the status of the refused screen change.
 */
static int title_tick_whoosh(double seconds) {
    if (TitleWhoosh_Phase() == TITLE_WHOOSH_IDLE || TitleWhoosh_Phase() == TITLE_WHOOSH_DONE) {
        return MOTECH_OK;
    }
    const int sounding = whoosh_voice != 0 && S_EventState(whoosh_voice) != 0;
    const TitleExit exit = TitleWhoosh_Step(seconds, sounding);
    return exit != TITLE_EXIT_NONE ? title_exit(exit) : UI_ScreenRefresh(TITLE_OWNER_MAIN);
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
 * Steps the press prompt blink once a game tick while the press page is the top of the menu layer, and rebuilds the page on
 * the tick the prompt turns on or off. A page left idle for the whole wait starts the demo. Off the page the blink and the
 * wait start over.
 * @return MOTECH_OK or the status of the refresh.
 */
static int title_tick_prompt(void) {
    if (UI_ScreenTop(UI_LAYER_MENU) != TITLE_OWNER_PRESS) {
        TitlePrompt_Reset();
        return MOTECH_OK;
    }
    const int status = TitlePrompt_Tick() ? UI_ScreenRefresh(TITLE_OWNER_PRESS) : MOTECH_OK;
    /* A demo refused by a mode change in flight is offered again on the next tick. */
    if (status == MOTECH_OK && TitlePrompt_Idle() && Frontend_StartAttractDemo()) {
        TitlePrompt_Reset();
    }
    return status;
}

/**
 * Steps the title once a game tick: the whoosh, the landing of the mode 20 fade, the press prompt blink and the idle wait.
 */
void G_MenuTitleTick(double seconds) {
    int status = title_tick_whoosh(seconds);
    if (status == MOTECH_OK) {
        status = title_tick_landing();
    }
    if (status == MOTECH_OK) {
        status = title_tick_prompt();
    }
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "title tick failed: status %d\n", status);
        abort();
    }
}
