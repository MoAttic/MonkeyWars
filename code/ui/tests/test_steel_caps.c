/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "ui/steel_caps.h"
#include "ui_test_pack.h"
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_checks, g_failures;

static void check(int cond, const char *msg) {
    ++g_checks;
    if (!cond) {
        (void)fprintf(stderr, "FAIL: %s\n", msg);
        ++g_failures;
    }
}

static int is_icon(const SteelCap *c, const char *name) { return !strcmp(c->icon, name); }

static void test_every_keyboard_key(void) {
    SteelCap c;
    /* every pack icon a bind can name resolves, each scancode of the standard 105 key board and keypad too */
    for (int sc = 4; sc <= 231; ++sc) {
        const int r = steel_cap_for_key(sc, &c);
        check(r == 0 || r == 1, "key lookup gives an icon or a blank cap");
        if (r == 1)
            check(steel_icon_exists(c.icon), "key icon is in the pack");
        else
            check(c.icon[0] == 0 && c.code[0] && strlen(c.code) <= STEEL_CODE_MAX, "blank key has a code");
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
        check(steel_cap_for_key(named[i].sc, &c) == 1 && is_icon(&c, named[i].icon), named[i].icon);
    }
    /* letters, digits, F keys and keypad digits all land on an icon */
    int icons = 0;
    for (int sc = 4; sc <= 29; ++sc) icons += steel_cap_for_key(sc, &c) == 1;
    for (int sc = 30; sc <= 39; ++sc) icons += steel_cap_for_key(sc, &c) == 1;
    for (int sc = 58; sc <= 69; ++sc) icons += steel_cap_for_key(sc, &c) == 1;
    for (int sc = 89; sc <= 98; ++sc) icons += steel_cap_for_key(sc, &c) == 1;
    check(icons == 26 + 10 + 12 + 10, "letters, digits, F1 to F12 and keypad digits all have icons");
}

static void test_mouse(void) {
    SteelCap c;
    check(steel_cap_for_mouse_button(1, &c) == 1 && is_icon(&c, "mouse_left"), "left mouse");
    check(steel_cap_for_mouse_button(2, &c) == 1 && is_icon(&c, "mouse_middle"), "middle mouse");
    check(steel_cap_for_mouse_button(3, &c) == 1 && is_icon(&c, "mouse_right"), "right mouse");
    check(steel_cap_for_mouse_button(4, &c) == 1 && is_icon(&c, "mouse_4"), "mouse 4");
    check(steel_cap_for_mouse_button(5, &c) == 1 && is_icon(&c, "mouse_5"), "mouse 5");
    check(steel_cap_for_mouse_button(IN_CODE_WHEEL_UP, &c) == 1 && is_icon(&c, "mouse_wheel_up"), "wheel up");
    check(steel_cap_for_mouse_button(IN_CODE_WHEEL_DOWN, &c) == 1 && is_icon(&c, "mouse_wheel_down"),
          "wheel down");
    check(steel_cap_for_key_name("mouse1", &c) == 1 && is_icon(&c, "mouse_left"), "mouse1 names the left button");
    check(steel_cap_for_key_name("mouse2", &c) == 1 && is_icon(&c, "mouse_right"), "mouse2 names the right button");
    check(steel_cap_for_mouse_button(9, &c) == 0 && !strcmp(c.code, "M9"), "mouse 9 is a blank cap");
}

