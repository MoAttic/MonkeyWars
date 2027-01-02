/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The Input plugin end to end on a MoTech engine: SDL events become MoTechInputEvent, the shared map follows the
 * binds of the config, and the pad read of the game goes through the map.
 */
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_scancode.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "in_held.h"
#include "in_pad.h"
#include "in_keymap.h"
#include "in_life.h"
#include "in_plugin.h"
#include "in_script.h"
#include "in_sdl.h"
#include "in_test_support.h"
#include "qcommon/com_format.h"

/**
 * Reads one player for one tick and checks that the read succeeds.
 * @param player Zero based player.
 * @param frame Receives the frame.
 */
static void read_player(int player, IN_PadFrame *frame)
{
    TEST_CHECK(IN_PadRead(player, frame) == MOTECH_OK);
}

/**
 * Gives the edge bit of a menu action.
 * @param target An IN_MenuTarget value.
 * @return The bit.
 */
static uint32_t edge_of(int target)
{
    return 1u << (unsigned)target;
}

/**
 * Presses a mouse button through the SDL event path.
 * @param button SDL button number.
 * @param down True for a press.
 */
static void mouse_button(int button, bool down)
{
    SDL_Event event = {0};
    event.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
    event.button.button = (Uint8)button;
    event.button.down = down;
    IN_SdlEvent(&event);
}

/**
 * The plugin registers on the engine as the Input kind and builds a map for each seat and a shared one.
 */
static void builds_and_registers(void)
{
    TEST_CHECK(InTest_Engine() != nullptr);
    const MoTechPluginInfo info = IN_Plugin();
    TEST_CHECK(info.kind == MOTECH_PLUGIN_INPUT && info.api == IN_InputApi());
    TEST_CHECK(motech_engine_register_plugin(InTest_Engine(), &info) == MOTECH_OK);
    const IN_Maps *maps = IN_PluginMaps();
    TEST_CHECK(maps != nullptr && IN_Config() != nullptr);
    TEST_CHECK(motech_input_find_action(maps->seat[0], "a") >= 0 && motech_input_find_action(maps->seat[7], "dright") >= 0);
    TEST_CHECK(motech_input_find_axis(maps->seat[1], "move_x") >= 0 && motech_input_find_axis(maps->shared, "mouse_y") >= 0);
    TEST_CHECK(IN_Plugin().api == info.api);
}

/**
 * A factory bound key moves the player and a release stops it.
 */
static void keyboard_moves_the_player(void)
{
    IN_PadFrame frame;
    TEST_CHECK(InTest_Frame() == 0);
    InTest_Key(SDL_SCANCODE_W, true);
    TEST_CHECK(InTest_Frame() == 1);
    read_player(0, &frame);
    TEST_CHECK(frame.connected && frame.stick_y == IN_STICK_MAX && frame.stick_x == 0);
    InTest_Key(SDL_SCANCODE_W, false);
    TEST_CHECK(InTest_Frame() == 1);
    read_player(0, &frame);
    TEST_CHECK(frame.stick_y == 0);
    InTest_Key(SDL_SCANCODE_A, true);
    InTest_Key(SDL_SCANCODE_W, true);
    TEST_CHECK(InTest_Frame() == 2);
    read_player(0, &frame);
    TEST_CHECK(frame.stick_x < 0 && frame.stick_y > 0);
    InTest_Key(SDL_SCANCODE_A, false);
    InTest_Key(SDL_SCANCODE_W, false);
    (void)InTest_Frame();
}

/**
 * Left Shift walks and Left Ctrl fires from the factory. Every modifier key binds, reaches the map and saves by its name.
 */
