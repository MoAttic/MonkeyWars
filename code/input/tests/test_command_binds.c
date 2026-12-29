/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Console commands and cvar toggles as binds: a key, a mouse button or a pad button runs its command once when it
 * goes down, the binds are saved and loaded over the factory ones, and a bad command is refused. Every event takes the way
 * of the engine: the plugin first, then the console, then the config.
 */
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_scancode.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "in_capture.h"
#include "in_keymap.h"
#include "in_life.h"
#include "in_pad.h"
#include "in_plugin.h"
#include "in_sdl.h"
#include "in_test_support.h"

enum { PAD_BACK = 4, PAD_NORTH = 3, PAD_RIGHT_TRIGGER = 25 };

static int runs;
static char last_argument[16];

/**
 * Stands in for a console command: counts its runs and keeps its argument.
 * @param console Unused.
 * @param user Unused.
 * @param argc Argument count.
 * @param argv Arguments.
 */
static void count_run(MoTechConsole *console, void *user, int argc, const char *const *argv)
{
    (void)console;
    (void)user;
    ++runs;
    TEST_CHECK(snprintf(last_argument, sizeof last_argument, "%s", argc > 1 ? argv[1] : "") < (int)sizeof last_argument);
}

/**
 * Drains one frame and hands every event on as motech_engine_pump_input does.
 */
static void route(void)
{
    MoTechEngine *engine = InTest_Engine();
    const MoTechInputApi *api = IN_InputApi();
    MoTechInputEvent event;
    while (api->poll(api->self, &event) == 1)
        if (!motech_console_handle_input(motech_engine_console(engine), &event))
            (void)motech_config_handle_input(motech_engine_config(engine), &event);
}

/**
 * Presses or releases a pad button as the plugin queues it, for its player and for the menu of its seat.
 * @param player Zero based player.
 * @param button Pad key number.
 * @param down True for a press.
 */
static void pad_button(int player, int button, bool down)
{
    const int owners[] = {player, IN_PAD_MENU_SEAT + player};
    for (size_t i = 0; i < sizeof owners / sizeof owners[0]; ++i) {
        const MoTechInputEvent event = {.type = MOTECH_INPUT_BUTTON,
                                        .device = MOTECH_DEVICE_GAMEPAD,
                                        .code = IN_CODE_PAD(owners[i], button),
                                        .value = down ? 1.0f : 0.0f};
        TEST_CHECK(IN_SdlPush(&event) == MOTECH_OK);
    }
}

/**
 * Presses and lets go of a key, one frame each.
 * @param scancode The key.
 */
static void tap(int scancode)
{
    InTest_Key(scancode, true);
    route();
    InTest_Key(scancode, false);
    route();
}

/**
 * Reads the value of a cvar.
 * @param name The cvar.
 * @return The value.
 */
static int value_of(const char *name)
{
    const MoTechCvar *cvar = motech_cvar_find(motech_engine_cvars(InTest_Engine()), name);
    TEST_CHECK(cvar != nullptr);
    return cvar->integer;
}

/**
 * Tells whether a key has exactly this bind.
 * @param key A MoTech key name.
 * @param command The command text, or nullptr for no bind.
 * @return True when the bind is the one wanted.
 */
static bool bound(const char *key, const char *command)
{
    const char *held = motech_config_binding(motech_engine_config(InTest_Engine()), key);
    return command ? held && !strcmp(held, command) : !held;
}

/**
 * Runs the text of a config.cfg on a new engine and builds the plugin over it.
 * @param text The text.
 */
static void start_with(const char *text)
{
    MoTechEngine *engine = InTest_Engine();
    TEST_CHECK(engine != nullptr && motech_config_load_text(motech_engine_config(engine), text) == MOTECH_OK);
    const MoTechPluginInfo info = IN_Plugin();
    TEST_CHECK(info.kind == MOTECH_PLUGIN_INPUT && motech_engine_register_plugin(engine, &info) == MOTECH_OK);
    TEST_CHECK(motech_console_register(motech_engine_console(engine), "view_next", count_run, nullptr, "") == MOTECH_OK);
    TEST_CHECK(motech_console_register(motech_engine_console(engine), "view_slot", count_run, nullptr, "") == MOTECH_OK);
    TEST_CHECK(motech_cvar_register(motech_engine_cvars(engine), "test_switch", "0", 0) != nullptr);
    TEST_CHECK(motech_cvar_register(motech_engine_cvars(engine), "test_level", "1", 0) != nullptr);
    route();
}

