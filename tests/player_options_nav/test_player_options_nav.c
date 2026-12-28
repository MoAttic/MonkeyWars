/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Every page under Controls is reached by its rows and left again, from Options outside a match and from the
 * Pause Menu, and a key is bound, replaced and reset from the page a player uses.
 */
#include <SDL3/SDL_scancode.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../test_audio_table.h"
#include "PORT/MENU_SEAM.H"
#include "in_control_labels.h"
#include "in_life.h"
#include "in_plugin.h"
#include "in_test_support.h"
#include "motech/config.h"
#include "motech/status.h"
#include "sys/sys_cvars.h"
#include "ui/screens/options_rows.h"
#include "../test_no_mods.h"
#include "ui/screens/pause_ids.h"
#include "ui/screens/players_state.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"

/* The length of one built frame of the game, thirty a second. */
#define SWEEP_FRAME (1.0 / 30.0)
/* The built frame on which a sweep's screen changes: its darkening and its half second of black. */
#define SWEEP_STEPS(sweep) ((int)lround(menu_sweep_seconds(sweep) * 30.0))

enum { OPTIONS = 20001, SETTLE_TICKS = 64 };

static bool in_match;

/**
 * Stands in for the paused match of the game.
 * @return True while the test walks the Pause Menu.
 */
bool G_MatchPaused(void)
{
    return in_match;
}

/**
 * Stands in for the snapshot of a paused match with no Skip Map row.
 * @param view Receives the snapshot.
 */
void G_PauseSnapshot(PauseView *view)
{
    *view = (PauseView){.skip_row = PAUSE_SKIP_HIDDEN};
}

/**
 * Takes a menu cue and plays nothing.
 * @param cue The cue.
 * @return MOTECH_OK.
 */
static int silent(uint32_t cue)
{
    (void)cue;
    return MOTECH_OK;
}

/** Steps the menus, and the sweep that leads from the pause bay to a page, until the screen on top stands open. */
static void settle(void)
{
    for (int i = 0; i < SETTLE_TICKS; ++i) {
        TEST_CHECK(UI_ScreenTick(silent) == MOTECH_OK);
        G_PauseStartTick(SWEEP_FRAME);
    }
}

/**
 * Sends one menu input as the game does and lets the menus settle.
 * @param input The input.
 */
static void press(MwuiInput input)
{
    TEST_CHECK(UI_ScreenInput(input, 0, 0.0f, 0.0f) == MOTECH_OK);
    settle();
}

/**
 * Steps down some rows.
 * @param rows The number of rows.
 */
static void down(int rows)
{
    for (int i = 0; i < rows; ++i)
        press(MWUI_IN_DOWN);
}

/**
 * Sends an input that must bring a screen.
 * @param input The input.
 * @param owner The screen.
 * @param focus The row the focus must stand on.
 */
static void go(MwuiInput input, int owner, int focus)
{
    press(input);
    if (UI_ScreenTop(UI_LAYER_MENU) != owner || UI_SceneFocus(UI_LAYER_MENU) != focus) {
        (void)fprintf(stderr, "FAIL screen %d row %d is up, screen %d row %d is wanted\n", UI_ScreenTop(UI_LAYER_MENU),
                      UI_SceneFocus(UI_LAYER_MENU), owner, focus);
        exit(EXIT_FAILURE);
    }
}

/**
 * Presses a key for the running capture and applies it.
 * @param scancode The key.
 */
static void capture(int scancode)
{
    TEST_CHECK(Players_Capturing());
    InTest_Key(scancode, true);
    (void)InTest_Frame();
    Players_CapturePoll();
    TEST_CHECK(!Players_Capturing());
    InTest_Key(scancode, false);
    (void)InTest_Frame();
}

/**
 * Walks from the Controls row of the Options page through every page and back to the Options page.
 */
