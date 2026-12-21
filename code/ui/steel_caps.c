/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "steel_caps.h"
#include "steel_pack.h"
#include <stdio.h>
#include <stdlib.h>

/**
 * The pack in use.
 * @behavior Returns the pack SteelPack_Load made current.
 * @invariant A lookup before the pack is loaded is a stop that says so, never a blank cap.
 */
static const SteelPack *need_pack(void)
{
    const SteelPack *pack = SteelPack_Current();
    if (!pack) {
        fputs("steel caps: the button pack is not loaded\n", stderr);
        abort();
    }
    return pack;
}
#include <ctype.h>
#include <stdio.h>
#include <string.h>

#define COUNT(a) ((int)(sizeof(a) / sizeof *(a)))

/* ---- names ---- */
static void set_icon(SteelCap *c, const char *name) {
    memset(c, 0, sizeof *c);
    snprintf(c->icon, sizeof c->icon, "%s", name);
}

int steel_icon_exists(const char *name) {
    for (int i = 0; i < need_pack()->icon_count; ++i)
        if (!strcmp(need_pack()->icons[i].name, name))
            return 1;
    return 0;
}

static const SteelGlyphRec *glyph_of(char ch) {
    for (int i = 0; i < need_pack()->glyph_count; ++i)
        if (need_pack()->glyphs[i].ch == ch)
            return &need_pack()->glyphs[i];
    return NULL;
}

void steel_cap_blank(const char *text, SteelCap *out) {
    int n = 0;
    memset(out, 0, sizeof *out);
    for (const char *p = text ? text : ""; *p && n < STEEL_CODE_MAX; ++p) {
        char ch = (char)toupper((unsigned char)*p);
        out->code[n++] = glyph_of(ch) ? ch : '?';
    }
    if (!n)
        out->code[0] = '?';
}

/* A pack icon when the name is in the pack, else a blank cap with the fallback code. */
static int icon_or_blank(SteelCap *out, const char *name, const char *fallback) {
    if (name && steel_icon_exists(name)) {
        set_icon(out, name);
        return 1;
    }
    steel_cap_blank(fallback, out);
    return 0;
}

/* ---- keyboard: USB usage numbers, the scancode numbering of SDL ---- */
static const struct { int code; const char *icon; } k_keys[] = {
    {40, "kb_enter"}, {41, "kb_escape"}, {42, "kb_backspace"}, {43, "kb_tab"}, {44, "kb_space"},
    {45, "kb_minus"}, {46, "kb_equals"}, {47, "kb_leftbracket"}, {48, "kb_rightbracket"},
    {49, "kb_backslash"}, {51, "kb_semicolon"}, {52, "kb_apostrophe"}, {53, "kb_grave"},
    {54, "kb_comma"}, {55, "kb_period"}, {56, "kb_slash"}, {57, "kb_capslock"},
    {70, "kb_printscreen"}, {71, "kb_scrolllock"}, {72, "kb_pause"}, {73, "kb_insert"}, {74, "kb_home"},
    {75, "kb_pageup"}, {76, "kb_delete"}, {77, "kb_end"}, {78, "kb_pagedown"},
    {79, "kb_right"}, {80, "kb_left"}, {81, "kb_down"}, {82, "kb_up"}, {83, "kb_numlock"},
    {84, "kb_kp_divide"}, {85, "kb_kp_multiply"}, {86, "kb_kp_minus"}, {87, "kb_kp_plus"},
    {88, "kb_kp_enter"}, {99, "kb_kp_period"}, {103, "kb_kp_equals"}, {101, "kb_menu"},
    {224, "kb_lctrl"}, {225, "kb_lshift"}, {226, "kb_lalt"}, {227, "kb_super"},
    {228, "kb_rctrl"}, {229, "kb_rshift"}, {230, "kb_ralt"}, {231, "kb_super"},
};