static void test_pad_families(void) {
    static const struct { InputFamily f; int button; const char *icon; } buttons[] = {
        {INPUT_FAMILY_XBOX, 0, "xbox_a"}, {INPUT_FAMILY_XBOX, 1, "xbox_b"},
        {INPUT_FAMILY_XBOX, 2, "xbox_x"}, {INPUT_FAMILY_XBOX, 3, "xbox_y"},
        {INPUT_FAMILY_XBOX, 4, "xbox_view"}, {INPUT_FAMILY_XBOX, 6, "xbox_menu"},
        {INPUT_FAMILY_XBOX, 9, "xbox_lb"}, {INPUT_FAMILY_XBOX, 10, "xbox_rb"},
        {INPUT_FAMILY_XBOX, 7, "pad_stick_l_click"}, {INPUT_FAMILY_XBOX, 11, "pad_dpad_up"},
        {INPUT_FAMILY_SWITCH, 0, "switch_b"}, {INPUT_FAMILY_SWITCH, 1, "switch_a"},
        {INPUT_FAMILY_SWITCH, 2, "switch_y"}, {INPUT_FAMILY_SWITCH, 3, "switch_x"},
        {INPUT_FAMILY_SWITCH, 4, "switch_minus"}, {INPUT_FAMILY_SWITCH, 6, "switch_plus"},
        {INPUT_FAMILY_SWITCH, 9, "switch_l"}, {INPUT_FAMILY_SWITCH, 10, "switch_r"},
        {INPUT_FAMILY_SWITCH, 15, "switch_capture"}, {INPUT_FAMILY_SWITCH, 14, "pad_dpad_right"},
        {INPUT_FAMILY_PS4, 0, "ps_cross"}, {INPUT_FAMILY_PS4, 1, "ps_circle"},
        {INPUT_FAMILY_PS4, 2, "ps_square"}, {INPUT_FAMILY_PS4, 3, "ps_triangle"},
        {INPUT_FAMILY_PS4, 4, "ps_create"}, {INPUT_FAMILY_PS4, 6, "ps_options"},
        {INPUT_FAMILY_PS4, 9, "ps_l1"}, {INPUT_FAMILY_PS4, 10, "ps_r1"},
        {INPUT_FAMILY_PS4, 20, "ps_touchpad"}, {INPUT_FAMILY_PS4, 13, "pad_dpad_left"},
        {INPUT_FAMILY_LEGACY, 0, "legacy_a"}, {INPUT_FAMILY_LEGACY, 1, "legacy_b"},
        {INPUT_FAMILY_LEGACY, 6, "legacy_start"}, {INPUT_FAMILY_LEGACY, 9, "legacy_l"},
        {INPUT_FAMILY_LEGACY, 10, "legacy_r"}, {INPUT_FAMILY_LEGACY, 3, "legacy_c_up"},
        {INPUT_FAMILY_LEGACY, 12, "pad_dpad_down"},
    };
    SteelCap c;
    for (size_t i = 0; i < sizeof buttons / sizeof *buttons; ++i) {
        const int r = steel_cap_for_pad_button(buttons[i].f, buttons[i].button, &c);
        check(r == 1 && is_icon(&c, buttons[i].icon), buttons[i].icon);
    }
    /* triggers per family, sticks and the legacy C buttons from the right stick */
    check(steel_cap_for_pad_axis(INPUT_FAMILY_XBOX, 4, 1, &c) == 1 && is_icon(&c, "xbox_lt"), "xbox lt");
    check(steel_cap_for_pad_axis(INPUT_FAMILY_XBOX, 5, 1, &c) == 1 && is_icon(&c, "xbox_rt"), "xbox rt");
    check(steel_cap_for_pad_axis(INPUT_FAMILY_PS4, 4, 1, &c) == 1 && is_icon(&c, "ps_l2"), "ps l2");
    check(steel_cap_for_pad_axis(INPUT_FAMILY_SWITCH, 5, 1, &c) == 1 && is_icon(&c, "switch_zr"), "zr");
    check(steel_cap_for_pad_axis(INPUT_FAMILY_LEGACY, 4, 1, &c) == 1 && is_icon(&c, "legacy_z"), "legacy z");
    check(steel_cap_for_pad_axis(INPUT_FAMILY_XBOX, 0, -1, &c) == 1 && is_icon(&c, "pad_stick_l_left"),
          "left stick left");
    check(steel_cap_for_pad_axis(INPUT_FAMILY_PS4, 3, 1, &c) == 1 && is_icon(&c, "pad_stick_r_down"),
          "right stick down");
    check(steel_cap_for_pad_axis(INPUT_FAMILY_LEGACY, 3, -1, &c) == 1 && is_icon(&c, "legacy_c_up"), "c up");
    check(steel_cap_for_pad_axis(INPUT_FAMILY_LEGACY, 0, 1, &c) == 1 && is_icon(&c, "legacy_stick"), "legacy stick");
    /* a pad shown on a keyboard player reads as Xbox */
    check(steel_cap_for_pad_button(INPUT_FAMILY_KBM, 0, &c) == 1 && is_icon(&c, "xbox_a"), "kbm pad is xbox");
    /* the four families draw four different icons for the same button */
    SteelCap x, s, p, n;
    steel_cap_for_pad_button(INPUT_FAMILY_XBOX, 1, &x);
    steel_cap_for_pad_button(INPUT_FAMILY_SWITCH, 1, &s);
    steel_cap_for_pad_button(INPUT_FAMILY_PS4, 1, &p);
    steel_cap_for_pad_button(INPUT_FAMILY_LEGACY, 1, &n);
    check(strcmp(x.icon, s.icon) != 0 && strcmp(x.icon, p.icon) != 0 && strcmp(x.icon, n.icon) != 0 &&
              strcmp(s.icon, p.icon) != 0 && strcmp(s.icon, n.icon) != 0 && strcmp(p.icon, n.icon) != 0,
          "four pad families, four icons");
}

static void test_prompts_resolve_to_pack(void) {
    SteelCap c;
    for (int f = 0; f < INPUT_FAMILY_COUNT; ++f)
        for (int g = 0; g < PROMPT_COUNT; ++g) {
            steel_cap_for_prompt((InputFamily)f, (PromptGlyph)g, &c);
            if (f == INPUT_FAMILY_GENERIC)
                check(!c.icon[0] && c.code[0], "a generic pad prompt is a blank cap of its label");
            else
                check(c.icon[0] && steel_icon_exists(c.icon), "every prompt is a pack icon");
        }
}

