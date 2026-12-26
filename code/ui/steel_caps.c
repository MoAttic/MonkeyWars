/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "steel_caps.h"
#include "steel_pack.h"
#include <ctype.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/**
 * The pack in use.
 * @behavior Returns the pack SteelPack_Load made current.
 * @invariant A lookup before the pack is loaded is a stop that says so, never a blank cap.
 */
static const SteelPack *need_pack(void)
{
    const SteelPack *pack = SteelPack_Current();
    if (!pack) {
        (void)fputs("steel caps: the button pack is not loaded\n", stderr);
        abort();
    }
    return pack;
}

#define COUNT(a) ((int)(sizeof(a) / sizeof *(a)))

/* ---- names ---- */
static void set_icon(SteelCap *c, const char *name) {
    memset(c, 0, sizeof *c);
    (void)snprintf(c->icon, sizeof c->icon, "%s", name); /* only a name the pack holds arrives, all fit */
}

int steel_icon_exists(const char *name) {
    if (!name)
        return 0;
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
    if (!out)
        return;
    memset(out, 0, sizeof *out);
    int follow = 0; /* UTF-8 bytes still owed to the character already counted */
    for (const char *p = text ? text : ""; *p && n < STEEL_CODE_MAX; ++p) {
        const unsigned char byte = (unsigned char)*p;
        if (follow > 0 && (byte & 0xC0u) == 0x80u) {
            --follow;
            continue;
        }
        if (byte >= 0xF0u)
            follow = 3;
        else if (byte >= 0xE0u)
            follow = 2;
        else
            follow = byte >= 0xC0u ? 1 : 0;
        char ch = (char)toupper(byte);
        out->code[n++] = glyph_of(ch) ? ch : '?';
    }
    if (!n)
        out->code[0] = '?';
}

/* A pack icon when the name is in the pack, else a blank cap with the fallback code. */
static int icon_or_blank(SteelCap *out, const char *name, const char *fallback) {
    if (!out)
        return -1;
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
        (void)snprintf(name, sizeof name, "kb_%c", 'a' + (sc - 4));
        return icon_or_blank(out, name, name + 3);
    }
    if (sc >= 30 && sc <= 39) {
        (void)snprintf(name, sizeof name, "kb_%d", (sc - 29) % 10);
        return icon_or_blank(out, name, name + 3);
    }
    if (sc >= 58 && sc <= 69) {
        (void)snprintf(name, sizeof name, "kb_f%d", sc - 57);
        return icon_or_blank(out, name, name + 3);
    }
    if (sc >= 104 && sc <= 115) {
        (void)snprintf(name, sizeof name, "kb_f%d", sc - 91);
        return icon_or_blank(out, name, name + 3);
    }
    if (sc >= 89 && sc <= 98) {
        (void)snprintf(name, sizeof name, "kb_kp_%d", sc == 98 ? 0 : sc - 88);
        (void)snprintf(code, sizeof code, "KP%d", sc == 98 ? 0 : sc - 88);
        return icon_or_blank(out, name, code);
    }
    (void)snprintf(code, sizeof code, "K%d", sc);
    for (int i = 0; i < COUNT(k_keys); ++i)
        if (k_keys[i].code == sc)
            return icon_or_blank(out, k_keys[i].icon, code);
    return icon_or_blank(out, NULL, code);
}

/* ---- mouse ---- */
int steel_cap_for_mouse_button(int button, SteelCap *out) {
    char code[16];
    (void)snprintf(code, sizeof code, "M%d", button);
    switch (button) {
    case 1: return icon_or_blank(out, "mouse_left", code);
    case 2: return icon_or_blank(out, "mouse_middle", code);
    case 3: return icon_or_blank(out, "mouse_right", code);
    case 4: return icon_or_blank(out, "mouse_4", code);
    case 5: return icon_or_blank(out, "mouse_5", code);
    case IN_CODE_WHEEL_UP: return icon_or_blank(out, "mouse_wheel_up", "WHL+");
    case IN_CODE_WHEEL_DOWN: return icon_or_blank(out, "mouse_wheel_down", "WHL-");
    default: return icon_or_blank(out, NULL, code);
    }
}

