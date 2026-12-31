/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Button prompts: the button pack (code/assets/ui/textures/ui/buttons) behind one lookup.
 * A mouse button and an Xbox, PlayStation, Switch or classic pad input map to one named icon of the pack. A keyboard key
 * and an input the pack has no name for are caps drawn while the game runs, a word over the three slices of the key.
 * Pure C: no SDL. steel_pack.h loads the pack through the VFS. */
#ifndef STEEL_CAPS_H
#define STEEL_CAPS_H

#include "input/in_actions.h"
#include "input/in_keymap.h"
#include "motech/config.h"
#include "button_icons.h"
#include "motech/render.h"
#include "motech/status.h"
#include "mwui_menu.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    STEEL_CAP_H = 13,        /* every cap is 13 rows on the 320x240 grid */
    STEEL_CODE_MAX = 9,      /* a drawn cap shows at most 9 characters */
    STEEL_CODE_BYTES = 4 * STEEL_CODE_MAX + 1, /* their UTF-8 and the NUL */
    STEEL_NAME_MAX = 24,
    STEEL_CAP_MAX_W = 56,    /* widest cap of the pack, stored or drawn */
    STEEL_BIND_KEYS_MAX = 8, /* keys read from the config for one prompt */
};

enum {
    /* Sheet texels to a design pixel: the point sampled pack art stays crisp through the linear sampler of the renderer
     * at every menu scale. */
    STEEL_CAP_SHEET_SCALE = 4,
    /* Clear texels around every rect of the sheet, so the linear sampler never reads a neighbour: one design pixel. */
    STEEL_CAP_SHEET_GUTTER = 4,
};

/* One cap to draw: a pack icon by name, or a drawn key with a word when icon[0] is 0. The word is UTF-8. */
typedef struct {
    char icon[STEEL_NAME_MAX];
    char code[STEEL_CODE_BYTES];
} SteelCap;

/* The shapes a cap is drawn in: the key, and the pills that START of the classic pad and the Xbox button stand on. */
typedef enum { STEEL_STYLE_KEY = 0, STEEL_STYLE_PILL_RED = 1, STEEL_STYLE_PILL_BLACK = 2, STEEL_STYLE_COUNT = 3 } SteelStyle;

/* Pack data, loaded by steel_pack.h. An icon is a rect of the atlas, or a word drawn in a style when word[0] is set. The
 * width of a drawn icon is the width its word takes. */
typedef struct {
    const char *name;
    int x, y, w, h;
    char word[STEEL_CODE_BYTES];
    SteelStyle style;
} SteelIconRec;
/* A letter is a column of the font, STEEL_CAP_H rows with the letter on its row of the cap and its dark edge around it. The
 * space has a width and no picture. */
typedef struct { uint32_t ch; int x, w; } SteelGlyphRec;

/* The left end, the middle that repeats and the right end of a cap, STEEL_CAP_H rows each. */
typedef struct {
    const uint8_t *left, *mid, *right;
    int left_w, mid_w, right_w;
    int pad;     /* columns kept left and right of the word */
    int least_w; /* the narrowest cap, a key of one letter */
} SteelSlices;
typedef struct {
    const uint8_t *atlas;
    int atlas_w, atlas_h;
    const SteelIconRec *icons;
    int icon_count;
    const uint8_t *font;
    int font_w;
    const SteelGlyphRec *glyphs;
    int glyph_count;
    SteelSlices slices[STEEL_STYLE_COUNT];
    /* The one picture every cap is drawn from: each icon and each key of the keyboard at STEEL_CAP_SHEET_SCALE, then the
     * slots of the odd labels. */
    struct SteelSheet *sheet;
} SteelPack;

/* The Unicode character at *text, which holds one or more, or 0xFFFD for broken UTF-8. Moves *text past it. */
uint32_t steel_next_char(const char **text);

/* The width of the cap a word takes in a style of a pack, or 0 when the font lacks a character of it, the word is empty or longer
 * than STEEL_CODE_MAX, or the cap would be wider than STEEL_CAP_MAX_W. */
int steel_word_width(const SteelPack *pack, SteelStyle style, const char *word);

/* Whether the pack holds every icon a lookup names and no other, and a letter for every key of the keyboard. */
bool steel_pack_complete(const SteelPack *pack);

/* Builds the sheet of a complete pack whose tables and pictures are in place. Returns MOTECH_OK with *out,
 * MOTECH_ERR_INVALID for a missing argument or no icon, MOTECH_ERR_FORMAT for more icons than a picture holds, or
 * MOTECH_ERR_NOMEM. */
int steel_sheet_build(const SteelPack *pack, struct SteelSheet **out);

/* Frees a sheet. Safe on NULL. */
void steel_sheet_free(struct SteelSheet *sheet);

