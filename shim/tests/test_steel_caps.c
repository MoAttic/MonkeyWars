/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "ui/n64c_steel_caps.h"
#include <stdio.h>
#include <string.h>

static int g_checks, g_failures;

static void check(int cond, const char *msg) {
    ++g_checks;
    if (!cond) {
        fprintf(stderr, "FAIL: %s\n", msg);
        ++g_failures;
    }
}

static int is_icon(const N64cSteelCap *c, const char *name) { return !strcmp(c->icon, name); }

static void test_every_keyboard_key(void) {
    N64cSteelCap c;
    /* every pack icon a bind can name resolves, each scancode of the standard 105 key board and keypad too */
    for (int sc = 4; sc <= 231; ++sc) {
        const int r = n64c_steel_cap_for_key(sc, &c);
        check(r == 0 || r == 1, "key lookup gives an icon or a blank cap");
        if (r == 1)
            check(n64c_steel_icon_exists(c.icon), "key icon is in the pack");
        else
            check(c.icon[0] == 0 && c.code[0] && strlen(c.code) <= N64C_STEEL_CODE_MAX, "blank key has a code");
    }
    static const struct { int sc; const char *icon; } named[] = {
        {4, "kb_a"}, {29, "kb_z"}, {30, "kb_1"}, {39, "kb_0"}, {40, "kb_enter"}, {41, "kb_escape"},
        {42, "kb_backspace"}, {43, "kb_tab"}, {44, "kb_space"}, {45, "kb_minus"}, {53, "kb_grave"},
        {58, "kb_f1"}, {69, "kb_f12"}, {104, "kb_f13"}, {115, "kb_f24"}, {70, "kb_printscreen"},
        {79, "kb_right"}, {80, "kb_left"}, {81, "kb_down"}, {82, "kb_up"}, {89, "kb_kp_1"}, {98, "kb_kp_0"},
        {99, "kb_kp_period"}, {103, "kb_kp_equals"}, {224, "kb_lctrl"}, {225, "kb_lshift"}, {229, "kb_rshift"},
        {230, "kb_ralt"}, {227, "kb_super"}, {101, "kb_menu"}, {57, "kb_capslock"}, {83, "kb_numlock"},
    };
    for (size_t i = 0; i < sizeof named / sizeof *named; ++i) {
        check(n64c_steel_cap_for_key(named[i].sc, &c) == 1 && is_icon(&c, named[i].icon), named[i].icon);
    }
    /* letters, digits, F keys and keypad digits all land on an icon */
    int icons = 0;
    for (int sc = 4; sc <= 29; ++sc) icons += n64c_steel_cap_for_key(sc, &c) == 1;
    for (int sc = 30; sc <= 39; ++sc) icons += n64c_steel_cap_for_key(sc, &c) == 1;
    for (int sc = 58; sc <= 69; ++sc) icons += n64c_steel_cap_for_key(sc, &c) == 1;
    for (int sc = 89; sc <= 98; ++sc) icons += n64c_steel_cap_for_key(sc, &c) == 1;
    check(icons == 26 + 10 + 12 + 10, "letters, digits, F1 to F12 and keypad digits all have icons");
}

static void test_mouse(void) {
    N64cSteelCap c;
    check(n64c_steel_cap_for_mouse_button(1, &c) == 1 && is_icon(&c, "mouse_left"), "left mouse");
    check(n64c_steel_cap_for_mouse_button(2, &c) == 1 && is_icon(&c, "mouse_middle"), "middle mouse");
    check(n64c_steel_cap_for_mouse_button(3, &c) == 1 && is_icon(&c, "mouse_right"), "right mouse");
    check(n64c_steel_cap_for_mouse_button(4, &c) == 1 && is_icon(&c, "mouse_4"), "mouse 4");
    check(n64c_steel_cap_for_mouse_button(5, &c) == 1 && is_icon(&c, "mouse_5"), "mouse 5");
    check(n64c_steel_cap_for_mouse_button(N64C_MOUSE_WHEEL_UP, &c) == 1 && is_icon(&c, "mouse_wheel_up"), "wheel up");
    check(n64c_steel_cap_for_mouse_button(N64C_MOUSE_WHEEL_DOWN, &c) == 1 && is_icon(&c, "mouse_wheel_down"),
          "wheel down");
    N64cBind look = {N64C_BIND_MOUSE_LOOK, 1, 0};
    check(n64c_steel_cap_for_bind(N64C_INPUT_FAMILY_KBM, &look, &c) == 1 && is_icon(&c, "mouse_look_right"),
          "mouse look right");
    look.code = 1;
    look.dir = -1;
    check(n64c_steel_cap_for_bind(N64C_INPUT_FAMILY_KBM, &look, &c) == 1 && is_icon(&c, "mouse_look_up"),
          "mouse look up");
    check(n64c_steel_cap_for_mouse_button(9, &c) == 0 && !strcmp(c.code, "M9"), "mouse 9 is a blank cap");
}

