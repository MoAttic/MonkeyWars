/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Standardized button prompt iconography for Xbox, Switch, PS4, classic, generic joystick and keyboard/mouse.
 * A prompt is drawn only as an MWUI_IMAGE node (button_icon_node): the steel cap pack is the one source of its pixels. */
#ifndef BUTTON_ICONS_H
#define BUTTON_ICONS_H

#include "motech/prompt.h"
#include "motech/seat.h"
#include "mwui_menu.h"
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The order is the order of MoTechPromptFamily: button_icons.c asserts it, so a family converts by a plain cast. */
typedef enum {
    INPUT_FAMILY_KBM = 0,
    INPUT_FAMILY_XBOX = 1,
    INPUT_FAMILY_PS4 = 2,
    INPUT_FAMILY_SWITCH = 3,
    INPUT_FAMILY_LEGACY = 4,
    INPUT_FAMILY_GENERIC = 5,
    INPUT_FAMILY_COUNT = 6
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

enum {
    BTN_ICON_COLS = 56, /* cell holds the widest cap, STEEL_CAP_MAX_W */
    BTN_ICON_ROWS = 13, /* every steel cap is 13 rows */
    BTN_ICON_MAX_SCALE = 8
};

/* Lower case MoTech name of a family ("keyboard", "xbox", "playstation", "nintendo", "classic", "generic"), or nullptr
 * for a family out of range. */
const char *input_family_name(InputFamily family);

/* Classifies a pad through motech_prompt_detect. pad_type is a MoTechPadType and east_label_a is nonzero when SDL labels
 * the east face button A. Returns MOTECH_OK with *out set, or MOTECH_ERR_INVALID with *out unchanged. */
int input_family_detect(int pad_type, unsigned vendor, unsigned product, int east_label_a, InputFamily *out);

/* The prompt family of a seat, read from the seat the input layer binds a pad to (input/in_seat.h). port is below IN_PLAYERS.
 * Returns MOTECH_OK with *out set, or MOTECH_ERR_INVALID with *out unchanged for a port out of range. input_menu_family
 * reads the seat of Player 1. */
int input_player_family(int port, InputFamily *out);
int input_menu_family(InputFamily *out);

/* The glyph a seat shows for a meaning. A pad whose seat confirms on the face button other than the native one of its
 * family (Nintendo confirms on east, every other pad on south) swaps CONFIRM and RESPAWN with BACK, so the prompt names
 * the button the seat layout presses. The keyboard, classic and generic families return the glyph unchanged. */
PromptGlyph button_icon_glyph_for_layout(InputFamily family, MoTechSeatLayout layout, PromptGlyph glyph);

/* The label MoTech names for a family and glyph, for native text widgets. nullptr for a family or glyph out of range. */
const char *button_icon_label(InputFamily family, PromptGlyph glyph);

/* Name of the pack steel cap a family draws for a glyph, from the same MoTech row as its label. nullptr for a family or
 * glyph out of range and for the keyboard and the generic family, whose caps the game draws from the label. */
const char *button_icon_cap_name(InputFamily family, PromptGlyph glyph);

/* Maps an IN_Target game bind target to the closest standardized prompt glyph. */
PromptGlyph button_icon_glyph_for_target(int target);

/* Maps an IN_MenuTarget menu bind target to its prompt glyph: BACK for IN_MENU_BACK, else CONFIRM. */
PromptGlyph button_icon_glyph_for_menu_target(int target);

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

/* Fills an MWUI_IMAGE node that shows the steel cap a prompt draws for an input family. key is the storage of the node's
 * image key and must live as long as the node. Returns 0, or -1 for a missing argument. */
int button_icon_node(InputFamily family, PromptGlyph glyph, MwuiNode *node, char key[]);

#ifdef __cplusplus
}
#endif

#endif