static void walk_tree(void)
{
    go(MWUI_IN_ACCEPT, PLAYERS_SCREEN_HUB, PLAYERS_ID_SELECT);
    go(MWUI_IN_ACCEPT, PLAYERS_SCREEN_SELECT, PLAYERS_ID_PLAYER);
    go(MWUI_IN_BACK, PLAYERS_SCREEN_HUB, PLAYERS_ID_SELECT);
    down(1);
    go(MWUI_IN_ACCEPT, PLAYERS_SCREEN_BINDINGS, PLAYERS_ID_PLAYER);
    down(1);
    for (int tab = 0; tab < IN_BIND_CATEGORY_COUNT; ++tab) {
        TEST_CHECK(Players_Category() == tab);
        go(MWUI_IN_RIGHT, PLAYERS_SCREEN_BINDINGS, PLAYERS_ID_TABS);
    }
    TEST_CHECK(Players_Category() == IN_BIND_MOVEMENT);
    for (int row = 0; row < IN_BINDING_PAGE_ROWS; ++row)
        go(MWUI_IN_DOWN, PLAYERS_SCREEN_BINDINGS, PLAYERS_ID_ROW_FIRST + row * PLAYERS_SLOTS);
    go(MWUI_IN_RIGHT, PLAYERS_SCREEN_BINDINGS, PLAYERS_ID_ROW_FIRST + (IN_BINDING_PAGE_ROWS - 1) * PLAYERS_SLOTS + 1);
    go(MWUI_IN_DOWN, PLAYERS_SCREEN_BINDINGS, PLAYERS_ID_RESET);
    go(MWUI_IN_ACCEPT, PLAYERS_SCREEN_RESET, PLAYERS_ID_NO);
    go(MWUI_IN_ACCEPT, PLAYERS_SCREEN_BINDINGS, PLAYERS_ID_PLAYER);
    go(MWUI_IN_BACK, PLAYERS_SCREEN_HUB, PLAYERS_ID_SELECT);
    down(2);
    go(MWUI_IN_ACCEPT, PLAYERS_SCREEN_KEYBOARD, PLAYERS_ID_ROW_FIRST);
    go(MWUI_IN_BACK, PLAYERS_SCREEN_HUB, PLAYERS_ID_SELECT);
    down(3);
    go(MWUI_IN_ACCEPT, PLAYERS_SCREEN_GAMEPAD, PLAYERS_ID_PLAYER);
    go(MWUI_IN_BACK, PLAYERS_SCREEN_HUB, PLAYERS_ID_SELECT);
    press(MWUI_IN_BACK);
    TEST_CHECK(UI_ScreenTop(UI_LAYER_MENU) == OPTIONS);
}

/**
 * Binds the primary and the secondary key of Move Forward from the page, then brings the factory binds back.
 */
static void rebind_and_reset(void)
{
    const MoTechConfig *config = IN_Config();
    go(MWUI_IN_ACCEPT, PLAYERS_SCREEN_HUB, PLAYERS_ID_SELECT);
    down(1);
    go(MWUI_IN_ACCEPT, PLAYERS_SCREEN_BINDINGS, PLAYERS_ID_PLAYER);
    down(2);
    TEST_CHECK(!strcmp(Players_CellKey(0, 0), "w") && Players_CellKey(0, 1) == nullptr);
    press(MWUI_IN_ACCEPT);
    capture(SDL_SCANCODE_G);
    /* The new key takes the place of the old one, which keeps its menu use, and the page stays up. */
    TEST_CHECK(!strcmp(Players_CellKey(0, 0), "g") && Players_CellKey(0, 1) == nullptr);
    TEST_CHECK(!strcmp(motech_config_binding(config, "w"), "+menu_up"));
    go(MWUI_IN_RIGHT, PLAYERS_SCREEN_BINDINGS, PLAYERS_ID_ROW_FIRST + 1);
    press(MWUI_IN_ACCEPT);
    capture(SDL_SCANCODE_H);
    TEST_CHECK(!strcmp(Players_CellKey(0, 0), "g") && !strcmp(Players_CellKey(0, 1), "h"));
    press(MWUI_IN_ACCEPT);
    capture(SDL_SCANCODE_ESCAPE);
    TEST_CHECK(!strcmp(Players_CellKey(0, 1), "h") && UI_ScreenTop(UI_LAYER_MENU) == PLAYERS_SCREEN_BINDINGS);
    size_t size = 0;
    const uint8_t *file = InTest_File(SYS_CONFIG_FILE, &size);
    TEST_CHECK(file && size > 0);
    down(5);
    go(MWUI_IN_DOWN, PLAYERS_SCREEN_BINDINGS, PLAYERS_ID_RESET);
    go(MWUI_IN_ACCEPT, PLAYERS_SCREEN_RESET, PLAYERS_ID_NO);
    go(MWUI_IN_UP, PLAYERS_SCREEN_RESET, PLAYERS_ID_YES);
    go(MWUI_IN_ACCEPT, PLAYERS_SCREEN_BINDINGS, PLAYERS_ID_PLAYER);
    TEST_CHECK(!strcmp(Players_CellKey(0, 0), "w") && Players_CellKey(0, 1) == nullptr &&
               motech_config_binding(config, "g") == nullptr);
    go(MWUI_IN_BACK, PLAYERS_SCREEN_HUB, PLAYERS_ID_SELECT);
    press(MWUI_IN_BACK);
    TEST_CHECK(UI_ScreenTop(UI_LAYER_MENU) == OPTIONS);
}

