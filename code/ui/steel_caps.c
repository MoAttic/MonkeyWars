/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "steel_caps.h"
#include "steel_pack.h"
#include <limits.h>
#include <math.h>
#include <stdarg.h>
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
        if (fputs("steel caps: the button pack is not loaded\n", stderr) == EOF)
            abort();
        abort();
    }
    return pack;
}

#define COUNT(a) ((int)(sizeof(a) / sizeof *(a)))

/**
 * Formats a name or code into its buffer. Every caller sizes the buffer for its longest text, so a text that does not
 * fit is a broken invariant and stops the process.
 * @param out the buffer
 * @param room its size
 * @param format the printf format
 */
[[gnu::format(printf, 3, 4)]] static void put_text(char *out, size_t room, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    const int written = vsnprintf(out, room, format, args);
    va_end(args);
    if (written < 0 || (size_t)written >= room)
        abort();
}

/* ---- names ---- */
static void set_icon(SteelCap *c, const char *name) {
    memset(c, 0, sizeof *c);
    put_text(c->icon, sizeof c->icon, "%s", name); /* only a name the pack holds arrives, all fit */
}

/* The place of an icon in the pack's table, or -1 when the pack lacks it. */
static int icon_index(const SteelPack *pack, const char *name)
{
    for (int i = 0; i < pack->icon_count; ++i)
        if (!strcmp(pack->icons[i].name, name))
            return i;
    return -1;
}

int steel_icon_exists(const char *name) {
    return name && icon_index(need_pack(), name) >= 0;
}

/** The character that stands for broken UTF-8. */
enum { BROKEN_CHAR = 0xFFFD };

/** The bytes that follow a lead byte, or -1 for a byte that leads nothing. */
static int bytes_after(unsigned char lead)
{
    if (lead < 0x80u)
        return 0;
    if (lead < 0xC2u || lead > 0xF4u)
        return -1;
    if (lead < 0xE0u)
        return 1;
    return lead < 0xF0u ? 2 : 3;
}

uint32_t steel_next_char(const char **text)
{
    static const uint32_t least[] = {0u, 0x80u, 0x800u, 0x10000u};
    static const uint8_t lead_bits[] = {0x7Fu, 0x1Fu, 0x0Fu, 0x07u};
    const char *at = *text;
    const unsigned char lead = (unsigned char)*at++;
    const int after = bytes_after(lead);
    uint32_t value = after < 0 ? 0u : (uint32_t)lead & lead_bits[after];
    int read = 0;
    for (; read < after && ((unsigned char)*at & 0xC0u) == 0x80u; ++read)
        value = (value << 6u) | ((unsigned char)*at++ & 0x3Fu);
    *text = at;
    if (after < 0 || read < after)
        return BROKEN_CHAR;
    return value < least[after] ? BROKEN_CHAR : value;
}

/** Appends a character as UTF-8 and ends the text there. The room is the caller's to know. */
static void append_char(char *text, uint32_t ch)
{
    static const uint8_t leads[] = {0x00u, 0xC0u, 0xE0u, 0xF0u};
    int after = 0;
    if (ch >= 0x80u)
        after = ch < 0x800u ? 1 : 2;
    if (ch >= 0x10000u)
        after = 3;
    text += strlen(text);
    *text++ = (char)(leads[after] | (ch >> (6u * (unsigned)after)));
    while (after-- > 0)
        *text++ = (char)(0x80u | ((ch >> (6u * (unsigned)after)) & 0x3Fu));
    *text = '\0';
}

/** The capital of a letter of ASCII or Latin-1, any other character as it is. */
static uint32_t capital_of(uint32_t ch)
{
    if (ch == 0xF7u)
        return ch; /* the division sign stands among the accented letters */
    const bool ascii = ch >= 'a' && ch <= 'z';
    const bool accented = ch >= 0xE0u && ch <= 0xFEu;
    return ascii || accented ? ch - 0x20u : ch;
}

static const SteelGlyphRec *glyph_of(const SteelPack *pack, uint32_t ch)
{
    for (int i = 0; i < pack->glyph_count; ++i)
        if (pack->glyphs[i].ch == ch)
            return &pack->glyphs[i];
    return NULL;
}

/** The columns a word takes. The last column of a letter is the gap to the next one, so the word ends one before it. */
static int text_width(const SteelPack *pack, const char *word)
{
    int w = 0;
    for (const char *p = word; *p;) {
        const SteelGlyphRec *g = glyph_of(pack, steel_next_char(&p));
        w += g ? g->w : 0;
    }
    return w > 0 ? w - 1 : 0;
}