static void modifier_keys_bind_and_drive(void)
{
    static const struct {
        int scancode;
        const char *name;
    } keys[] = {{SDL_SCANCODE_LSHIFT, "lshift"}, {SDL_SCANCODE_LCTRL, "lctrl"}, {SDL_SCANCODE_LALT, "lalt"},
                {SDL_SCANCODE_RSHIFT, "rshift"}, {SDL_SCANCODE_RCTRL, "rctrl"}, {SDL_SCANCODE_RALT, "ralt"}};
    IN_PadFrame frame;
    InTest_Key(SDL_SCANCODE_W, true);
    InTest_Key(SDL_SCANCODE_LSHIFT, true);
    (void)InTest_Frame();
    read_player(0, &frame);
    TEST_CHECK(frame.stick_y == IN_STICK_MAX / 2);
    InTest_Key(SDL_SCANCODE_LSHIFT, false);
    InTest_Key(SDL_SCANCODE_W, false);
    (void)InTest_Frame();
    InTest_Key(SDL_SCANCODE_LCTRL, true);
    (void)InTest_Frame();
    read_player(0, &frame);
    TEST_CHECK((frame.buttons & (unsigned)IN_PAD_Z) != 0 && IN_ActionDown(0, IN_ACT_Z));
    InTest_Key(SDL_SCANCODE_LCTRL, false);
    (void)InTest_Frame();
    TEST_CHECK(!IN_ActionDown(0, IN_ACT_Z));
    for (size_t i = 0; i < sizeof keys / sizeof keys[0]; ++i) {
        TEST_CHECK(IN_KeymapAssign(IN_Config(), keys[i].name, 0, IN_ACT_CUP) == MOTECH_OK);
        InTest_Key(keys[i].scancode, true);
        (void)InTest_Frame();
        TEST_CHECK(IN_ActionDown(0, IN_ACT_CUP));
        InTest_Key(keys[i].scancode, false);
        (void)InTest_Frame();
        TEST_CHECK(!IN_ActionDown(0, IN_ACT_CUP));
        const char *bound[8];
        const size_t count = IN_KeymapKeysFor(IN_Config(), 0, IN_ACT_CUP, bound, 8);
        bool listed = false;
        for (size_t k = 0; k < count; ++k)
            listed = listed || !strcmp(bound[k], keys[i].name);
        TEST_CHECK(listed);
        char line[32];
        Com_Text(line, sizeof line, "bind %s ", keys[i].name);
        char *text = nullptr;
        TEST_CHECK(motech_config_render(IN_Config(), &text) == MOTECH_OK && strstr(text, line) != nullptr);
        free(text);
        TEST_CHECK(IN_KeymapRelease(IN_Config(), keys[i].name, 0, IN_ACT_CUP) == MOTECH_OK);
    }
    TEST_CHECK(IN_KeymapFactory(IN_Config()) == MOTECH_OK);
    (void)InTest_Frame();
    IN_ClearMenuInputs();
}

/**
 * Tests one menu action in the snapshot of a seat.
 * @param seat Seat, in range or not.
 * @param target IN_MenuTarget value, in range or not.
 * @return True while the snapshot holds it.
 */
static bool menu_down(int seat, int target)
{
    return target >= 0 && target < 32 && (IN_MenuHeld(seat) & (1u << (unsigned)target)) != 0u;
}

/**
 * A mask of more actions than one word holds fills as many words as it takes and no more. The up key is held.
 */
static void held_mask_spans_words(void)
{
    enum { COUNT = 130 };
    int actions[COUNT];
    for (int i = 0; i < COUNT; ++i)
        actions[i] = IN_Ids()->menu[i == 0 || i == 64 || i == COUNT - 1 ? IN_MENU_UP : IN_MENU_DOWN];
    uint64_t held[IN_HELD_WORDS(COUNT) + 1];
    memset(held, 0xFF, sizeof held);
    IN_HeldMask(IN_PluginMaps()->shared, actions, COUNT, held);
    TEST_CHECK(held[0] == 1u && held[1] == 1u && held[2] == 2u && held[3] == UINT64_MAX);
}

/**
 * Mouse buttons and menu actions follow the factory binds.
 */
