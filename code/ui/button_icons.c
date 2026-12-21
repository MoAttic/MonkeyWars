/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "button_icons.h"
#include "input/in_binds.h"
#include "steel_caps.h"
#include <stdatomic.h>
#include <string.h>

static _Atomic int g_port_input_family[4] = {
    INPUT_FAMILY_LEGACY,
    INPUT_FAMILY_LEGACY,
    INPUT_FAMILY_LEGACY,
    INPUT_FAMILY_LEGACY,
};

void input_set_player_family(int port, InputFamily family) {
    if (port < 0 || port >= 4)
        return;
    atomic_store_explicit(&g_port_input_family[port], (int)family, memory_order_relaxed);
}

InputFamily input_player_family(int port) {
    if (port < 0 || port >= 4)
        return INPUT_FAMILY_LEGACY;
    const int fam = atomic_load_explicit(&g_port_input_family[port], memory_order_relaxed);
    if (fam < (int)INPUT_FAMILY_KBM || fam >= (int)INPUT_FAMILY_COUNT)
        return INPUT_FAMILY_LEGACY;
    return (InputFamily)fam;
}

InputFamily input_menu_family(void) {
    return input_player_family(0);
}

const char *input_family_name(InputFamily family) {
    switch (family) {
    case INPUT_FAMILY_KBM:
        return "KBM";
    case INPUT_FAMILY_XBOX:
        return "XBOX";
    case INPUT_FAMILY_SWITCH:
        return "SWITCH";
    case INPUT_FAMILY_PS4:
        return "PS4";
    case INPUT_FAMILY_LEGACY:
        return "LEGACY";
    default:
        return "LEGACY";
    }
}

/* Adapters and pads that SDL reports as a Switch Pro or a standard pad although their buttons are the classic pad's. This is the
 * whole list: a pad that is not here and has no SDL type of its own plays the standard layout. Vendor and product are the
 * USB ids SDL reports for the open pad. A zero product means every product of that vendor. */
static const struct {
    unsigned short vendor, product;
    int any_product;
} k_legacy_pads[] = {
    {0x057e, 0x2019, 0}, /* Nintendo Switch Online classic controller */
    {0x289b, 0x0000, 1}, /* Raphnet classic adapters */
};

InputFamily input_family_detect(int gamepad_type, unsigned vendor, unsigned product,
                                         int nintendo_confirm) {
    for (size_t i = 0; i < sizeof k_legacy_pads / sizeof *k_legacy_pads; ++i)
        if (vendor == k_legacy_pads[i].vendor && (k_legacy_pads[i].any_product || product == k_legacy_pads[i].product))
            return INPUT_FAMILY_LEGACY;

    switch (gamepad_type) {
    case GPAD_TYPE_PS3:
    case GPAD_TYPE_PS4:
    case GPAD_TYPE_PS5:
        return INPUT_FAMILY_PS4;
    case GPAD_TYPE_NINTENDO_SWITCH_PRO:
    case GPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT:
    case GPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT:
    case GPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR:
        return INPUT_FAMILY_SWITCH;
    case GPAD_TYPE_XBOX360:
    case GPAD_TYPE_XBOXONE:
        return INPUT_FAMILY_XBOX;
    default:
        break;
    }

    /* A pad SDL gives no type, whose east face button SDL labels A, has the Nintendo layout. */
    if (nintendo_confirm)
        return INPUT_FAMILY_SWITCH;

    /* SDL names the buttons of a standard pad by the Xbox layout. */
    return INPUT_FAMILY_XBOX;
}

/* The one table of prompts: each family's label for each glyph, the text the menu shows where it cannot draw a cap, and
 * the name of the steel cap the menu draws instead. A glyph's label and cap are one row, so they cannot disagree. */
typedef struct {
    const char *label;
    const char *cap;
} PromptRow;

static const PromptRow k_prompts[INPUT_FAMILY_COUNT][PROMPT_COUNT] = {
    [INPUT_FAMILY_KBM] = {{"ENTER", "kb_enter"}, {"ESC", "kb_escape"}, {"TAB", "kb_tab"}, {"E", "kb_e"},
                               {"ESC", "kb_escape"}, {"SPACE", "kb_space"}, {"Q", "kb_q"}, {"R", "kb_r"}},
    [INPUT_FAMILY_XBOX] = {{"A", "xbox_a"}, {"B", "xbox_b"}, {"Y", "xbox_y"}, {"X", "xbox_x"},
                                {"MENU", "xbox_menu"}, {"A", "xbox_a"}, {"LB", "xbox_lb"}, {"RB", "xbox_rb"}},
    [INPUT_FAMILY_SWITCH] = {{"A", "switch_a"}, {"B", "switch_b"}, {"X", "switch_x"}, {"Y", "switch_y"},
                                  {"+", "switch_plus"}, {"A", "switch_a"}, {"L", "switch_l"}, {"R", "switch_r"}},
    [INPUT_FAMILY_PS4] = {{"CROSS", "ps_cross"}, {"CIRCLE", "ps_circle"}, {"TRIANGLE", "ps_triangle"},
                               {"SQUARE", "ps_square"}, {"OPTIONS", "ps_options"}, {"CROSS", "ps_cross"},
                               {"L1", "ps_l1"}, {"R1", "ps_r1"}},
    [INPUT_FAMILY_LEGACY] = {{"A", "legacy_a"}, {"B", "legacy_b"}, {"C-UP", "legacy_c_up"}, {"Z", "legacy_z"},
                               {"START", "legacy_start"}, {"A", "legacy_a"}, {"L", "legacy_l"}, {"R", "legacy_r"}},
};