/**
 * The binds a player saved hold on the next start: a factory key on a command, a factory key set free and a pad button on a
 * command. Leaves the plugin built.
 */
static void saved_binds_outlive_the_start(void)
{
    MoTechConfig *config = motech_engine_config(InTest_Engine());
    TEST_CHECK(bound("w", "+p1_stick_up; +menu_up") && bound("q", "+p1_dright; +menu_prev_page") && bound("pad4", nullptr));
    TEST_CHECK(motech_config_bind(config, "w", "view_next") == MOTECH_OK && motech_config_unbind(config, "q") == MOTECH_OK &&
               motech_config_bind(config, "pad4", "toggle test_switch") == MOTECH_OK);
    char *text = nullptr;
    TEST_CHECK(motech_config_render(config, &text) == MOTECH_OK);
    InTest_Destroy();
    start_with(text);
    free(text);
    TEST_CHECK(bound("w", "view_next") && bound("q", nullptr) && bound("pad4", "toggle test_switch"));
    TEST_CHECK(bound("s", "+p1_stick_down; +menu_down"));
    tap(SDL_SCANCODE_W);
    TEST_CHECK(runs == 1);
}

/**
 * A command text is one registered command, a toggle of a registered cvar or a cvar with its value.
 */
static void commands_are_checked(void)
{
    const MoTechConsole *console = motech_engine_console(InTest_Engine());
    const MoTechCvarRegistry *cvars = motech_engine_cvars(InTest_Engine());
    static const struct {
        const char *command;
        int status;
    } rows[] = {{"view_next", MOTECH_OK},
                {"view_slot 3", MOTECH_OK},
                {"toggle test_switch", MOTECH_OK},
                {"test_level 3", MOTECH_OK},
                {"set test_level 3", MOTECH_OK},
                {"no_such_command", MOTECH_ERR_NOT_FOUND},
                {"toggle no_such_cvar", MOTECH_ERR_NOT_FOUND},
                {"toggle", MOTECH_ERR_INVALID},
                {"toggle test_switch 1", MOTECH_ERR_INVALID},
                {"test_level", MOTECH_ERR_INVALID},
                {"test_level 3 4", MOTECH_ERR_INVALID},
                {"", MOTECH_ERR_INVALID},
                {" view_next", MOTECH_ERR_INVALID},
                {"view_next ", MOTECH_ERR_INVALID},
                {"view_next; view_next", MOTECH_ERR_INVALID},
                {"view_next // again", MOTECH_ERR_INVALID},
                {"view_next\nquit", MOTECH_ERR_INVALID},
                {"echo \"text\"", MOTECH_ERR_INVALID},
                {"+p1_a", MOTECH_ERR_INVALID},
                {"-p1_a", MOTECH_ERR_INVALID}};
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; ++i)
        if (IN_KeymapCommandCheck(console, cvars, rows[i].command) != rows[i].status) {
            (void)fprintf(stderr, "FAIL: \"%s\" is not answered with %d\n", rows[i].command, rows[i].status);
            exit(EXIT_FAILURE);
        }
    char longest[IN_KEYMAP_COMMAND_MAX + 1];
    memset(longest, 'x', sizeof longest);
    memcpy(longest, "echo ", 5);
    longest[IN_KEYMAP_COMMAND_MAX - 1] = '\0';
    TEST_CHECK(IN_KeymapCommandCheck(console, cvars, longest) == MOTECH_OK);
    longest[IN_KEYMAP_COMMAND_MAX - 1] = 'x';
    longest[IN_KEYMAP_COMMAND_MAX] = '\0';
    TEST_CHECK(IN_KeymapCommandCheck(console, cvars, longest) == MOTECH_ERR_INVALID);
    TEST_CHECK(IN_KeymapCommandCheck(nullptr, cvars, "view_next") == MOTECH_ERR_INVALID &&
               IN_KeymapCommandCheck(console, nullptr, "view_next") == MOTECH_ERR_INVALID &&
               IN_KeymapCommandCheck(console, cvars, nullptr) == MOTECH_ERR_INVALID);
}

