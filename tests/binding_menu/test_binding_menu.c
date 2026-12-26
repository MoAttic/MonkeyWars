/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The Game Bindings editor over the binds of config.cfg: capture of a key, mouse button or gamepad button,
 * unbind, factory reset, labels, and the refusals. The editor writes only the engine config.
 */
#include <SDL3/SDL_scancode.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "in_keymap.h"
#include "in_life.h"
#include "in_plugin.h"
#include "in_sdl.h"
#include "in_test_support.h"
#include "in_tune.h"
#include "ui/binding_menu.h"
#include "ui/steel_caps.h"

/**
 * Reads the text of config.cfg through the config of the engine.
 * @return A heap string the caller frees, or nullptr when the file is missing.
 */
static char *saved_config(void)
{
    char *text = nullptr;
    return motech_config_read_file(IN_Config(), "config.cfg", &text) == MOTECH_OK ? text : nullptr;
}

/**
 * A key press ends a capture, the bind lands in the config and config.cfg is saved with it.
 */
static void key_capture_binds_and_saves(void)
{
    TEST_CHECK(UI_BindingCapture(0, IN_ACT_Z, nullptr));
    TEST_CHECK(!UI_BindingCapture(0, IN_ACT_A, nullptr) && !UI_BindingCaptureMenu(IN_MENU_BACK, nullptr));
    TEST_CHECK(UI_BindingPoll() == 0);
    InTest_Key(SDL_SCANCODE_G, true);
    (void)InTest_Frame();
    TEST_CHECK(UI_BindingPoll() == 1 && UI_BindingError()[0] == '\0');
    const char *keys[8];
    const size_t count = UI_BindingKeys(0, IN_ACT_Z, keys, 8);
    bool has_g = false;
    for (size_t i = 0; i < count; ++i)
        has_g = has_g || !strcmp(keys[i], "g");
    TEST_CHECK(has_g);
    char *text = saved_config();
    TEST_CHECK(text && strstr(text, "+p1_z") != nullptr);
    free(text);
    InTest_Key(SDL_SCANCODE_G, false);
    (void)InTest_Frame();
}

/**
 * The saved text ends right after the last byte of the file, so a search for a missing command stops there.
 */
static void saved_text_ends_with_the_file(void)
{
    size_t size = 0;
    const uint8_t *file = InTest_File("config.cfg", &size);
    TEST_CHECK(file && size > 0);
    char *text = saved_config();
    TEST_CHECK(text && text[size] == '\0' && strlen(text) == size);
    TEST_CHECK(memcmp(text, file, size) == 0);
    TEST_CHECK(strstr(text, "+no_such_command") == nullptr);
    free(text);
}

/**
 * Escape cancels a capture and nothing is bound.
 */
static void escape_cancels(void)
{
    const char *keys[8];
    const size_t before = UI_BindingKeys(1, IN_ACT_B, keys, 8);
    TEST_CHECK(UI_BindingCapture(1, IN_ACT_B, nullptr));
    InTest_Key(SDL_SCANCODE_ESCAPE, true);
    (void)InTest_Frame();
    TEST_CHECK(UI_BindingPoll() == -1);
    TEST_CHECK(UI_BindingPoll() == -1);
    InTest_Key(SDL_SCANCODE_ESCAPE, false);
    (void)InTest_Frame();
    TEST_CHECK(UI_BindingKeys(1, IN_ACT_B, keys, 8) == before);
}

/**
 * A gamepad button binds for the pad of every player, a menu capture keeps the game statement of the key.
 */
