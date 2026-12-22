/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_ui_screen.c
 * @brief The screen registry: definitions, layers, the stack of open screens and the route from input to G_MenuAction.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "../../../tests/test_check.h"
#include "../../game/include/PORT/MENU_SEAM.H"
#include "../ui_screen.h"

enum { OWNER_MAIN = 101, OWNER_SIDE = 102, OWNER_NOTICE = 103, OWNER_HUD = 104, OWNER_BROKEN = 105, OWNER_BAR = 106 };

static int g_actions, g_opened_count, g_closed_count;
static int g_last_owner = -1;
static MwuiAction g_last_action;
static int g_opened_log[16], g_closed_log[16];
static int g_builds;

/**
 * Records the action the registry routes.
 * @param owner the screen owner
 * @param action the solved action
 * @return MOTECH_OK
 */
int G_MenuAction(int owner, const MwuiAction *action)
{
    ++g_actions;
    g_last_owner = owner;
    g_last_action = *action;
    return MOTECH_OK;
}

/**
 * Records one screen opening.
 * @param owner the screen owner
 */
void G_MenuOpened(int owner)
{
    if (g_opened_count < 16)
        g_opened_log[g_opened_count] = owner;
    ++g_opened_count;
}

/**
 * Records one screen closing.
 * @param owner the screen owner
 */
void G_MenuClosed(int owner)
{
    if (g_closed_count < 16)
        g_closed_log[g_closed_count] = owner;
    ++g_closed_count;
}

static const MwuiNode k_main_rows[] = {
    {.kind = MWUI_LABEL, .text_key = "title"},
    {.kind = MWUI_BUTTON, .id = 1, .text_key = "play"},
    {.kind = MWUI_BUTTON, .id = 2, .text_key = "quit"},
};
static const MwuiNode k_main = {.kind = MWUI_PANEL, .id = 100, MWUI_CHILDREN(k_main_rows)};
static const MwuiNode k_side_rows[] = {{.kind = MWUI_BUTTON, .id = 11, .text_key = "yes"},
                                       {.kind = MWUI_BUTTON, .id = 12, .text_key = "no"}};
static const MwuiNode k_side = {.kind = MWUI_PANEL, .id = 110, MWUI_CHILDREN(k_side_rows)};
static const MwuiNode k_bar_rows[] = {{.kind = MWUI_BAR, .id = 21, .text_key = "title"},
                                      {.kind = MWUI_IMAGE, .id = 22, .text_key = "portrait"},
                                      {.kind = MWUI_BUTTON, .id = 23, .text_key = "play"}};
static const MwuiNode k_bar = {.kind = MWUI_PANEL, .id = 120, MWUI_CHILDREN(k_bar_rows)};

/**
 * Builds the main screen.
 * @param state unused
 * @param focus the starting focus, kept
 * @return the tree
 */
static const MwuiNode *build_main(void *state, int *focus)
{
    (void)state;
    ++g_builds;
    (void)focus;
    return &k_main;
}

/**
 * Builds the side screen.
 * @param state unused
 * @param focus the starting focus, kept
 * @return the tree
 */
static const MwuiNode *build_side(void *state, int *focus)
{
    (void)state;
    (void)focus;
    return &k_side;
}

/**
 * Builds the bar screen.
 * @param state unused
 * @param focus the starting focus, kept
 * @return the tree
 */
static const MwuiNode *build_bar(void *state, int *focus)
{
    (void)state;
    (void)focus;
    return &k_bar;
}

/**
 * Builds nothing, as a broken screen does.
 * @param state unused
 * @param focus unused
 * @return nullptr
 */
static const MwuiNode *build_none(void *state, int *focus)
{
    (void)state;
    (void)focus;
    return nullptr;
}

/**
 * Answers every key with itself.
 * @param state unused
 * @param key the text key
 * @return the key
 */
static const char *echo(void *state, const char *key)
{
    (void)state;
    return key;
}

/**
 * Fills every bar halfway.
 * @param state unused
 * @param id unused
 * @return one half
 */
static float half(void *state, int id)
{
    (void)state;
    (void)id;
    return 0.5f;
}

static int g_cue_open, g_cue_close, g_cue_refuse;

/**
 * Records one cue the registry plays on a tick, or refuses it when asked to.
 * @param cue the cue id
 * @return MOTECH_OK, or MOTECH_ERR_NOT_FOUND while g_cue_refuse is set
 */
static int play_stub(uint32_t cue)
{
    if (cue == MWUI_SOUND_OPEN)
        ++g_cue_open;
    if (cue == MWUI_SOUND_CLOSE)
        ++g_cue_close;
    return g_cue_refuse ? MOTECH_ERR_NOT_FOUND : MOTECH_OK;
}

