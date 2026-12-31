/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Keys and odd labels are drawn from the slices and the font while the game runs, and the pack stores the pictures of
 * pads and the mouse alone. */
#include "ui/steel_caps.h"
#include "ui_test_pack.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_checks, g_failures;

/** Counts a check and goes on, so one run shows every key that is wrong. */
static void check(bool cond, const char *what)
{
    ++g_checks;
    if (!cond) {
        ++g_failures;
        (void)fprintf(stderr, "FAIL: %s\n", what);
    }
}

/** The names the pack holds: 11 of the mouse, 20 of the classic pad, 36 of modern pads and 17 of sticks and the D pad. */
static const char *const k_names[] = {
    "mouse_left",         "mouse_right",       "mouse_middle",      "mouse_wheel_up",      "mouse_wheel_down",
    "mouse_look_up",      "mouse_look_down",   "mouse_look_left",   "mouse_look_right",    "mouse_4",
    "mouse_5",            "legacy_a",          "legacy_b",          "legacy_z",            "legacy_start",
    "legacy_c_up",        "legacy_c_down",     "legacy_c_left",     "legacy_c_right",      "legacy_l",
    "legacy_r",           "legacy_stick",      "legacy_stick_up",   "legacy_stick_down",   "legacy_stick_left",
    "legacy_stick_right", "legacy_dpad",       "legacy_dpad_up",    "legacy_dpad_down",    "legacy_dpad_left",
    "legacy_dpad_right",  "xbox_a",            "xbox_b",            "xbox_x",              "xbox_y",
    "xbox_lb",            "xbox_rb",           "xbox_lt",           "xbox_rt",             "xbox_view",
    "xbox_menu",          "xbox_guide",        "xbox_share",        "ps_cross",            "ps_circle",
    "ps_square",          "ps_triangle",       "ps_l1",             "ps_r1",               "ps_l2",
    "ps_r2",              "ps_create",         "ps_options",        "ps_touchpad",         "ps_home",
    "switch_a",           "switch_b",          "switch_x",          "switch_y",            "switch_l",
    "switch_r",           "switch_zl",         "switch_zr",         "switch_plus",         "switch_minus",
    "switch_home",        "switch_capture",    "pad_stick_l",       "pad_stick_l_click",   "pad_stick_l_up",
    "pad_stick_l_down",   "pad_stick_l_left",  "pad_stick_l_right", "pad_stick_r",         "pad_stick_r_click",
    "pad_stick_r_up",     "pad_stick_r_down",  "pad_stick_r_left",  "pad_stick_r_right",   "pad_dpad",
    "pad_dpad_up",        "pad_dpad_down",     "pad_dpad_left",     "pad_dpad_right",
};
enum { NAMES = sizeof k_names / sizeof k_names[0] };

/** The pack holds these names and no other, so no key has a stored picture. */
static void pack_holds_pads_and_mouse_alone(void)
{
    static_assert(NAMES == 84, "75 stored pictures, 4 drawn and 5 that share the D pad");
    const SteelPack *pack = SteelPack_Current();
    for (int i = 0; i < NAMES; ++i)
        check(steel_icon_exists(k_names[i]), k_names[i]);
    for (int i = 0; i < pack->icon_count; ++i)
        check(strncmp(pack->icons[i].name, "kb_", 3) != 0, pack->icons[i].name);
    check(pack->icon_count == NAMES, "the pack holds no other name");
}

/** What a scancode or a key name shows. */
typedef struct KeyWord {
    int scancode;
    const char *name, *word;
} KeyWord;