static void pad_and_menu_capture(void)
{
    TEST_CHECK(UI_BindingCapture(2, IN_ACT_Z, nullptr));
    const MoTechInputEvent press = {.type = MOTECH_INPUT_BUTTON, .device = MOTECH_DEVICE_GAMEPAD, .code = IN_CODE_PAD(2, 3), .value = 1.0f};
    TEST_CHECK(IN_SdlPush(&press) == MOTECH_OK);
    (void)InTest_Frame();
    TEST_CHECK(UI_BindingPoll() == 1);
    const char *command = motech_config_binding(IN_Config(), "pad3");
    TEST_CHECK(command && strstr(command, "+z") && !strstr(command, "+dup") && strstr(command, "+menu_options"));
    const MoTechInputEvent release = {.type = MOTECH_INPUT_BUTTON, .device = MOTECH_DEVICE_GAMEPAD, .code = IN_CODE_PAD(2, 3), .value = 0.0f};
    TEST_CHECK(IN_SdlPush(&release) == MOTECH_OK);
    (void)InTest_Frame();
    TEST_CHECK(UI_BindingCaptureMenu(IN_MENU_BACK, nullptr));
    InTest_Key(SDL_SCANCODE_G, true);
    (void)InTest_Frame();
    TEST_CHECK(UI_BindingPoll() == 1);
    command = motech_config_binding(IN_Config(), "g");
    TEST_CHECK(command && strstr(command, "+menu_back") && strstr(command, "+p1_z"));
    const char *keys[8];
    TEST_CHECK(UI_BindingMenuKeys(IN_MENU_BACK, keys, 8) >= 2);
    InTest_Key(SDL_SCANCODE_G, false);
    (void)InTest_Frame();
}

/**
 * Unbind drops a key and saves, reset brings back the factory binds.
 */
static void unbind_and_reset(void)
{
    TEST_CHECK(UI_BindingUnbind("g") && motech_config_binding(IN_Config(), "g") == nullptr);
    TEST_CHECK(UI_BindingUnbind("no such key") == false && UI_BindingError()[0] != '\0');
    TEST_CHECK(UI_BindingReset());
    const char *command = motech_config_binding(IN_Config(), "w");
    TEST_CHECK(command && strstr(command, "+p1_stick_up") && strstr(command, "+menu_up"));
    TEST_CHECK(motech_config_binding(IN_Config(), "pad3") != nullptr && !strcmp(motech_config_binding(IN_Config(), "pad3"), "+dup; +menu_options"));
    TEST_CHECK(UI_BindingError()[0] == '\0');
}

/**
 * Presses and releases a key for the running capture and applies it.
 * @param scancode The key.
 */
static void capture_key(int scancode)
{
    InTest_Key(scancode, true);
    (void)InTest_Frame();
    TEST_CHECK(UI_BindingPoll() == 1);
    InTest_Key(scancode, false);
    (void)InTest_Frame();
}

/**
 * A caught key takes the place of the one it replaces and leaves the other uses of that key alone. A pad button never takes
 * the place of a key, and a key pressed again on its own cell stays bound. Runs on the factory binds and restores them.
 */
static void replacing_a_key(void)
{
    MoTechConfig *config = IN_Config();
    TEST_CHECK(UI_BindingCapture(0, IN_ACT_STICK_UP, "w"));
    capture_key(SDL_SCANCODE_G);
    TEST_CHECK(!strcmp(motech_config_binding(config, "g"), "+p1_stick_up") && !strcmp(motech_config_binding(config, "w"), "+menu_up"));
    TEST_CHECK(UI_BindingCapture(0, IN_ACT_STICK_UP, "g"));
    capture_key(SDL_SCANCODE_G);
    TEST_CHECK(!strcmp(motech_config_binding(config, "g"), "+p1_stick_up"));
    /* A key with no other use is unbound once it is replaced. */
    TEST_CHECK(UI_BindingCaptureMenu(IN_MENU_CONFIRM, "enter"));
    capture_key(SDL_SCANCODE_H);
    TEST_CHECK(motech_config_binding(config, "enter") == nullptr && !strcmp(motech_config_binding(config, "h"), "+menu_confirm"));
    TEST_CHECK(UI_BindingCapture(0, IN_ACT_R, "space"));
    const MoTechInputEvent press = {.type = MOTECH_INPUT_BUTTON, .device = MOTECH_DEVICE_GAMEPAD, .code = IN_CODE_PAD(0, 3), .value = 1.0f};
    TEST_CHECK(IN_SdlPush(&press) == MOTECH_OK);
    (void)InTest_Frame();
    TEST_CHECK(UI_BindingPoll() == 1 && !strcmp(motech_config_binding(config, "space"), "+p1_r") &&
               strstr(motech_config_binding(config, "pad3"), "+r") && !strstr(motech_config_binding(config, "pad3"), "+dup"));
    const MoTechInputEvent release = {.type = MOTECH_INPUT_BUTTON, .device = MOTECH_DEVICE_GAMEPAD, .code = IN_CODE_PAD(0, 3)};
    TEST_CHECK(IN_SdlPush(&release) == MOTECH_OK);
    (void)InTest_Frame();
    /* A pad key drops the statement for the pad of every player, and its menu use stays. */
    TEST_CHECK(IN_KeymapRelease(config, "pad0", 0, IN_ACT_R) == MOTECH_OK &&
               !strcmp(motech_config_binding(config, "pad0"), "+menu_confirm"));
    TEST_CHECK(IN_KeymapRelease(config, "pad0", 0, IN_ACT_R) == MOTECH_ERR_NOT_FOUND &&
               IN_KeymapRelease(config, "k", 0, IN_ACT_R) == MOTECH_ERR_NOT_FOUND);
    TEST_CHECK(UI_BindingReset());
}

