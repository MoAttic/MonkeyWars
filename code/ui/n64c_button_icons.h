/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Standardized button prompt iconography for Xbox, Switch, PS4, N64, and keyboard/mouse.
 * Follows the pixel-grid asset workflow of n64c_cursor.h: self-contained bundled pixel grids
 * and palettes rendered cleanly at integer scale into RGBA8 buffers for native UI/HUD atlases. */
#ifndef N64C_BUTTON_ICONS_H
#define N64C_BUTTON_ICONS_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    N64C_INPUT_FAMILY_KBM = 0,
    N64C_INPUT_FAMILY_XBOX = 1,
    N64C_INPUT_FAMILY_SWITCH = 2,
    N64C_INPUT_FAMILY_PS4 = 3,
    N64C_INPUT_FAMILY_N64 = 4,
    N64C_INPUT_FAMILY_COUNT = 5
} N64cInputFamily;

typedef enum {
    N64C_PROMPT_CONFIRM = 0,
    N64C_PROMPT_BACK = 1,
    N64C_PROMPT_OPTION = 2,
    N64C_PROMPT_ACTION = 3,
    N64C_PROMPT_START = 4,
    N64C_PROMPT_RESPAWN = 5,
    N64C_PROMPT_BUMPER_L = 6,
    N64C_PROMPT_BUMPER_R = 7,
    N64C_PROMPT_COUNT = 8
} N64cPromptGlyph;

/* What the input a prompt's cap shows is called: a key of the keyboard, else a button (of a pad or a mouse). A prompt
 * that names its input ("PRESS THE A BUTTON") reads the noun of the input it shows. */
typedef enum { N64C_PROMPT_NOUN_BUTTON = 0, N64C_PROMPT_NOUN_KEY = 1 } N64cPromptNoun;

/* Portable gamepad type values mirroring SDL_GamepadType without requiring SDL headers. */
typedef enum {
    N64C_GPAD_TYPE_UNKNOWN = 0,
    N64C_GPAD_TYPE_STANDARD = 1,
    N64C_GPAD_TYPE_XBOX360 = 2,
    N64C_GPAD_TYPE_XBOXONE = 3,
    N64C_GPAD_TYPE_PS3 = 4,
    N64C_GPAD_TYPE_PS4 = 5,
    N64C_GPAD_TYPE_PS5 = 6,
    N64C_GPAD_TYPE_NINTENDO_SWITCH_PRO = 7,
    N64C_GPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT = 8,
    N64C_GPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT = 9,
    N64C_GPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR = 10
} N64cGamepadType;

enum {
    N64C_BTN_ICON_COLS = 48, /* cell holds the widest steel cap */
    N64C_BTN_ICON_ROWS = 13, /* every steel cap is 13 rows */
    N64C_BTN_ICON_MAX_SCALE = 8
};

/* Human-readable family name ("KBM", "XBOX", "SWITCH", "PS4", "N64"). */
const char *n64c_input_family_name(N64cInputFamily family);

/* Pure C device family classifier for a connected gamepad, from data only: the vendor and product ids against one table
 * of N64 pads, then SDL's gamepad type, then nintendo_confirm (SDL labels the east face button A). Names are never read.
 * Falls back to N64C_INPUT_FAMILY_XBOX, the layout SDL names the buttons of a standard pad by. */
N64cInputFamily n64c_input_family_detect(int gamepad_type, unsigned vendor, unsigned product,
                                         int nintendo_confirm);

/* Thread-safe per-port active input family state (host layer only, no SDL dependency).
 * n64c_input_menu_family always returns Player 1's assigned device family. */
void n64c_input_set_player_family(int port, N64cInputFamily family);
N64cInputFamily n64c_input_player_family(int port);
N64cInputFamily n64c_input_menu_family(void);

/* Short uppercase ASCII label for a family/glyph pair for native text widgets. */
const char *n64c_button_icon_label(N64cInputFamily family, N64cPromptGlyph glyph);

/* Name of the steel cap a family draws for a glyph, from the same row as its label. */
const char *n64c_button_icon_cap_name(N64cInputFamily family, N64cPromptGlyph glyph);

/* Maps an N64cAction enum value to the closest standardized prompt glyph. */
N64cPromptGlyph n64c_button_icon_glyph_for_action(int action);

static inline int n64c_button_icon_width(int scale) {
    if (scale < 1)
        scale = 1;
    if (scale > N64C_BTN_ICON_MAX_SCALE)
        scale = N64C_BTN_ICON_MAX_SCALE;
    return N64C_BTN_ICON_COLS * scale;
}

static inline int n64c_button_icon_height(int scale) {
    if (scale < 1)
        scale = 1;
    if (scale > N64C_BTN_ICON_MAX_SCALE)
        scale = N64C_BTN_ICON_MAX_SCALE;
    return N64C_BTN_ICON_ROWS * scale;
}

/* Size in pixels of the steel cap a prompt draws, at an integer scale. */
void n64c_button_icon_size(N64cInputFamily family, N64cPromptGlyph glyph, int scale, int *w, int *h);

/* Renders one icon into tightly packed RGBA8 pixels (width * height * 4 bytes). */
void n64c_button_icon_render(N64cInputFamily family, N64cPromptGlyph glyph, uint8_t *rgba,
                             int scale);

/* Renders one icon into a sub-rectangle of an RGBA8 atlas at (dst_x, dst_y). Returns 1 when it drew the icon and 0
 * when the icon does not fit the atlas at that place, in which case nothing is drawn. */
int n64c_button_icon_blit_atlas(N64cInputFamily family, N64cPromptGlyph glyph, uint8_t *atlas_rgba,
                                 int atlas_w, int atlas_h, int dst_x, int dst_y, int scale);

#ifdef __cplusplus
}
#endif

#endif
