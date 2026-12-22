/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Game side of the title screens: boot and legal, title, press any button, main menu with its whoosh, scrolling
 *         choice, six choice and paired choices. G_MenuTitleAction answers one solved action of a screen and
 *         G_MenuTitleTick steps the whoosh once a game tick.
 */
#include "PORT/BOOT_SEQUENCE.H"
#include "PORT/MENU_SEAM.H"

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
    PAGE_CHARACTER_SELECT = 7,
    PAGE_PLAYER_STATS = 16,
    PAGE_PAK = 19,
    PAGE_CHEATS = 28,
    PAGE_OPTIONS = 20001,
    PAGE_MULTIPLAYER = 20018,
    PAGE_TRIALS = 20020
};

/* The voice of the whoosh cue, or zero when none sounds. */
static uint32_t whoosh_voice;

extern void Frontend_EnsureStatsProfile(void);
extern void Frontend_ResetPlayedLevels(void);
extern int Frontend_BeginTitleFade(void);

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
    const S_EventSource source = {.gain = 1.0f, .pitch = 1.0f};
    int status;

    if (!TitleWhoosh_Start(exit)) {
        return MOTECH_OK;
    }
    status = S_EventPlay(TITLE_WHOOSH_CUE, &source, &whoosh_voice);
    if (status != MOTECH_OK) {
        TitleWhoosh_Reset();
        whoosh_voice = 0;
        return status;
    }
    return UI_ScreenRefresh(TITLE_OWNER_MAIN);
}

/**
 * Answers an action on the boot and legal page.
 * @param action The solved action.
 * @return MOTECH_OK or the status of the screen change.
 */
static int title_boot(const MwuiAction *action) {
    if (action->kind != MWUI_ACT_ACTIVATE && action->kind != MWUI_ACT_BACK) {
        return MOTECH_OK;
    }
    int status = title_go(TITLE_OWNER_BOOT, TITLE_OWNER_BACKDROP);
    if (status != MOTECH_OK) {
        return status;
    }
    return UI_ScreenOpen(TITLE_OWNER_PRESS);
}

/**
 * Answers an action on the press any button page: the title fades out. The main menu opens when the fade has covered the
 * screen (G_MenuTitleTick) and fades in.
 * @param action The solved action.
 * @return MOTECH_OK.
 */
static int title_press(const MwuiAction *action) {
    if (action->kind != MWUI_ACT_ACTIVATE) {
        return MOTECH_OK;
    }
    if (!TitleFade_Start(TITLE_FADE_OUT)) {
        return MOTECH_OK;
    }
    G_BootPress();
    UI_SceneFade(TitleFade_Level());
    return MOTECH_OK;
}

/**
 * Takes the press of the title when the intro is skipped: the press prompt closes and the main menu opens in its place.
 * @return MOTECH_OK or the status of the screen change.
 */