static void mouse_and_menu_follow_binds(void)
{
    IN_PadFrame frame;
    IN_ClearMenuInputs();
    read_player(0, &frame); /* the tick that sees the buttons of the test before let go */
    mouse_button(1, true);
    (void)InTest_Frame();
    read_player(0, &frame);
    TEST_CHECK((frame.buttons & (unsigned)IN_PAD_Z) != 0 && menu_down(0, IN_MENU_CONFIRM) && IN_ActionDown(0, IN_ACT_Z));
    TEST_CHECK(IN_ConfirmPressed() && IN_ConfirmPressed()); /* it takes nothing */
    TEST_CHECK(IN_ConsumePointerPress() && !IN_ConsumePointerPress());
    TEST_CHECK((IN_ConsumeMenuEdges(0) & edge_of(IN_MENU_CONFIRM)) != 0u && IN_ConsumeMenuEdges(0) == 0u);
    TEST_CHECK(IN_ConsumeAnyButtonPress() && !IN_ConsumeAnyButtonPress());
    mouse_button(1, false);
    (void)InTest_Frame();
    TEST_CHECK(!menu_down(0, IN_MENU_CONFIRM) && !IN_ActionDown(0, IN_ACT_Z));
    InTest_Key(SDL_SCANCODE_UP, true);
    (void)InTest_Frame();
    TEST_CHECK(menu_down(0, IN_MENU_UP) && !menu_down(1, IN_MENU_UP));
    held_mask_spans_words();
    /* Latched menu edge survives a subsequent zero-tick render frame before consume. */
    (void)InTest_Frame();
    TEST_CHECK(menu_down(0, IN_MENU_UP) && IN_ConsumeMenuEdges(1) == 0u);
    TEST_CHECK(!IN_ConfirmPressed());
    TEST_CHECK((IN_ConsumeMenuEdges(0) & edge_of(IN_MENU_UP)) != 0u && IN_ConsumeMenuEdges(0) == 0u);
    TEST_CHECK(IN_ConsumeAnyButtonPress());
    InTest_Key(SDL_SCANCODE_UP, false);
    (void)InTest_Frame();
    /* Bound Enter key still latches IN_MENU_CONFIRM even when consumed by config bindings. */
    InTest_Key(SDL_SCANCODE_RETURN, true);
    (void)InTest_Frame();
    TEST_CHECK((IN_ConsumeMenuEdges(0) & edge_of(IN_MENU_CONFIRM)) != 0u);
    TEST_CHECK(IN_ConsumeAnyButtonPress());
    InTest_Key(SDL_SCANCODE_RETURN, false);
    (void)InTest_Frame();
}

/**
 * Counts the reads of three ticks that see a pad bit of the first player.
 * @param bit The pad bit.
 * @return The number of reads with the bit.
 */
static int reads_with(unsigned bit)
{
    int seen = 0;
    for (int read = 0; read < 3; ++read) {
        IN_PadFrame frame;
        read_player(0, &frame);
        seen += (frame.buttons & bit) != 0u;
    }
    return seen;
}

/**
 * The right button is the key mouse2 and fires the secondary fire, held or tapped between two ticks. The middle button is
 * mouse3, which the factory leaves unbound.
 */
static void right_button_is_secondary_fire(void)
{
    IN_PadFrame frame;
    MoTechInputSource right, middle;
    TEST_CHECK(motech_config_key_parse("mouse2", &right) == MOTECH_OK && motech_config_key_parse("mouse3", &middle) == MOTECH_OK);
    TEST_CHECK(IN_KeymapMouseCode(SDL_BUTTON_RIGHT) == right.code && IN_KeymapMouseCode(SDL_BUTTON_MIDDLE) == middle.code);
    IN_ClearMenuInputs();
    read_player(0, &frame);

    /* Held: down for every tick until it is let go. */
    mouse_button(SDL_BUTTON_RIGHT, true);
    (void)InTest_Frame();
    TEST_CHECK(reads_with(IN_PAD_B) == 3 && IN_ActionDown(0, IN_ACT_B) && menu_down(0, IN_MENU_BACK));
    mouse_button(SDL_BUTTON_RIGHT, false);
    (void)InTest_Frame();
    TEST_CHECK(reads_with(IN_PAD_B) == 0 && !menu_down(0, IN_MENU_BACK));
    IN_ClearMenuInputs();

    /* A trackpad tap: down and up in one poll, with pictures but no tick after it. The next tick fires once. */
    mouse_button(SDL_BUTTON_RIGHT, true);
    mouse_button(SDL_BUTTON_RIGHT, false);
    for (int picture = 0; picture < 3; ++picture)
        (void)InTest_Frame();
    TEST_CHECK(!IN_ActionDown(0, IN_ACT_B) && reads_with(IN_PAD_B) == 1);
    TEST_CHECK(IN_ConsumeMenuEdges(0) == edge_of(IN_MENU_BACK));
    MoTechPointerEvent pointer[IN_POINTER_QUEUE];
    TEST_CHECK(IN_DrainPointerEvents(pointer, IN_POINTER_QUEUE) == 1 && pointer[0].kind == MOTECH_POINTER_BACK);

    mouse_button(SDL_BUTTON_MIDDLE, true);
    mouse_button(SDL_BUTTON_MIDDLE, false);
    (void)InTest_Frame();
    TEST_CHECK(reads_with(UINT16_MAX) == 0 && IN_ConsumeMenuEdges(0) == 0u);
    IN_ClearMenuInputs();
}