/**
 * A command takes the place of the game target of a key and of an older command, a game target takes the place of a command,
 * and the menu target stays through both.
 */
static void commands_share_a_key_with_the_menu(void)
{
    MoTechConfig *config = IN_Config();
    TEST_CHECK(IN_KeymapFactory(config) == MOTECH_OK);
    TEST_CHECK(IN_KeymapAssignCommand(config, "tab", "view_next") == MOTECH_OK && bound("tab", "+menu_options; view_next"));
    TEST_CHECK(IN_KeymapAssignCommand(config, "tab", "view_slot 3") == MOTECH_OK && bound("tab", "+menu_options; view_slot 3"));
    TEST_CHECK(IN_KeymapAssignMenu(config, "tab", IN_MENU_BACK) == MOTECH_OK && bound("tab", "view_slot 3; +menu_back"));
    const char *keys[4];
    TEST_CHECK(IN_KeymapCommandKeysFor(config, "view_slot 3", keys, 4) == 1 && !strcmp(keys[0], "tab"));
    TEST_CHECK(IN_KeymapCommandKeysFor(config, "view_slot 4", keys, 4) == 0 && IN_KeymapCommandKeysFor(config, nullptr, keys, 4) == 0);
    TEST_CHECK(IN_KeymapReleaseCommand(config, "tab", "view_slot 4") == MOTECH_ERR_NOT_FOUND &&
               IN_KeymapReleaseCommand(config, "tab", nullptr) == MOTECH_ERR_INVALID &&
               IN_KeymapReleaseCommand(config, "tab", "view_slot 3") == MOTECH_OK && bound("tab", "+menu_back"));
    TEST_CHECK(IN_KeymapAssignCommand(config, "v", "view_next") == MOTECH_OK &&
               IN_KeymapAssign(config, "v", 0, IN_ACT_R) == MOTECH_OK && bound("v", "+p1_r"));
    TEST_CHECK(IN_KeymapAssignCommand(config, "v", "view_next") == MOTECH_OK &&
               IN_KeymapReleaseCommand(config, "v", "view_next") == MOTECH_OK && bound("v", nullptr));
    TEST_CHECK(IN_KeymapRelease(config, nullptr, 0, IN_ACT_A) == MOTECH_ERR_NOT_FOUND &&
               IN_KeymapReleaseCommand(config, nullptr, "view_next") == MOTECH_ERR_NOT_FOUND &&
               IN_KeymapAssignCommand(config, nullptr, "view_next") < 0);
    TEST_CHECK(IN_KeymapAssignCommand(config, "no such key", "view_next") < 0 && IN_KeymapAssignCommand(config, "v", "+p1_a") < 0 &&
               IN_KeymapAssignCommand(config, "v", "view_next; quit") < 0 && IN_KeymapAssignCommand(config, "v", nullptr) < 0 &&
               bound("v", nullptr));
}

/**
 * A key and a mouse button run their command once a press, and nothing when they come up.
 */
static void keys_run_commands(void)
{
    MoTechConfig *config = IN_Config();
    TEST_CHECK(IN_KeymapAssignCommand(config, "v", "view_next") == MOTECH_OK &&
               IN_KeymapAssignCommand(config, "f3", "view_slot 3") == MOTECH_OK &&
               IN_KeymapAssignCommand(config, "mouse4", "view_next") == MOTECH_OK);
    runs = 0;
    InTest_Key(SDL_SCANCODE_V, true);
    route();
    TEST_CHECK(runs == 1);
    route();
    TEST_CHECK(runs == 1);
    InTest_Key(SDL_SCANCODE_V, false);
    route();
    TEST_CHECK(runs == 1);
    tap(SDL_SCANCODE_F3);
    TEST_CHECK(runs == 2 && !strcmp(last_argument, "3"));
    SDL_Event click = {.button = {.type = SDL_EVENT_MOUSE_BUTTON_DOWN, .button = 4, .down = true}};
    IN_SdlEvent(&click);
    route();
    click.button.type = SDL_EVENT_MOUSE_BUTTON_UP;
    click.button.down = false;
    IN_SdlEvent(&click);
    route();
    TEST_CHECK(runs == 3);
}