/**
 * Ticks the registry until every layer is settled, with a bound well past the longest lifecycle.
 * @return the status of the first refused tick, MOTECH_OK when every tick passed
 */
static int settle(void)
{
    int status = MOTECH_OK;
    for (int tick = 0; tick < 40; ++tick) {
        const int stepped = UI_ScreenTick(play_stub);
        if (status == MOTECH_OK)
            status = stepped;
    }
    return status;
}

/**
 * Runs the registry checks.
 * @return 0 when every check passes
 */
int main(void)
{
    char why[96];
    const UI_ScreenDef good = {.owner = OWNER_MAIN, .backdrop = UI_BACKDROP_ROCK, .layer = UI_LAYER_MENU, .name = "main",
                               .build = build_main, .text = echo};
    Test_Check(UI_ScreenCheck(&good, why, sizeof why) == MOTECH_OK, "a whole definition passes the check");
    UI_ScreenDef bad = good;
    bad.name = "";
    Test_Check(UI_ScreenCheck(&bad, why, sizeof why) == MOTECH_ERR_INVALID && strstr(why, "name"), "no name is refused");
    bad = good;
    bad.backdrop = UI_BACKDROP_LIVE + 1;
    Test_Check(UI_ScreenCheck(&bad, why, sizeof why) == MOTECH_ERR_INVALID && strstr(why, "backdrop"),
               "a backdrop out of range is refused");
    bad = good;
    bad.layer = UI_LAYER_COUNT;
    Test_Check(UI_ScreenCheck(&bad, why, sizeof why) == MOTECH_ERR_INVALID && strstr(why, "layer"),
               "a layer out of range is refused");
    bad = good;
    bad.build = nullptr;
    Test_Check(UI_ScreenCheck(&bad, nullptr, 0) == MOTECH_ERR_INVALID, "no build callback is refused");
    bad = good;
    bad.text = nullptr;
    Test_Check(UI_ScreenCheck(&bad, why, sizeof why) == MOTECH_ERR_INVALID && strstr(why, "text"),
               "no text callback is refused");
    Test_Check(UI_ScreenCheck(nullptr, why, sizeof why) == MOTECH_ERR_INVALID, "a missing definition is refused");

    Test_Check(UI_ScreenRegister(&bad) == MOTECH_ERR_INVALID, "a registry refuses a definition the check refuses");
    Test_Check(UI_ScreenRegister(&good) == MOTECH_OK, "a definition registers");
    Test_Check(UI_ScreenRegister(&good) == MOTECH_ERR_EXISTS, "a second definition of one owner is refused");
    const UI_ScreenDef side = {.owner = OWNER_SIDE, .backdrop = UI_BACKDROP_LIVE, .layer = UI_LAYER_MENU, .name = "side",
                               .build = build_side, .text = echo};
    const UI_ScreenDef notice = {.owner = OWNER_NOTICE, .layer = UI_LAYER_NOTICE, .name = "notice", .build = build_side,
                                 .text = echo};
    const UI_ScreenDef hud = {.owner = OWNER_HUD, .backdrop = UI_BACKDROP_BLACK, .layer = UI_LAYER_HUD, .name = "hud",
                              .build = build_main, .text = echo};
    const UI_ScreenDef broken = {.owner = OWNER_BROKEN, .layer = UI_LAYER_MENU, .name = "broken", .build = build_none,
                                 .text = echo};
    const UI_ScreenDef bar = {.owner = OWNER_BAR, .layer = UI_LAYER_MENU, .name = "bar", .build = build_bar, .text = echo,
                              .level = half};
    Test_Check(UI_ScreenRegister(&side) == MOTECH_OK && UI_ScreenRegister(&notice) == MOTECH_OK &&
                   UI_ScreenRegister(&hud) == MOTECH_OK && UI_ScreenRegister(&broken) == MOTECH_OK &&
                   UI_ScreenRegister(&bar) == MOTECH_OK,
               "the other definitions register");

    Test_Check(UI_ScreenOpen(999) == MOTECH_ERR_NOT_FOUND, "an owner with no definition does not open");
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == -1 && UI_ScreenTop(42) == -1, "no screen is open at the start");
    Test_Check(UI_ScreenInput(MWUI_IN_ACCEPT, 0.5f, 0.5f) == MOTECH_ERR_NOT_FOUND && g_actions == 0,
               "input with no screen open is refused and routes nothing");

    Test_Check(UI_ScreenOpen(OWNER_MAIN) == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == OWNER_MAIN &&
                   UI_SceneActive() && g_opened_count == 1 && g_opened_log[0] == OWNER_MAIN,
               "a screen opens, becomes the top of its layer and tells the game");
    Test_Check(UI_ScreenOpen(OWNER_BROKEN) == MOTECH_ERR_CONTRACT && UI_ScreenTop(UI_LAYER_MENU) == OWNER_MAIN &&
                   g_opened_count == 1,
               "a build that answers no tree fails and the layer keeps its screen");

    /* Pad input reaches G_MenuAction with the owner of the top screen. */
    Test_Check(UI_ScreenInput(MWUI_IN_DOWN, 0.0f, 0.0f) == MOTECH_OK && g_actions == 1 && g_last_owner == OWNER_MAIN &&
                   g_last_action.kind == MWUI_ACT_FOCUS && g_last_action.id == 2,
               "a pad direction routes a focus action to the game");
    Test_Check(UI_ScreenInput(MWUI_IN_ACCEPT, 0.0f, 0.0f) == MOTECH_OK && g_last_action.kind == MWUI_ACT_ACTIVATE &&
                   g_last_action.id == 2,
               "accept routes an activate action");
    Test_Check(UI_ScreenInput(MWUI_IN_BACK, 0.0f, 0.0f) == MOTECH_OK && g_last_action.kind == MWUI_ACT_BACK,
               "back routes a back action");

    /* A pointer press at the centre of a row activates that row. */
    UI_SceneRow rows[8];
    const int row_count = UI_SceneRows(UI_LAYER_MENU, rows, 8);
    Test_Check(row_count == 3, "the main screen solves to its panel and two buttons");
    const int before = g_actions;
    Test_Check(UI_ScreenInput(MWUI_IN_POINTER_PRESS, (rows[1].x0 + rows[1].x1) * 0.5f, (rows[1].y0 + rows[1].y1) * 0.5f) ==
                       MOTECH_OK &&
                   g_actions == before + 1 && g_last_action.kind == MWUI_ACT_ACTIVATE && g_last_action.id == 1,
               "a pointer press on a row routes an activate action with that row's id");
    const int quiet = g_actions;
    Test_Check(UI_ScreenInput(MWUI_IN_POINTER_PRESS, 0.001f, 0.001f) == MOTECH_OK && g_actions == quiet,
               "a pointer press on nothing routes nothing");

    /* Refresh keeps the focus, keeps the layer settled and rebuilds the tree without replaying the open sound. */
    Test_Check(settle() == MOTECH_OK && UI_SceneSettled(UI_LAYER_MENU), "the main screen settles before refresh");
    const int focus_before = UI_SceneFocus(UI_LAYER_MENU);
    const int builds_before = g_builds;
    const int open_cues_before = g_cue_open;
    Test_Check(UI_ScreenRefresh(OWNER_MAIN) == MOTECH_OK && g_builds == builds_before + 1 &&
                   UI_SceneFocus(UI_LAYER_MENU) == focus_before && UI_SceneSettled(UI_LAYER_MENU) &&
                   UI_ScreenTick(play_stub) == MOTECH_OK && g_cue_open == open_cues_before,
               "a refresh rebuilds the tree in place, keeps the focus and stays settled");
    Test_Check(UI_ScreenRefresh(OWNER_SIDE) == MOTECH_ERR_NOT_FOUND, "a refresh of a screen that is not open is refused");

    /* A second screen on the same layer covers the first and gives it back on close. */
    Test_Check(UI_ScreenOpen(OWNER_SIDE) == MOTECH_OK && settle() == MOTECH_OK &&
                   UI_ScreenTop(UI_LAYER_MENU) == OWNER_SIDE &&
                   UI_ScreenInput(MWUI_IN_ACCEPT, 0.0f, 0.0f) == MOTECH_OK && g_last_owner == OWNER_SIDE &&
                   g_last_action.id == 11,
               "a screen opened over another takes the input");
    Test_Check(UI_ScreenOpen(OWNER_NOTICE) == MOTECH_OK && UI_ScreenTop(UI_LAYER_NOTICE) == OWNER_NOTICE &&
                   UI_ScreenTop(UI_LAYER_MENU) == OWNER_SIDE && UI_SceneTopLayer() == UI_LAYER_NOTICE,
               "a notice sits on its own layer over the menu");
    Test_Check(UI_ScreenInput(MWUI_IN_ACCEPT, 0.0f, 0.0f) == MOTECH_OK && g_last_owner == OWNER_NOTICE,
               "the notice layer takes the input before the menu");
    Test_Check(UI_ScreenClose(OWNER_NOTICE) == MOTECH_OK && UI_ScreenTop(UI_LAYER_NOTICE) == -1 &&
                   !UI_SceneSettled(UI_LAYER_NOTICE),
               "a closed notice leaves the stack at once and its scene plays the closing");
    Test_Check(settle() == MOTECH_OK && UI_SceneSettled(UI_LAYER_NOTICE) && UI_SceneTopLayer() == UI_LAYER_MENU,
               "when the closing ends the notice is gone and the menu has the input");
    Test_Check(g_cue_close >= 1, "the closing played the close sound through the seam");
    Test_Check(UI_ScreenClose(OWNER_SIDE) == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == OWNER_MAIN &&
                   !UI_SceneSettled(UI_LAYER_MENU),
               "closing the side screen puts the main screen on top of the stack while the closing plays");
    Test_Check(settle() == MOTECH_OK && UI_SceneSettled(UI_LAYER_MENU) &&
                   UI_ScreenInput(MWUI_IN_ACCEPT, 0.0f, 0.0f) == MOTECH_OK && g_last_owner == OWNER_MAIN,
               "when the closing ends the main screen shows and takes the input");
    Test_Check(g_cue_open >= 1, "an opening played the open sound through the seam");
    Test_Check(UI_ScreenClose(OWNER_SIDE) == MOTECH_ERR_NOT_FOUND, "a screen that is not open does not close");
    const int opened_once = g_opened_count;
    Test_Check(UI_ScreenOpen(OWNER_MAIN) == MOTECH_OK && g_opened_count == opened_once,
               "opening a screen that is already open does not tell the game twice");
    Test_Check(g_closed_count == 2 && g_closed_log[0] == OWNER_NOTICE && g_closed_log[1] == OWNER_SIDE,
               "the game heard of each close in order");

    /* A handoff rebuilds the top screen and refuses a screen that is not the top. */
    const int builds_handoff = g_builds;
    Test_Check(UI_ScreenHandoff(OWNER_MAIN) == MOTECH_OK && g_builds == builds_handoff + 1 &&
                   UI_ScreenTop(UI_LAYER_MENU) == OWNER_MAIN,
               "a handoff rebuilds the top screen and keeps it on top");
    Test_Check(UI_ScreenHandoff(OWNER_SIDE) == MOTECH_ERR_NOT_FOUND, "a handoff of a screen that is not open is refused");
    Test_Check(UI_ScreenOpen(OWNER_SIDE) == MOTECH_OK && UI_ScreenHandoff(OWNER_MAIN) == MOTECH_ERR_NOT_FOUND,
               "a handoff of a screen under the top is refused");
    Test_Check(settle() == MOTECH_OK, "a screen opened over another settles");

    /* A screen opened while the one above closes takes the layer back and nothing is shown late. */
    Test_Check(UI_ScreenClose(OWNER_SIDE) == MOTECH_OK && UI_ScreenOpen(OWNER_SIDE) == MOTECH_OK &&
                   UI_ScreenTop(UI_LAYER_MENU) == OWNER_SIDE,
               "a screen reopened during its closing is the top again");
    Test_Check(settle() == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == OWNER_SIDE &&
                   UI_ScreenInput(MWUI_IN_ACCEPT, 0.0f, 0.0f) == MOTECH_OK && g_last_owner == OWNER_SIDE,
               "the reopened screen is not replaced when the old closing would have ended");
    Test_Check(UI_ScreenClose(OWNER_SIDE) == MOTECH_OK && settle() == MOTECH_OK, "the side screen closes again");

    /* A refused cue reaches the caller of the tick. */
    g_cue_refuse = 1;
    Test_Check(UI_ScreenHandoff(OWNER_MAIN) == MOTECH_OK && settle() == MOTECH_ERR_NOT_FOUND,
               "a seam that refuses a cue fails the tick with its status");
    g_cue_refuse = 0;

    /* The HUD layer lies under the menu. */
    Test_Check(UI_ScreenOpen(OWNER_HUD) == MOTECH_OK && UI_ScreenTop(UI_LAYER_HUD) == OWNER_HUD &&
                   UI_SceneTopLayer() == UI_LAYER_MENU,
               "a HUD screen sits under the menu and does not take its input");

    /* A bar, an image and the asset binding. */
    Test_Check(UI_ScreenOpen(OWNER_BAR) == MOTECH_OK, "a screen with a bar and an image opens with no assets bound");
    void *stand_in = why;
    Test_Check(UI_ScreenBind(stand_in, nullptr) == MOTECH_ERR_INVALID &&
                   UI_ScreenBind(nullptr, stand_in) == MOTECH_ERR_INVALID,
               "a half bound asset pair is refused");
    Test_Check(UI_ScreenBind(nullptr, nullptr) == MOTECH_OK, "the pair unbinds");

    /* Reset closes everything, newest layer first. */
    const int closed_before = g_closed_count;
    UI_ScreenReset();
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == -1 && UI_ScreenTop(UI_LAYER_HUD) == -1 && !UI_SceneActive() &&
                   g_closed_count == closed_before + 3,
               "a reset closes every open screen and empties every layer");
    Test_Check(UI_ScreenOpen(OWNER_MAIN) == MOTECH_OK, "the registry keeps its definitions across a reset");
    UI_ScreenReset();
    puts("ui_screen: ok");
    return 0;
}