/**
 * Presses or releases a pad key as the menu of a seat sees it.
 * @param seat Zero based seat.
 * @param key Pad key number.
 * @param down True for a press.
 */
static void menu_key(int seat, int key, bool down)
{
    const MoTechInputEvent event = {.type = MOTECH_INPUT_BUTTON,
                                    .device = MOTECH_DEVICE_GAMEPAD,
                                    .code = IN_CODE_PAD(IN_PAD_MENU_SEAT + seat, key),
                                    .value = down ? 1.0f : 0.0f};
    TEST_CHECK(IN_SdlPush(&event) == MOTECH_OK);
}

/**
 * Every pad drives the menu actions of its own seat: a key one pad holds hides no press of another pad, the keyboard stays
 * with the first seat, and a rebound pad key moves for all four seats.
 */
static void each_pad_has_its_own_menu(void)
{
    enum { PAD_SOUTH = 0, PAD_WEST = 2, PAD_DPAD_DOWN = 11 };
    IN_ClearMenuInputs();
    menu_key(0, PAD_DPAD_DOWN, true);
    (void)InTest_Frame();
    for (int seat = 1; seat < IN_PLAYERS; ++seat) {
        menu_key(seat, PAD_DPAD_DOWN, true);
        (void)InTest_Frame();
        for (int other = 0; other < IN_PLAYERS; ++other)
            TEST_CHECK(menu_down(other, IN_MENU_DOWN) == (other <= seat));
        TEST_CHECK(IN_ConsumeMenuEdges(seat) == edge_of(IN_MENU_DOWN) && IN_ConsumeMenuEdges(seat) == 0u);
    }
    TEST_CHECK(IN_ConsumeMenuEdges(0) == edge_of(IN_MENU_DOWN));
    /* A tap inside one frame still leaves its edge. */
    menu_key(2, PAD_SOUTH, true);
    menu_key(2, PAD_SOUTH, false);
    (void)InTest_Frame();
    TEST_CHECK(IN_ConfirmPressed()); /* of any seat */
    TEST_CHECK(!menu_down(2, IN_MENU_CONFIRM) && IN_ConsumeMenuEdges(2) == edge_of(IN_MENU_CONFIRM));
    TEST_CHECK(!IN_ConfirmPressed());
    TEST_CHECK(IN_ConsumeMenuEdges(0) == 0u && IN_ConsumeMenuEdges(1) == 0u && IN_ConsumeMenuEdges(3) == 0u);
    for (int seat = 0; seat < IN_PLAYERS; ++seat)
        menu_key(seat, PAD_DPAD_DOWN, false);
    (void)InTest_Frame();
    for (int seat = 0; seat < IN_PLAYERS; ++seat)
        TEST_CHECK(!menu_down(seat, IN_MENU_DOWN) && IN_ConsumeMenuEdges(seat) == 0u);

    TEST_CHECK(IN_KeymapAssignMenu(IN_Config(), "pad2", IN_MENU_CONFIRM) == MOTECH_OK);
    (void)InTest_Frame();
    menu_key(3, PAD_WEST, true);
    (void)InTest_Frame();
    TEST_CHECK(IN_ConsumeMenuEdges(3) == edge_of(IN_MENU_CONFIRM) && !menu_down(0, IN_MENU_CONFIRM));
    menu_key(3, PAD_WEST, false);
    TEST_CHECK(IN_KeymapRelease(IN_Config(), "pad2", IN_PLAYER_MENU, IN_MENU_CONFIRM) == MOTECH_OK);
    (void)InTest_Frame();

    TEST_CHECK(!menu_down(-1, IN_MENU_UP) && !menu_down(IN_PLAYERS, IN_MENU_UP) && !menu_down(0, IN_MENU_COUNT));
    TEST_CHECK(IN_ConsumeMenuEdges(-1) == 0u && IN_ConsumeMenuEdges(IN_PLAYERS) == 0u);
    IN_ClearMenuInputs();
}

/**
 * A bind written to the config reaches the map at the next frame and renders back into config.cfg text.
 */