/** The width of a cap drawn for a word, whatever the word is. */
static int drawn_width(const SteelPack *pack, SteelStyle style, const char *word)
{
    const SteelSlices *slices = &pack->slices[style];
    const int w = text_width(pack, word) + 2 * slices->pad;
    return w < slices->least_w ? slices->least_w : w;
}

int steel_word_width(const SteelPack *pack, SteelStyle style, const char *word)
{
    int length = 0;
    for (const char *p = word; *p; ++length)
        if (!glyph_of(pack, steel_next_char(&p)))
            return 0;
    const int w = drawn_width(pack, style, word);
    const bool held = length > 0 && length <= STEEL_CODE_MAX;
    return held && w <= STEEL_CAP_MAX_W ? w : 0;
}

/** The drawn key of any text in one pack. */
static void key_of_text(const SteelPack *pack, const char *text, SteelCap *out)
{
    memset(out, 0, sizeof *out);
    const char *p = text ? text : "";
    for (int n = 0; *p && n < STEEL_CODE_MAX; ++n) {
        const uint32_t ch = capital_of(steel_next_char(&p));
        const size_t length = strlen(out->code);
        append_char(out->code, glyph_of(pack, ch) ? ch : '?');
        if (drawn_width(pack, STEEL_STYLE_KEY, out->code) > STEEL_CAP_MAX_W) {
            out->code[length] = '\0';
            break;
        }
    }
    if (!out->code[0])
        out->code[0] = '?';
}

void steel_cap_blank(const char *text, SteelCap *out) {
    if (out)
        key_of_text(need_pack(), text, out);
}

/* The cap of a pack icon. Every name a lookup gives is in k_icon_names, which the pack holds. */
static int put_icon(SteelCap *out, const char *name) {
    if (!out)
        return -1;
    set_icon(out, name);
    return 1;
}

/* The drawn key of a label. */
static int put_word(SteelCap *out, const char *text) {
    if (!out)
        return -1;
    steel_cap_blank(text, out);
    return 0;
}

/* The icon where a pad has one, else the label. */
static int put_either(SteelCap *out, const char *name, const char *label) {
    return name ? put_icon(out, name) : put_word(out, label);
}

/* ---- the names of the pack ---- */
static const char *const k_icon_names[] = {
    "mouse_left", "mouse_right", "mouse_middle", "mouse_wheel_up", "mouse_wheel_down",
    "mouse_look_up", "mouse_look_down", "mouse_look_left", "mouse_look_right", "mouse_4",
    "mouse_5", "legacy_a", "legacy_b", "legacy_z", "legacy_start",
    "legacy_c_up", "legacy_c_down", "legacy_c_left", "legacy_c_right", "legacy_l",
    "legacy_r", "legacy_stick", "legacy_stick_up", "legacy_stick_down", "legacy_stick_left",
    "legacy_stick_right", "legacy_dpad", "legacy_dpad_up", "legacy_dpad_down", "legacy_dpad_left",
    "legacy_dpad_right", "xbox_a", "xbox_b", "xbox_x", "xbox_y",
    "xbox_lb", "xbox_rb", "xbox_lt", "xbox_rt", "xbox_view",
    "xbox_menu", "xbox_guide", "xbox_share", "ps_cross", "ps_circle",
    "ps_square", "ps_triangle", "ps_l1", "ps_r1", "ps_l2",
    "ps_r2", "ps_create", "ps_options", "ps_touchpad", "ps_home",
    "switch_a", "switch_b", "switch_x", "switch_y", "switch_l",
    "switch_r", "switch_zl", "switch_zr", "switch_plus", "switch_minus",
    "switch_home", "switch_capture", "pad_stick_l", "pad_stick_l_click", "pad_stick_l_up",
    "pad_stick_l_down", "pad_stick_l_left", "pad_stick_l_right", "pad_stick_r", "pad_stick_r_click",
    "pad_stick_r_up", "pad_stick_r_down", "pad_stick_r_left", "pad_stick_r_right", "pad_dpad",
    "pad_dpad_up", "pad_dpad_down", "pad_dpad_left", "pad_dpad_right",
};