int steel_cap_for_key(int sc, SteelCap *out) {
    char name[STEEL_NAME_MAX], code[16];
    if (sc >= 4 && sc <= 29) {
        snprintf(name, sizeof name, "kb_%c", 'a' + (sc - 4));
        return icon_or_blank(out, name, name + 3);
    }
    if (sc >= 30 && sc <= 39) {
        snprintf(name, sizeof name, "kb_%d", (sc - 29) % 10);
        return icon_or_blank(out, name, name + 3);
    }
    if (sc >= 58 && sc <= 69) {
        snprintf(name, sizeof name, "kb_f%d", sc - 57);
        return icon_or_blank(out, name, name + 3);
    }
    if (sc >= 104 && sc <= 115) {
        snprintf(name, sizeof name, "kb_f%d", sc - 91);
        return icon_or_blank(out, name, name + 3);
    }
    if (sc >= 89 && sc <= 98) {
        snprintf(name, sizeof name, "kb_kp_%d", sc == 98 ? 0 : sc - 88);
        snprintf(code, sizeof code, "KP%d", sc == 98 ? 0 : sc - 88);
        return icon_or_blank(out, name, code);
    }
    for (int i = 0; i < COUNT(k_keys); ++i)
        if (k_keys[i].code == sc) {
            snprintf(code, sizeof code, "K%d", sc);
            return icon_or_blank(out, k_keys[i].icon, code);
        }
    snprintf(code, sizeof code, "K%d", sc);
    return icon_or_blank(out, NULL, code);
}

/* ---- mouse ---- */
int steel_cap_for_mouse_button(int button, SteelCap *out) {
    char code[16];
    snprintf(code, sizeof code, "M%d", button);
    switch (button) {
    case 1: return icon_or_blank(out, "mouse_left", code);
    case 2: return icon_or_blank(out, "mouse_middle", code);
    case 3: return icon_or_blank(out, "mouse_right", code);
    case 4: return icon_or_blank(out, "mouse_4", code);
    case 5: return icon_or_blank(out, "mouse_5", code);
    case NATIVE_MOUSE_WHEEL_UP: return icon_or_blank(out, "mouse_wheel_up", "WHL+");
    case NATIVE_MOUSE_WHEEL_DOWN: return icon_or_blank(out, "mouse_wheel_down", "WHL-");
    default: return icon_or_blank(out, NULL, code);
    }
}

/* ---- gamepads: SDL gamepad button numbers, then axes ---- */
enum { PAD_BUTTONS = 21 };
static const char *const k_dpad[4] = {"pad_dpad_up", "pad_dpad_down", "pad_dpad_left", "pad_dpad_right"};
/* The keyboard family has no pad of its own: it shows pad inputs as Xbox (pad_family). */
static const char *const k_pad_buttons[INPUT_FAMILY_COUNT][PAD_BUTTONS] = {
    [INPUT_FAMILY_XBOX] = {"xbox_a", "xbox_b", "xbox_x", "xbox_y", "xbox_view", "xbox_guide", "xbox_menu",
                                "pad_stick_l_click", "pad_stick_r_click", "xbox_lb", "xbox_rb"},
    /* Switch: SDL names the face buttons by position, the pad labels them the Nintendo way. */
    [INPUT_FAMILY_SWITCH] = {"switch_b", "switch_a", "switch_y", "switch_x", "switch_minus", "switch_home",
                                  "switch_plus", "pad_stick_l_click", "pad_stick_r_click", "switch_l", "switch_r",
                                  NULL, NULL, NULL, NULL, "switch_capture"},
    [INPUT_FAMILY_PS4] = {"ps_cross", "ps_circle", "ps_square", "ps_triangle", "ps_create", "ps_home",
                               "ps_options", "pad_stick_l_click", "pad_stick_r_click", "ps_l1", "ps_r1", NULL, NULL,
                               NULL, NULL, NULL, NULL, NULL, NULL, NULL, "ps_touchpad"},
    [INPUT_FAMILY_LEGACY] = {"legacy_a", "legacy_b", "legacy_c_left", "legacy_c_up", NULL, NULL, "legacy_start", NULL, NULL,
                               "legacy_l", "legacy_r"},
};