/**
 * A caught modifier key binds by its name, takes the place of the one it replaces and is saved. Restores the factory binds.
 */
static void modifier_capture(void)
{
    MoTechConfig *config = IN_Config();
    TEST_CHECK(UI_BindingCapture(0, IN_ACT_WALK, "lshift"));
    capture_key(SDL_SCANCODE_RSHIFT);
    TEST_CHECK(motech_config_binding(config, "lshift") == nullptr &&
               !strcmp(motech_config_binding(config, "rshift"), "+p1_walk"));
    char *text = saved_config();
    TEST_CHECK(text && strstr(text, "bind rshift \"+p1_walk\"") != nullptr);
    free(text);
    TEST_CHECK(UI_BindingReset());
}

static int command_runs;

/**
 * Stands in for a console command and counts its runs.
 * @param console Unused.
 * @param user Unused.
 * @param argc Unused.
 * @param argv Unused.
 */
static void count_run(MoTechConsole *console, void *user, int argc, const char *const *argv)
{
    (void)console;
    (void)user;
    (void)argc;
    (void)argv;
    ++command_runs;
}

/**
 * A capture binds a key and a pad button to a console command and saves both. A caught key takes the place of the one it
 * replaces, the menu use of a key stays, and the press that is caught runs nothing. Restores the factory binds.
 */
static void command_capture(void)
{
    MoTechConfig *config = IN_Config();
    TEST_CHECK(!UI_BindingCaptureCommand("view_next", nullptr) && strstr(UI_BindingError(), "view_next") != nullptr);
    TEST_CHECK(!UI_BindingCaptureCommand(nullptr, nullptr) && !UI_BindingCaptureCommand("", nullptr) &&
               !UI_BindingCaptureCommand("toggle no_such_cvar", nullptr));
    TEST_CHECK(motech_console_register(motech_engine_console(InTest_Engine()), "view_next", count_run, nullptr, "") == MOTECH_OK);
    TEST_CHECK(!UI_BindingCaptureCommand("view_next", "a key name no key has") && UI_BindingPoll() == -1);
    TEST_CHECK(UI_BindingCaptureCommand("view_next", nullptr) && !UI_BindingCaptureCommand("view_next", nullptr));
    capture_key(SDL_SCANCODE_V);
    const char *keys[8];
    TEST_CHECK(UI_BindingCommandKeys("view_next", keys, 8) == 1 && !strcmp(keys[0], "v") && UI_BindingError()[0] == '\0');
    char *text = saved_config();
    TEST_CHECK(text && strstr(text, "bind v \"view_next\"") != nullptr);
    free(text);
    /* The caught key replaces v. Tab stops choosing a weapon and keeps its menu use. */
    TEST_CHECK(UI_BindingCaptureCommand("view_next", "v"));
    capture_key(SDL_SCANCODE_TAB);
    TEST_CHECK(motech_config_binding(config, "v") == nullptr &&
               !strcmp(motech_config_binding(config, "tab"), "+menu_options; view_next"));
    /* A pad button adds a bind beside the key. */
    TEST_CHECK(UI_BindingCaptureCommand("view_next", "tab"));
    const MoTechInputEvent press = {.type = MOTECH_INPUT_BUTTON,
                                    .device = MOTECH_DEVICE_GAMEPAD,
                                    .code = IN_CODE_PAD(1, 4),
                                    .value = 1.0f};
    TEST_CHECK(IN_SdlPush(&press) == MOTECH_OK);
    (void)InTest_Frame();
    TEST_CHECK(UI_BindingPoll() == 1 && !strcmp(motech_config_binding(config, "pad4"), "view_next") &&
               UI_BindingCommandKeys("view_next", keys, 8) == 2);
    TEST_CHECK(command_runs == 0);
    /* The next press runs it. */
    TEST_CHECK(IN_SdlPush(&press) == MOTECH_OK);
    (void)InTest_Frame();
    TEST_CHECK(command_runs == 1);
    /* A captured press of a button that already runs the command runs nothing. */
    TEST_CHECK(UI_BindingCapture(0, IN_ACT_Z, nullptr) && IN_SdlPush(&press) == MOTECH_OK);
    (void)InTest_Frame();
    TEST_CHECK(UI_BindingPoll() == 1 && command_runs == 1 && !strcmp(motech_config_binding(config, "pad4"), "+z"));
    TEST_CHECK(UI_BindingReset() && UI_BindingCommandKeys("view_next", keys, 8) == 0);
}