static void test_pad_families(void) {
    static const struct { N64cInputFamily f; int button; const char *icon; } buttons[] = {
        {N64C_INPUT_FAMILY_XBOX, 0, "xbox_a"}, {N64C_INPUT_FAMILY_XBOX, 1, "xbox_b"},
        {N64C_INPUT_FAMILY_XBOX, 2, "xbox_x"}, {N64C_INPUT_FAMILY_XBOX, 3, "xbox_y"},
        {N64C_INPUT_FAMILY_XBOX, 4, "xbox_view"}, {N64C_INPUT_FAMILY_XBOX, 6, "xbox_menu"},
        {N64C_INPUT_FAMILY_XBOX, 9, "xbox_lb"}, {N64C_INPUT_FAMILY_XBOX, 10, "xbox_rb"},
        {N64C_INPUT_FAMILY_XBOX, 7, "pad_stick_l_click"}, {N64C_INPUT_FAMILY_XBOX, 11, "pad_dpad_up"},
        {N64C_INPUT_FAMILY_SWITCH, 0, "switch_b"}, {N64C_INPUT_FAMILY_SWITCH, 1, "switch_a"},
        {N64C_INPUT_FAMILY_SWITCH, 2, "switch_y"}, {N64C_INPUT_FAMILY_SWITCH, 3, "switch_x"},
        {N64C_INPUT_FAMILY_SWITCH, 4, "switch_minus"}, {N64C_INPUT_FAMILY_SWITCH, 6, "switch_plus"},
        {N64C_INPUT_FAMILY_SWITCH, 9, "switch_l"}, {N64C_INPUT_FAMILY_SWITCH, 10, "switch_r"},
        {N64C_INPUT_FAMILY_SWITCH, 15, "switch_capture"}, {N64C_INPUT_FAMILY_SWITCH, 14, "pad_dpad_right"},
        {N64C_INPUT_FAMILY_PS4, 0, "ps_cross"}, {N64C_INPUT_FAMILY_PS4, 1, "ps_circle"},
        {N64C_INPUT_FAMILY_PS4, 2, "ps_square"}, {N64C_INPUT_FAMILY_PS4, 3, "ps_triangle"},
        {N64C_INPUT_FAMILY_PS4, 4, "ps_create"}, {N64C_INPUT_FAMILY_PS4, 6, "ps_options"},
        {N64C_INPUT_FAMILY_PS4, 9, "ps_l1"}, {N64C_INPUT_FAMILY_PS4, 10, "ps_r1"},
        {N64C_INPUT_FAMILY_PS4, 20, "ps_touchpad"}, {N64C_INPUT_FAMILY_PS4, 13, "pad_dpad_left"},
        {N64C_INPUT_FAMILY_N64, 0, "n64_a"}, {N64C_INPUT_FAMILY_N64, 1, "n64_b"},
        {N64C_INPUT_FAMILY_N64, 6, "n64_start"}, {N64C_INPUT_FAMILY_N64, 9, "n64_l"},
        {N64C_INPUT_FAMILY_N64, 10, "n64_r"}, {N64C_INPUT_FAMILY_N64, 3, "n64_c_up"},
        {N64C_INPUT_FAMILY_N64, 12, "pad_dpad_down"},
    };
    N64cSteelCap c;
    for (size_t i = 0; i < sizeof buttons / sizeof *buttons; ++i) {
        const int r = n64c_steel_cap_for_pad_button(buttons[i].f, buttons[i].button, &c);
        check(r == 1 && is_icon(&c, buttons[i].icon), buttons[i].icon);
    }
    /* triggers per family, sticks and the N64 C buttons from the right stick */
    check(n64c_steel_cap_for_pad_axis(N64C_INPUT_FAMILY_XBOX, 4, 1, &c) == 1 && is_icon(&c, "xbox_lt"), "xbox lt");
    check(n64c_steel_cap_for_pad_axis(N64C_INPUT_FAMILY_XBOX, 5, 1, &c) == 1 && is_icon(&c, "xbox_rt"), "xbox rt");
    check(n64c_steel_cap_for_pad_axis(N64C_INPUT_FAMILY_PS4, 4, 1, &c) == 1 && is_icon(&c, "ps_l2"), "ps l2");
    check(n64c_steel_cap_for_pad_axis(N64C_INPUT_FAMILY_SWITCH, 5, 1, &c) == 1 && is_icon(&c, "switch_zr"), "zr");
    check(n64c_steel_cap_for_pad_axis(N64C_INPUT_FAMILY_N64, 4, 1, &c) == 1 && is_icon(&c, "n64_z"), "n64 z");
    check(n64c_steel_cap_for_pad_axis(N64C_INPUT_FAMILY_XBOX, 0, -1, &c) == 1 && is_icon(&c, "pad_stick_l_left"),
          "left stick left");
    check(n64c_steel_cap_for_pad_axis(N64C_INPUT_FAMILY_PS4, 3, 1, &c) == 1 && is_icon(&c, "pad_stick_r_down"),
          "right stick down");
    check(n64c_steel_cap_for_pad_axis(N64C_INPUT_FAMILY_N64, 3, -1, &c) == 1 && is_icon(&c, "n64_c_up"), "c up");
    check(n64c_steel_cap_for_pad_axis(N64C_INPUT_FAMILY_N64, 0, 1, &c) == 1 && is_icon(&c, "n64_stick"), "n64 stick");
    /* a pad shown on a keyboard player reads as Xbox */
    check(n64c_steel_cap_for_pad_button(N64C_INPUT_FAMILY_KBM, 0, &c) == 1 && is_icon(&c, "xbox_a"), "kbm pad is xbox");
    /* the four families draw four different icons for the same button */
    N64cSteelCap x, s, p, n;
    n64c_steel_cap_for_pad_button(N64C_INPUT_FAMILY_XBOX, 1, &x);
    n64c_steel_cap_for_pad_button(N64C_INPUT_FAMILY_SWITCH, 1, &s);
    n64c_steel_cap_for_pad_button(N64C_INPUT_FAMILY_PS4, 1, &p);
    n64c_steel_cap_for_pad_button(N64C_INPUT_FAMILY_N64, 1, &n);
    check(strcmp(x.icon, s.icon) && strcmp(x.icon, p.icon) && strcmp(x.icon, n.icon) && strcmp(s.icon, p.icon) &&
              strcmp(s.icon, n.icon) && strcmp(p.icon, n.icon),
          "four pad families, four icons");
}