/* ---- keyboard: USB usage numbers, the scancode numbering of SDL ---- */
/* The word each key shows, by its scancode and by the name the config binds. A key that is not here shows its name. */
static const struct { int code; const char *name, *word; } k_keys[] = {
    {40, "enter", "ENTER"}, {41, "escape", "ESC"}, {42, "backspace", "BKSP"}, {43, "tab", "TAB"},
    {44, "space", "SPACE"}, {45, "minus", "-"}, {46, "equals", "="}, {47, "leftbracket", "["},
    {48, "rightbracket", "]"}, {49, "backslash", "\\"}, {51, "semicolon", ";"}, {52, "apostrophe", "'"},
    {52, "quote", "'"}, {53, "grave", "`"}, {54, "comma", ","}, {55, "period", "."},
    {56, "slash", "/"}, {57, "capslock", "CAPS"}, {70, "printscreen", "PRINT"}, {71, "scrolllock", "SCROLL"},
    {72, "pause", "PAUSE"}, {73, "insert", "INS"}, {74, "home", "HOME"}, {75, "pageup", "PGUP"},
    {76, "delete", "DEL"}, {77, "end", "END"}, {78, "pagedown", "PGDN"}, {79, "right", "\u2192"},
    {80, "left", "\u2190"}, {81, "down", "\u2193"}, {82, "up", "\u2191"}, {83, "numlock", "NUM LOCK"},
    {84, "kp_divide", "NUM /"}, {85, "kp_multiply", "NUM *"}, {86, "kp_minus", "NUM -"}, {87, "kp_plus", "NUM +"},
    {88, "kp_enter", "NUM ENTER"}, {89, "kp_1", "NUM 1"}, {90, "kp_2", "NUM 2"}, {91, "kp_3", "NUM 3"},
    {92, "kp_4", "NUM 4"}, {93, "kp_5", "NUM 5"}, {94, "kp_6", "NUM 6"}, {95, "kp_7", "NUM 7"},
    {96, "kp_8", "NUM 8"}, {97, "kp_9", "NUM 9"}, {98, "kp_0", "NUM 0"}, {99, "kp_period", "NUM ."},
    {103, "kp_equals", "NUM ="}, {101, "menu", "MENU"}, {224, "lctrl", "LCTRL"}, {225, "lshift", "LSHIFT"},
    {226, "lalt", "LALT"}, {227, "super", "WIN"}, {228, "rctrl", "RCTRL"}, {229, "rshift", "RSHIFT"},
    {230, "ralt", "RALT"}, {231, "super", "WIN"},
};

enum { KEY_CODES = 232, KEY_WORD_MAX = 16 }; /* one past the last scancode of a keyboard, and the room of its word */

/** Writes the word of a scancode. Returns false for a scancode no key has. */
static bool key_word(int sc, char word[KEY_WORD_MAX])
{
    if (sc >= 4 && sc <= 29)
        put_text(word, KEY_WORD_MAX, "%c", 'A' + (sc - 4));
    else if (sc >= 30 && sc <= 39)
        put_text(word, KEY_WORD_MAX, "%d", (sc - 29) % 10);
    else if (sc >= 58 && sc <= 69)
        put_text(word, KEY_WORD_MAX, "F%d", sc - 57);
    else if (sc >= 104 && sc <= 115)
        put_text(word, KEY_WORD_MAX, "F%d", sc - 91);
    else {
        for (int i = 0; i < COUNT(k_keys); ++i)
            if (k_keys[i].code == sc) {
                put_text(word, KEY_WORD_MAX, "%s", k_keys[i].word);
                return true;
            }
        return false;
    }
    return true;
}

int steel_cap_for_key(int sc, SteelCap *out) {
    char word[KEY_WORD_MAX];
    if (!key_word(sc, word))
        put_text(word, sizeof word, "K%d", sc);
    return put_word(out, word);
}

/** Whether the pack holds a name. */
static bool names_icon(const char *name)
{
    for (int i = 0; i < COUNT(k_icon_names); ++i)
        if (!strcmp(k_icon_names[i], name))
            return true;
    return false;
}

bool steel_pack_complete(const SteelPack *pack)
{
    for (int i = 0; i < COUNT(k_icon_names); ++i)
        if (icon_index(pack, k_icon_names[i]) < 0)
            return false;
    for (int i = 0; i < pack->icon_count; ++i)
        if (!names_icon(pack->icons[i].name))
            return false;
    for (int sc = 0; sc < KEY_CODES; ++sc) {
        char word[KEY_WORD_MAX];
        if (key_word(sc, word) && steel_word_width(pack, STEEL_STYLE_KEY, word) == 0)
            return false;
    }
    /* What an odd label is made of beside the letters and digits of the keys. */
    return glyph_of(pack, ' ') && glyph_of(pack, '?');
}

/* ---- mouse ---- */
int steel_cap_for_mouse_button(int button, SteelCap *out) {
    char code[16];
    put_text(code, sizeof code, "M%d", button);
    switch (button) {
    case 1: return put_icon(out, "mouse_left");
    case 2: return put_icon(out, "mouse_middle");
    case 3: return put_icon(out, "mouse_right");
    case 4: return put_icon(out, "mouse_4");
    case 5: return put_icon(out, "mouse_5");
    case IN_CODE_WHEEL_UP: return put_icon(out, "mouse_wheel_up");
    case IN_CODE_WHEEL_DOWN: return put_icon(out, "mouse_wheel_down");
    default: return put_word(out, code);
    }
}

