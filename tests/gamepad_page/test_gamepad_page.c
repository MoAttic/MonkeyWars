/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The Controls hub and the Gamepad page follow the controllers that are plugged in and pulled: the hub greys its
 * Gamepad row with none, the page turns through the connected controllers alone, copies the settings of one to the others, goes
 * to the first when its own is pulled, leaves as by Back when the last one is and shows a controller plugged in again as it was.
 */
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_joystick.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../fake_pads.h"
#include "../test_menu_steps.h"
#include "PORT/MENU_SEAM.H"
#include "in_life.h"
#include "in_plugin.h"
#include "in_sdl.h"
#include "in_seat.h"
#include "in_test_support.h"
#include "in_tune.h"
#include "motech/status.h"
#include "qcommon/com_format.h"
#include "sys/sys_cvars.h"
#include "ui/binding_menu.h"
#include "ui/mwui_theme.h"
#include "ui/screens/players_state.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"

enum { SETTLE_TICKS = 64, CUES_MOST = 64, LOOK_ROW = PLAYERS_ID_ROW_FIRST };

/** The cues one way off a page played. */
typedef struct Cues {
    uint32_t cue[CUES_MOST];
    int count;
} Cues;

static Cues cues;
static int failures;

/**
 * Notes a check that does not hold and goes on, so one run names everything that is wrong.
 * @param holds The check.
 * @param what What must hold.
 */
static void check(bool holds, const char *what)
{
    if (holds)
        return;
    (void)fprintf(stderr, "FAIL %s\n", what);
    ++failures;
}

/**
 * Keeps a menu cue.
 * @param cue The cue.
 * @return MOTECH_OK.
 */
static int keep(uint32_t cue)
{
    TEST_CHECK(cues.count < CUES_MOST);
    cues.cue[cues.count++] = cue;
    return MOTECH_OK;
}

/** Runs one tick as the game does: the events of SDL, the menus, then the look at the controllers. */
static void tick(void)
{
    SDL_Event event;
    while (SDL_PollEvent(&event))
        IN_SdlEvent(&event);
    (void)InTest_Frame();
    TEST_CHECK(UI_ScreenStep(MENU_STEP, keep) == MOTECH_OK);
    check(Players_Step() == MOTECH_OK, "the menus take the change of the controllers");
}

/** Runs the menus until the screen on top stands open. */
static void settle(void)
{
    for (int i = 0; i < SETTLE_TICKS; ++i)
        tick();
}

/**
 * Plugs a controller in.
 * @param name The name it gives.
 * @return Its id.
 */
static SDL_JoystickID plug(const char *name)
{
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.name = name;
    const SDL_JoystickID id = SDL_AttachVirtualJoystick(&desc);
    TEST_CHECK(id != 0);
    return id;
}

/**
 * Pulls a controller out.
 * @param id Its id.
 */
static void pull(SDL_JoystickID id)
{
    TEST_CHECK(SDL_DetachVirtualJoystick(id));
}

/**
 * Sends one menu input and lets the menus settle.
 * @param input The input.
 */
static void press(MwuiInput input)
{
    TEST_CHECK(UI_ScreenInput(input, 0, 0.0f, 0.0f) == MOTECH_OK);
    settle();
}

/**
 * Presses a row of the Gamepad page by its id.
 * @param id The row.
 * @return The status of the router.
 */
static int press_row(int id)
{
    const MwuiAction action = {.kind = MWUI_ACT_ACTIVATE, .id = id};
    return G_MenuAction(PLAYERS_SCREEN_GAMEPAD, &action);
}

/**
 * Tells whether a row of the screen on top takes the cursor.
 * @param id The row.
 * @return True for a row that is there and not grey.
 */
static bool takes_cursor(int id)
{
    UI_SceneRow rows[UI_SCENE_MAX_BOXES];
    const int count = UI_SceneRows(UI_LAYER_MENU, rows, UI_SCENE_MAX_BOXES);
    for (int i = 0; i < count; ++i)
        if (rows[i].id == id && rows[i].focusable)
            return true;
    return false;
}

/**
 * Tells whether a screen is up.
 * @param owner The screen.
 * @return True when it is on top.
 */
static bool up(int owner)
{
    return UI_ScreenTop(UI_LAYER_MENU) == owner;
}

/**
 * Gives the tree of the Gamepad page as it stands.
 * @return The root.
 */
static const MwuiNode *page(void)
{
    const UI_ScreenDef *def = Players_ScreenDef(PLAYERS_SCREEN_GAMEPAD);
    int focus = PLAYERS_ID_BACK;
    const MwuiNode *root = def->build(def->state, &focus);
    TEST_CHECK(root != nullptr && root->child_count > 2);
    return root;
}