/* Every button of a generic pad reads as its own number: the space stays a space and the last digit is not cut. */
static void test_generic_pad_buttons_read_apart(void) {
    enum { BUTTONS = 16, WIDTH = STEEL_CAP_MAX_W, BYTES = WIDTH * STEEL_CAP_H * 4 };
    static uint8_t px[BUTTONS][BYTES];
    SteelCap caps[BUTTONS];
    for (int i = 0; i < BUTTONS; ++i) {
        char want[STEEL_NAME_MAX], key[STEEL_CAP_KEY_MAX];
        check(snprintf(want, sizeof want, "BTN %d", i + 1) > 0, "a label is formatted");
        steel_cap_blank(want, &caps[i]);
        check(!caps[i].icon[0] && !strcmp(caps[i].code, want), want);
        SteelCap pad, back;
        check(steel_cap_for_pad_button(INPUT_FAMILY_GENERIC, i, &pad) == 0 && !strcmp(pad.code, want),
              "the generic pad button shows the whole label");
        check(steel_cap_key(&pad, key) == 0 && steel_cap_from_key(key, &back) == 0 && !strcmp(back.code, want),
              "a label with a space survives its image key");
        steel_cap_render(&caps[i], px[i], WIDTH, 1);
        for (int k = 0; k < i; ++k)
            check(strcmp(caps[i].code, caps[k].code) != 0 && memcmp(px[i], px[k], BYTES) != 0,
                  "no two buttons show the same cap");
    }
    /* The space is clear steel between the word and the number, no question mark. */
    SteelCap spaced, joined, asked;
    steel_cap_blank("BTN 1", &spaced);
    steel_cap_blank("BTN1", &joined);
    steel_cap_blank("BTN?1", &asked);
    int wide = 0, close = 0, h = 0;
    steel_cap_size(&spaced, &wide, &h);
    steel_cap_size(&joined, &close, &h);
    check(wide > close, "the space has a width");
    uint8_t a[BYTES] = {0}, b[BYTES] = {0};
    steel_cap_render(&spaced, a, WIDTH, 1);
    steel_cap_render(&asked, b, WIDTH, 1);
    check(memcmp(a, b, BYTES) != 0, "a space is not drawn as a question mark");
}

static void test_blank_cap_truncation(void) {
    SteelCap c;
    steel_cap_blank("ABCDEFGHIJKL", &c);
    check(!c.icon[0] && !strcmp(c.code, "ABCDEFGHI"), "12 characters cut to 9");
    steel_cap_blank("abc", &c);
    check(!strcmp(c.code, "ABC"), "short code kept, in capitals");
    steel_cap_blank("123456789", &c);
    check(!strcmp(c.code, "123456789"), "exactly 9 kept");
    steel_cap_blank("A~C@E!G", &c);
    check(!strcmp(c.code, "A?C?E?G"), "a character the font lacks becomes ?");
    steel_cap_blank("", &c);
    check(!strcmp(c.code, "?"), "empty text still draws a cap");
    steel_cap_blank(NULL, &c);
    check(!strcmp(c.code, "?"), "null text still draws a cap");

    /* an unrecognized bound code draws as a blank cap that shows it */
    check(steel_cap_for_key(30000, &c) == 0 && !c.icon[0] && !strcmp(c.code, "K30000"), "unknown key code");
    check(steel_cap_for_pad_button(INPUT_FAMILY_XBOX, 25, &c) == 0 && !strcmp(c.code, "B25"), "unknown pad button");
    check(steel_cap_for_pad_axis(INPUT_FAMILY_XBOX, 12345, 1, &c) == 0 && !strcmp(c.code, "A12345+"),
          "unknown axis code");
    check(steel_cap_for_key_name("zzzzzzzzzzzz", &c) == 0 && !c.icon[0] && !strcmp(c.code, "ZZZZZZZZZ"),
          "unknown key name cut to 9");
    check(steel_cap_for_key_name("", &c) == -1 && steel_cap_for_key_name(nullptr, &c) == -1,
          "nothing bound draws no cap");

    /* the blank cap is drawn: width is text plus 8, left, middle and right slices, clear outside the rim */
    steel_cap_blank("AB", &c);
    int w, h;
    steel_cap_size(&c, &w, &h);
    check(h == STEEL_CAP_H && w == 3 + 1 + 3 + 8, "blank cap width is text width plus 8");
    uint8_t px[STEEL_CAP_MAX_W * STEEL_CAP_H * 4];
    memset(px, 0, sizeof px);
    steel_cap_render(&c, px, w, 1);
    int opaque = 0, ink = 0;
    for (size_t i = 0; i < (size_t)w * (size_t)h; ++i) {
        opaque += px[i * 4 + 3] == 255;
        ink += px[i * 4] == SteelPack_Current()->ink[0] && px[i * 4 + 1] == SteelPack_Current()->ink[1] &&
               px[i * 4 + 2] == SteelPack_Current()->ink[2];
    }
    check(opaque > w * h / 2, "blank cap body is opaque steel");
    check(ink > 4, "blank cap letters are drawn in the ink tone");
    /* a label of the widest letters ends before it is wider than the widest cap, and no letter is cut through */
    steel_cap_blank("WMWMWMWMW", &c);
    steel_cap_size(&c, &w, &h);
    check(w <= STEEL_CAP_MAX_W && strlen(c.code) >= 5 && !strncmp(c.code, "WMWMWMWMW", strlen(c.code)),
          "the widest label fits the widest cap");
}