/* Lookups return 1 for a pack icon, 0 for a drawn key, -1 when nothing is bound. */
int steel_cap_for_key(int scancode, SteelCap *out);
int steel_cap_for_pad_button(InputFamily family, int button, SteelCap *out);
int steel_cap_for_pad_axis(InputFamily family, int axis, int dir, SteelCap *out);
int steel_cap_for_mouse_button(int button, SteelCap *out);
int steel_cap_for_key_name(const char *name, SteelCap *out);
void steel_cap_for_prompt(InputFamily family, PromptGlyph glyph, SteelCap *out);

/* The cap that names glyph for the device one player plays on: the first key the config binds to the glyph's menu
 * target for the keyboard family (a "mouseN" key is a mouse button), else the family's own cap. A pad always shows its
 * family's own cap. present: a device plays the player's port, else nothing is drawn and the result is 0.
 * config: the config that holds the binds, or NULL for the family's own cap. Returns 1 with *out filled, and
 * *noun (when not NULL) the noun of the input the cap shows. */
int steel_cap_for_player(int present, InputFamily family, PromptGlyph glyph, const MoTechConfig *config,
                         SteelCap *out, PromptNoun *noun);

/* Drawn key for any text: capitals, a character the font lacks becomes '?'. The label ends after STEEL_CODE_MAX
 * characters, or before the one that would make the cap wider than STEEL_CAP_MAX_W. */
void steel_cap_blank(const char *text, SteelCap *out);

/* True when the pack holds this icon name. */
int steel_icon_exists(const char *name);

/* Size of the cap on the 240 line grid. */
void steel_cap_size(const SteelCap *cap, int *w, int *h);

/* Extra menu-pixel breathing room after an inline prompt cap before proceeding text.
 * Wide bordered keycaps (ENTER, ESC, SPACE, START, TAB, MENU: width > 16) take 3 px
 * and narrower caps take 2 px; negative font letter spacing is cancelled so proceeding
 * text never crowds or overlaps the cap's right edge. */
static inline int steel_cap_trail_gap_for_width(int cap_w, int glyph_spacing) {
    int gap = cap_w > 16 ? 3 : 2;
    if (glyph_spacing < 0)
        gap -= glyph_spacing;
    return gap;
}

/* Trailing gap in menu pixels for cap given the font's letter spacing. */
int steel_cap_inline_trail_gap(const SteelCap *cap, int glyph_spacing);

/* Composes the cap at an integer scale into RGBA8 pixels at dst, rows dst_stride_px apart. Clear pixels stay untouched.
 * The sheet holds its caps composed this way. */
void steel_cap_render(const SteelCap *cap, uint8_t *dst, int dst_stride_px, int scale);

/* The longest image key steel_cap_key writes, with its NUL. */
enum { STEEL_CAP_KEY_MAX = STEEL_CODE_BYTES + 5 };

/* Writes the image key of a cap: "cap/<icon>" for a pack icon, "cap/=<WORD>" for a drawn key. Returns 0, or -1 for a
 * missing argument or a drawn key with no word. */
int steel_cap_key(const SteelCap *cap, char key[STEEL_CAP_KEY_MAX]);

/* Reads a key written by steel_cap_key back into a cap. Returns 0, or -1 when the key is not a cap key, names an icon
 * the pack lacks or holds a word steel_cap_blank would not give. */
int steel_cap_from_key(const char *key, SteelCap *out);

/* Fills an MWUI_IMAGE node that shows the cap: its image key lives in key, which the caller keeps as long as the node,
 * and its minimum size is the cap's own on the design grid. Returns 0, or -1 for a missing argument. */
int steel_cap_node(const SteelCap *cap, MwuiNode *node, char key[STEEL_CAP_KEY_MAX]);

/* Most distinct odd labels the sheet of one pack holds, beside the keys of the keyboard. */
enum { STEEL_EMIT_SLOTS = 64 };

/* Draws the cap as one quad of the sheet fitted inside dst, uniform scale, centred, multiplied by tint. Every icon
 * and every key of the keyboard stand on the sheet from the load on. An odd label is written into a slot the first time it
 * is drawn, and the sheet's image then has fresh pixels.
 * Returns MOTECH_OK, MOTECH_ERR_INVALID for a missing argument, an empty cap, an icon the pack lacks or an empty rect,
 * MOTECH_ERR_NOMEM when STEEL_EMIT_SLOTS distinct odd labels are already held, or the status draw_quad refused with. */
int steel_cap_emit(const SteelCap *cap, const MoTechRendererApi *r, MoTechRect dst, MoTechColor tint);

/* Resolves the cap of one binding key name as the Bindings editor lists it: a keyboard key name, "mouseN", or "padN"
 * for the gamepad inputs UI_BindingLabel names. Returns 1 for a pack icon, 0 for a drawn key, -1 for an empty or
 * missing key with *out cleared. */
int steel_cap_for_binding(const char *binding_key, SteelCap *out);


#ifdef __cplusplus
}
#endif

#endif
