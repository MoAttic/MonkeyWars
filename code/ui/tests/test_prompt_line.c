/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The confirm cap of a menu is the keycap of the input Player 1 confirms with: the key the config binds on a keyboard,
 * the button the seat layout presses on a pad of any family, read again at every call so a rebind or a new pad shows at
 * once. */
#include "input/in_actions.h"
#include "input/in_keymap.h"
#include "input/in_life.h"
#include "input/in_plugin.h"
#include "input/in_sdl.h"
#include "input/in_seat.h"
#include "input/in_tune.h"
#include "input/tests/in_test_support.h"
#include "motech/engine.h"
#include "ui/button_icons.h"
#include "ui/prompt_line.h"
#include "ui/steel_caps.h"
#include "ui_test_pack.h"
#include <SDL3/SDL_events.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The line of one keycap: the image key between two marks. */
#define CAP(cap) MWUI_CAP_MARK "cap/" cap MWUI_CAP_MARK

static int g_checks;
static int g_failures;

static void check(int cond, const char *msg) {
    ++g_checks;
    if (!cond) {
        (void)fprintf(stderr, "FAIL: %s\n", msg);
        ++g_failures;
    }
}

/* Binds exactly one key to confirm, so the first key the config lists is the one the line must name. */
static void bind_only(const char *key) {
    motech_config_unbind_all(IN_Config());
    check(IN_KeymapAssignMenu(IN_Config(), key, IN_MENU_CONFIRM) == MOTECH_OK, "the key binds to confirm");
}

static void expect_line(const char *want, int want_status, const char *msg) {
    char line[PROMPT_LINE_BYTES];
    const int status = prompt_confirm_cap(line, sizeof line);
    check(status == want_status && !strcmp(line, want), msg);
    check(strchr(line, '\'') == nullptr, "no line quotes the name of an input");
    if (strcmp(line, want) != 0)
        (void)fprintf(stderr, "  got [%s] status %d, want [%s]\n", line, status, want);
}

static void test_keyboard_rebinds_live(void) {
    bind_only("enter");
    expect_line(CAP("=ENTER"), MOTECH_OK, "a keyboard bound to Enter shows the Enter keycap");
    bind_only("f5");
    expect_line(CAP("=F5"), MOTECH_OK, "a keyboard shows the key bound to confirm");
    bind_only("space");
    expect_line(CAP("=SPACE"), MOTECH_OK, "a rebind shows on the next read with no rebuild");
    bind_only("mouse2");
    expect_line(CAP("mouse_right"), MOTECH_OK, "a mouse button shows its own cap");
    motech_config_unbind_all(IN_Config());
    expect_line("", MOTECH_ERR_NOT_FOUND, "a keyboard with nothing on confirm shows no cap, not Enter");
}

static void test_pad_families_and_layouts(void) {
    bind_only("f5");
    static const InputFamily pads[] = {INPUT_FAMILY_XBOX, INPUT_FAMILY_PS4, INPUT_FAMILY_SWITCH, INPUT_FAMILY_LEGACY,
                                       INPUT_FAMILY_GENERIC};
    char seen[sizeof pads / sizeof pads[0]][PROMPT_LINE_BYTES];
    for (size_t i = 0; i < sizeof pads / sizeof pads[0]; ++i) {
        check(IN_SeatFamilySet(0, (MoTechPromptFamily)pads[i]) == MOTECH_OK, "Player 1 takes a pad family");
        SteelCap cap;
        char key[STEEL_CAP_KEY_MAX], want[PROMPT_LINE_BYTES];
        steel_cap_for_prompt(pads[i], button_icon_glyph_for_layout(pads[i], IN_SeatLayout(0), PROMPT_CONFIRM), &cap);
        check(steel_cap_key(&cap, key) == 0, "the confirm button of every family has a cap");
        check(snprintf(want, sizeof want, MWUI_CAP_MARK "%s" MWUI_CAP_MARK, key) < (int)sizeof want,
              "the line fits the room of a prompt line");
        expect_line(want, MOTECH_OK, "a pad shows the button its family and layout press for confirm");
        (void)prompt_confirm_cap(seen[i], sizeof seen[i]);
        check(strcmp(seen[i], CAP("=F5")) != 0, "a pad ignores the keyboard bind");
    }
    check(strcmp(seen[0], seen[1]) != 0, "an Xbox pad and a PlayStation pad show different buttons");
    check(IN_SeatFamilySet(0, MOTECH_PROMPT_NINTENDO) == MOTECH_OK &&
              motech_cvar_set(motech_engine_cvars(InTest_Engine()),
                              IN_TuneName(0, IN_TUNE_CONFIRM_BUTTON), "2") == MOTECH_OK,
          "Player 1 plays a Nintendo pad on the east layout");
    expect_line(CAP("switch_a"), MOTECH_OK, "a Nintendo pad on east confirms with A");
    check(motech_cvar_set(motech_engine_cvars(InTest_Engine()),
                          IN_TuneName(0, IN_TUNE_CONFIRM_BUTTON), "1") == MOTECH_OK, "the seat moves to the south layout");
    expect_line(CAP("switch_b"), MOTECH_OK, "the same pad on the south layout confirms with B");
    check(IN_SeatFamilySet(1, MOTECH_PROMPT_XBOX) == MOTECH_OK, "Player 2 plays another pad");
    expect_line(CAP("switch_b"), MOTECH_OK, "only Player 1 decides the line");
    IN_SeatUnbind(0);
    IN_SeatUnbind(1);
    expect_line(CAP("=F5"), MOTECH_OK, "unplugging the pad returns the line to the keyboard bind");
}