/**
 * Stands in for the cheats, which these walks never open.
 * @param index The cheat.
 * @return Zero: off and open.
 */
static int no_cheat(int index)
{
    (void)index;
    return 0;
}

/**
 * Turns no cheat.
 * @param index The cheat.
 * @param on The value.
 */
static void no_cheat_set(int index, int on)
{
    (void)index;
    (void)on;
}

/**
 * Names no monitor.
 * @param out The outputs, zeroed by the caller.
 */
static void no_outputs(OptOutputs *out)
{
    (void)out;
}

/**
 * Gives no credits.
 * @param index The line.
 * @return Null, the end of the credits.
 */
static const char *no_credits(int index)
{
    (void)index;
    return nullptr;
}

/** Stands in for the reset of the binds and the input tuning. */
static bool controls_reset(void) { return true; }

/**
 * Refuses a negative seat and a pointer that is not a finite place, and moves no focus for them.
 */
static void hostile_input_is_refused(void)
{
    static const float bad[] = {NAN, INFINITY, -INFINITY};
    const int focus = UI_SceneFocus(UI_LAYER_MENU);
    TEST_CHECK(UI_ScreenInput(MWUI_IN_DOWN, -1, 0.0f, 0.0f) == MOTECH_ERR_INVALID);
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i) {
        TEST_CHECK(UI_ScreenInput(MWUI_IN_ACCEPT, 0, bad[i], 0.0f) == MOTECH_ERR_INVALID);
        TEST_CHECK(UI_ScreenInput(MWUI_IN_ACCEPT, 0, 0.0f, bad[i]) == MOTECH_ERR_INVALID);
    }
    settle();
    TEST_CHECK(UI_ScreenTop(UI_LAYER_MENU) == OPTIONS && UI_SceneFocus(UI_LAYER_MENU) == focus);
}

/**
 * Runs both walks.
 * @return Zero when every check held.
 */
int main(void)
{
    MoTechEngine *engine = InTest_Engine();
    TEST_CHECK(engine != nullptr && Sys_CvarsRegister(motech_engine_cvars(engine)) == MOTECH_OK);
    const MoTechPluginInfo info = IN_Plugin();
    TEST_CHECK(info.kind == MOTECH_PLUGIN_INPUT && motech_engine_register_plugin(engine, &info) == MOTECH_OK);
    (void)InTest_Frame();
    TEST_CHECK(test_audio_table_open(motech_engine_cvars(engine)) == MOTECH_OK);
    const OptBinding binding = {.cvars = motech_engine_cvars(engine),
                                .config = motech_engine_config(engine),
                                .cheat_is_on = no_cheat,
                                .cheat_set = no_cheat_set,
                                .cheat_is_locked = no_cheat,
                                .mods = TEST_NO_MODS,
                                .outputs = no_outputs,
                                .credits_line = no_credits,
                                .audio = test_audio_table,
                                .controls_reset = controls_reset};
    TEST_CHECK(Options_Bind(&binding) == MOTECH_OK);
    UI_ScreensRegisterAll();

    TEST_CHECK(UI_ScreenOpen(OPTIONS) == MOTECH_OK);
    settle();
    hostile_input_is_refused();
    down(2);
    walk_tree();
    down(2);
    rebind_and_reset();
    press(MWUI_IN_BACK);
    TEST_CHECK(UI_ScreenTop(UI_LAYER_MENU) < 0);
    TEST_CHECK(UI_ScreenInput(MWUI_IN_ACCEPT, 0, 0.0f, 0.0f) == MOTECH_ERR_NOT_FOUND);

    in_match = true;
    TEST_CHECK(UI_ScreenOpen(PAUSE_SCREEN_ROOT) == MOTECH_OK);
    settle();
    down(1);
    press(MWUI_IN_ACCEPT);
    TEST_CHECK(UI_ScreenTop(UI_LAYER_MENU) == OPTIONS);
    down(2);
    walk_tree();
    down(2);
    rebind_and_reset();
    press(MWUI_IN_BACK);
    TEST_CHECK(UI_ScreenTop(UI_LAYER_MENU) == PAUSE_SCREEN_ROOT);

    UI_ScreenReset();
    IN_Shutdown();
    test_audio_table_close();
    InTest_Destroy();
    (void)printf("player options navigation passed\n");
    return 0;
}