static const KeyWord k_words[] = {
    {4, "a", "A"},           {29, "z", "Z"},           {30, "1", "1"},           {39, "0", "0"},
    {40, "enter", "ENTER"},  {41, "escape", "ESC"},    {42, "backspace", "BKSP"}, {43, "tab", "TAB"},
    {44, "space", "SPACE"},  {45, "-", "-"},           {46, "=", "="},           {47, "[", "["},
    {48, "]", "]"},          {49, "\\", "\\"},         {51, "semicolon", ";"},   {52, "quote", "'"},
    {53, "`", "`"},          {54, ",", ","},           {55, ".", "."},           {56, "/", "/"},
    {57, "capslock", "CAPS"}, {58, "f1", "F1"},        {69, "f12", "F12"},       {104, "f13", "F13"},
    {115, "f24", "F24"},     {70, "printscreen", "PRINT"}, {71, "scrolllock", "SCROLL"}, {72, "pause", "PAUSE"},
    {73, "insert", "INS"},   {74, "home", "HOME"},     {75, "pageup", "PGUP"},   {76, "delete", "DEL"},
    {77, "end", "END"},      {78, "pagedown", "PGDN"}, {79, "right", "\u2192"},  {80, "left", "\u2190"},
    {81, "down", "\u2193"},  {82, "up", "\u2191"},     {83, "numlock", "NUM LOCK"}, {84, "kp_divide", "NUM /"},
    {85, "kp_multiply", "NUM *"}, {86, "kp_minus", "NUM -"}, {87, "kp_plus", "NUM +"}, {88, "kp_enter", "NUM ENTER"},
    {89, "kp_1", "NUM 1"},     {98, "kp_0", "NUM 0"},      {99, "kp_period", "NUM ."}, {103, "kp_equals", "NUM ="},
    {101, "menu", "MENU"},   {224, "lctrl", "LCTRL"},  {225, "lshift", "LSHIFT"}, {226, "lalt", "LALT"},
    {227, "super", "WIN"},   {228, "rctrl", "RCTRL"},  {229, "rshift", "RSHIFT"}, {230, "ralt", "RALT"},
};

/** Every key shows its whole word on a drawn cap, by its scancode and by the name the config binds. */
static void keys_show_their_word(void)
{
    for (size_t i = 0; i < sizeof k_words / sizeof k_words[0]; ++i) {
        SteelCap by_code, by_name;
        check(steel_cap_for_key(k_words[i].scancode, &by_code) == 0 && !by_code.icon[0], k_words[i].name);
        check(!strcmp(by_code.code, k_words[i].word), k_words[i].word);
        check(steel_cap_for_key_name(k_words[i].name, &by_name) == 0 && !by_name.icon[0], k_words[i].name);
        check(!strcmp(by_name.code, k_words[i].word), k_words[i].name);
    }
    for (int code = 4; code < 256; ++code) {
        SteelCap cap;
        check(steel_cap_for_key(code, &cap) == 0 && !cap.icon[0] && cap.code[0], "no key has a stored picture");
    }
}

/** A key of one character is a square, and a longer word makes a wider key. */
static void keys_grow_with_their_word(void)
{
    static const char *const names[] = {"i", "f12", "tab", "enter", "lshift", "kp_enter"};
    int before = 0;
    for (size_t i = 0; i < sizeof names / sizeof names[0]; ++i) {
        SteelCap cap;
        int w = 0, h = 0;
        (void)steel_cap_for_key_name(names[i], &cap);
        steel_cap_size(&cap, &w, &h);
        check(h == STEEL_CAP_H && w > before && w <= STEEL_CAP_MAX_W, names[i]);
        check(i > 0 || w == h, "a one letter key is a square");
        before = w;
    }
}

/** The classic stick shows its way, the classic D pad has names of its own, and the Xbox pad has its Share button. */
static void classic_and_share_names(void)
{
    static const struct {
        int axis, dir;
        const char *icon;
    } ways[] = {{0, -1, "legacy_stick_left"}, {0, 1, "legacy_stick_right"}, {1, -1, "legacy_stick_up"}, {1, 1, "legacy_stick_down"}};
    static const char *const pad[] = {"legacy_dpad_up", "legacy_dpad_down", "legacy_dpad_left", "legacy_dpad_right"};
    SteelCap cap;
    for (int i = 0; i < 4; ++i) {
        check(steel_cap_for_pad_axis(INPUT_FAMILY_LEGACY, ways[i].axis, ways[i].dir, &cap) == 1 &&
                       !strcmp(cap.icon, ways[i].icon),
                   ways[i].icon);
        check(steel_cap_for_pad_button(INPUT_FAMILY_LEGACY, 11 + i, &cap) == 1 && !strcmp(cap.icon, pad[i]), pad[i]);
    }
    check(steel_cap_for_pad_button(INPUT_FAMILY_XBOX, 15, &cap) == 1 && !strcmp(cap.icon, "xbox_share"),
               "the button right of the middle is Share");
    check(steel_cap_for_binding("pad15", &cap) == 1 && !strcmp(cap.icon, "xbox_share"), "and so is its bind");
}

int main(void)
{
    ui_test_pack_load();
    pack_holds_pads_and_mouse_alone();
    keys_show_their_word();
    keys_grow_with_their_word();
    classic_and_share_names();
    printf("dynamic_caps: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