/**
 * A pad button and a trigger run their command once a press on the pad of every player. The menu copy of the press runs
 * nothing, and a button with a game target too still holds it.
 */
static void pads_run_commands(void)
{
    MoTechConfig *config = IN_Config();
    TEST_CHECK(IN_KeymapAssignCommand(config, "pad4", "view_next") == MOTECH_OK &&
               IN_KeymapAssignCommand(config, "pad25", "view_slot 2") == MOTECH_OK &&
               motech_config_bind(config, "pad3", "+dup; view_next") == MOTECH_OK);
    route();
    runs = 0;
    for (int player = 0; player < IN_PLAYERS; ++player) {
        pad_button(player, PAD_BACK, true);
        route();
        TEST_CHECK(runs == 2 * player + 1);
        pad_button(player, PAD_BACK, false);
        route();
        TEST_CHECK(runs == 2 * player + 1);
        pad_button(player, PAD_RIGHT_TRIGGER, true);
        pad_button(player, PAD_RIGHT_TRIGGER, false);
        route();
        TEST_CHECK(runs == 2 * player + 2 && !strcmp(last_argument, "2"));
    }
    runs = 0;
    pad_button(1, PAD_NORTH, true);
    route();
    TEST_CHECK(runs == 1 && IN_ActionDown(1, IN_ACT_DUP) && !IN_ActionDown(0, IN_ACT_DUP));
    pad_button(1, PAD_NORTH, false);
    route();
    TEST_CHECK(runs == 1 && !IN_ActionDown(1, IN_ACT_DUP));
}

/**
 * A key and a pad button flip a cvar with every press, and a cvar with a value sets it.
 */
static void binds_change_cvars(void)
{
    MoTechConfig *config = IN_Config();
    TEST_CHECK(IN_KeymapAssignCommand(config, "l", "toggle test_switch") == MOTECH_OK &&
               IN_KeymapAssignCommand(config, "pad4", "toggle test_switch") == MOTECH_OK &&
               IN_KeymapAssignCommand(config, "k", "test_level 7") == MOTECH_OK);
    TEST_CHECK(value_of("test_switch") == 0 && value_of("test_level") == 1);
    tap(SDL_SCANCODE_L);
    TEST_CHECK(value_of("test_switch") == 1);
    pad_button(2, PAD_BACK, true);
    route();
    TEST_CHECK(value_of("test_switch") == 0);
    pad_button(2, PAD_BACK, false);
    route();
    TEST_CHECK(value_of("test_switch") == 0);
    tap(SDL_SCANCODE_K);
    TEST_CHECK(value_of("test_level") == 7);
}

/**
 * A key, a mouse button and a pad button that only run a command are no "any button", so they leave a bot match alone. Every
 * other press is one, a bound target beside the command among them.
 */
static void commands_are_no_any_button(void)
{
    MoTechConfig *config = IN_Config();
    TEST_CHECK(IN_KeymapAssignCommand(config, "l", "toggle test_switch") == MOTECH_OK &&
               IN_KeymapAssignCommand(config, "mouse4", "view_next") == MOTECH_OK &&
               motech_config_bind(config, "pad4", "view_next; toggle test_switch") == MOTECH_OK &&
               motech_config_bind(config, "pad3", "+dup; view_next") == MOTECH_OK);
    route();
    (void)IN_ConsumeAnyButtonPress();
    runs = 0;
    tap(SDL_SCANCODE_L);
    SDL_Event click = {.button = {.type = SDL_EVENT_MOUSE_BUTTON_DOWN, .button = 4, .down = true}};
    IN_SdlEvent(&click);
    click.button.type = SDL_EVENT_MOUSE_BUTTON_UP;
    click.button.down = false;
    IN_SdlEvent(&click);
    for (int player = 0; player < IN_PLAYERS; ++player) {
        pad_button(player, PAD_BACK, true);
        pad_button(player, PAD_BACK, false);
    }
    route();
    TEST_CHECK(runs == 1 + IN_PLAYERS && !IN_ConsumeAnyButtonPress());
    pad_button(0, PAD_NORTH, true);
    pad_button(0, PAD_NORTH, false);
    route();
    TEST_CHECK(IN_ConsumeAnyButtonPress());
    tap(SDL_SCANCODE_J); /* bound to nothing */
    TEST_CHECK(IN_ConsumeAnyButtonPress());
    tap(SDL_SCANCODE_W); /* a game target */
    TEST_CHECK(IN_ConsumeAnyButtonPress() && !IN_ConsumeAnyButtonPress());
    TEST_CHECK(motech_cvar_set(motech_engine_cvars(InTest_Engine()), "test_switch", "0") == MOTECH_OK);
}