static void test_prompts_resolve_to_pack(void) {
    N64cSteelCap c;
    for (int f = 0; f < N64C_INPUT_FAMILY_COUNT; ++f)
        for (int g = 0; g < N64C_PROMPT_COUNT; ++g) {
            n64c_steel_cap_for_prompt((N64cInputFamily)f, (N64cPromptGlyph)g, &c);
            check(c.icon[0] && n64c_steel_icon_exists(c.icon), "every prompt is a pack icon");
        }
}

static void test_blank_cap_truncation(void) {
    N64cSteelCap c;
    n64c_steel_cap_blank("ABCDEFGH", &c);
    check(!c.icon[0] && !strcmp(c.code, "ABCDE"), "8 characters cut to 5");
    n64c_steel_cap_blank("abc", &c);
    check(!strcmp(c.code, "ABC"), "short code kept, in capitals");
    n64c_steel_cap_blank("12345", &c);
    check(!strcmp(c.code, "12345"), "exactly 5 kept");
    n64c_steel_cap_blank("A~C@E!G", &c);
    check(!strcmp(c.code, "A?C?E"), "a character the font lacks becomes ?");
    n64c_steel_cap_blank("", &c);
    check(!strcmp(c.code, "?"), "empty text still draws a cap");
    n64c_steel_cap_blank(NULL, &c);
    check(!strcmp(c.code, "?"), "null text still draws a cap");

    /* an unrecognized bound code draws as a blank cap of at most 5 characters */
    N64cBind key = {N64C_BIND_KEY, 0, 30000};
    check(n64c_steel_cap_for_bind(N64C_INPUT_FAMILY_KBM, &key, &c) == 0 && !c.icon[0] &&
              !strcmp(c.code, "K3000"),
          "unknown key code cut to 5");
    N64cBind pad = {N64C_BIND_PAD_BUTTON, 0, 25};
    check(n64c_steel_cap_for_bind(N64C_INPUT_FAMILY_XBOX, &pad, &c) == 0 && !strcmp(c.code, "B25"),
          "unknown pad button");
    N64cBind axis = {N64C_BIND_PAD_AXIS, 1, 12345};
    check(n64c_steel_cap_for_bind(N64C_INPUT_FAMILY_XBOX, &axis, &c) == 0 && !strcmp(c.code, "A1234"),
          "unknown axis code cut to 5");
    N64cBind none = {N64C_BIND_NONE, 0, 0};
    check(n64c_steel_cap_for_bind(N64C_INPUT_FAMILY_XBOX, &none, &c) == -1, "nothing bound draws no cap");

    /* the blank cap is drawn: width is text plus 8, left, middle and right slices, clear outside the rim */
    n64c_steel_cap_blank("AB", &c);
    int w, h;
    n64c_steel_cap_size(&c, &w, &h);
    check(h == N64C_STEEL_CAP_H && w == 3 + 1 + 3 + 8, "blank cap width is text width plus 8");
    uint8_t px[N64C_STEEL_CAP_MAX_W * N64C_STEEL_CAP_H * 4];
    memset(px, 0, sizeof px);
    n64c_steel_cap_render(&c, px, w, 1);
    int opaque = 0, ink = 0;
    for (int i = 0; i < w * h; ++i) {
        opaque += px[i * 4 + 3] == 255;
        ink += px[i * 4] == n64c_steel_pack.ink[0] && px[i * 4 + 1] == n64c_steel_pack.ink[1] &&
               px[i * 4 + 2] == n64c_steel_pack.ink[2];
    }
    check(opaque > w * h / 2, "blank cap body is opaque steel");
    check(ink > 4, "blank cap letters are drawn in the ink tone");
    /* five wide letters make the widest cap, the widest a cap gets */
    n64c_steel_cap_blank("WMWMW", &c);
    n64c_steel_cap_size(&c, &w, &h);
    check(w <= N64C_STEEL_CAP_MAX_W, "widest blank cap fits the widest cap size");
}

