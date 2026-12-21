/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Standardized button prompt iconography for Xbox, Switch, PS4, classic, and keyboard/mouse.
 * Follows the pixel-grid asset workflow of cursor.h: self-contained bundled pixel grids
 * and palettes rendered cleanly at integer scale into RGBA8 buffers for native UI/HUD atlases. */
#ifndef BUTTON_ICONS_H
#define BUTTON_ICONS_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    INPUT_FAMILY_KBM = 0,
    INPUT_FAMILY_XBOX = 1,
    INPUT_FAMILY_SWITCH = 2,
    INPUT_FAMILY_PS4 = 3,
    INPUT_FAMILY_LEGACY = 4,
    INPUT_FAMILY_COUNT = 5
} InputFamily;

typedef enum {
    PROMPT_CONFIRM = 0,
    PROMPT_BACK = 1,
    PROMPT_OPTION = 2,
    PROMPT_ACTION = 3,
    PROMPT_START = 4,
    PROMPT_RESPAWN = 5,
    PROMPT_BUMPER_L = 6,
    PROMPT_BUMPER_R = 7,
    PROMPT_COUNT = 8
} PromptGlyph;

/* What the input a prompt's cap shows is called: a key of the keyboard, else a button (of a pad or a mouse). A prompt
 * that names its input ("PRESS THE A BUTTON") reads the noun of the input it shows. */
typedef enum { PROMPT_NOUN_BUTTON = 0, PROMPT_NOUN_KEY = 1 } PromptNoun;

/* Portable gamepad type values mirroring SDL_GamepadType without requiring SDL headers. */
typedef enum {
    GPAD_TYPE_UNKNOWN = 0,
    GPAD_TYPE_STANDARD = 1,
    GPAD_TYPE_XBOX360 = 2,
    GPAD_TYPE_XBOXONE = 3,
    GPAD_TYPE_PS3 = 4,
    GPAD_TYPE_PS4 = 5,
    GPAD_TYPE_PS5 = 6,
    GPAD_TYPE_NINTENDO_SWITCH_PRO = 7,
    GPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT = 8,
    GPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT = 9,
    GPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR = 10
} GamepadType;

enum {
    BTN_ICON_COLS = 48, /* cell holds the widest steel cap */
    BTN_ICON_ROWS = 13, /* every steel cap is 13 rows */
    BTN_ICON_MAX_SCALE = 8
};

/* Human-readable family name ("KBM", "XBOX", "SWITCH", "PS4", "LEGACY"). */
const char *input_family_name(InputFamily family);

/* Pure C device family classifier for a connected gamepad, from data only: the vendor and product ids against one table
 * of classic pads, then SDL's gamepad type, then nintendo_confirm (SDL labels the east face button A). Names are never read.
 * Falls back to INPUT_FAMILY_XBOX, the layout SDL names the buttons of a standard pad by. */
InputFamily input_family_detect(int gamepad_type, unsigned vendor, unsigned product,
                                         int nintendo_confirm);

/* Thread-safe per-port active input family state (host layer only, no SDL dependency).
 * input_menu_family always returns Player 1's assigned device family. */
void input_set_player_family(int port, InputFamily family);
InputFamily input_player_family(int port);
InputFamily input_menu_family(void);

/* Short uppercase ASCII label for a family/glyph pair for native text widgets. */
const char *button_icon_label(InputFamily family, PromptGlyph glyph);

/* Name of the steel cap a family draws for a glyph, from the same row as its label. */
const char *button_icon_cap_name(InputFamily family, PromptGlyph glyph);

/* Maps an NativeAction enum value to the closest standardized prompt glyph. */
PromptGlyph button_icon_glyph_for_action(int action);

static inline int button_icon_width(int scale) {
    if (scale < 1)
        scale = 1;
    if (scale > BTN_ICON_MAX_SCALE)
        scale = BTN_ICON_MAX_SCALE;
    return BTN_ICON_COLS * scale;
}

static inline int button_icon_height(int scale) {
    if (scale < 1)
        scale = 1;
    if (scale > BTN_ICON_MAX_SCALE)
        scale = BTN_ICON_MAX_SCALE;
    return BTN_ICON_ROWS * scale;
}

/* Size in pixels of the steel cap a prompt draws, at an integer scale. */
void button_icon_size(InputFamily family, PromptGlyph glyph, int scale, int *w, int *h);

/* Renders one icon into tightly packed RGBA8 pixels (width * height * 4 bytes). */
void button_icon_render(InputFamily family, PromptGlyph glyph, uint8_t *rgba,
                             int scale);

/* Renders one icon into a sub-rectangle of an RGBA8 atlas at (dst_x, dst_y). Returns 1 when it drew the icon and 0
 * when the icon does not fit the atlas at that place, in which case nothing is drawn. */
int button_icon_blit_atlas(InputFamily family, PromptGlyph glyph, uint8_t *atlas_rgba,
                                 int atlas_w, int atlas_h, int dst_x, int dst_y, int scale);

#ifdef __cplusplus
}
#endif

#endif