static int render_opaque(const SteelCap *c, uint8_t *px, int *w) {
    int h, n = 0;
    steel_cap_size(c, w, &h);
    memset(px, 0, (size_t)STEEL_CAP_MAX_W * STEEL_CAP_H * 4);
    steel_cap_render(c, px, *w, 1);
    for (int i = 0; i < *w * h; ++i)
        n += px[i * 4 + 3] != 0;
    return n;
}

/* Gap 3: an input code outside the atlas draws a real blank cap, never an empty box. */
static void test_unknown_code_draws_pixels(void) {
    uint8_t a[STEEL_CAP_MAX_W * STEEL_CAP_H * 4], b[sizeof a];
    uint8_t empty[sizeof a] = {0};
    for (int i = 0; i < 6; ++i) {
        SteelCap c;
        int w, status = -1;
        switch (i) {
        case 0: status = steel_cap_for_key(30000, &c); break;
        case 1: status = steel_cap_for_key(3, &c); break;
        case 2: status = steel_cap_for_pad_button(INPUT_FAMILY_XBOX, 77, &c); break;
        case 3: status = steel_cap_for_pad_axis(INPUT_FAMILY_XBOX, 9, 1, &c); break;
        case 4: status = steel_cap_for_mouse_button(9, &c); break;
        default: status = steel_cap_for_mouse_button(12345, &c); break;
        }
        check(status == 0, "unknown input is not an icon");
        check(!c.icon[0] && c.code[0] && strlen(c.code) <= STEEL_CODE_MAX, "unknown input has a code of 1 to 9 characters");
        const int opaque = render_opaque(&c, a, &w);
        check(opaque > w * STEEL_CAP_H / 2, "unknown input cap has an opaque steel body");
        check(memcmp(a, empty, (size_t)w * STEEL_CAP_H * 4) != 0, "unknown input pixels differ from empty");
    }
    /* two different unknown codes draw two different pictures, and a lettered one differs from a blank code */
    SteelCap k1, k2, q;
    int w1, w2;
    steel_cap_for_key(30000, &k1);
    steel_cap_for_key(29999, &k2);
    render_opaque(&k1, a, &w1);
    render_opaque(&k2, b, &w2);
    check(w1 != w2 || memcmp(a, b, (size_t)w1 * STEEL_CAP_H * 4) != 0, "two unknown codes draw different pixels");
    steel_cap_blank("", &q);
    render_opaque(&q, b, &w2);
    check(memcmp(a, b, (size_t)(w1 < w2 ? w1 : w2) * STEEL_CAP_H * 4) != 0, "a code differs from the ? cap");
}

/* Gap 4: the Switch, PlayStation and Xbox sets, one family at a time, drawn from the pack with no pad attached. */
static void check_family_set(InputFamily f, const char *prefix, const char *const *icons, int count) {
    uint8_t px[STEEL_CAP_MAX_W * STEEL_CAP_H * 4];
    SteelCap c;
    int w;
    for (int g = 0; g < count; ++g) {
        steel_cap_for_prompt(f, (PromptGlyph)g, &c);
        check(is_icon(&c, icons[g]), icons[g]);
        check(!strncmp(c.icon, prefix, strlen(prefix)), "prompt icon belongs to its family");
        check(render_opaque(&c, px, &w) > 40, "family prompt draws pixels");
    }
}