/**
 * Checks the words of the top row of the Gamepad page.
 * @param wanted The words.
 * @param what What must hold.
 */
static void check_name(const char *wanted, const char *what)
{
    const UI_ScreenDef *def = Players_ScreenDef(PLAYERS_SCREEN_GAMEPAD);
    const char *have = def->text(def->state, page()->children[0].text_key);
    if (!have || strcmp(have, wanted) != 0)
        (void)fprintf(stderr, "the top row reads %s, wanted %s\n", have ? have : "nothing", wanted);
    check(have && strcmp(have, wanted) == 0, what);
}

/** Opens the hub alone with the factory settings on every seat. */
static void open_hub(void)
{
    UI_ScreenReset();
    UI_SceneClearAll();
    cues.count = 0;
    TEST_CHECK(UI_ControlsReset());
    TEST_CHECK(UI_ScreenOpen(PLAYERS_SCREEN_HUB) == MOTECH_OK);
    settle();
}

/** Opens the Gamepad page from its row of the hub. */
static void open_page(void)
{
    open_hub();
    for (int i = 0; i < 3; ++i)
        press(MWUI_IN_DOWN);
    press(MWUI_IN_ACCEPT);
    TEST_CHECK(up(PLAYERS_SCREEN_GAMEPAD));
}

/** The hub greys Gamepad with no controller, and a plug and a pull turn it on the same tick with the page open. */
static void hub_follows(void)
{
    open_hub();
    check(!takes_cursor(PLAYERS_ID_GAMEPAD), "hub: GAMEPAD is grey with no controller");
    const SDL_JoystickID one = plug("Alpha Pad");
    tick();
    check(takes_cursor(PLAYERS_ID_GAMEPAD), "hub: GAMEPAD lights the tick a controller is plugged in");
    const SDL_JoystickID two = plug("Bravo Pad");
    tick();
    pull(one);
    tick();
    check(takes_cursor(PLAYERS_ID_GAMEPAD), "hub: GAMEPAD stays lit while one controller is left");
    for (int i = 0; i < 3; ++i)
        press(MWUI_IN_DOWN);
    check(UI_SceneFocus(UI_LAYER_MENU) == PLAYERS_ID_GAMEPAD, "hub: the cursor reaches GAMEPAD");
    pull(two);
    tick();
    check(!takes_cursor(PLAYERS_ID_GAMEPAD), "hub: GAMEPAD greys the tick the last controller is pulled");
    check(takes_cursor(UI_SceneFocus(UI_LAYER_MENU)), "hub: the cursor leaves the grey row");
    press(MWUI_IN_ACCEPT);
    check(!up(PLAYERS_SCREEN_GAMEPAD), "hub: no press opens GAMEPAD with no controller");
}

/** The top row turns through the connected controllers, and each has its own settings. */
static void selector_turns(void)
{
    const SDL_JoystickID pads[] = {plug("Alpha Pad"), plug("Bravo Pad"), plug("Bravo Pad")};
    tick();
    open_page();
    check(page()->children[0].kind == MWUI_TABS, "selector: the top row has arrows");
    check_name("ALPHA PAD", "selector: it opens on the first controller");
    press(MWUI_IN_RIGHT);
    check_name("BRAVO PAD", "selector: right goes to the second controller");
    const int before = UI_BindingTuneGet(1, IN_TUNE_LOOK_SENSITIVITY);
    const MwuiAction more = {.kind = MWUI_ACT_ADJUST, .id = LOOK_ROW, .delta = 1};
    TEST_CHECK(G_MenuAction(PLAYERS_SCREEN_GAMEPAD, &more) == MOTECH_OK);
    check(UI_BindingTuneGet(1, IN_TUNE_LOOK_SENSITIVITY) == before + 1 && UI_BindingTuneGet(0, IN_TUNE_LOOK_SENSITIVITY) == before &&
              UI_BindingTuneGet(2, IN_TUNE_LOOK_SENSITIVITY) == before,
          "selector: a setting changes for the controller on show alone");
    press(MWUI_IN_RIGHT);
    check_name("BRAVO PAD 2", "selector: a second controller of one name has a number");
    press(MWUI_IN_RIGHT);
    check_name("ALPHA PAD", "selector: past the last comes the first, and no seat without a controller");
    press(MWUI_IN_LEFT);
    check_name("BRAVO PAD 2", "selector: left goes around the other end");
    pull(pads[0]);
    pull(pads[1]);
    pull(pads[2]);
    settle();
}