/* The family whose pad names a family's pad inputs: the family itself, the Xbox names for the keyboard and for none. */
static InputFamily pad_family(InputFamily family) {
    return (unsigned)family >= INPUT_FAMILY_COUNT || family == INPUT_FAMILY_KBM ? INPUT_FAMILY_XBOX
                                                                                          : family;
}

int steel_cap_for_pad_button(InputFamily family, int button, SteelCap *out) {
    char code[16];
    snprintf(code, sizeof code, "B%d", button);
    family = pad_family(family);
    if (button >= 11 && button <= 14)
        return icon_or_blank(out, k_dpad[button - 11], code);
    if (button >= 0 && button < PAD_BUTTONS)
        return icon_or_blank(out, k_pad_buttons[family][button], code);
    return icon_or_blank(out, NULL, code);
}

int steel_cap_for_pad_axis(InputFamily family, int axis, int dir, SteelCap *out) {
    static const char *const triggers[INPUT_FAMILY_COUNT][2] = {
        [INPUT_FAMILY_XBOX] = {"xbox_lt", "xbox_rt"}, [INPUT_FAMILY_SWITCH] = {"switch_zl", "switch_zr"},
        [INPUT_FAMILY_PS4] = {"ps_l2", "ps_r2"},      [INPUT_FAMILY_LEGACY] = {"legacy_z", "legacy_z"},
    };
    static const char *const c_buttons[2][2] = {{"legacy_c_left", "legacy_c_right"}, {"legacy_c_up", "legacy_c_down"}};
    static const char *const names[4] = {"LS", "LS", "RS", "RS"};
    static const char *const sides[4][2] = {{"L", "R"}, {"U", "D"}, {"L", "R"}, {"U", "D"}};
    char code[16], name[STEEL_NAME_MAX];
    family = pad_family(family);
    if (axis == 4 || axis == 5)
        return icon_or_blank(out, triggers[family][axis - 4], axis == 4 ? "LT" : "RT");
    if (axis >= 0 && axis < 4) {
        const int side = dir > 0 ? 1 : 0;
        if (family == INPUT_FAMILY_LEGACY) {
            if (axis >= 2)
                return icon_or_blank(out, c_buttons[axis - 2][side], "C");
            return icon_or_blank(out, "legacy_stick", "LS");
        }
        snprintf(code, sizeof code, "%s-%s", names[axis], sides[axis][side]);
        snprintf(name, sizeof name, "pad_stick_%c_%s", axis < 2 ? 'l' : 'r',
                 axis % 2 ? (side ? "down" : "up") : (side ? "right" : "left"));
        return icon_or_blank(out, name, code);
    }
    snprintf(code, sizeof code, "A%d%c", axis, dir > 0 ? '+' : '-');
    return icon_or_blank(out, NULL, code);
}

int steel_cap_for_bind(InputFamily family, const NativeBind *b, SteelCap *out) {
    char code[16];
    memset(out, 0, sizeof *out);
    if (!b)
        return -1;
    switch (b->kind) {
    case NATIVE_BIND_KEY: return steel_cap_for_key(b->code, out);
    case NATIVE_BIND_PAD_BUTTON: return steel_cap_for_pad_button(family, b->code, out);
    case NATIVE_BIND_PAD_AXIS: return steel_cap_for_pad_axis(family, b->code, b->dir, out);
    case NATIVE_BIND_MOUSE_BUTTON: return steel_cap_for_mouse_button(b->code, out);
    case NATIVE_BIND_MOUSE_LOOK:
        snprintf(code, sizeof code, "M-%c", b->code ? (b->dir > 0 ? 'D' : 'U') : (b->dir > 0 ? 'R' : 'L'));
        return icon_or_blank(out, b->code ? (b->dir > 0 ? "mouse_look_down" : "mouse_look_up")
                                          : (b->dir > 0 ? "mouse_look_right" : "mouse_look_left"),
                             code);
    default: return -1;
    }
}

void steel_cap_for_prompt(InputFamily family, PromptGlyph glyph, SteelCap *out) {
    icon_or_blank(out, button_icon_cap_name(family, glyph), button_icon_label(family, glyph));
}