/* ---- gamepads: SDL gamepad button numbers, then axes ---- */
enum { PAD_BUTTONS = 21 };
static const char *const k_dpad[4] = {"pad_dpad_up", "pad_dpad_down", "pad_dpad_left", "pad_dpad_right"};
/* The keyboard family has no pad of its own: it shows pad inputs as Xbox (pad_family). The generic family has no art and
 * no row here: its buttons are blank caps of MoTech's numbered labels. */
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
    (void)snprintf(code, sizeof code, "B%d", button);
    family = pad_family(family);
    if (family == INPUT_FAMILY_GENERIC) {
        /* A generic joystick numbers its buttons and the pack has no art for them: a blank cap of MoTech's label. */
        const char *label = motech_prompt_physical_label(MOTECH_PROMPT_GENERIC, button);
        return icon_or_blank(out, NULL, label ? label : code);
    }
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
        return icon_or_blank(out, triggers[family][axis - 4], axis == 4 ? "LT" : "RT"); /* generic: no art, blank cap */
    if (axis >= 0 && axis < 4) {
        const int side = dir > 0 ? 1 : 0;
        if (family == INPUT_FAMILY_LEGACY) {
            if (axis >= 2)
                return icon_or_blank(out, c_buttons[axis - 2][side], "C");
            return icon_or_blank(out, "legacy_stick", "LS");
        }
        (void)snprintf(code, sizeof code, "%s-%s", names[axis], sides[axis][side]);
        const char *direction;
        if (axis % 2)
            direction = side ? "down" : "up";
        else
            direction = side ? "right" : "left";
        (void)snprintf(name, sizeof name, "pad_stick_%c_%s", axis < 2 ? 'l' : 'r', direction);
        return icon_or_blank(out, name, code);
    }
    (void)snprintf(code, sizeof code, "A%d%c", axis, dir > 0 ? '+' : '-');
    return icon_or_blank(out, NULL, code);
}

int steel_cap_for_key_name(const char *name, SteelCap *out) {
    char icon[STEEL_NAME_MAX];
    if (!out)
        return -1;
    memset(out, 0, sizeof *out);
    if (!name || !*name)
        return -1;
    if (!strncmp(name, "mouse", 5) && name[5] >= '1' && name[5] <= '9' && !name[6]) {
        int button = name[5] - '0';
        /* Quake key names map mouse2 to right (SDL button 3) and mouse3 to middle (SDL button 2). */
        if (button == 2)
            button = 3;
        else if (button == 3)
            button = 2;
        return steel_cap_for_mouse_button(button, out);
    }
    const int n = snprintf(icon, sizeof icon, "kb_%s", name);
    /* A name too long for any icon is never cut to one that might exist. */
    return icon_or_blank(out, n > 0 && (size_t)n < sizeof icon ? icon : NULL, name);
}

void steel_cap_for_prompt(InputFamily family, PromptGlyph glyph, SteelCap *out) {
    icon_or_blank(out, button_icon_cap_name(family, glyph), button_icon_label(family, glyph));
}

/* The menu target each prompt glyph stands for, or -1 where the game's text names a pad button with no menu target. */
static int menu_target_for_glyph(PromptGlyph glyph) {
    switch (glyph) {
    case PROMPT_CONFIRM: return IN_MENU_CONFIRM;
    case PROMPT_BACK: return IN_MENU_BACK;
    default: return -1;
    }
}