/** Apply to All copies every row of both tabs and the confirm button to the other connected controllers and to no empty seat. */
static void apply_copies(void)
{
    enum { PADS = 3, EMPTY = 5 };
    static const int values[][2] = {{IN_TUNE_LOOK_SENSITIVITY, 7},     {IN_TUNE_LOOK_INVERT_Y, 1}, {IN_TUNE_LOOK_INVERT_X, 1},
                                    {IN_TUNE_LOOK_CURVE, 2},           {IN_TUNE_MOVE_DEAD_ZONE, 9}, {IN_TUNE_LOOK_DEAD_ZONE, 8},
                                    {IN_TUNE_STICK_LAYOUT, 1},         {IN_TUNE_TRIGGER_THRESHOLD, 35}, {IN_TUNE_VIBRATION, 0},
                                    {IN_TUNE_VIBRATION_STRENGTH, 40}};
    const SDL_JoystickID pads[PADS] = {plug("Alpha Pad"), plug("Bravo Pad"), plug("Charlie Pad")};
    tick();
    open_page();
    const MwuiNode *root = page();
    const MwuiNode *foot = &root->children[root->child_count - 3];
    check(foot[0].kind == MWUI_SPACER && foot[0].min_h >= MWUI_ACTIONS_GAP && foot[1].id == PLAYERS_ID_APPLY &&
              foot[2].id == PLAYERS_ID_BACK,
          "apply: the button stands with GO BACK under the gap of the actions");
    check(takes_cursor(PLAYERS_ID_APPLY), "apply: the button is lit with another controller");
    press(MWUI_IN_RIGHT);
    for (size_t i = 0; i < sizeof values / sizeof values[0]; ++i) {
        int least = 0;
        int most = 0;
        TEST_CHECK(IN_TuneRange(values[i][0], &least, &most) && values[i][1] >= least && values[i][1] <= most);
        TEST_CHECK(UI_BindingTuneSet(1, values[i][0], values[i][1]));
        TEST_CHECK(UI_BindingTuneGet(0, values[i][0]) != values[i][1]);
    }
    TEST_CHECK(UI_BindingTuneSet(1, IN_TUNE_CONFIRM_BUTTON, IN_CONFIRM_EAST));
    check(press_row(PLAYERS_ID_APPLY) == MOTECH_OK, "apply: the button takes the press");
    int missed = 0;
    int spilled = 0;
    for (size_t i = 0; i < sizeof values / sizeof values[0]; ++i) {
        for (int seat = 0; seat < PADS; ++seat)
            missed += UI_BindingTuneGet(seat, values[i][0]) != values[i][1];
        spilled += UI_BindingTuneGet(EMPTY, values[i][0]) == values[i][1];
    }
    check(missed == 0, "apply: every row of the controller on show reaches the others");
    check(spilled == 0, "apply: a seat with no controller keeps its settings");
    check(IN_SeatLayout(0) == MOTECH_SEAT_EAST_CONFIRM && IN_SeatLayout(2) == MOTECH_SEAT_EAST_CONFIRM,
          "apply: the confirm button reaches the others");
    check_name("BRAVO PAD", "apply: the page stays on its controller");
    pull(pads[0]);
    pull(pads[2]);
    settle();
    check(up(PLAYERS_SCREEN_GAMEPAD) && !takes_cursor(PLAYERS_ID_APPLY), "apply: the button greys with no other controller");
    check(page()->children[0].kind == MWUI_BUTTON, "apply: one controller alone has no arrows");
    pull(pads[1]);
    settle();
}

/** A pull of the controller on show goes to the first one, and a pull of another changes nothing but the turns. */
static void pull_resets(void)
{
    const SDL_JoystickID pads[] = {plug("Alpha Pad"), plug("Bravo Pad"), plug("Charlie Pad")};
    tick();
    open_page();
    press(MWUI_IN_LEFT);
    check_name("CHARLIE PAD", "pull: the page shows the third controller");
    pull(pads[1]);
    tick();
    check_name("CHARLIE PAD", "pull: another controller leaves the page where it is");
    press(MWUI_IN_DOWN);
    press(MWUI_IN_DOWN);
    const int focus = UI_SceneFocus(UI_LAYER_MENU);
    pull(pads[2]);
    tick();
    check(up(PLAYERS_SCREEN_GAMEPAD) && Players_DeviceSeat() == 0,
          "pull: the page goes to the first controller on the same tick");
    check_name("ALPHA PAD", "pull: and names it");
    check(UI_SceneFocus(UI_LAYER_MENU) == focus, "pull: the cursor stays on its row");
    pull(pads[0]);
    settle();
}