/* A pad is connected and Player 1 then touches the keyboard or the mouse: the line shows the confirm key, the pad prompt
 * returns when the pad is touched again. */
static void test_line_follows_the_last_device(void) {
    bind_only("f5");
    check(IN_SeatFamilySet(0, MOTECH_PROMPT_XBOX) == MOTECH_OK, "Player 1 has an Xbox pad");
    expect_line(CAP("xbox_a"), MOTECH_OK, "a connected pad shows its button before any key");
    InTest_Key(SDL_SCANCODE_DOWN, true);
    expect_line(CAP("=F5"), MOTECH_OK, "a key press brings the confirm key back over the pad button");
    IN_SeatInputPad(0);
    expect_line(CAP("xbox_a"), MOTECH_OK, "pad input brings the pad button back");
    SDL_Event motion = {0};
    motion.type = SDL_EVENT_MOUSE_MOTION;
    motion.motion.xrel = 2.0f;
    IN_SdlEvent(&motion);
    expect_line(CAP("=F5"), MOTECH_OK, "mouse motion brings the confirm key back over the pad button");
    IN_SeatUnbind(0);
}

/* The strap of a console names the input that presses it: the bound key on a keyboard, the button on a pad. */
static void test_strap_names_the_options_input(void) {
    char line[PROMPT_LINE_BYTES];
    IN_SeatUnbind(0);
    InTest_Key(SDL_SCANCODE_DOWN, true);
    motech_config_unbind_all(IN_Config());
    check(prompt_strap("OPTIONS", line, sizeof line) == MOTECH_OK && !strcmp(line, "OPTIONS"),
          "a strap with no key bound keeps its words alone");
    check(IN_KeymapAssignMenu(IN_Config(), "f5", IN_MENU_OPTIONS) == MOTECH_OK &&
              prompt_strap("OPTIONS", line, sizeof line) == MOTECH_OK &&
              !strcmp(line, "OPTIONS " MWUI_CAP_MARK "cap/=F5" MWUI_CAP_MARK),
          "the strap shows the key bound to the options input");
    check(IN_SeatFamilySet(0, MOTECH_PROMPT_XBOX) == MOTECH_OK && prompt_strap("OPTIONS", line, sizeof line) == MOTECH_OK &&
              !strcmp(line, "OPTIONS"),
          "a pad with no button bound to the options input keeps the words alone");
    char upper[PROMPT_LINE_BYTES], lower[PROMPT_LINE_BYTES];
    check(IN_KeymapAssignMenu(IN_Config(), "pad3", IN_MENU_OPTIONS) == MOTECH_OK &&
              prompt_strap("OPTIONS", upper, sizeof upper) == MOTECH_OK && strstr(upper, "cap/xbox_") != nullptr,
          "a pad shows its own button");
    motech_config_unbind_all(IN_Config());
    check(IN_KeymapAssignMenu(IN_Config(), "pad2", IN_MENU_OPTIONS) == MOTECH_OK &&
              prompt_strap("OPTIONS", lower, sizeof lower) == MOTECH_OK && strstr(lower, "cap/xbox_") != nullptr &&
              strcmp(upper, lower) != 0,
          "the pad cap follows the button the options input is bound to");
    IN_SeatUnbind(0);
    char tiny[4];
    check(prompt_strap("OPTIONS", tiny, sizeof tiny) == MOTECH_ERR_INVALID && prompt_strap(nullptr, line, sizeof line) < 0,
          "a buffer too short and missing words are refused");
}

/* The keycap of the confirm input alone follows the device, and an unbound keyboard has none. */
static void test_confirm_cap(void) {
    char cap[PROMPT_LINE_BYTES];
    IN_SeatUnbind(0);
    InTest_Key(SDL_SCANCODE_DOWN, true);
    motech_config_unbind_all(IN_Config());
    check(prompt_confirm_cap(cap, sizeof cap) == MOTECH_ERR_NOT_FOUND && cap[0] == '\0', "an unbound confirm has no cap");
    bind_only("f5");
    check(prompt_confirm_cap(cap, sizeof cap) == MOTECH_OK && !strcmp(cap, MWUI_CAP_MARK "cap/=F5" MWUI_CAP_MARK),
          "the keyboard shows its confirm key alone");
    check(IN_SeatFamilySet(0, MOTECH_PROMPT_XBOX) == MOTECH_OK && prompt_confirm_cap(cap, sizeof cap) == MOTECH_OK &&
              !strcmp(cap, MWUI_CAP_MARK "cap/xbox_a" MWUI_CAP_MARK),
          "a pad shows its confirm button alone");
    IN_SeatUnbind(0);
    char tiny[4];
    check(prompt_confirm_cap(tiny, sizeof tiny) == MOTECH_ERR_INVALID && tiny[0] == '\0' &&
              prompt_confirm_cap(nullptr, sizeof cap) == MOTECH_ERR_INVALID && prompt_confirm_cap(cap, 0) == MOTECH_ERR_INVALID,
          "a buffer too short or missing is refused");
}