static void test_switch_playstation_xbox_sets(void) {
    static const char *const xbox[PROMPT_COUNT] = {"xbox_a", "xbox_b", "xbox_y", "xbox_x",
                                                        "xbox_menu", "xbox_a", "xbox_lb", "xbox_rb"};
    static const char *const sw[PROMPT_COUNT] = {"switch_a", "switch_b", "switch_x", "switch_y",
                                                      "switch_plus", "switch_a", "switch_l", "switch_r"};
    static const char *const ps[PROMPT_COUNT] = {"ps_cross", "ps_circle", "ps_triangle", "ps_square",
                                                      "ps_options", "ps_cross", "ps_l1", "ps_r1"};
    check_family_set(INPUT_FAMILY_XBOX, "xbox_", xbox, PROMPT_COUNT);
    check_family_set(INPUT_FAMILY_SWITCH, "switch_", sw, PROMPT_COUNT);
    check_family_set(INPUT_FAMILY_PS4, "ps_", ps, PROMPT_COUNT);

    /* SDL numbers the face buttons by position: Switch swaps A and B, X and Y against Xbox, PlayStation names shapes. */
    static const struct { int button; const char *xbox, *sw, *ps; } faces[] = {
        {0, "xbox_a", "switch_b", "ps_cross"},   {1, "xbox_b", "switch_a", "ps_circle"},
        {2, "xbox_x", "switch_y", "ps_square"},  {3, "xbox_y", "switch_x", "ps_triangle"},
        {4, "xbox_view", "switch_minus", "ps_create"}, {6, "xbox_menu", "switch_plus", "ps_options"},
        {9, "xbox_lb", "switch_l", "ps_l1"},     {10, "xbox_rb", "switch_r", "ps_r1"},
    };
    SteelCap c;
    for (size_t i = 0; i < sizeof faces / sizeof *faces; ++i) {
        check(steel_cap_for_pad_button(INPUT_FAMILY_XBOX, faces[i].button, &c) == 1 && is_icon(&c, faces[i].xbox),
              faces[i].xbox);
        check(steel_cap_for_pad_button(INPUT_FAMILY_SWITCH, faces[i].button, &c) == 1 && is_icon(&c, faces[i].sw),
              faces[i].sw);
        check(steel_cap_for_pad_button(INPUT_FAMILY_PS4, faces[i].button, &c) == 1 && is_icon(&c, faces[i].ps),
              faces[i].ps);
    }
    /* triggers: Xbox LT RT, Switch ZL ZR, PlayStation L2 R2 */
    check(steel_cap_for_pad_axis(INPUT_FAMILY_XBOX, 4, 1, &c) == 1 && is_icon(&c, "xbox_lt"), "lt");
    check(steel_cap_for_pad_axis(INPUT_FAMILY_SWITCH, 4, 1, &c) == 1 && is_icon(&c, "switch_zl"), "zl");
    check(steel_cap_for_pad_axis(INPUT_FAMILY_PS4, 5, 1, &c) == 1 && is_icon(&c, "ps_r2"), "r2");

    /* the same prompt is drawn with three different pictures, one per family */
    for (int g = 0; g < PROMPT_COUNT; ++g) {
        uint8_t a[STEEL_CAP_MAX_W * STEEL_CAP_H * 4], b[sizeof a], d[sizeof a];
        SteelCap cx, cs, cp;
        int wx, ws, wp;
        steel_cap_for_prompt(INPUT_FAMILY_XBOX, (PromptGlyph)g, &cx);
        steel_cap_for_prompt(INPUT_FAMILY_SWITCH, (PromptGlyph)g, &cs);
        steel_cap_for_prompt(INPUT_FAMILY_PS4, (PromptGlyph)g, &cp);
        render_opaque(&cx, a, &wx);
        render_opaque(&cs, b, &ws);
        render_opaque(&cp, d, &wp);
        const int nx = wx * STEEL_CAP_H * 4, ns = ws * STEEL_CAP_H * 4, np = wp * STEEL_CAP_H * 4;
        /* Plain A and B letter caps are shared between Xbox and Switch, the rest of the set differs. */
        const int same_art = g == PROMPT_CONFIRM || g == PROMPT_BACK || g == PROMPT_RESPAWN;
        check(same_art || nx != ns || memcmp(a, b, (size_t)nx) != 0, "xbox and switch caps differ");
        check(nx != np || memcmp(a, d, (size_t)nx) != 0, "xbox and playstation caps differ");
        check(ns != np || memcmp(b, d, (size_t)ns) != 0, "switch and playstation caps differ");
    }
}

static void test_inline_trail_gap(void) {
    SteelCap enter, esc, space, start, legacyA, xboxa;
    steel_cap_for_prompt(INPUT_FAMILY_KBM, PROMPT_CONFIRM, &enter);
    steel_cap_for_prompt(INPUT_FAMILY_KBM, PROMPT_BACK, &esc);
    steel_cap_for_prompt(INPUT_FAMILY_KBM, PROMPT_RESPAWN, &space);
    steel_cap_for_prompt(INPUT_FAMILY_LEGACY, PROMPT_START, &start);
    steel_cap_for_prompt(INPUT_FAMILY_LEGACY, PROMPT_CONFIRM, &legacyA);
    steel_cap_for_prompt(INPUT_FAMILY_XBOX, PROMPT_CONFIRM, &xboxa);

    check(steel_cap_inline_trail_gap(&enter, 1) == 3, "ENTER takes 3 px trail gap at positive spacing");
    check(steel_cap_inline_trail_gap(&esc, 1) == 3, "ESC takes 3 px trail gap");
    check(steel_cap_inline_trail_gap(&space, 1) == 3, "SPACE takes 3 px trail gap");
    check(steel_cap_inline_trail_gap(&start, 1) == 3, "START takes 3 px trail gap");
    check(steel_cap_inline_trail_gap(&legacyA, 1) == 2, "legacy A takes 2 px trail gap");
    check(steel_cap_inline_trail_gap(&xboxa, 0) == 2, "Xbox A takes 2 px trail gap at zero spacing");
    check(steel_cap_inline_trail_gap(&enter, -1) == 4, "ENTER cancels -1 font spacing");
    check(steel_cap_inline_trail_gap(&legacyA, -2) == 4, "legacy A cancels -2 font spacing");
    check(steel_cap_inline_trail_gap(NULL, 1) == 0, "NULL cap reports zero gap");
}