/* The menu action each prompt glyph stands for, or -1 where the game's text names a pad button with no menu action. */
static int menu_action_for_glyph(PromptGlyph glyph) {
    switch (glyph) {
    case PROMPT_CONFIRM: return NATIVE_ACT_MENU_CONFIRM;
    case PROMPT_BACK: return NATIVE_ACT_MENU_BACK;
    case PROMPT_START: return NATIVE_ACT_MENU_PAUSE;
    default: return -1;
    }
}

int steel_cap_for_player(int present, InputFamily family, PromptGlyph glyph,
                              const NativePlayerBinds *binds, SteelCap *out, PromptNoun *noun) {
    if (!present)
        return 0;
    const int keyboard = family == INPUT_FAMILY_KBM;
    const int action = binds ? menu_action_for_glyph(glyph) : -1;
    if (action >= 0) {
        /* Slots run keyboard, gamepad, mouse, primary before secondary: the keyboard family reads its keys then its
         * mouse buttons, a pad its own gamepad slots. */
        for (int slot = 0; slot < NATIVE_SLOT_COUNT; ++slot) {
            const NativeBind *bind = &binds->slot[action][slot];
            if ((IN_BindSlotDevice(slot) == NATIVE_DEV_GAMEPAD) == keyboard || bind->kind == NATIVE_BIND_NONE)
                continue;
            if (steel_cap_for_bind(family, bind, out) >= 0) {
                if (noun)
                    *noun = bind->kind == NATIVE_BIND_KEY ? PROMPT_NOUN_KEY : PROMPT_NOUN_BUTTON;
                return 1;
            }
        }
    }
    steel_cap_for_prompt(family, glyph, out);
    if (noun)
        *noun = keyboard ? PROMPT_NOUN_KEY : PROMPT_NOUN_BUTTON;
    return 1;
}

/* ---- raster ---- */
static const SteelIconRec *icon_rec(const char *name) {
    for (int i = 0; i < need_pack()->icon_count; ++i)
        if (!strcmp(need_pack()->icons[i].name, name))
            return &need_pack()->icons[i];
    return NULL;
}

static int text_width(const char *code) {
    int w = 0;
    for (const char *p = code; *p; ++p) {
        const SteelGlyphRec *g = glyph_of(*p);
        w += (g ? g->w : 0) + (p != code);
    }
    return w;
}

void steel_cap_size(const SteelCap *cap, int *w, int *h) {
    const SteelIconRec *rec = cap->icon[0] ? icon_rec(cap->icon) : NULL;
    if (h)
        *h = STEEL_CAP_H;
    if (w)
        *w = rec ? rec->w : text_width(cap->code) + 8;
}

int steel_cap_inline_trail_gap(const SteelCap *cap, int glyph_spacing) {
    int w = 0, h = 0;
    if (!cap)
        return 0;
    steel_cap_size(cap, &w, &h);
    return steel_cap_trail_gap_for_width(w, glyph_spacing);
}

/* Base resolution cap, 13 rows, clear where nothing is drawn. */
static void render_base(const SteelCap *cap, uint8_t *px, int w) {
    const SteelPack *p = need_pack();
    const SteelIconRec *rec = cap->icon[0] ? icon_rec(cap->icon) : NULL;
    memset(px, 0, (size_t)w * STEEL_CAP_H * 4u);
    if (rec) {
        for (int y = 0; y < rec->h; ++y)
            memcpy(px + (size_t)y * w * 4u, p->atlas + ((size_t)(rec->y + y) * p->atlas_w + rec->x) * 4u,
                   (size_t)rec->w * 4u);
        return;
    }
    for (int y = 0; y < STEEL_CAP_H; ++y) {
        for (int x = 0; x < w; ++x) {
            const uint8_t *src;
            if (x < p->left_w)
                src = p->left + ((size_t)y * p->left_w + x) * 4u;
            else if (x >= w - p->right_w)
                src = p->right + ((size_t)y * p->right_w + (x - (w - p->right_w))) * 4u;
            else
                src = p->mid + (size_t)y * p->mid_w * 4u + (size_t)((x - p->left_w) % p->mid_w) * 4u;
            memcpy(px + ((size_t)y * w + x) * 4u, src, 4u);
        }
    }
    const int tw = text_width(cap->code);
    int x0 = (w - tw) / 2;
    for (int pass = 0; pass < 2; ++pass) {
        const uint8_t *tone = pass ? p->ink : p->shade;
        int x = x0;
        for (const char *c = cap->code; *c; ++c) {
            const SteelGlyphRec *g = glyph_of(*c);
            if (!g)
                continue;
            for (int gy = 0; gy < p->font_h; ++gy)
                for (int gx = 0; gx < g->w; ++gx) {
                    const uint8_t *f = p->font + ((size_t)gy * p->font_w + g->x + gx) * 4u;
                    const int y = 3 + gy + (pass ? 0 : 1);
                    if (f[3] && y < STEEL_CAP_H && x + gx < w) {
                        uint8_t *d = px + ((size_t)y * w + x + gx) * 4u;
                        d[0] = tone[0], d[1] = tone[1], d[2] = tone[2], d[3] = f[3];
                    }
                }
            x += g->w + 1;
        }
    }
}