/**
 * Labels name pad buttons by position, mouse buttons by number and keys in capitals.
 */
static void labels_are_display_text(void)
{
    char label[UI_BINDING_LABEL];
    UI_BindingLabel("pad0", label, sizeof label);
    TEST_CHECK(!strcmp(label, "SOUTH"));
    UI_BindingLabel("pad25", label, sizeof label);
    TEST_CHECK(!strcmp(label, "RT"));
    UI_BindingLabel("mouse1", label, sizeof label);
    TEST_CHECK(!strcmp(label, "MOUSE 1"));
    UI_BindingLabel("space", label, sizeof label);
    TEST_CHECK(!strcmp(label, "SPACE"));
    UI_BindingLabel("escape", label, 4);
    TEST_CHECK(!strcmp(label, "ESC"));
}

/**
 * A bad player or target never starts a capture.
 */
static void bad_targets_are_refused(void)
{
    TEST_CHECK(!UI_BindingCapture(IN_PLAYERS, IN_ACT_A, nullptr) && !UI_BindingCapture(-1, IN_ACT_A, nullptr));
    TEST_CHECK(!UI_BindingCapture(0, IN_ACT_GAME_COUNT, nullptr) && !UI_BindingCaptureMenu(IN_MENU_COUNT, nullptr));
    TEST_CHECK(UI_BindingPoll() == -1);
}

/**
 * A tuning row takes a value inside its range through the engine cvars and refuses everything else with a reason.
 */
static void tuning_rows_edit_cvars(void)
{
    int minimum = 0;
    int maximum = 0;
    TEST_CHECK(IN_TuneRange(IN_TUNE_LOOK_SENSITIVITY, &minimum, &maximum));
    TEST_CHECK(UI_BindingTuneSet(0, IN_TUNE_LOOK_SENSITIVITY, maximum) && UI_BindingError()[0] == '\0');
    TEST_CHECK(UI_BindingTuneGet(0, IN_TUNE_LOOK_SENSITIVITY) == maximum);
    TEST_CHECK(UI_BindingTuneSet(0, IN_TUNE_LOOK_SENSITIVITY, minimum) && UI_BindingTuneGet(0, IN_TUNE_LOOK_SENSITIVITY) == minimum);
    TEST_CHECK(!UI_BindingTuneSet(0, IN_TUNE_LOOK_SENSITIVITY, maximum + 1) && UI_BindingError()[0] != '\0');
    TEST_CHECK(UI_BindingTuneGet(0, IN_TUNE_LOOK_SENSITIVITY) == minimum);
    TEST_CHECK(!UI_BindingTuneSet(0, IN_TUNE_COUNT, 0) && !UI_BindingTuneSet(0, -1, 0));
    /* A seat owns its own gamepad table: seat 2 keeps its value while seat 1 changes. */
    TEST_CHECK(UI_BindingTuneSet(1, IN_TUNE_LOOK_SENSITIVITY, maximum) && UI_BindingTuneGet(0, IN_TUNE_LOOK_SENSITIVITY) == minimum);
    TEST_CHECK(!UI_BindingTuneSet(IN_TUNE_SEATS, IN_TUNE_LOOK_SENSITIVITY, minimum));
    TEST_CHECK(UI_BindingTuneSet(0, IN_TUNE_MOUSE_INVERT, 1) && UI_BindingTuneGet(0, IN_TUNE_MOUSE_INVERT) == 1);
}