int G_MenuTitleSkip(void) {
    int status = UI_ScreenClose(TITLE_OWNER_PRESS);
    if (status != MOTECH_OK) {
        return status;
    }
    if (UI_ScreenTop(UI_LAYER_HUD) == TITLE_OWNER_BACKDROP) {
        status = UI_ScreenClose(TITLE_OWNER_BACKDROP);
        if (status != MOTECH_OK) {
            return status;
        }
    }
    return UI_ScreenOpen(TITLE_OWNER_MAIN);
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
 * Answers an action on the scrolling choice.
 * @param action The solved action.
 * @return MOTECH_OK or the status of the screen change.
 */
static int title_scroll(const MwuiAction *action) {
    if (action->kind == MWUI_ACT_BACK) {
        return UI_ScreenClose(TITLE_OWNER_SCROLL);
    }
    if (action->kind != MWUI_ACT_ACTIVATE) {
        return MOTECH_OK;
    }
    switch (action->id) {
    case TITLE_ID_SCROLL_CHEATS:
        return title_go(TITLE_OWNER_SCROLL, PAGE_CHEATS);
    case TITLE_ID_SCROLL_SETTINGS:
        return title_go(TITLE_OWNER_SCROLL, PAGE_OPTIONS);
    case TITLE_ID_SCROLL_BACK:
        return UI_ScreenClose(TITLE_OWNER_SCROLL);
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
    const int row = action->id - TITLE_ID_SIX_FIRST;
    if (row < 0 || row > 5) {
        return MOTECH_ERR_INVALID;
    }
    if (row == 5) {
        return UI_ScreenClose(TITLE_OWNER_SIX);
    }
    return title_go(TITLE_OWNER_SIX, PAGE_PAK);
}

/**
 * Answers an action on the paired choices: Reset clears the played levels and opens the character select, Keep goes back.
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
    case TITLE_ID_PAIR_RESET:
        Frontend_ResetPlayedLevels();
        return title_go(TITLE_OWNER_PAIR, PAGE_CHARACTER_SELECT);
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
    case TITLE_OWNER_SCROLL:
        return title_scroll(action);
    case TITLE_OWNER_SIX:
        return title_six(action);
    case TITLE_OWNER_PAIR:
        return title_pair(action);
    default:
        return MOTECH_ERR_NOT_FOUND;
    }
}

/**
 * Runs the exit the whoosh sweep waited for.
 * @param exit The exit that came due.
 * @return MOTECH_OK or the status of the screen change.
 */
static int title_exit(TitleExit exit) {
    if (exit == TITLE_EXIT_QUIT) {
        Sys_FrameRequestQuit();
        return MOTECH_OK;
    }
    if (!Frontend_BeginTitleFade()) {
        /* A fade or a mode change in flight refused it before anything changed: hold and offer the exit again. */
        TitleWhoosh_Retry();
        return MOTECH_OK;
    }
    TitleWhoosh_Reset();
    whoosh_voice = 0;
    const int status = title_go(TITLE_OWNER_MAIN, TITLE_OWNER_PRESS);
    if (status == MOTECH_OK && TitleFade_Start(TITLE_FADE_IN)) {
        UI_SceneFade(TitleFade_Level());
    }
    return status;
}

/**
 * Steps the whoosh once a game tick: one frame a tick whatever the picture rate, the exit once the sweep has covered the
 * menu and, for Quit, the cue has ended.
 * @return MOTECH_OK or the status of the refused screen change.
 */
static int title_tick_whoosh(void) {
    if (TitleWhoosh_Phase() == TITLE_WHOOSH_IDLE) {
        return MOTECH_OK;
    }
    const int sounding = whoosh_voice != 0 && S_EventState(whoosh_voice) != 0;
    const TitleExit exit = TitleWhoosh_Step(sounding);
    return exit != TITLE_EXIT_NONE ? title_exit(exit) : UI_ScreenRefresh(TITLE_OWNER_MAIN);
}

/**
 * Steps the title fade once a game tick and hands its level to the scene. The tick a fade out covers the screen, the press
 * page closes, the main menu opens on a fresh game state and a fade in starts.
 * @return MOTECH_OK or the status of the refused screen change.
 */
static int title_tick_fade(void) {
    if (TitleFade_Phase() == TITLE_FADE_IDLE) {
        return MOTECH_OK;
    }
    const int covered = TitleFade_Step();
    UI_SceneFade(TitleFade_Level());
    if (!covered) {
        return MOTECH_OK;
    }
    int status = UI_ScreenClose(TITLE_OWNER_PRESS);
    if (status == MOTECH_OK && UI_ScreenTop(UI_LAYER_HUD) == TITLE_OWNER_BACKDROP) {
        status = UI_ScreenClose(TITLE_OWNER_BACKDROP);
    }
    if (status == MOTECH_OK) {
        status = UI_ScreenOpen(TITLE_OWNER_MAIN);
    }
    if (status == MOTECH_OK && TitleFade_Start(TITLE_FADE_IN)) {
        UI_SceneFade(TitleFade_Level());
    }
    return status;
}

/**
 * Steps the press prompt blink once a game tick while the press page is the top of the menu layer, and rebuilds the page on
 * the tick the prompt turns on or off. Off the page the blink starts over.
 * @return MOTECH_OK or the status of the refresh.
 */
static int title_tick_prompt(void) {
    if (UI_ScreenTop(UI_LAYER_MENU) != TITLE_OWNER_PRESS) {
        TitlePrompt_Reset();
        return MOTECH_OK;
    }
    return TitlePrompt_Tick() ? UI_ScreenRefresh(TITLE_OWNER_PRESS) : MOTECH_OK;
}

/**
 * Steps the title once a game tick: the whoosh, the fade and the press prompt blink.
 */
void G_MenuTitleTick(void) {
    int status = title_tick_whoosh();
    if (status == MOTECH_OK) {
        status = title_tick_fade();
    }
    if (status == MOTECH_OK) {
        status = title_tick_prompt();
    }
    if (status != MOTECH_OK) {
        fprintf(stderr, "title tick failed: status %d\n", status);
        abort();
    }
}