/* A faked renderer seam: records the last quad and counts the calls. */
typedef struct { int calls; MoTechQuad last; int refuse; } QuadLog;

static int log_quad(void *self, const MoTechQuad *quad) {
    QuadLog *log = self;
    ++log->calls;
    log->last = *quad;
    return log->refuse;
}

static void test_binding_caps(void) {
    SteelCap c;
    check(steel_cap_for_binding("mouse1", &c) == 1 && is_icon(&c, "mouse_left"), "mouse1 is the left button");
    check(steel_cap_for_binding("g", &c) == 1 && is_icon(&c, "kb_g"), "a letter key is its keycap");
    check(steel_cap_for_binding("pad0", &c) == 1 && is_icon(&c, "xbox_a"), "pad0 is south");
    check(steel_cap_for_binding("pad8", &c) == 1 && is_icon(&c, "xbox_lb"), "pad8 is the left bumper");
    check(steel_cap_for_binding("pad12", &c) == 1 && is_icon(&c, "pad_dpad_left"), "pad12 is dpad left");
    check(steel_cap_for_binding("pad15", &c) == 0 && !strcmp(c.code, "MISC"), "pad15 is a blank MISC cap");
    check(steel_cap_for_binding("pad16", &c) >= 0 && (is_icon(&c, "pad_stick_l_left") || !strcmp(c.code, "LS-L")),
          "pad16 is LS left");
    check(steel_cap_for_binding("pad19", &c) >= 0 && (is_icon(&c, "pad_stick_l_down") || !strcmp(c.code, "LS-D")),
          "pad19 is LS down");
    check(steel_cap_for_binding("pad24", &c) == 1 && is_icon(&c, "xbox_lt"), "pad24 is the left trigger");
    check(steel_cap_for_binding("pad25", &c) == 1 && is_icon(&c, "xbox_rt"), "pad25 is the right trigger");
    check(steel_cap_for_binding("pad99", &c) == 0 && !strcmp(c.code, "PAD99"), "a pad past the table is blank");
    check(steel_cap_for_binding("", &c) == -1 && !c.icon[0] && !c.code[0], "an empty key is nothing");
    check(steel_cap_for_binding(NULL, &c) == -1, "a missing key is nothing");
    check(steel_cap_for_binding("g", NULL) == -1, "a missing output is refused");
    /* Each side of each modifier has a keycap of its own in the pack, named after the key. */
    static const char *const modifiers[] = {"lshift", "lctrl", "lalt", "rshift", "rctrl", "ralt"};
    for (size_t i = 0; i < sizeof modifiers / sizeof *modifiers; ++i) {
        char icon[STEEL_NAME_MAX];
        check(snprintf(icon, sizeof icon, "kb_%s", modifiers[i]) > 0, "an icon name is formatted");
        check(steel_cap_for_binding(modifiers[i], &c) == 1 && is_icon(&c, icon), modifiers[i]);
    }
}

