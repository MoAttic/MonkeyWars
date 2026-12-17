/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "n64c_button_icons.h"
#include "input/n64c_binds.h"
#include "n64c_steel_caps.h"
#include <stdatomic.h>
#include <string.h>

static _Atomic int g_port_input_family[4] = {
    N64C_INPUT_FAMILY_N64,
    N64C_INPUT_FAMILY_N64,
    N64C_INPUT_FAMILY_N64,
    N64C_INPUT_FAMILY_N64,
};

void n64c_input_set_player_family(int port, N64cInputFamily family) {
    if (port < 0 || port >= 4)
        return;
    atomic_store_explicit(&g_port_input_family[port], (int)family, memory_order_relaxed);
}

N64cInputFamily n64c_input_player_family(int port) {
    if (port < 0 || port >= 4)
        return N64C_INPUT_FAMILY_N64;
    const int fam = atomic_load_explicit(&g_port_input_family[port], memory_order_relaxed);
    if (fam < (int)N64C_INPUT_FAMILY_KBM || fam >= (int)N64C_INPUT_FAMILY_COUNT)
        return N64C_INPUT_FAMILY_N64;
    return (N64cInputFamily)fam;
}

N64cInputFamily n64c_input_menu_family(void) {
    return n64c_input_player_family(0);
}

const char *n64c_input_family_name(N64cInputFamily family) {
    switch (family) {
    case N64C_INPUT_FAMILY_KBM:
        return "KBM";
    case N64C_INPUT_FAMILY_XBOX:
        return "XBOX";
    case N64C_INPUT_FAMILY_SWITCH:
        return "SWITCH";
    case N64C_INPUT_FAMILY_PS4:
        return "PS4";
    case N64C_INPUT_FAMILY_N64:
        return "N64";
    default:
        return "N64";
    }
}

/* Adapters and pads that SDL reports as a Switch Pro or a standard pad although their buttons are the N64's. This is the
 * whole list: a pad that is not here and has no SDL type of its own plays the standard layout. Vendor and product are the
 * USB ids SDL reports for the open pad. A zero product means every product of that vendor. */
static const struct {
    unsigned short vendor, product;
    int any_product;
} k_n64_pads[] = {
    {0x057e, 0x2019, 0}, /* Nintendo Switch Online N64 controller */
    {0x289b, 0x0000, 1}, /* Raphnet N64 adapters */
};

N64cInputFamily n64c_input_family_detect(int gamepad_type, unsigned vendor, unsigned product,
                                         int nintendo_confirm) {
    for (size_t i = 0; i < sizeof k_n64_pads / sizeof *k_n64_pads; ++i)
        if (vendor == k_n64_pads[i].vendor && (k_n64_pads[i].any_product || product == k_n64_pads[i].product))
            return N64C_INPUT_FAMILY_N64;

    switch (gamepad_type) {
    case N64C_GPAD_TYPE_PS3:
    case N64C_GPAD_TYPE_PS4:
    case N64C_GPAD_TYPE_PS5:
        return N64C_INPUT_FAMILY_PS4;
    case N64C_GPAD_TYPE_NINTENDO_SWITCH_PRO:
    case N64C_GPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT:
    case N64C_GPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT:
    case N64C_GPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR:
        return N64C_INPUT_FAMILY_SWITCH;
    case N64C_GPAD_TYPE_XBOX360:
    case N64C_GPAD_TYPE_XBOXONE:
        return N64C_INPUT_FAMILY_XBOX;
    default:
        break;
    }

    /* A pad SDL gives no type, whose east face button SDL labels A, has the Nintendo layout. */
    if (nintendo_confirm)
        return N64C_INPUT_FAMILY_SWITCH;

    /* SDL names the buttons of a standard pad by the Xbox layout. */
    return N64C_INPUT_FAMILY_XBOX;
}

/* The one table of prompts: each family's label for each glyph, the text the menu shows where it cannot draw a cap, and
 * the name of the steel cap the menu draws instead. A glyph's label and cap are one row, so they cannot disagree. */
typedef struct {
    const char *label;
    const char *cap;
} PromptRow;

static const PromptRow k_prompts[N64C_INPUT_FAMILY_COUNT][N64C_PROMPT_COUNT] = {
    [N64C_INPUT_FAMILY_KBM] = {{"ENTER", "kb_enter"}, {"ESC", "kb_escape"}, {"TAB", "kb_tab"}, {"E", "kb_e"},
                               {"ESC", "kb_escape"}, {"SPACE", "kb_space"}, {"Q", "kb_q"}, {"R", "kb_r"}},
    [N64C_INPUT_FAMILY_XBOX] = {{"A", "xbox_a"}, {"B", "xbox_b"}, {"Y", "xbox_y"}, {"X", "xbox_x"},
                                {"MENU", "xbox_menu"}, {"A", "xbox_a"}, {"LB", "xbox_lb"}, {"RB", "xbox_rb"}},
    [N64C_INPUT_FAMILY_SWITCH] = {{"A", "switch_a"}, {"B", "switch_b"}, {"X", "switch_x"}, {"Y", "switch_y"},
                                  {"+", "switch_plus"}, {"A", "switch_a"}, {"L", "switch_l"}, {"R", "switch_r"}},
    [N64C_INPUT_FAMILY_PS4] = {{"CROSS", "ps_cross"}, {"CIRCLE", "ps_circle"}, {"TRIANGLE", "ps_triangle"},
                               {"SQUARE", "ps_square"}, {"OPTIONS", "ps_options"}, {"CROSS", "ps_cross"},
                               {"L1", "ps_l1"}, {"R1", "ps_r1"}},
    [N64C_INPUT_FAMILY_N64] = {{"A", "n64_a"}, {"B", "n64_b"}, {"C-UP", "n64_c_up"}, {"Z", "n64_z"},
                               {"START", "n64_start"}, {"A", "n64_a"}, {"L", "n64_l"}, {"R", "n64_r"}},
};