static const PromptRow *prompt_row(InputFamily family, PromptGlyph glyph) {
    if ((unsigned)family >= INPUT_FAMILY_COUNT)
        family = INPUT_FAMILY_LEGACY;
    if ((unsigned)glyph >= PROMPT_COUNT)
        glyph = PROMPT_CONFIRM;
    return &k_prompts[family][glyph];
}

const char *button_icon_label(InputFamily family, PromptGlyph glyph) {
    return prompt_row(family, glyph)->label;
}

const char *button_icon_cap_name(InputFamily family, PromptGlyph glyph) {
    return prompt_row(family, glyph)->cap;
}

PromptGlyph button_icon_glyph_for_action(int action) {
    switch (action) {
    case NATIVE_ACT_A:
        return PROMPT_CONFIRM;
    case NATIVE_ACT_B:
        return PROMPT_BACK;
    case NATIVE_ACT_CUP:
        return PROMPT_OPTION;
    case NATIVE_ACT_Z:
        return PROMPT_ACTION;
    case NATIVE_ACT_START:
        return PROMPT_START;
    case NATIVE_ACT_L:
        return PROMPT_BUMPER_L;
    case NATIVE_ACT_R:
        return PROMPT_BUMPER_R;
    case NATIVE_ACT_MENU_CONFIRM:
        return PROMPT_CONFIRM;
    case NATIVE_ACT_MENU_BACK:
        return PROMPT_BACK;
    case NATIVE_ACT_MENU_PAUSE:
        return PROMPT_START;
    default:
        return PROMPT_CONFIRM;
    }
}

/* ---- Steel caps (code/assets/ui/buttons): one cap per prompt, centred in the icon cell ---- */
void button_icon_size(InputFamily family, PromptGlyph glyph, int scale, int *w,
                           int *h) {
    SteelCap cap;
    int cw, ch;
    if (scale < 1)
        scale = 1;
    steel_cap_for_prompt(family, glyph, &cap);
    steel_cap_size(&cap, &cw, &ch);
    if (w)
        *w = cw * scale;
    if (h)
        *h = ch * scale;
}

int button_icon_blit_atlas(InputFamily family, PromptGlyph glyph, uint8_t *atlas_rgba,
                                int atlas_w, int atlas_h, int dst_x, int dst_y, int scale) {
    SteelCap cap;
    int w, h;
    if (!atlas_rgba || atlas_w <= 0 || atlas_h <= 0)
        return 0;
    if (scale < 1)
        scale = 1;
    if (scale > BTN_ICON_MAX_SCALE)
        scale = BTN_ICON_MAX_SCALE;
    steel_cap_for_prompt(family, glyph, &cap);
    steel_cap_size(&cap, &w, &h);
    w *= scale;
    h *= scale;
    const int ox = dst_x + (BTN_ICON_COLS * scale - w) / 2;
    const int oy = dst_y + (BTN_ICON_ROWS * scale - h) / 2;
    if (ox < 0 || oy < 0 || ox + w > atlas_w || oy + h > atlas_h)
        return 0;
    steel_cap_render(&cap, atlas_rgba + ((size_t)oy * (size_t)atlas_w + (size_t)ox) * 4u,
                          atlas_w, scale);
    return 1;
}

void button_icon_render(InputFamily family, PromptGlyph glyph, uint8_t *rgba,
                             int scale) {
    if (!rgba)
        return;
    if (scale < 1)
        scale = 1;
    if (scale > BTN_ICON_MAX_SCALE)
        scale = BTN_ICON_MAX_SCALE;
    const int width = BTN_ICON_COLS * scale;
    const int height = BTN_ICON_ROWS * scale;
    memset(rgba, 0, (size_t)width * (size_t)height * 4u);
    button_icon_blit_atlas(family, glyph, rgba, width, height, 0, 0, scale);
}