/** A pull of the last controller leaves the page with the cues and the closing of Back, and the hub comes up with the row grey. */
static void last_pull_leaves(void)
{
    SDL_JoystickID pad = plug("Alpha Pad");
    tick();
    open_page();
    cues.count = 0;
    press(MWUI_IN_BACK);
    const Cues back = cues;
    check(up(PLAYERS_SCREEN_HUB), "leave: Back goes to the hub");

    open_page();
    cues.count = 0;
    pull(pad);
    tick();
    check(up(PLAYERS_SCREEN_HUB), "leave: the last pull goes to the hub on the same tick");
    check(!UI_SceneSettled(UI_LAYER_MENU), "leave: the page plays its closing");
    settle();
    check(cues.count == back.count && memcmp(cues.cue, back.cue, (size_t)back.count * sizeof back.cue[0]) == 0,
          "leave: the last pull sounds as Back does");
    check(!takes_cursor(PLAYERS_ID_GAMEPAD) && takes_cursor(UI_SceneFocus(UI_LAYER_MENU)), "leave: GAMEPAD is grey on the hub");

    /* A cable that slips out and in again while the page closes lights the row once the hub stands. */
    pad = plug("Alpha Pad");
    settle();
    open_page();
    pull(pad);
    tick();
    pad = plug("Alpha Pad");
    settle();
    check(up(PLAYERS_SCREEN_HUB) && takes_cursor(PLAYERS_ID_GAMEPAD) && takes_cursor(UI_SceneFocus(UI_LAYER_MENU)),
          "leave: a controller back in time lights GAMEPAD on the hub");
    pull(pad);
    settle();
}

/**
 * Copies the words a setting row of the Gamepad page shows.
 * @param row Zero based row.
 * @param out Receives the words.
 * @param room The bytes of out.
 */
static void shown_value(int row, char *out, size_t room)
{
    const UI_ScreenDef *def = Players_ScreenDef(PLAYERS_SCREEN_GAMEPAD);
    char key[24];
    TEST_CHECK(Com_Format(key, sizeof key, "device.value.%d", row));
    const char *words = def->text(def->state, key);
    TEST_CHECK(words != nullptr);
    TEST_CHECK(Com_Format(out, room, "%s", words));
}

/** A controller that is pulled and plugged in again has every setting of its page as it was, the confirm button included. */
static void replug_keeps(void)
{
    enum { ROWS = 11, WORDS = 32 };
    const SDL_JoystickID first = plug("Alpha Pad");
    SDL_JoystickID second = plug("Bravo Pad");
    tick();
    open_page();
    press(MWUI_IN_RIGHT);
    TEST_CHECK(Players_DeviceSeat() == 1 && Players_DeviceRows() == ROWS);
    char chosen[ROWS][WORDS];
    for (int row = 0; row < ROWS; ++row) {
        char factory[WORDS];
        shown_value(row, factory, sizeof factory);
        TEST_CHECK(Players_DeviceAdjust(row, 1));
        shown_value(row, chosen[row], WORDS);
        if (!strcmp(chosen[row], factory)) { /* a bar at its top goes down */
            TEST_CHECK(Players_DeviceAdjust(row, -1));
            shown_value(row, chosen[row], WORDS);
        }
        TEST_CHECK(strcmp(chosen[row], factory) != 0);
    }

    pull(second);
    settle();
    second = plug("Bravo Pad");
    settle();
    Players_PadTurn(1);
    check(Players_DeviceSeat() == 1, "replug: the controller is back in its seat");
    for (int row = 0; row < ROWS; ++row) {
        char have[WORDS];
        shown_value(row, have, sizeof have);
        if (strcmp(have, chosen[row]) != 0) {
            (void)fprintf(stderr, "row %d reads %s, wanted %s\n", row, have, chosen[row]);
            check(false, "replug: the setting of the row stays");
        }
    }
    pull(first);
    pull(second);
    settle();
}

/**
 * Runs every walk on the plugin built over a memory file system.
 * @return Zero when every check held.
 */
int main(void)
{
    MoTechEngine *engine = InTest_Engine();
    TEST_CHECK(engine != nullptr && Sys_CvarsRegister(motech_engine_cvars(engine)) == MOTECH_OK);
    FakePads_Start();
    const MoTechPluginInfo info = IN_Plugin();
    TEST_CHECK(info.kind == MOTECH_PLUGIN_INPUT && motech_engine_register_plugin(engine, &info) == MOTECH_OK);
    UI_ScreensPlayers();

    hub_follows();
    selector_turns();
    apply_copies();
    pull_resets();
    last_pull_leaves();
    replug_keeps();

    UI_ScreenReset();
    IN_Shutdown();
    InTest_Destroy();
    if (failures == 0)
        (void)printf("gamepad page passed\n");
    else
        (void)fprintf(stderr, "%d checks of the gamepad page failed\n", failures);
    return failures == 0 ? 0 : 1;
}