/**
 * While the console is open, and while a capture waits for its key, a bound key or button runs nothing.
 */
static void console_and_capture_come_first(void)
{
    MoTechConsole *console = motech_engine_console(InTest_Engine());
    TEST_CHECK(IN_KeymapAssignCommand(IN_Config(), "v", "view_next") == MOTECH_OK &&
               IN_KeymapAssignCommand(IN_Config(), "pad4", "view_next") == MOTECH_OK);
    runs = 0;
    motech_console_set_open(console, true);
    tap(SDL_SCANCODE_V);
    pad_button(0, PAD_BACK, true);
    pad_button(0, PAD_BACK, false);
    route();
    TEST_CHECK(runs == 0);
    motech_console_set_open(console, false);
    route();
    char name[IN_CAPTURE_NAME];
    TEST_CHECK(IN_CaptureBegin());
    tap(SDL_SCANCODE_V);
    TEST_CHECK(runs == 0 && IN_CapturePoll(name) == 1 && !strcmp(name, "v"));
    TEST_CHECK(IN_CaptureBegin());
    pad_button(0, PAD_BACK, true);
    pad_button(0, PAD_BACK, false);
    route();
    TEST_CHECK(runs == 0 && IN_CapturePoll(name) == 1 && !strcmp(name, "pad4"));
    tap(SDL_SCANCODE_V);
    TEST_CHECK(runs == 1);
}

/**
 * The bind command of the console and the bind line of a saved file give the same bind.
 */
static void binds_round_trip(void)
{
    MoTechConfig *config = IN_Config();
    MoTechConsole *console = motech_engine_console(InTest_Engine());
    TEST_CHECK(motech_console_exec(console, "bind g view_slot 5; bind pad7 \"view_next; toggle test_switch\"") == MOTECH_OK);
    TEST_CHECK(bound("g", "view_slot 5") && bound("pad7", "view_next; toggle test_switch"));
    TEST_CHECK(motech_console_exec(console, "unbind escape") == MOTECH_OK);
    char *text = nullptr;
    TEST_CHECK(motech_config_render(config, &text) == MOTECH_OK);
    TEST_CHECK(strstr(text, "bind g \"view_slot 5\"") && strstr(text, "bind pad7 \"view_next; toggle test_switch\""));
    TEST_CHECK(IN_KeymapFactory(config) == MOTECH_OK && motech_config_unbind(config, "g") == MOTECH_OK);
    TEST_CHECK(motech_config_load_text(config, text) == MOTECH_OK);
    free(text);
    TEST_CHECK(bound("g", "view_slot 5") && bound("pad7", "view_next; toggle test_switch") && bound("escape", nullptr));
}

/**
 * Runs the tests in order on two starts of the engine.
 * @return Zero when every check held.
 */
int main(void)
{
    TEST_CHECK(InTest_Engine() != nullptr);
    saved_binds_outlive_the_start();
    commands_are_checked();
    commands_share_a_key_with_the_menu();
    keys_run_commands();
    pads_run_commands();
    binds_change_cvars();
    commands_are_no_any_button();
    console_and_capture_come_first();
    binds_round_trip();
    IN_Shutdown();
    InTest_Destroy();
    (void)printf("command binds passed\n");
    return 0;
}