void steel_cap_render(const SteelCap *cap, uint8_t *dst, int stride, int scale) {
    uint8_t base[STEEL_CAP_MAX_W * STEEL_CAP_H * 4];
    int w, h;
    if (!cap || !dst || scale < 1)
        return;
    steel_cap_size(cap, &w, &h);
    if (w > STEEL_CAP_MAX_W)
        w = STEEL_CAP_MAX_W;
    render_base(cap, base, w);
    for (int y = 0; y < h * scale; ++y)
        for (int x = 0; x < w * scale; ++x) {
            const uint8_t *s = base + ((size_t)(y / scale) * w + x / scale) * 4u;
            if (s[3])
                memcpy(dst + ((size_t)y * stride + x) * 4u, s, 4u);
        }
}

/**
 * Writes the image key of a cap.
 * @param cap the cap
 * @param key the key buffer of STEEL_CAP_KEY_MAX bytes
 * @return 0 on success, -1 for a missing argument or a blank cap with no code
 */
int steel_cap_key(const SteelCap *cap, char key[STEEL_CAP_KEY_MAX]) {
    if (!cap || !key)
        return -1;
    if (cap->icon[0]) {
        snprintf(key, STEEL_CAP_KEY_MAX, "cap/%s", cap->icon);
        return 0;
    }
    if (!cap->code[0])
        return -1;
    snprintf(key, STEEL_CAP_KEY_MAX, "cap/%c%s", MWUI_LITERAL_PREFIX, cap->code);
    return 0;
}

/**
 * Reads a key written by steel_cap_key back into a cap.
 * @param key the image key
 * @param out the cap to fill
 * @return 0 on success, -1 when the key is not a cap key or names an icon the pack lacks
 */
int steel_cap_from_key(const char *key, SteelCap *out) {
    if (!key || !out || strncmp(key, "cap/", 4) != 0 || !key[4])
        return -1;
    memset(out, 0, sizeof *out);
    if (key[4] == MWUI_LITERAL_PREFIX) {
        if (!key[5] || strlen(key + 5) > STEEL_CODE_MAX)
            return -1;
        snprintf(out->code, sizeof out->code, "%s", key + 5);
        return 0;
    }
    if (strlen(key + 4) >= STEEL_NAME_MAX || !steel_icon_exists(key + 4))
        return -1;
    set_icon(out, key + 4);
    return 0;
}

/**
 * Fills an MWUI_IMAGE node that shows the cap.
 * @param cap the cap
 * @param node the node to fill
 * @param key the key storage the node points at
 * @return 0 on success, -1 for a missing argument
 */
int steel_cap_node(const SteelCap *cap, MwuiNode *node, char key[STEEL_CAP_KEY_MAX]) {
    int w, h;
    if (!cap || !node || steel_cap_key(cap, key) != 0)
        return -1;
    steel_cap_size(cap, &w, &h);
    *node = (MwuiNode){.kind = MWUI_IMAGE, .text_key = key, .min_w = (float)w, .min_h = (float)h};
    return 0;
}