static const PromptRow *prompt_row(N64cInputFamily family, N64cPromptGlyph glyph) {
    if ((unsigned)family >= N64C_INPUT_FAMILY_COUNT)
        family = N64C_INPUT_FAMILY_N64;
    if ((unsigned)glyph >= N64C_PROMPT_COUNT)
        glyph = N64C_PROMPT_CONFIRM;
    return &k_prompts[family][glyph];
}

const char *n64c_button_icon_label(N64cInputFamily family, N64cPromptGlyph glyph) {
    return prompt_row(family, glyph)->label;
}

const char *n64c_button_icon_cap_name(N64cInputFamily family, N64cPromptGlyph glyph) {
    return prompt_row(family, glyph)->cap;
}

N64cPromptGlyph n64c_button_icon_glyph_for_action(int action) {
    switch (action) {
    case N64C_ACT_A:
        return N64C_PROMPT_CONFIRM;
    case N64C_ACT_B:
        return N64C_PROMPT_BACK;
    case N64C_ACT_CUP:
        return N64C_PROMPT_OPTION;
    case N64C_ACT_Z:
        return N64C_PROMPT_ACTION;
    case N64C_ACT_START:
        return N64C_PROMPT_START;
    case N64C_ACT_L:
        return N64C_PROMPT_BUMPER_L;
    case N64C_ACT_R:
        return N64C_PROMPT_BUMPER_R;
#if RAGE_NATIVE_SETTINGS
    case N64C_ACT_MENU_CONFIRM:
        return N64C_PROMPT_CONFIRM;
    case N64C_ACT_MENU_BACK:
        return N64C_PROMPT_BACK;
    case N64C_ACT_MENU_PAUSE:
        return N64C_PROMPT_START;
#endif
    default:
        return N64C_PROMPT_CONFIRM;
    }
}

/* ---- Steel caps (shim/assets/ui/buttons): one cap per prompt, centred in the icon cell ---- */
void n64c_button_icon_size(N64cInputFamily family, N64cPromptGlyph glyph, int scale, int *w,
                           int *h) {
    N64cSteelCap cap;
    int cw, ch;
    if (scale < 1)
        scale = 1;
    n64c_steel_cap_for_prompt(family, glyph, &cap);
    n64c_steel_cap_size(&cap, &cw, &ch);
    if (w)
        *w = cw * scale;
    if (h)
        *h = ch * scale;
}

int n64c_button_icon_blit_atlas(N64cInputFamily family, N64cPromptGlyph glyph, uint8_t *atlas_rgba,
                                int atlas_w, int atlas_h, int dst_x, int dst_y, int scale) {
    N64cSteelCap cap;
    int w, h;
    if (!atlas_rgba || atlas_w <= 0 || atlas_h <= 0)
        return 0;
    if (scale < 1)
        scale = 1;
    if (scale > N64C_BTN_ICON_MAX_SCALE)
        scale = N64C_BTN_ICON_MAX_SCALE;
    n64c_steel_cap_for_prompt(family, glyph, &cap);
    n64c_steel_cap_size(&cap, &w, &h);
    w *= scale;
    h *= scale;
    const int ox = dst_x + (N64C_BTN_ICON_COLS * scale - w) / 2;
    const int oy = dst_y + (N64C_BTN_ICON_ROWS * scale - h) / 2;
    if (ox < 0 || oy < 0 || ox + w > atlas_w || oy + h > atlas_h)
        return 0;
    n64c_steel_cap_render(&cap, atlas_rgba + ((size_t)oy * (size_t)atlas_w + (size_t)ox) * 4u,
                          atlas_w, scale);
    return 1;
}

void n64c_button_icon_render(N64cInputFamily family, N64cPromptGlyph glyph, uint8_t *rgba,
                             int scale) {
    if (!rgba)
        return;
    if (scale < 1)
        scale = 1;
    if (scale > N64C_BTN_ICON_MAX_SCALE)
        scale = N64C_BTN_ICON_MAX_SCALE;
    const int width = N64C_BTN_ICON_COLS * scale;
    const int height = N64C_BTN_ICON_ROWS * scale;
    memset(rgba, 0, (size_t)width * (size_t)height * 4u);
    n64c_button_icon_blit_atlas(family, glyph, rgba, width, height, 0, 0, scale);
}