static int render_opaque(const N64cSteelCap *c, uint8_t *px, int *w) {
    int h, n = 0;
    n64c_steel_cap_size(c, w, &h);
    memset(px, 0, (size_t)N64C_STEEL_CAP_MAX_W * N64C_STEEL_CAP_H * 4);
    n64c_steel_cap_render(c, px, *w, 1);
    for (int i = 0; i < *w * h; ++i)
        n += px[i * 4 + 3] != 0;
    return n;
}

/* Gap 3: an input code outside the atlas draws a real blank cap of at most 5 characters, never an empty box. */
static void test_unknown_code_draws_pixels(void) {
    static const N64cBind unknown[] = {
        {N64C_BIND_KEY, 0, 30000},         {N64C_BIND_KEY, 0, 3},        {N64C_BIND_PAD_BUTTON, 0, 77},
        {N64C_BIND_PAD_AXIS, 1, 9},        {N64C_BIND_MOUSE_BUTTON, 0, 9}, {N64C_BIND_MOUSE_BUTTON, 0, 12345},
    };
    uint8_t a[N64C_STEEL_CAP_MAX_W * N64C_STEEL_CAP_H * 4], b[sizeof a];
    uint8_t empty[sizeof a] = {0};
    for (size_t i = 0; i < sizeof unknown / sizeof *unknown; ++i) {
        N64cSteelCap c;
        int w;
        check(n64c_steel_cap_for_bind(N64C_INPUT_FAMILY_XBOX, &unknown[i], &c) == 0, "unknown input is not an icon");
        check(!c.icon[0] && c.code[0] && strlen(c.code) <= 5, "unknown input has a code of 1 to 5 characters");
        const int opaque = render_opaque(&c, a, &w);
        check(opaque > w * N64C_STEEL_CAP_H / 2, "unknown input cap has an opaque steel body");
        check(memcmp(a, empty, (size_t)w * N64C_STEEL_CAP_H * 4) != 0, "unknown input pixels differ from empty");
    }
    /* two different unknown codes draw two different pictures, and a lettered one differs from a blank code */
    N64cSteelCap k1, k2, q;
    int w1, w2;
    const N64cBind b1 = {N64C_BIND_KEY, 0, 30000}, b2 = {N64C_BIND_KEY, 0, 29999};
    n64c_steel_cap_for_bind(N64C_INPUT_FAMILY_KBM, &b1, &k1);
    n64c_steel_cap_for_bind(N64C_INPUT_FAMILY_KBM, &b2, &k2);
    render_opaque(&k1, a, &w1);
    render_opaque(&k2, b, &w2);
    check(w1 != w2 || memcmp(a, b, (size_t)w1 * N64C_STEEL_CAP_H * 4) != 0, "two unknown codes draw different pixels");
    n64c_steel_cap_blank("", &q);
    render_opaque(&q, b, &w2);
    check(memcmp(a, b, (size_t)(w1 < w2 ? w1 : w2) * N64C_STEEL_CAP_H * 4) != 0, "a code differs from the ? cap");
}