int steel_cap_for_player(int present, InputFamily family, PromptGlyph glyph, const MoTechConfig *config,
                         SteelCap *out, PromptNoun *noun) {
    if (!present || !out)
        return 0;
    const int keyboard = family == INPUT_FAMILY_KBM;
    const int target = keyboard && config ? menu_target_for_glyph(glyph) : -1;
    if (target >= 0) {
        /* The keyboard family reads the keys the config binds to the menu target, first bound key first. */
        const char *names[STEEL_BIND_KEYS_MAX];
        const size_t count = IN_KeymapMenuKeysFor(config, target, names, STEEL_BIND_KEYS_MAX);
        for (size_t i = 0; i < count; ++i) {
            if (steel_cap_for_key_name(names[i], out) >= 0) {
                if (noun)
                    *noun = strncmp(names[i], "mouse", 5) ? PROMPT_NOUN_KEY : PROMPT_NOUN_BUTTON;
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
    if (!cap) {
        if (w)
            *w = 0;
        if (h)
            *h = 0;
        return;
    }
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
    if (!cap || !dst || scale < 1 || scale > INT_MAX / STEEL_CAP_MAX_W)
        return;
    steel_cap_size(cap, &w, &h);
    if (w > STEEL_CAP_MAX_W)
        w = STEEL_CAP_MAX_W;
    if (stride < w * scale)
        return; /* rows of the picture would run into each other */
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
        (void)snprintf(key, STEEL_CAP_KEY_MAX, "cap/%s", cap->icon); /* STEEL_CAP_KEY_MAX holds any icon name */
        return 0;
    }
    if (!cap->code[0])
        return -1;
    (void)snprintf(key, STEEL_CAP_KEY_MAX, "cap/%c%s", MWUI_LITERAL_PREFIX, cap->code);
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
        (void)snprintf(out->code, sizeof out->code, "%s", key + 5); /* the length was checked above */
        return 0;
    }
    if (strlen(key + 4) >= STEEL_NAME_MAX || !steel_icon_exists(key + 4))
        return -1;
    set_icon(out, key + 4);
    return 0;
}

/* The editor's pad numbering: the icon of each of the 26 pad inputs, nullptr where the pack has none. Index 16 to 25 are
 * stick directions and triggers, drawn through steel_cap_for_pad_axis. */
static const char *const k_binding_pads[16] = {
    "xbox_a", "xbox_b", "xbox_x", "xbox_y", "xbox_view", "xbox_menu", "pad_stick_l_click", "pad_stick_r_click",
    "xbox_lb", "xbox_rb", "pad_dpad_up", "pad_dpad_down", "pad_dpad_left", "pad_dpad_right", "xbox_guide", NULL,
};

/* Reads "pad" and decimal digits, nothing else: no sign, no space. A number past the table stops growing, so no count of
 * digits wraps back into it. */
static bool pad_number(const char *key, unsigned *number)
{
    if (strncmp(key, "pad", 3) != 0 || !key[3])
        return false;
    unsigned v = 0;
    for (const char *p = key + 3; *p; ++p) {
        if (*p < '0' || *p > '9')
            return false;
        if (v < 1000u)
            v = v * 10u + (unsigned)(*p - '0');
    }
    *number = v;
    return true;
}

/**
 * Resolves the cap of one binding key name.
 * @param binding_key the key as the Bindings editor lists it
 * @param out the cap to fill
 * @return 1 for a pack icon, 0 for a blank cap, -1 for an empty or missing key
 */
int steel_cap_for_binding(const char *binding_key, SteelCap *out)
{
    unsigned pad = 0;
    if (!out)
        return -1;
    memset(out, 0, sizeof *out);
    if (!binding_key || !*binding_key)
        return -1;
    if (!pad_number(binding_key, &pad))
        return steel_cap_for_key_name(binding_key, out);
    if (pad < 16)
        return icon_or_blank(out, k_binding_pads[pad], pad == 15 ? "MISC" : binding_key);
    if (pad < 24) {
        const int axis = (int)(pad - 16) / 2;
        return steel_cap_for_pad_axis(INPUT_FAMILY_XBOX, axis, (pad & 1u) != 0 ? 1 : -1, out);
    }
    if (pad < 26)
        return steel_cap_for_pad_axis(INPUT_FAMILY_XBOX, (int)pad - 20, 1, out);
    return icon_or_blank(out, NULL, binding_key);
}

/* One composed cap the emitter keeps: its key, its pixels and the image the renderer is handed. */
typedef struct {
    char key[STEEL_CAP_KEY_MAX];
    uint8_t *px;
    MoTechImage image;
} EmitSlot;

enum { EMIT_SCALE = 4 };
static EmitSlot emit_slots[STEEL_EMIT_SLOTS];
static int emit_used;

/* Declared here and in steel_pack.c, its one caller. */
void steel_cap_emit_forget(void);

/**
 * Drops every composed cap, so the next draw of each composes it from the pack in use.
 */
void steel_cap_emit_forget(void)
{
    for (int i = 0; i < emit_used; ++i)
        free(emit_slots[i].px);
    memset(emit_slots, 0, sizeof emit_slots);
    emit_used = 0;
}

/**
 * Finds or composes the kept picture of a cap.
 * @param cap the cap
 * @param status receives MOTECH_OK or the refusal
 * @return the slot, or NULL with *status set
 */
static EmitSlot *emit_slot(const SteelCap *cap, int *status)
{
    char key[STEEL_CAP_KEY_MAX] = {0};
    if (steel_cap_key(cap, key) != 0) {
        *status = MOTECH_ERR_INVALID;
        return NULL;
    }
    for (int i = 0; i < emit_used; ++i)
        if (!strcmp(emit_slots[i].key, key))
            return &emit_slots[i];
    if (emit_used >= STEEL_EMIT_SLOTS) {
        *status = MOTECH_ERR_NOMEM;
        return NULL;
    }
    int w, h;
    steel_cap_size(cap, &w, &h);
    if (w > STEEL_CAP_MAX_W)
        w = STEEL_CAP_MAX_W;
    const int px_w = w * EMIT_SCALE, px_h = h * EMIT_SCALE;
    uint8_t *px = calloc((size_t)px_w * (size_t)px_h, 4);
    if (!px) {
        *status = MOTECH_ERR_NOMEM;
        return NULL;
    }
    steel_cap_render(cap, px, px_w, EMIT_SCALE);
    EmitSlot *slot = &emit_slots[emit_used++];
    memcpy(slot->key, key, sizeof slot->key);
    slot->px = px;
    slot->image = (MoTechImage){(uint32_t)px_w, (uint32_t)px_h, px};
    return slot;
}

/**
 * Draws a cap as one quad fitted inside a rect.
 * @param cap the cap
 * @param r the renderer
 * @param dst the rect to fit the cap in
 * @param tint the color the cap is multiplied by
 * @return MOTECH_OK or a negative MoTechStatus
 */
int steel_cap_emit(const SteelCap *cap, const MoTechRendererApi *r, MoTechRect dst, MoTechColor tint)
{
    if (!cap || !r || !r->draw_quad || !isfinite(dst.x) || !isfinite(dst.y) || !isfinite(dst.w) || !isfinite(dst.h) ||
        dst.w <= 0.0f || dst.h <= 0.0f)
        return MOTECH_ERR_INVALID;
    int status = MOTECH_OK;
    EmitSlot *slot = emit_slot(cap, &status);
    if (!slot)
        return status;
    const float sx = dst.w / (float)slot->image.width, sy = dst.h / (float)slot->image.height;
    const float scale = sx < sy ? sx : sy;
    const float w = (float)slot->image.width * scale, h = (float)slot->image.height * scale;
    const MoTechQuad quad = {
        .dst = {dst.x + (dst.w - w) * 0.5f, dst.y + (dst.h - h) * 0.5f, w, h},
        .src = {0.0f, 0.0f, (float)slot->image.width, (float)slot->image.height},
        .image = &slot->image,
        .color = tint,
    };
    return r->draw_quad(r->self, &quad);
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