static void rebinding_follows_the_config(void)
{
    IN_PadFrame frame;
    TEST_CHECK(IN_KeymapAssign(IN_Config(), "x", 0, IN_ACT_A) == MOTECH_OK);
    InTest_Key(SDL_SCANCODE_X, true);
    (void)InTest_Frame();
    TEST_CHECK(IN_ActionDown(0, IN_ACT_A));
    InTest_Key(SDL_SCANCODE_X, false);
    (void)InTest_Frame();
    const char *keys[8];
    const size_t count = IN_KeymapKeysFor(IN_Config(), 0, IN_ACT_A, keys, 8);
    bool has_x = false;
    for (size_t i = 0; i < count; ++i)
        has_x = has_x || !strcmp(keys[i], "x");
    TEST_CHECK(count >= 2 && has_x);
    char *text = nullptr;
    TEST_CHECK(motech_config_render(IN_Config(), &text) == MOTECH_OK && strstr(text, "+p1_a") != nullptr);
    free(text);
    TEST_CHECK(IN_KeymapAssignMenu(IN_Config(), "x", IN_MENU_BACK) == MOTECH_OK);
    TEST_CHECK(motech_config_binding(IN_Config(), "x") != nullptr && strstr(motech_config_binding(IN_Config(), "x"), "+menu_back") &&
               strstr(motech_config_binding(IN_Config(), "x"), "+p1_a"));
    TEST_CHECK(IN_KeymapAssign(IN_Config(), "no such key", 0, IN_ACT_A) < 0);
    TEST_CHECK(IN_KeymapAssign(IN_Config(), "x", IN_PLAYERS, IN_ACT_A) < 0);
    read_player(0, &frame);
}

/**
 * An open console takes the keyboard from the game and gives it back.
 */
static void console_takes_the_keyboard(void)
{
    IN_PadFrame frame;
    MoTechConsole *console = motech_engine_console(InTest_Engine());
    InTest_Key(SDL_SCANCODE_W, true);
    (void)InTest_Frame();
    read_player(0, &frame);
    TEST_CHECK(frame.stick_y == IN_STICK_MAX);
    motech_console_set_open(console, true);
    (void)InTest_Frame();
    read_player(0, &frame);
    TEST_CHECK(frame.stick_y == 0);
    InTest_Key(SDL_SCANCODE_W, false);
    InTest_Key(SDL_SCANCODE_W, true);
    (void)InTest_Frame();
    read_player(0, &frame);
    TEST_CHECK(frame.stick_y == 0);
    motech_console_set_open(console, false);
    InTest_Key(SDL_SCANCODE_W, false);
    (void)InTest_Frame();
}

/**
 * A key that goes down and up inside one polled frame still reaches the next pad read once, then reads released.
 */
static void same_frame_tap_reaches_the_pad(void)
{
    IN_PadFrame frame;
    InTest_Key(SDL_SCANCODE_ESCAPE, true);
    InTest_Key(SDL_SCANCODE_ESCAPE, false);
    (void)InTest_Frame();
    TEST_CHECK(!IN_ActionDown(0, IN_ACT_START));
    read_player(0, &frame);
    TEST_CHECK(((unsigned)frame.buttons & (unsigned)IN_PAD_START) != 0u);
    read_player(0, &frame);
    TEST_CHECK(((unsigned)frame.buttons & (unsigned)IN_PAD_START) == 0u);
    (void)InTest_Frame();
    read_player(0, &frame);
    TEST_CHECK(((unsigned)frame.buttons & (unsigned)IN_PAD_START) == 0u);
}

/**
 * A tap pressed on one render frame and released on the next survives many empty render frames before the tick reads.
 */
static void fast_tap_survives_render_frames(void)
{
    IN_PadFrame frame;
    InTest_Key(SDL_SCANCODE_ESCAPE, true);
    (void)InTest_Frame();
    InTest_Key(SDL_SCANCODE_ESCAPE, false);
    (void)InTest_Frame();
    for (int i = 0; i < 32; ++i)
        (void)InTest_Frame();
    read_player(0, &frame);
    TEST_CHECK(((unsigned)frame.buttons & (unsigned)IN_PAD_START) != 0u);
    read_player(0, &frame);
    TEST_CHECK(((unsigned)frame.buttons & (unsigned)IN_PAD_START) == 0u);
    (void)InTest_Frame();
    read_player(0, &frame);
    TEST_CHECK(((unsigned)frame.buttons & (unsigned)IN_PAD_START) == 0u);
}

/**
 * A held key reads down on every tick and a second tick of the same press adds nothing after release.
 */