/* Gap 4: the Switch, PlayStation and Xbox sets, one family at a time, drawn from the pack with no pad attached. */
static void check_family_set(N64cInputFamily f, const char *prefix, const char *const *icons, int count) {
    uint8_t px[N64C_STEEL_CAP_MAX_W * N64C_STEEL_CAP_H * 4];
    N64cSteelCap c;
    int w;
    for (int g = 0; g < count; ++g) {
        n64c_steel_cap_for_prompt(f, (N64cPromptGlyph)g, &c);
        check(is_icon(&c, icons[g]), icons[g]);
        check(!strncmp(c.icon, prefix, strlen(prefix)), "prompt icon belongs to its family");
        check(render_opaque(&c, px, &w) > 40, "family prompt draws pixels");
    }
}

static void test_switch_playstation_xbox_sets(void) {
    static const char *const xbox[N64C_PROMPT_COUNT] = {"xbox_a", "xbox_b", "xbox_y", "xbox_x",
                                                        "xbox_menu", "xbox_a", "xbox_lb", "xbox_rb"};
    static const char *const sw[N64C_PROMPT_COUNT] = {"switch_a", "switch_b", "switch_x", "switch_y",
                                                      "switch_plus", "switch_a", "switch_l", "switch_r"};
    static const char *const ps[N64C_PROMPT_COUNT] = {"ps_cross", "ps_circle", "ps_triangle", "ps_square",
                                                      "ps_options", "ps_cross", "ps_l1", "ps_r1"};
    check_family_set(N64C_INPUT_FAMILY_XBOX, "xbox_", xbox, N64C_PROMPT_COUNT);
    check_family_set(N64C_INPUT_FAMILY_SWITCH, "switch_", sw, N64C_PROMPT_COUNT);
    check_family_set(N64C_INPUT_FAMILY_PS4, "ps_", ps, N64C_PROMPT_COUNT);

    /* SDL numbers the face buttons by position: Switch swaps A and B, X and Y against Xbox, PlayStation names shapes. */
    static const struct { int button; const char *xbox, *sw, *ps; } faces[] = {
        {0, "xbox_a", "switch_b", "ps_cross"},   {1, "xbox_b", "switch_a", "ps_circle"},
        {2, "xbox_x", "switch_y", "ps_square"},  {3, "xbox_y", "switch_x", "ps_triangle"},
        {4, "xbox_view", "switch_minus", "ps_create"}, {6, "xbox_menu", "switch_plus", "ps_options"},
        {9, "xbox_lb", "switch_l", "ps_l1"},     {10, "xbox_rb", "switch_r", "ps_r1"},
    };
    N64cSteelCap c;
    for (size_t i = 0; i < sizeof faces / sizeof *faces; ++i) {
        check(n64c_steel_cap_for_pad_button(N64C_INPUT_FAMILY_XBOX, faces[i].button, &c) == 1 && is_icon(&c, faces[i].xbox),
              faces[i].xbox);
        check(n64c_steel_cap_for_pad_button(N64C_INPUT_FAMILY_SWITCH, faces[i].button, &c) == 1 && is_icon(&c, faces[i].sw),
              faces[i].sw);
        check(n64c_steel_cap_for_pad_button(N64C_INPUT_FAMILY_PS4, faces[i].button, &c) == 1 && is_icon(&c, faces[i].ps),
              faces[i].ps);
    }
    /* triggers: Xbox LT RT, Switch ZL ZR, PlayStation L2 R2 */
    check(n64c_steel_cap_for_pad_axis(N64C_INPUT_FAMILY_XBOX, 4, 1, &c) == 1 && is_icon(&c, "xbox_lt"), "lt");
    check(n64c_steel_cap_for_pad_axis(N64C_INPUT_FAMILY_SWITCH, 4, 1, &c) == 1 && is_icon(&c, "switch_zl"), "zl");
    check(n64c_steel_cap_for_pad_axis(N64C_INPUT_FAMILY_PS4, 5, 1, &c) == 1 && is_icon(&c, "ps_r2"), "r2");

    /* the same prompt is drawn with three different pictures, one per family */
    for (int g = 0; g < N64C_PROMPT_COUNT; ++g) {
        uint8_t a[N64C_STEEL_CAP_MAX_W * N64C_STEEL_CAP_H * 4], b[sizeof a], d[sizeof a];
        N64cSteelCap cx, cs, cp;
        int wx, ws, wp;
        n64c_steel_cap_for_prompt(N64C_INPUT_FAMILY_XBOX, (N64cPromptGlyph)g, &cx);
        n64c_steel_cap_for_prompt(N64C_INPUT_FAMILY_SWITCH, (N64cPromptGlyph)g, &cs);
        n64c_steel_cap_for_prompt(N64C_INPUT_FAMILY_PS4, (N64cPromptGlyph)g, &cp);
        render_opaque(&cx, a, &wx);
        render_opaque(&cs, b, &ws);
        render_opaque(&cp, d, &wp);
        const int nx = wx * N64C_STEEL_CAP_H * 4, ns = ws * N64C_STEEL_CAP_H * 4, np = wp * N64C_STEEL_CAP_H * 4;
        /* Plain A and B letter caps are shared between Xbox and Switch, the rest of the set differs. */
        const int same_art = g == N64C_PROMPT_CONFIRM || g == N64C_PROMPT_BACK || g == N64C_PROMPT_RESPAWN;
        check(same_art || nx != ns || memcmp(a, b, (size_t)nx), "xbox and switch caps differ");
        check(nx != np || memcmp(a, d, (size_t)nx), "xbox and playstation caps differ");
        check(ns != np || memcmp(b, d, (size_t)ns), "switch and playstation caps differ");
    }
}