static void test_emit(void) {
    SteelCap cap;
    QuadLog log = {0};
    MoTechRendererApi api = {0};
    api.self = &log;
    api.draw_quad = log_quad;
    const MoTechColor tint = {0};
    steel_cap_for_binding("mouse1", &cap);
    int w, h;
    steel_cap_size(&cap, &w, &h);
    const MoTechRect box = {10.0f, 20.0f, (float)w * 8.0f, (float)h * 4.0f};
    check(steel_cap_emit(&cap, &api, box, tint) == MOTECH_OK && log.calls == 1, "a cap draws one quad");
    check(log.last.dst.h == box.h && log.last.dst.w == (float)w * 4.0f, "the tighter axis sets the uniform scale");
    check(log.last.dst.x == box.x + (box.w - log.last.dst.w) * 0.5f && log.last.dst.y == box.y, "the cap is centred");
    check(log.last.src.w == (float)(w * STEEL_CAP_SHEET_SCALE) && log.last.src.h == (float)(h * STEEL_CAP_SHEET_SCALE),
          "the source is the cap's rect of the sheet");
    const MoTechImage *first = log.last.image;
    check(steel_cap_emit(&cap, &api, box, tint) == MOTECH_OK && log.last.image == first,
          "the same cap keeps one stable image");
    SteelCap blank;
    steel_cap_blank("ESC", &blank);
    const uint8_t *pixels = log.last.image->rgba;
    check(steel_cap_emit(&blank, &api, box, tint) == MOTECH_OK && log.last.image == first && first->rgba != pixels,
          "a new blank cap joins the sheet in fresh pixels");
    pixels = first->rgba;
    check(steel_cap_emit(&blank, &api, box, tint) == MOTECH_OK && first->rgba == pixels, "a written slot is kept");
    SteelCap stray = {.icon = "no_such_icon"};
    check(steel_cap_emit(&stray, &api, box, tint) == MOTECH_ERR_INVALID, "an icon the pack lacks is refused");
    const MoTechRect empty = {0.0f, 0.0f, 0.0f, 5.0f};
    check(steel_cap_emit(&cap, &api, empty, tint) == MOTECH_ERR_INVALID, "an empty rect is refused");
    check(steel_cap_emit(NULL, &api, box, tint) == MOTECH_ERR_INVALID, "a missing cap is refused");
    check(steel_cap_emit(&cap, NULL, box, tint) == MOTECH_ERR_INVALID, "a missing renderer is refused");
    SteelCap none = {0};
    check(steel_cap_emit(&none, &api, box, tint) == MOTECH_ERR_INVALID, "a cap with no icon and no code is refused");
    log.refuse = MOTECH_ERR_INVALID;
    check(steel_cap_emit(&cap, &api, box, tint) == MOTECH_ERR_INVALID, "a refused quad reports its status");
    log.refuse = 0;
    int status = MOTECH_OK;
    for (int i = 0; i < STEEL_EMIT_SLOTS + 2; ++i) {
        char text[8];
        check(snprintf(text, sizeof text, "%c%c%c", 'A' + i % 26, 'A' + i / 26, 'Z') > 0, "a code is formatted");
        steel_cap_blank(text, &blank);
        status = steel_cap_emit(&blank, &api, box, tint);
    }
    check(status == MOTECH_ERR_NOMEM, "a full emitter fails fast on a new cap");
    check(steel_cap_emit(&cap, &api, box, tint) == MOTECH_OK, "a cap already held still draws when the emitter is full");
}

/* The texels of a rect's gutter ring that are not clear. */
static int dirty_gutter(const MoTechImage *sheet, MoTechRect src) {
    const int gutter = STEEL_CAP_SHEET_GUTTER;
    int dirty = 0;
    for (int y = (int)src.y - gutter; y < (int)(src.y + src.h) + gutter; ++y)
        for (int x = (int)src.x - gutter; x < (int)(src.x + src.w) + gutter; ++x) {
            const int inside = x >= (int)src.x && x < (int)(src.x + src.w) && y >= (int)src.y && y < (int)(src.y + src.h);
            dirty += !inside && sheet->rgba[((size_t)y * sheet->width + (size_t)x) * 4u + 3u] != 0;
        }
    return dirty;
}

static int rects_meet(MoTechRect a, MoTechRect b) {
    return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
}

/* Twenty caps, icons and blank ones, are one picture: each rect inside it, apart from the others, in a clear gutter. */
static void test_sheet(void) {
    enum { CAPS = 20, ICONS = 14 };
    static const char *const names[ICONS] = {"a", "b", "c", "d", "w", "enter", "escape", "space", "tab", "mouse1",
                                             "mouse2", "pad0", "pad8", "f5"};
    QuadLog log = {0};
    const MoTechRendererApi api = {.self = &log, .draw_quad = log_quad};
    const MoTechRect box = {0.0f, 0.0f, 100.0f, 50.0f};
    const MoTechImage *sheet = NULL;
    MoTechRect src[CAPS] = {0};
    for (int i = 0; i < CAPS; ++i) {
        SteelCap cap;
        if (i < ICONS) {
            check(steel_cap_for_binding(names[i], &cap) == 1, names[i]);
        } else {
            const char code[3] = {'Q', (char)('0' + i - ICONS), '\0'};
            steel_cap_blank(code, &cap);
        }
        check(steel_cap_emit(&cap, &api, box, (MoTechColor){255, 255, 255, 255}) == MOTECH_OK, "a cap of the sheet draws");
        sheet = sheet ? sheet : log.last.image;
        check(log.last.image == sheet, "every cap is one image");
        src[i] = log.last.src;
    }
    for (int i = 0; sheet && i < CAPS; ++i) {
        check(src[i].x >= (float)STEEL_CAP_SHEET_GUTTER && src[i].y >= (float)STEEL_CAP_SHEET_GUTTER &&
                  src[i].x + src[i].w + (float)STEEL_CAP_SHEET_GUTTER <= (float)sheet->width &&
                  src[i].y + src[i].h + (float)STEEL_CAP_SHEET_GUTTER <= (float)sheet->height,
              "a rect and its gutter stay in the sheet");
        check(dirty_gutter(sheet, src[i]) == 0, "the gutter is clear");
        for (int k = 0; k < i; ++k)
            check(!rects_meet(src[i], src[k]), "no two caps overlap");
    }
}