/**
 * Runs the editor tests on a plugin built over a memory file system.
 * @return Zero when every check held.
 */
/**
 * Seats, rows and targets far out of range read nothing and change nothing, and a label never passes its buffer.
 */
static void hostile_arguments_are_refused(void)
{
    const char *keys[8] = {nullptr};
    TEST_CHECK(!UI_BindingCapture(INT_MIN, IN_ACT_A, nullptr) && !UI_BindingCapture(INT_MAX, IN_ACT_A, nullptr));
    TEST_CHECK(!UI_BindingCapture(0, INT_MIN, nullptr) && !UI_BindingCapture(0, -1, nullptr));
    TEST_CHECK(!UI_BindingCaptureMenu(-1, nullptr) && !UI_BindingCaptureMenu(INT_MAX, nullptr));
    TEST_CHECK(UI_BindingTuneGet(INT_MIN, IN_TUNE_LOOK_SENSITIVITY) == 0 && UI_BindingTuneGet(0, INT_MAX) == 0 &&
               UI_BindingTuneGet(0, -1) == 0);
    TEST_CHECK(!UI_BindingTuneSet(INT_MIN, IN_TUNE_LOOK_SENSITIVITY, 1) && !UI_BindingTuneSet(0, INT_MAX, 1) &&
               !UI_BindingTuneSet(0, IN_TUNE_LOOK_SENSITIVITY, INT_MIN) && UI_BindingError()[0] != '\0');
    TEST_CHECK(UI_BindingKeys(0, IN_ACT_Z, keys, 0) == 0 && keys[0] == nullptr);
    char label[4] = {'x', 'x', 'x', 'x'};
    UI_BindingLabel("space", label, 1);
    TEST_CHECK(label[0] == '\0' && label[1] == 'x');
    UI_BindingLabel("pad4294967295", label, sizeof label);
    TEST_CHECK(!strcmp(label, "PAD"));
}

/**
 * A bound key becomes a keycap node that carries the key and one cap of height; an empty key is refused.
 */
static void cap_node_carries_the_key(void)
{
    MwuiNode node;
    TEST_CHECK(UI_BindingCapNode("mouse1", &node));
    TEST_CHECK(node.kind == MWUI_CAP && !strcmp(node.value_key, "mouse1") && node.min_h == (float)STEEL_CAP_H);
    TEST_CHECK(!UI_BindingCapNode("", &node) && !UI_BindingCapNode(nullptr, &node) && !UI_BindingCapNode("g", nullptr));
}

int main(void)
{
    TEST_CHECK(InTest_Engine() != nullptr);
    const MoTechPluginInfo info = IN_Plugin();
    TEST_CHECK(info.kind == MOTECH_PLUGIN_INPUT && motech_engine_register_plugin(InTest_Engine(), &info) == MOTECH_OK);
    (void)InTest_Frame();
    key_capture_binds_and_saves();
    saved_text_ends_with_the_file();
    escape_cancels();
    pad_and_menu_capture();
    unbind_and_reset();
    replacing_a_key();
    modifier_capture();
    command_capture();
    labels_are_display_text();
    bad_targets_are_refused();
    tuning_rows_edit_cvars();
    cap_node_carries_the_key();
    hostile_arguments_are_refused();
    IN_Shutdown();
    InTest_Destroy();
    (void)printf("binding menu passed\n");
    return 0;
}