static void test_inline_trail_gap(void) {
    N64cSteelCap enter, esc, space, start, n64a, xboxa;
    n64c_steel_cap_for_prompt(N64C_INPUT_FAMILY_KBM, N64C_PROMPT_CONFIRM, &enter);
    n64c_steel_cap_for_prompt(N64C_INPUT_FAMILY_KBM, N64C_PROMPT_BACK, &esc);
    n64c_steel_cap_for_prompt(N64C_INPUT_FAMILY_KBM, N64C_PROMPT_RESPAWN, &space);
    n64c_steel_cap_for_prompt(N64C_INPUT_FAMILY_N64, N64C_PROMPT_START, &start);
    n64c_steel_cap_for_prompt(N64C_INPUT_FAMILY_N64, N64C_PROMPT_CONFIRM, &n64a);
    n64c_steel_cap_for_prompt(N64C_INPUT_FAMILY_XBOX, N64C_PROMPT_CONFIRM, &xboxa);

    check(n64c_steel_cap_inline_trail_gap(&enter, 1) == 3, "ENTER takes 3 px trail gap at positive spacing");
    check(n64c_steel_cap_inline_trail_gap(&esc, 1) == 3, "ESC takes 3 px trail gap");
    check(n64c_steel_cap_inline_trail_gap(&space, 1) == 3, "SPACE takes 3 px trail gap");
    check(n64c_steel_cap_inline_trail_gap(&start, 1) == 3, "START takes 3 px trail gap");
    check(n64c_steel_cap_inline_trail_gap(&n64a, 1) == 2, "N64 A takes 2 px trail gap");
    check(n64c_steel_cap_inline_trail_gap(&xboxa, 0) == 2, "Xbox A takes 2 px trail gap at zero spacing");
    check(n64c_steel_cap_inline_trail_gap(&enter, -1) == 4, "ENTER cancels -1 font spacing");
    check(n64c_steel_cap_inline_trail_gap(&n64a, -2) == 4, "N64 A cancels -2 font spacing");
    check(n64c_steel_cap_inline_trail_gap(NULL, 1) == 0, "NULL cap reports zero gap");
}

int main(void) {
    test_every_keyboard_key();
    test_mouse();
    test_pad_families();
    test_prompts_resolve_to_pack();
    test_blank_cap_truncation();
    test_unknown_code_draws_pixels();
    test_switch_playstation_xbox_sets();
    test_inline_trail_gap();
    printf("steel_caps: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures ? 1 : 0;
}
