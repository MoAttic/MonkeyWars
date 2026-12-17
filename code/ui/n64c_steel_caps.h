/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Steel cap prompt icons: the button pack (shim/assets/ui/buttons) behind one lookup.
 * Every bound input, keyboard key, mouse button and Xbox, PlayStation, Switch or N64 pad input, maps to one named
 * icon of the pack. An input the pack lacks draws as a blank steel cap holding its code, cut to 5 characters.
 * Pure C: no SDL, no file reads. cmake/steel_caps.cmake turns the pack into n64c_steel_data.c. */
#ifndef N64C_STEEL_CAPS_H
#define N64C_STEEL_CAPS_H

#include "input/n64c_binds.h"
#include "n64c_button_icons.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    N64C_STEEL_CAP_H = 13,        /* every cap is 13 rows on the 320x240 grid */
    N64C_STEEL_CODE_MAX = 5,      /* a blank cap shows at most 5 characters */
    N64C_STEEL_NAME_MAX = 24,
    N64C_STEEL_CAP_MAX_W = 48,    /* widest cap in the pack or blank form */
};

/* One cap to draw: a pack icon by name, or a blank cap with a code when icon[0] is 0. */
typedef struct {
    char icon[N64C_STEEL_NAME_MAX];
    char code[N64C_STEEL_CODE_MAX + 1];
} N64cSteelCap;

/* Pack data, written by cmake/steel_caps.cmake. */
typedef struct { const char *name; int x, y, w, h; } N64cSteelIconRec;
typedef struct { char ch; int x, w; } N64cSteelGlyphRec;
typedef struct {
    const uint8_t *atlas;
    int atlas_w, atlas_h;
    const N64cSteelIconRec *icons;
    int icon_count;
    const uint8_t *font;
    int font_w, font_h;
    const N64cSteelGlyphRec *glyphs;
    int glyph_count;
    int cap_h;
    const uint8_t *left;
    int left_w;
    const uint8_t *mid;
    int mid_w;
    const uint8_t *right;
    int right_w;
    uint8_t ink[3], shade[3];
} N64cSteelPack;
extern const N64cSteelPack n64c_steel_pack;

/* Lookups return 1 for a pack icon, 0 for a blank cap, -1 when nothing is bound. */
int n64c_steel_cap_for_key(int scancode, N64cSteelCap *out);
int n64c_steel_cap_for_pad_button(N64cInputFamily family, int button, N64cSteelCap *out);
int n64c_steel_cap_for_pad_axis(N64cInputFamily family, int axis, int dir, N64cSteelCap *out);
int n64c_steel_cap_for_mouse_button(int button, N64cSteelCap *out);
int n64c_steel_cap_for_bind(N64cInputFamily family, const N64cBind *bind, N64cSteelCap *out);
void n64c_steel_cap_for_prompt(N64cInputFamily family, N64cPromptGlyph glyph, N64cSteelCap *out);

/* The cap that names glyph for the device one player plays on: the primary bind of the glyph's menu action on that
 * device (the first bound keyboard then mouse slot for the keyboard family, the first bound gamepad slot for a pad),
 * else the family's own cap. present: a device plays the player's port, else nothing is drawn and the result is 0.
 * binds: the table the player is sampled from, or NULL for the family's own cap. Returns 1 with *out filled, and
 * *noun (when not NULL) the noun of the input the cap shows. */
int n64c_steel_cap_for_player(int present, N64cInputFamily family, N64cPromptGlyph glyph,
                              const N64cPlayerBinds *binds, N64cSteelCap *out, N64cPromptNoun *noun);

/* Blank cap for any text: capitals, a character the font lacks becomes '?', first 5 characters kept. */
void n64c_steel_cap_blank(const char *text, N64cSteelCap *out);

/* True when the pack holds this icon name. */
int n64c_steel_icon_exists(const char *name);

/* Size of the cap on the 240 line grid. */
void n64c_steel_cap_size(const N64cSteelCap *cap, int *w, int *h);

/* Extra menu-pixel breathing room after an inline prompt cap before proceeding text.
 * Wide bordered keycaps (ENTER, ESC, SPACE, START, TAB, MENU: width > 16) take 3 px
 * and narrower caps take 2 px; negative font letter spacing is cancelled so proceeding
 * text never crowds or overlaps the cap's right edge. */
static inline int n64c_steel_cap_trail_gap_for_width(int cap_w, int glyph_spacing) {
    int gap = cap_w > 16 ? 3 : 2;
    if (glyph_spacing < 0)
        gap -= glyph_spacing;
    return gap;
}

/* Trailing gap in menu pixels for cap given the font's letter spacing. */
int n64c_steel_cap_inline_trail_gap(const N64cSteelCap *cap, int glyph_spacing);

/* Draws the cap at an integer scale into RGBA8 pixels at dst, rows dst_stride_px apart. Clear pixels stay untouched. */
void n64c_steel_cap_render(const N64cSteelCap *cap, uint8_t *dst, int dst_stride_px, int scale);

/* The cap as an N64 texture for the display list: RGBA16 texels (big-endian 5551 words, alpha set from the cap's alpha
 * at 128), drawn at scale 2 when that fits the 2048 texels one load block holds, else at scale 1. Rows are *stride
 * texels apart (a multiple of 4, the padding is clear). dst holds max_texels words. Returns the texel count the
 * rows take (stride * h), or 0 when even scale 1 does not fit. */
int n64c_steel_cap_rgba16(const N64cSteelCap *cap, uint8_t *dst, int max_texels, int *w, int *h, int *stride);


#ifdef __cplusplus
}
#endif

#endif