/* Missing arguments, sizes that would overflow or overlap and rects that are not numbers draw nothing. */
static void test_broken_input(void) {
    SteelCap c, esc;
    check(!steel_icon_exists(NULL), "no name is no icon");
    steel_cap_blank("ESC", NULL);
    check(steel_cap_for_key(4, NULL) == -1 && steel_cap_for_mouse_button(1, NULL) == -1 &&
              steel_cap_for_pad_button(INPUT_FAMILY_XBOX, 0, NULL) == -1 &&
              steel_cap_for_pad_axis(INPUT_FAMILY_XBOX, 4, 1, NULL) == -1 && steel_cap_for_key_name("a", NULL) == -1 &&
              steel_cap_for_player(1, INPUT_FAMILY_XBOX, PROMPT_CONFIRM, NULL, NULL, NULL) == 0,
          "no destination is refused");
    int w = 7, h = 7;
    steel_cap_size(NULL, &w, &h);
    check(w == 0 && h == 0, "no cap has no size");
    check(steel_cap_for_binding("pad4294967296", &c) == 0 && !c.icon[0] && !strcmp(c.code, "PAD429496"),
          "a pad number past every integer stays past the table");
    check(steel_cap_for_binding("pad-1", &c) == 0 && !c.icon[0], "a signed pad number is a key name, not a pad");
    check(steel_cap_for_binding("pad 3", &c) == 0 && !c.icon[0], "as is a spaced one");
    check(steel_cap_for_key_name("escape_but_very_much_too_long_for_any_icon", &c) == 0 && !c.icon[0],
          "a long name is never cut into an icon");

    steel_cap_blank("ESC", &esc);
    static uint8_t px[STEEL_CAP_MAX_W * STEEL_CAP_H * 4], clean[sizeof px];
    steel_cap_size(&esc, &w, &h);
    steel_cap_render(&esc, px, w - 1, 1);
    steel_cap_render(&esc, px, -w, 1);
    steel_cap_render(&esc, px, w, 0);
    steel_cap_render(&esc, px, INT_MAX, INT_MAX);
    steel_cap_render(&esc, NULL, w, 1);
    check(!memcmp(px, clean, sizeof px), "a short stride or a scale out of range writes nothing");

    /* The scale a 10984 row screen asks of the 240 row grid draws every texel once, the same way each time. */
    const int scale = 10984 / 240;
    const size_t bytes = (size_t)w * (size_t)scale * (size_t)h * (size_t)scale * 4u;
    uint8_t *a = calloc(bytes, 1), *b = calloc(bytes, 1);
    check(a && b, "the pictures allocate");
    if (a && b) {
        steel_cap_render(&esc, a, w * scale, scale);
        steel_cap_render(&esc, b, w * scale, scale);
        steel_cap_render(&esc, px, w, 1);
        check(!memcmp(a, b, bytes), "a render is deterministic");
        const size_t x = (size_t)(w / 2), y = (size_t)(h / 2), row = (size_t)w * (size_t)scale;
        check(!memcmp(a + (y * (size_t)scale * row + x * (size_t)scale) * 4u, px + (y * (size_t)w + x) * 4u, 4),
              "a large scale repeats the base texels");
    }
    free(a);
    free(b);

    QuadLog log = {0};
    MoTechRendererApi api = {0};
    api.self = &log;
    api.draw_quad = log_quad;
    const float bad[] = {NAN, INFINITY, -INFINITY};
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i) {
        const MoTechRect rects[] = {{bad[i], 0, 10, 10}, {0, bad[i], 10, 10}, {0, 0, bad[i], 10}, {0, 0, 10, bad[i]}};
        for (size_t k = 0; k < sizeof rects / sizeof *rects; ++k)
            check(steel_cap_emit(&esc, &api, rects[k], (MoTechColor){0}) == MOTECH_ERR_INVALID,
                  "a rect that is not finite is refused");
    }
    check(log.calls == 0, "and no quad reaches the renderer");
}

int main(void) {
    ui_test_pack_load();
    test_broken_input();
    test_binding_caps();
    test_sheet();
    test_emit();
    test_every_keyboard_key();
    test_mouse();
    test_pad_families();
    test_prompts_resolve_to_pack();
    test_generic_pad_buttons_read_apart();
    test_blank_cap_truncation();
    test_unknown_code_draws_pixels();
    test_switch_playstation_xbox_sets();
    test_inline_trail_gap();
    printf("steel_caps: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures ? 1 : 0;
}