/* The two lines that say how to turn: the stick for a pad, the keys bound to left and right for the keyboard. */
static void test_turn_lines_match_the_family(void) {
    char first[PROMPT_LINE_BYTES], second[PROMPT_LINE_BYTES];
    IN_SeatUnbind(0);
    InTest_Key(SDL_SCANCODE_DOWN, true);
    motech_config_unbind_all(IN_Config());
    check(IN_KeymapAssignMenu(IN_Config(), "a", IN_MENU_LEFT) == MOTECH_OK &&
              IN_KeymapAssignMenu(IN_Config(), "d", IN_MENU_RIGHT) == MOTECH_OK &&
              prompt_turn(0, first, sizeof first) == MOTECH_OK && prompt_turn(1, second, sizeof second) == MOTECH_OK &&
              !strcmp(first, "PRESS " MWUI_CAP_MARK "cap/=A" MWUI_CAP_MARK) &&
              !strcmp(second, "OR " MWUI_CAP_MARK "cap/=D" MWUI_CAP_MARK),
          "the keyboard reads its own keys and no stick");
    check(IN_SeatFamilySet(0, MOTECH_PROMPT_XBOX) == MOTECH_OK && prompt_turn(0, first, sizeof first) == MOTECH_OK &&
              prompt_turn(1, second, sizeof second) == MOTECH_OK && !strcmp(first, "PRESS LEFT") && !strcmp(second, "OR RIGHT"),
          "a modern pad with no button bound names the directions and no stick");
    check(IN_KeymapAssignMenu(IN_Config(), "pad12", IN_MENU_LEFT) == MOTECH_OK &&
              IN_KeymapAssignMenu(IN_Config(), "pad13", IN_MENU_RIGHT) == MOTECH_OK &&
              prompt_turn(0, first, sizeof first) == MOTECH_OK && prompt_turn(1, second, sizeof second) == MOTECH_OK &&
              !strcmp(first, "PRESS " MWUI_CAP_MARK "cap/pad_dpad_left" MWUI_CAP_MARK) &&
              !strcmp(second, "OR " MWUI_CAP_MARK "cap/pad_dpad_right" MWUI_CAP_MARK),
          "a modern pad reads the buttons that turn");
    check(IN_SeatFamilySet(0, MOTECH_PROMPT_CLASSIC) == MOTECH_OK && prompt_turn(0, first, sizeof first) == MOTECH_OK &&
              prompt_turn(1, second, sizeof second) == MOTECH_OK && !strcmp(first, "MOVE STICK") && !strcmp(second, "< OR >"),
          "the cartridge's own pad reads the stick");
    IN_SeatUnbind(0);
    char tiny[2];
    check(prompt_turn(0, tiny, sizeof tiny) == MOTECH_ERR_INVALID && tiny[0] == '\0' &&
              prompt_turn(0, nullptr, sizeof first) == MOTECH_ERR_INVALID && prompt_turn(1, first, 0) == MOTECH_ERR_INVALID,
          "a buffer too short or missing is refused");
}

static void test_refusals(void) {
    char strap[8] = "x";
    check(prompt_strap("OPTIONS AND MORE", strap, sizeof strap) == MOTECH_ERR_INVALID && strap[0] == '\0',
          "a strap that does not fit is emptied");
    /* A capacity past INT_MAX is room enough, not a negative one. */
    static char room[PROMPT_LINE_BYTES];
    char *volatile out = room;
    volatile size_t huge = (size_t)INT_MAX + 1u;
    bind_only("f5");
    check(prompt_confirm_cap(out, huge) == MOTECH_OK && !strcmp(room, CAP("=F5")),
          "a huge capacity holds the line");
}

int main(void) {
    ui_test_pack_load();
    check(InTest_Engine() != nullptr, "the test engine builds");
    const MoTechPluginInfo info = IN_Plugin();
    check(motech_engine_register_plugin(InTest_Engine(), &info) == MOTECH_OK, "the input plugin registers");
    test_keyboard_rebinds_live();
    test_pad_families_and_layouts();
    test_line_follows_the_last_device();
    test_strap_names_the_options_input();
    test_confirm_cap();
    test_turn_lines_match_the_family();
    test_refusals();
    IN_Shutdown();
    InTest_Destroy();
    printf("prompt_line: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures ? 1 : 0;
}
