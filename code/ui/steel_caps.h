/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Steel cap prompt icons: the button pack (code/assets/ui/textures/ui/buttons) behind one lookup.
 * Every bound input, keyboard key, mouse button and Xbox, PlayStation, Switch or classic pad input, maps to one named
 * icon of the pack. An input the pack lacks draws as a blank steel cap holding its label.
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
    STEEL_CODE_MAX = 9,      /* a blank cap shows at most 9 characters */
    STEEL_NAME_MAX = 24,
    STEEL_CAP_MAX_W = 48,    /* widest cap in the pack or blank form */
    STEEL_BIND_KEYS_MAX = 8, /* keys read from the config for one prompt */
};

enum {
    /* Sheet texels to a design pixel: the point sampled pack art stays crisp through the linear sampler of the renderer
     * at every menu scale. */
    STEEL_CAP_SHEET_SCALE = 4,
    /* Clear texels around every rect of the sheet, so the linear sampler never reads a neighbour: one design pixel. */
    STEEL_CAP_SHEET_GUTTER = 4,
};

/* One cap to draw: a pack icon by name, or a blank cap with a code when icon[0] is 0. */
typedef struct {
    char icon[STEEL_NAME_MAX];
    char code[STEEL_CODE_MAX + 1];
} SteelCap;

/* Pack data, loaded from images/ui/buttons by steel_pack.h. */
typedef struct { const char *name; int x, y, w, h; } SteelIconRec;
typedef struct { char ch; int x, w; } SteelGlyphRec;
typedef struct {
    const uint8_t *atlas;
    int atlas_w, atlas_h;
    const SteelIconRec *icons;
    int icon_count;
    const uint8_t *font;
    int font_w, font_h;
    const SteelGlyphRec *glyphs;
    int glyph_count;
    int cap_h;
    const uint8_t *left;
    int left_w;
    const uint8_t *mid;
    int mid_w;
    const uint8_t *right;
    int right_w;
    uint8_t ink[3], shade[3];
    /* The one picture every cap is drawn from: each icon at STEEL_CAP_SHEET_SCALE, then the slots of the blank caps. */
    struct SteelSheet *sheet;
} SteelPack;

/* Builds the sheet of a pack whose tables and pictures are in place. Returns MOTECH_OK with *out, MOTECH_ERR_INVALID for
 * a missing argument or no icon, MOTECH_ERR_FORMAT for more icons than a picture holds, or MOTECH_ERR_NOMEM. */
int steel_sheet_build(const SteelPack *pack, struct SteelSheet **out);

/* Frees a sheet. Safe on NULL. */
void steel_sheet_free(struct SteelSheet *sheet);

/* Lookups return 1 for a pack icon, 0 for a blank cap, -1 when nothing is bound. */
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

/* Blank cap for any text: capitals, a character the font lacks becomes '?'. The label ends after STEEL_CODE_MAX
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
enum { STEEL_CAP_KEY_MAX = STEEL_NAME_MAX + 8 };

/* Writes the image key of a cap: "cap/<icon>" for a pack icon, "cap/=<CODE>" for a blank cap. Returns 0, or -1 for a
 * missing argument or a blank cap with no code. */
int steel_cap_key(const SteelCap *cap, char key[STEEL_CAP_KEY_MAX]);

/* Reads a key written by steel_cap_key back into a cap. Returns 0, or -1 when the key is not a cap key or names an icon
 * the pack lacks. */
int steel_cap_from_key(const char *key, SteelCap *out);

/* Fills an MWUI_IMAGE node that shows the cap: its image key lives in key, which the caller keeps as long as the node,
 * and its minimum size is the cap's own on the design grid. Returns 0, or -1 for a missing argument. */
int steel_cap_node(const SteelCap *cap, MwuiNode *node, char key[STEEL_CAP_KEY_MAX]);

/* Most distinct blank caps the sheet of one pack holds. */
enum { STEEL_EMIT_SLOTS = 64 };

/* Draws the cap as one quad of the sheet fitted inside dst, uniform scale, centred, multiplied by tint. Every icon
 * stands on the sheet from the load on. A blank cap is written into a slot the first time it is drawn, and the sheet's
 * image then has fresh pixels.
 * Returns MOTECH_OK, MOTECH_ERR_INVALID for a missing argument, an empty cap, an icon the pack lacks or an empty rect,
 * MOTECH_ERR_NOMEM when STEEL_EMIT_SLOTS distinct blank caps are already held, or the status draw_quad refused with. */
int steel_cap_emit(const SteelCap *cap, const MoTechRendererApi *r, MoTechRect dst, MoTechColor tint);

/* Resolves the cap of one binding key name as the Bindings editor lists it: a keyboard key name, "mouseN", or "padN"
 * for the gamepad inputs UI_BindingLabel names. Returns 1 for a pack icon, 0 for a blank cap, -1 for an empty or
 * missing key with *out cleared. */
int steel_cap_for_binding(const char *binding_key, SteelCap *out);


#ifdef __cplusplus
}
#endif

#endif