/* ---- gamepads: SDL gamepad button numbers, then axes ---- */
enum { PAD_BUTTONS = 21 };
static const char *const k_dpad[4] = {"pad_dpad_up", "pad_dpad_down", "pad_dpad_left", "pad_dpad_right"};
static const char *const k_classic_dpad[4] = {"legacy_dpad_up", "legacy_dpad_down", "legacy_dpad_left",
                                              "legacy_dpad_right"};
/* The keyboard family has no pad of its own: it shows pad inputs as Xbox (pad_family). The generic family has no art and
 * no row here: its buttons are drawn keys of MoTech's numbered labels. */
static const char *const k_pad_buttons[INPUT_FAMILY_COUNT][PAD_BUTTONS] = {
    [INPUT_FAMILY_XBOX] = {"xbox_a", "xbox_b", "xbox_x", "xbox_y", "xbox_view", "xbox_guide", "xbox_menu",
                                "pad_stick_l_click", "pad_stick_r_click", "xbox_lb", "xbox_rb", NULL, NULL, NULL, NULL,
                                "xbox_share"},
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
    put_text(code, sizeof code, "B%d", button);
    family = pad_family(family);
    if (family == INPUT_FAMILY_GENERIC) {
        /* A generic joystick numbers its buttons and the pack has no art for them: a drawn key of MoTech's label. */
        const char *label = motech_prompt_physical_label(MOTECH_PROMPT_GENERIC, button);
        return put_word(out, label ? label : code);
    }
    if (button >= 11 && button <= 14)
        return put_icon(out, (family == INPUT_FAMILY_LEGACY ? k_classic_dpad : k_dpad)[button - 11]);
    if (button >= 0 && button < PAD_BUTTONS)
        return put_either(out, k_pad_buttons[family][button], code);
    return put_word(out, code);
}

int steel_cap_for_pad_axis(InputFamily family, int axis, int dir, SteelCap *out) {
    static const char *const triggers[INPUT_FAMILY_COUNT][2] = {
        [INPUT_FAMILY_XBOX] = {"xbox_lt", "xbox_rt"}, [INPUT_FAMILY_SWITCH] = {"switch_zl", "switch_zr"},
        [INPUT_FAMILY_PS4] = {"ps_l2", "ps_r2"},      [INPUT_FAMILY_LEGACY] = {"legacy_z", "legacy_z"},
    };
    static const char *const c_buttons[2][2] = {{"legacy_c_left", "legacy_c_right"}, {"legacy_c_up", "legacy_c_down"}};
    char code[16], name[STEEL_NAME_MAX];
    family = pad_family(family);
    if (axis == 4 || axis == 5)
        return put_either(out, triggers[family][axis - 4], axis == 4 ? "LT" : "RT"); /* generic: no art, a drawn key */
    if (axis >= 0 && axis < 4) {
        const int side = dir > 0 ? 1 : 0;
        if (family == INPUT_FAMILY_LEGACY && axis >= 2)
            return put_icon(out, c_buttons[axis - 2][side]);
        const char *direction;
        if (axis % 2)
            direction = side ? "down" : "up";
        else
            direction = side ? "right" : "left";
        if (family == INPUT_FAMILY_LEGACY)
            put_text(name, sizeof name, "legacy_stick_%s", direction);
        else
            put_text(name, sizeof name, "pad_stick_%c_%s", axis < 2 ? 'l' : 'r', direction);
        return put_icon(out, name);
    }
    put_text(code, sizeof code, "A%d%c", axis, dir > 0 ? '+' : '-');
    return put_word(out, code);
}

/* "mouse1" to "mouse9". */
static bool is_mouse_name(const char *name)
{
    if (strncmp(name, "mouse", 5) != 0)
        return false;
    const bool digit = name[5] >= '1' && name[5] <= '9';
    return digit && !name[6];
}

int steel_cap_for_key_name(const char *name, SteelCap *out) {
    if (!out)
        return -1;
    memset(out, 0, sizeof *out);
    if (!name || !*name)
        return -1;
    if (is_mouse_name(name)) {
        int button = name[5] - '0';
        /* Quake key names map mouse2 to right (SDL button 3) and mouse3 to middle (SDL button 2). */
        if (button == 2)
            button = 3;
        else if (button == 3)
            button = 2;
        return steel_cap_for_mouse_button(button, out);
    }
    for (int i = 0; i < COUNT(k_keys); ++i)
        if (!strcmp(k_keys[i].name, name))
            return put_word(out, k_keys[i].word);
    return put_word(out, name);
}

void steel_cap_for_prompt(InputFamily family, PromptGlyph glyph, SteelCap *out) {
    (void)put_either(out, button_icon_cap_name(family, glyph), button_icon_label(family, glyph));
}