static void held_key_does_not_stick(void)
{
    IN_PadFrame frame;
    InTest_Key(SDL_SCANCODE_ESCAPE, true);
    (void)InTest_Frame();
    read_player(0, &frame);
    TEST_CHECK(((unsigned)frame.buttons & (unsigned)IN_PAD_START) != 0u);
    (void)InTest_Frame();
    read_player(0, &frame);
    TEST_CHECK(((unsigned)frame.buttons & (unsigned)IN_PAD_START) != 0u);
    InTest_Key(SDL_SCANCODE_ESCAPE, false);
    (void)InTest_Frame();
    read_player(0, &frame);
    TEST_CHECK(((unsigned)frame.buttons & (unsigned)IN_PAD_START) == 0u);
}

/**
 * Opening the console drops the taps that no tick read, so console keys never reach the game.
 */
static void console_open_clears_pad_edges(void)
{
    IN_PadFrame frame;
    MoTechConsole *console = motech_engine_console(InTest_Engine());
    InTest_Key(SDL_SCANCODE_ESCAPE, true);
    InTest_Key(SDL_SCANCODE_ESCAPE, false);
    (void)InTest_Frame();
    motech_console_set_open(console, true);
    (void)InTest_Frame();
    read_player(0, &frame);
    TEST_CHECK(((unsigned)frame.buttons & (unsigned)IN_PAD_START) == 0u);
    motech_console_set_open(console, false);
    (void)InTest_Frame();
    read_player(0, &frame);
    TEST_CHECK(((unsigned)frame.buttons & (unsigned)IN_PAD_START) == 0u);
    /* An explicit clear drops a latched tap as well. */
    InTest_Key(SDL_SCANCODE_ESCAPE, true);
    InTest_Key(SDL_SCANCODE_ESCAPE, false);
    (void)InTest_Frame();
    IN_PadClearPending();
    read_player(0, &frame);
    TEST_CHECK(((unsigned)frame.buttons & (unsigned)IN_PAD_START) == 0u);
}

/**
 * Other buttons and every player keep a fast tap once, with no other bit and no stuck bit.
 */
static void every_player_and_button_keeps_a_fast_tap(void)
{
    static const struct {
        int scancode;
        int player;
        int target;
        unsigned bit;
        const char *name;
    } taps[] = {
        /* A is the weapon wheel key and never reaches the pad word, so the taps use the other buttons. */
        {SDL_SCANCODE_J, 0, IN_ACT_R, IN_PAD_R, "j"},
        {SDL_SCANCODE_K, 0, IN_ACT_B, IN_PAD_B, "k"},
        {SDL_SCANCODE_U, 0, IN_ACT_Z, IN_PAD_Z, "u"},
        {SDL_SCANCODE_I, 1, IN_ACT_CUP, IN_PAD_CUP, "i"},
        {SDL_SCANCODE_O, 2, IN_ACT_B, IN_PAD_B, "o"},
        {SDL_SCANCODE_P, 3, IN_ACT_START, IN_PAD_START, "p"},
    };
    for (size_t t = 0; t < sizeof taps / sizeof taps[0]; ++t)
        TEST_CHECK(IN_KeymapAssign(IN_Config(), taps[t].name, taps[t].player, taps[t].target) == MOTECH_OK);
    (void)InTest_Frame();
    for (size_t t = 0; t < sizeof taps / sizeof taps[0]; ++t) {
        IN_PadFrame frame;
        /* Same frame tap. */
        InTest_Key(taps[t].scancode, true);
        InTest_Key(taps[t].scancode, false);
        (void)InTest_Frame();
        for (int player = 0; player < IN_PLAYERS; ++player) {
            read_player(player, &frame);
            if (player == taps[t].player)
                TEST_CHECK((frame.buttons & taps[t].bit) != 0);
            else
                TEST_CHECK((frame.buttons & taps[t].bit) == 0);
        }
        read_player(taps[t].player, &frame);
        TEST_CHECK((frame.buttons & taps[t].bit) == 0);
        /* Tap split over two render frames with idle frames between. */
        InTest_Key(taps[t].scancode, true);
        (void)InTest_Frame();
        InTest_Key(taps[t].scancode, false);
        (void)InTest_Frame();
        for (int i = 0; i < 32; ++i)
            (void)InTest_Frame();
        read_player(taps[t].player, &frame);
        TEST_CHECK((frame.buttons & taps[t].bit) != 0);
        read_player(taps[t].player, &frame);
        TEST_CHECK((frame.buttons & taps[t].bit) == 0);
    }
}

/**
 * The scenario runner presses a pad through the map, and the cartridge records show the pad.
 */