/* The menu target each prompt glyph stands for, or -1 where the game's text names a pad button with no menu target. */
static int menu_target_for_glyph(PromptGlyph glyph) {
    switch (glyph) {
    case PROMPT_CONFIRM: return IN_MENU_CONFIRM;
    case PROMPT_BACK: return IN_MENU_BACK;
    case PROMPT_OPTION:
    case PROMPT_ACTION:
    case PROMPT_START:
    case PROMPT_RESPAWN:
    case PROMPT_BUMPER_L:
    case PROMPT_BUMPER_R:
    case PROMPT_COUNT:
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
static const SteelIconRec *icon_rec(const SteelPack *pack, const char *name) {
    const int at = icon_index(pack, name);
    return at < 0 ? NULL : &pack->icons[at];
}

/* The width of a cap of one pack on the 240 line grid. */
static int cap_width(const SteelPack *pack, const SteelCap *cap)
{
    const SteelIconRec *rec = cap->icon[0] ? icon_rec(pack, cap->icon) : NULL;
    return rec ? rec->w : drawn_width(pack, STEEL_STYLE_KEY, cap->code);
}

void steel_cap_size(const SteelCap *cap, int *w, int *h) {
    if (!cap) {
        if (w)
            *w = 0;
        if (h)
            *h = 0;
        return;
    }
    if (h)
        *h = STEEL_CAP_H;
    if (w)
        *w = cap_width(need_pack(), cap);
}

int steel_cap_inline_trail_gap(const SteelCap *cap, int glyph_spacing) {
    int w = 0, h = 0;
    if (!cap)
        return 0;
    steel_cap_size(cap, &w, &h);
    return steel_cap_trail_gap_for_width(w, glyph_spacing);
}

/** Lays one texel over another by its opacity. The colours are not multiplied by it. */
static void lay_texel(uint8_t *under, const uint8_t *over)
{
    const unsigned a = over[3], below = (under[3] * (255u - a) + 127u) / 255u, sum = a + below;
    if (sum == 0u)
        return;
    for (int c = 0; c < 3; ++c)
        under[c] = (uint8_t)((over[c] * a + under[c] * below + sum / 2u) / sum);
    under[3] = (uint8_t)sum;
}

/** The left end, the repeated middle and the right end of a drawn cap. */
static void render_slices(const SteelSlices *s, uint8_t *px, int w)
{
    for (int y = 0; y < STEEL_CAP_H; ++y) {
        for (int x = 0; x < w; ++x) {
            const uint8_t *row = s->mid + (size_t)y * (size_t)s->mid_w * 4u;
            int column = (x - s->left_w) % s->mid_w;
            if (x < s->left_w) {
                row = s->left + (size_t)y * (size_t)s->left_w * 4u;
                column = x;
            } else if (x >= w - s->right_w) {
                row = s->right + (size_t)y * (size_t)s->right_w * 4u;
                column = x - (w - s->right_w);
            }
            memcpy(px + ((size_t)y * (size_t)w + (size_t)x) * 4u, row + (size_t)column * 4u, 4u);
        }
    }
}

/** One letter over the cap, its left edge at x. */
static void render_glyph(const SteelPack *p, const SteelGlyphRec *g, uint8_t *px, int w, int x)
{
    for (int gy = 0; gy < STEEL_CAP_H; ++gy)
        for (int gx = 0; gx < g->w && x + gx < w; ++gx)
            lay_texel(px + ((size_t)gy * (size_t)w + (size_t)(x + gx)) * 4u,
                      p->font + ((size_t)gy * (size_t)p->font_w + (size_t)(g->x + gx)) * 4u);
}

/** The word of a drawn cap, centred. */
static void render_word(const SteelPack *p, const char *word, uint8_t *px, int w)
{
    const int room = w - text_width(p, word);
    int x = room > 0 ? room / 2 : 0;
    for (const char *c = word; *c;) {
        const SteelGlyphRec *g = glyph_of(p, steel_next_char(&c));
        if (!g)
            continue;
        if (g->ch != ' ')
            render_glyph(p, g, px, w, x);
        x += g->w;
    }
}

/* Base resolution cap, 13 rows, clear where nothing is drawn. */
static void render_base(const SteelPack *p, const SteelCap *cap, uint8_t *px, int w) {
    const SteelIconRec *rec = cap->icon[0] ? icon_rec(p, cap->icon) : NULL;
    memset(px, 0, (size_t)w * STEEL_CAP_H * 4u);
    if (rec && !rec->word[0]) {
        for (int y = 0; y < rec->h; ++y)
            memcpy(px + (size_t)y * (size_t)w * 4u, p->atlas + ((size_t)(rec->y + y) * (size_t)p->atlas_w + (size_t)rec->x) * 4u,
                   (size_t)rec->w * 4u);
        return;
    }
    render_slices(&p->slices[rec ? rec->style : STEEL_STYLE_KEY], px, w);
    render_word(p, rec ? rec->word : cap->code, px, w);
}

/* Composes a cap of one pack at an integer scale. The arguments are checked by the callers. */
static void render_scaled(const SteelPack *pack, const SteelCap *cap, uint8_t *dst, int stride, int scale)
{
    uint8_t base[STEEL_CAP_MAX_W * STEEL_CAP_H * 4];
    const int h = STEEL_CAP_H;
    int w = cap_width(pack, cap);
    if (w > STEEL_CAP_MAX_W)
        w = STEEL_CAP_MAX_W;
    if (stride < w * scale)
        return; /* rows of the picture would run into each other */
    render_base(pack, cap, base, w);
    for (int y = 0; y < h * scale; ++y)
        for (int x = 0; x < w * scale; ++x) {
            const uint8_t *s = base + ((size_t)(y / scale) * (size_t)w + (size_t)(x / scale)) * 4u;
            if (s[3])
                memcpy(dst + ((size_t)y * (size_t)stride + (size_t)x) * 4u, s, 4u);
        }
}

void steel_cap_render(const SteelCap *cap, uint8_t *dst, int stride, int scale) {
    const bool given = cap && dst;
    const bool scaled = scale >= 1 && scale <= INT_MAX / STEEL_CAP_MAX_W;
    if (!given || !scaled)
        return;
    render_scaled(need_pack(), cap, dst, stride, scale);
}

/**
 * Writes the image key of a cap.
 * @param cap the cap
 * @param key the key buffer of STEEL_CAP_KEY_MAX bytes
 * @return 0 on success, -1 for a missing argument or a drawn key with no word
 */
int steel_cap_key(const SteelCap *cap, char key[STEEL_CAP_KEY_MAX]) {
    if (!cap || !key)
        return -1;
    if (cap->icon[0]) {
        put_text(key, STEEL_CAP_KEY_MAX, "cap/%s", cap->icon); /* STEEL_CAP_KEY_MAX holds any icon name */
        return 0;
    }
    if (!cap->code[0])
        return -1;
    put_text(key, STEEL_CAP_KEY_MAX, "cap/%c%s", MWUI_LITERAL_PREFIX, cap->code);
    return 0;
}

/**
 * Reads a key written by steel_cap_key back into a cap.
 * @param key the image key
 * @param out the cap to fill
 * @return 0 on success, -1 when the key is not a cap key, names an icon the pack lacks or holds a word no drawn key has
 */
int steel_cap_from_key(const char *key, SteelCap *out) {
    if (!key || !out)
        return -1;
    if (strncmp(key, "cap/", 4) != 0 || !key[4])
        return -1;
    memset(out, 0, sizeof *out);
    if (key[4] == MWUI_LITERAL_PREFIX) {
        SteelCap drawn;
        steel_cap_blank(key + 5, &drawn);
        if (strcmp(drawn.code, key + 5) != 0)
            return -1;
        *out = drawn;
        return 0;
    }
    if (strlen(key + 4) >= STEEL_NAME_MAX || !steel_icon_exists(key + 4))
        return -1;
    set_icon(out, key + 4);
    return 0;
}

/* The editor's pad numbering: the icon of each pad button. Index 16 to 25 are stick directions and triggers, drawn
 * through steel_cap_for_pad_axis. */
static const char *const k_binding_pads[16] = {
    "xbox_a", "xbox_b", "xbox_x", "xbox_y", "xbox_view", "xbox_menu", "pad_stick_l_click", "pad_stick_r_click",
    "xbox_lb", "xbox_rb", "pad_dpad_up", "pad_dpad_down", "pad_dpad_left", "pad_dpad_right", "xbox_guide", "xbox_share",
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
 * @return 1 for a pack icon, 0 for a drawn key, -1 for an empty or missing key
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
        return put_icon(out, k_binding_pads[pad]);
    if (pad < 24) {
        const int axis = (int)(pad - 16) / 2;
        return steel_cap_for_pad_axis(INPUT_FAMILY_XBOX, axis, (pad & 1u) != 0 ? 1 : -1, out);
    }
    if (pad < 26)
        return steel_cap_for_pad_axis(INPUT_FAMILY_XBOX, (int)pad - 20, 1, out);
    return put_word(out, binding_key);
}

/* ---- the sheet ---- */

enum {
    SHEET_WIDTH = 1024, /* texels, four of the widest slots to a row */
    CELL_H = STEEL_CAP_H * STEEL_CAP_SHEET_SCALE,
    SLOT_W = STEEL_CAP_MAX_W * STEEL_CAP_SHEET_SCALE,
    SLOTS_PER_ROW = (SHEET_WIDTH - STEEL_CAP_SHEET_GUTTER) / (SLOT_W + STEEL_CAP_SHEET_GUTTER),
    SLOT_ROWS = (STEEL_EMIT_SLOTS + SLOTS_PER_ROW - 1) / SLOTS_PER_ROW,
};

/* Where a rect of the sheet starts, in texels. */
typedef struct {
    int x, y;
} SheetAt;

struct SteelSheet {
    MoTechImage image; /* what every cap quad samples */
    uint8_t *px;       /* the pixels of the image */
    int rows;          /* the rows laid out: the icons, the keys, then the band of slots for odd labels */
    int band_y;        /* the first row of the band */
    int used;          /* slots written */
    char words[STEEL_EMIT_SLOTS][STEEL_CODE_BYTES];
    int key_count; /* the keys of the keyboard, each word once */
    SteelCap keys[KEY_CODES];
    SheetAt key_at[KEY_CODES];
    SheetAt icons[];   /* one for each icon of the pack, in its order */
};

/* The place of one slot. */
static SheetAt slot_at(const struct SteelSheet *sheet, int slot)
{
    return (SheetAt){STEEL_CAP_SHEET_GUTTER + (slot % SLOTS_PER_ROW) * (SLOT_W + STEEL_CAP_SHEET_GUTTER),
                     sheet->band_y + (slot / SLOTS_PER_ROW) * (CELL_H + STEEL_CAP_SHEET_GUTTER)};
}

static uint8_t *sheet_texel(uint8_t *px, SheetAt at)
{
    return px + ((size_t)at.y * SHEET_WIDTH + (size_t)at.x) * 4u;
}

/** Takes the next place left to right in rows of the sheet, a clear gutter around each. */
static SheetAt take_place(SheetAt *pen, int width)
{
    const int w = width * STEEL_CAP_SHEET_SCALE;
    if (pen->x + w + STEEL_CAP_SHEET_GUTTER > SHEET_WIDTH)
        *pen = (SheetAt){STEEL_CAP_SHEET_GUTTER, pen->y + CELL_H + STEEL_CAP_SHEET_GUTTER};
    const SheetAt at = *pen;
    pen->x += w + STEEL_CAP_SHEET_GUTTER;
    return at;
}

/** The key of the sheet that shows a word, or -1. */
static int sheet_key(const struct SteelSheet *sheet, const char *word)
{
    for (int i = 0; i < sheet->key_count; ++i)
        if (!strcmp(sheet->keys[i].code, word))
            return i;
    return -1;
}

/* Places every icon, every key of the keyboard and the band of slots below them. */
static void sheet_layout(const SteelPack *pack, struct SteelSheet *sheet)
{
    SheetAt pen = {STEEL_CAP_SHEET_GUTTER, STEEL_CAP_SHEET_GUTTER};
    for (int i = 0; i < pack->icon_count; ++i)
        sheet->icons[i] = take_place(&pen, pack->icons[i].w);
    for (int sc = 0; sc < KEY_CODES; ++sc) {
        char word[KEY_WORD_MAX];
        if (!key_word(sc, word) || sheet_key(sheet, word) >= 0)
            continue;
        SteelCap *key = &sheet->keys[sheet->key_count];
        key_of_text(pack, word, key);
        sheet->key_at[sheet->key_count++] = take_place(&pen, cap_width(pack, key));
    }
    sheet->band_y = pen.y + CELL_H + STEEL_CAP_SHEET_GUTTER;
    sheet->rows = sheet->band_y + SLOT_ROWS * (CELL_H + STEEL_CAP_SHEET_GUTTER);
}

int steel_sheet_build(const SteelPack *pack, struct SteelSheet **out)
{
    if (!pack || !out || pack->icon_count < 1)
        return MOTECH_ERR_INVALID;
    struct SteelSheet *sheet = calloc(1, sizeof *sheet + (size_t)pack->icon_count * sizeof sheet->icons[0]);
    if (!sheet)
        return MOTECH_ERR_NOMEM;
    sheet_layout(pack, sheet);
    if ((uint32_t)sheet->rows > MOTECH_RENDER_MAX_DIMENSION - STEEL_EMIT_SLOTS) {
        free(sheet);
        return MOTECH_ERR_FORMAT;
    }
    sheet->px = calloc((size_t)SHEET_WIDTH * (size_t)sheet->rows, 4u);
    if (!sheet->px) {
        free(sheet);
        return MOTECH_ERR_NOMEM;
    }
    for (int i = 0; i < pack->icon_count; ++i) {
        SteelCap cap;
        set_icon(&cap, pack->icons[i].name);
        render_scaled(pack, &cap, sheet_texel(sheet->px, sheet->icons[i]), SHEET_WIDTH, STEEL_CAP_SHEET_SCALE);
    }
    for (int i = 0; i < sheet->key_count; ++i)
        render_scaled(pack, &sheet->keys[i], sheet_texel(sheet->px, sheet->key_at[i]), SHEET_WIDTH, STEEL_CAP_SHEET_SCALE);
    sheet->image = (MoTechImage){SHEET_WIDTH, (uint32_t)sheet->rows, sheet->px};
    *out = sheet;
    return MOTECH_OK;
}

void steel_sheet_free(struct SteelSheet *sheet)
{
    if (!sheet)
        return;
    free(sheet->px);
    free(sheet);
}

/**
 * Finds a drawn key, or writes an odd label into a slot. A written slot goes into a fresh pixel buffer, so the renderer sees a new
 * picture and never old pixels. Each such picture is one clear row taller than the one before it, so no two of them
 * share a size, and a freed buffer's address that comes back is never taken for the picture that had it.
 * @param pack the pack of the sheet
 * @param cap the drawn key
 * @param at receives its place
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a cap with no word, or MOTECH_ERR_NOMEM with every slot held
 */
static int word_place(const SteelPack *pack, const SteelCap *cap, SheetAt *at)
{
    struct SteelSheet *sheet = pack->sheet;
    if (!cap->code[0])
        return MOTECH_ERR_INVALID;
    const int key = sheet_key(sheet, cap->code);
    if (key >= 0) {
        *at = sheet->key_at[key];
        return MOTECH_OK;
    }
    for (int i = 0; i < sheet->used; ++i)
        if (!strcmp(sheet->words[i], cap->code)) {
            *at = slot_at(sheet, i);
            return MOTECH_OK;
        }
    if (sheet->used >= STEEL_EMIT_SLOTS)
        return MOTECH_ERR_NOMEM;
    const size_t rows = (size_t)sheet->rows + (size_t)sheet->used + 1u;
    uint8_t *px = calloc((size_t)SHEET_WIDTH * rows, 4u);
    if (!px)
        return MOTECH_ERR_NOMEM;
    memcpy(px, sheet->px, (size_t)SHEET_WIDTH * (size_t)sheet->rows * 4u);
    *at = slot_at(sheet, sheet->used);
    render_scaled(pack, cap, sheet_texel(px, *at), SHEET_WIDTH, STEEL_CAP_SHEET_SCALE);
    free(sheet->px);
    sheet->px = px;
    sheet->image = (MoTechImage){SHEET_WIDTH, (uint32_t)rows, px};
    memcpy(sheet->words[sheet->used++], cap->code, sizeof cap->code);
    return MOTECH_OK;
}

/* A finite rect with a width and a height above zero. */
static bool rect_drawable(MoTechRect dst)
{
    const bool placed = isfinite(dst.x) && isfinite(dst.y);
    const bool finite = isfinite(dst.w) && isfinite(dst.h);
    const bool sized = dst.w > 0.0f && dst.h > 0.0f;
    return placed && finite && sized;
}

/**
 * Draws a cap as one quad of the sheet fitted inside a rect.
 * @param cap the cap
 * @param r the renderer
 * @param dst the rect to fit the cap in
 * @param tint the color the cap is multiplied by
 * @return MOTECH_OK or a negative MoTechStatus
 */
int steel_cap_emit(const SteelCap *cap, const MoTechRendererApi *r, MoTechRect dst, MoTechColor tint)
{
    const bool drawing = r && r->draw_quad;
    if (!cap || !drawing || !rect_drawable(dst))
        return MOTECH_ERR_INVALID;
    const SteelPack *pack = need_pack();
    SheetAt at;
    int width;
    if (cap->icon[0]) {
        const int icon = icon_index(pack, cap->icon);
        if (icon < 0)
            return MOTECH_ERR_INVALID;
        at = pack->sheet->icons[icon];
        width = pack->icons[icon].w;
    } else {
        const int status = word_place(pack, cap, &at);
        if (status != MOTECH_OK)
            return status;
        width = cap_width(pack, cap);
        if (width > STEEL_CAP_MAX_W)
            width = STEEL_CAP_MAX_W;
    }
    const float src_w = (float)(width * STEEL_CAP_SHEET_SCALE), src_h = (float)CELL_H;
    const float sx = dst.w / src_w, sy = dst.h / src_h;
    const float scale = sx < sy ? sx : sy;
    const float w = src_w * scale, h = src_h * scale;
    const MoTechQuad quad = {
        .dst = {dst.x + (dst.w - w) * 0.5f, dst.y + (dst.h - h) * 0.5f, w, h},
        .src = {(float)at.x, (float)at.y, src_w, src_h},
        .image = &pack->sheet->image,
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