static void script_pad_goes_through_the_map(void)
{
    IN_PadFrame frame;
    IN_ContPad pads[IN_PLAYERS];
    IN_ContStatus status[IN_PLAYERS];
    IN_PadStatusAll(status);
    TEST_CHECK(status[1].errno_ == IN_CONT_NO_CONTROLLER && status[1].type == 0);
    TEST_CHECK(IN_ScriptPad(1, (uint16_t)((unsigned)IN_PAD_START | (unsigned)IN_PAD_CUP), 40, -20) == MOTECH_OK);
    TEST_CHECK(InTest_Frame() >= 3);
    read_player(1, &frame);
    TEST_CHECK(frame.connected && ((unsigned)frame.buttons & (unsigned)IN_PAD_START) != 0u &&
               ((unsigned)frame.buttons & (unsigned)IN_PAD_CUP) != 0u);
    TEST_CHECK(frame.stick_x > 0 && frame.stick_y < 0);
    IN_PadReadAll(pads);
    TEST_CHECK(pads[1].errno_ == 0 && ((unsigned)pads[1].button & (unsigned)IN_PAD_START) != 0u &&
               pads[2].errno_ == IN_CONT_NO_CONTROLLER);
    IN_PadStatusAll(status);
    TEST_CHECK(status[1].type == IN_CONT_TYPE_STANDARD && (IN_PadPresence() & 2u) != 0);
    TEST_CHECK(IN_ScriptPad(1, 0, 0, 0) == MOTECH_OK);
    (void)InTest_Frame();
    read_player(1, &frame);
    TEST_CHECK(frame.buttons == 0 && frame.stick_x == 0 && frame.stick_y == 0);
    TEST_CHECK(IN_ScriptPad(IN_PLAYERS, 0, 0, 0) == MOTECH_ERR_INVALID && IN_ScriptPad(0, 0, 81, 0) == MOTECH_ERR_INVALID);
}

static IN_TypedKey typed_key;
static int typed_char, typed_count;
static bool typed_up;

/**
 * Stands in for the name page: takes every key while it is up.
 * @param key What the key types.
 * @param ch Its character.
 * @return True while the page is up.
 */
static bool take_typed(IN_TypedKey key, int ch)
{
    typed_key = key;
    typed_char = ch;
    typed_count += typed_up;
    return typed_up;
}

/**
 * Presses and lets go of a key that types a character.
 * @param scancode The key.
 * @param character What it types in the player's layout.
 */
static void type_key(int scancode, int character)
{
    SDL_Event event = {.key = {.type = SDL_EVENT_KEY_DOWN, .scancode = (SDL_Scancode)scancode, .key = (SDL_Keycode)character, .down = true}};
    IN_SdlEvent(&event);
    event.key.type = SDL_EVENT_KEY_UP;
    event.key.down = false;
    IN_SdlEvent(&event);
}

/**
 * While a text entry is up each key goes to it and to no bind. With no entry, or with the console over it, the binds have the
 * keys. TAB presses the options action of a console page, and the wheel counts a notch.
 */
static void typed_keys_reach_the_entry(void)
{
    IN_TypingSet(take_typed);
    typed_up = true;
    IN_ClearMenuInputs();
    type_key(SDL_SCANCODE_W, 'w');
    TEST_CHECK(typed_count == 1 && typed_key == IN_TYPED_CHAR && typed_char == 'w');
    type_key(SDL_SCANCODE_RETURN, SDLK_RETURN);
    TEST_CHECK(typed_count == 2 && typed_key == IN_TYPED_CONFIRM);
    type_key(SDL_SCANCODE_BACKSPACE, SDLK_BACKSPACE);
    TEST_CHECK(typed_count == 3 && typed_key == IN_TYPED_BACKSPACE);
    type_key(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE);
    TEST_CHECK(typed_count == 4 && typed_key == IN_TYPED_CANCEL);
    (void)InTest_Frame();
    TEST_CHECK(IN_ConsumeMenuEdges(0) == 0u);

    typed_up = false;
    type_key(SDL_SCANCODE_W, 'w');
    (void)InTest_Frame();
    TEST_CHECK(typed_count == 4 && IN_ConsumeMenuEdges(0) == (1u << (unsigned)IN_MENU_UP));
    type_key(SDL_SCANCODE_TAB, SDLK_TAB);
    (void)InTest_Frame();
    TEST_CHECK(IN_ConsumeMenuEdges(0) == (1u << (unsigned)IN_MENU_OPTIONS));

    typed_up = true;
    motech_console_set_open(motech_engine_console(InTest_Engine()), true);
    type_key(SDL_SCANCODE_W, 'w');
    TEST_CHECK(typed_count == 4);
    motech_console_set_open(motech_engine_console(InTest_Engine()), false);
    (void)InTest_Frame();
    IN_TypingSet(nullptr);
    IN_ClearMenuInputs();

    const SDL_Event wheel = {.wheel = {.type = SDL_EVENT_MOUSE_WHEEL, .y = -1.0f}};
    IN_SdlEvent(&wheel);
    (void)InTest_Frame();
    TEST_CHECK(IN_WheelNotches() == -1);
    (void)InTest_Frame();
    TEST_CHECK(IN_WheelNotches() == 0);
    IN_PadClearPending();
}

/**
 * Rumble refuses what it cannot do and says why.
 */
static void rumble_reports_its_refusals(void)
{
    TEST_CHECK(IN_Rumble(0, 0.5f, 10) == MOTECH_ERR_NOT_FOUND);
    TEST_CHECK(IN_Rumble(IN_PLAYERS, 0.5f, 10) == MOTECH_ERR_INVALID);
    TEST_CHECK(IN_Rumble(0, 1.5f, 10) == MOTECH_ERR_INVALID);
    TEST_CHECK(IN_Rumble(0, -0.5f, 10) == MOTECH_ERR_INVALID);
    TEST_CHECK(IN_Rumble(-1, 0.5f, 10) == MOTECH_ERR_INVALID);
    TEST_CHECK(IN_Rumble(0, NAN, 10) == MOTECH_ERR_INVALID && IN_Rumble(0, INFINITY, 10) == MOTECH_ERR_INVALID);
}

/**
 * Missing events, scancodes outside the table, a wheel that is not a number and bad pad reads change nothing.
 */
static void hostile_input_is_ignored(void)
{
    IN_PadFrame frame;
    (void)InTest_Frame();
    IN_SdlEvent(nullptr);
    static const int scancodes[] = {-1, SDL_SCANCODE_UNKNOWN, SDL_SCANCODE_COUNT, 100000};
    for (size_t i = 0; i < sizeof scancodes / sizeof scancodes[0]; ++i) {
        InTest_Key(scancodes[i], true);
        InTest_Key(scancodes[i], false);
    }
    static const float wheels[] = {NAN, INFINITY, -INFINITY};
    for (size_t i = 0; i < sizeof wheels / sizeof wheels[0]; ++i) {
        const SDL_Event wheel = {.wheel = {.type = SDL_EVENT_MOUSE_WHEEL, .y = wheels[i]}};
        IN_SdlEvent(&wheel);
    }
    TEST_CHECK(InTest_Frame() == 0 && IN_WheelNotches() == 0);
    TEST_CHECK(IN_SdlPush(nullptr) == MOTECH_ERR_INVALID);
    TEST_CHECK(IN_PadRead(-1, &frame) == MOTECH_ERR_INVALID && IN_PadRead(IN_PLAYERS, &frame) == MOTECH_ERR_INVALID);
    TEST_CHECK(IN_PadRead(0, nullptr) == MOTECH_ERR_INVALID);
    TEST_CHECK(IN_ScriptPad(-1, 0, 0, 0) == MOTECH_ERR_INVALID && IN_ScriptPad(0, 0, -81, 0) == MOTECH_ERR_INVALID);
    TEST_CHECK(IN_ScriptPad(0, 0, 0, 81) == MOTECH_ERR_INVALID && IN_ScriptPad(0, 0, 0, INT_MIN) == MOTECH_ERR_INVALID);
}

/**
 * Runs the plugin tests in order, since each step builds on the state of the map.
 * @return Zero when every check held.
 */
int main(void)
{
    builds_and_registers();
    keyboard_moves_the_player();
    modifier_keys_bind_and_drive();
    mouse_and_menu_follow_binds();
    right_button_is_secondary_fire();
    each_pad_has_its_own_menu();
    rebinding_follows_the_config();
    console_takes_the_keyboard();
    same_frame_tap_reaches_the_pad();
    fast_tap_survives_render_frames();
    held_key_does_not_stick();
    console_open_clears_pad_edges();
    every_player_and_button_keeps_a_fast_tap();
    script_pad_goes_through_the_map();
    typed_keys_reach_the_entry();
    rumble_reports_its_refusals();
    hostile_input_is_ignored();
    IN_Shutdown();
    InTest_Destroy();
    printf("input plugin passed\n");
    return 0;
}
