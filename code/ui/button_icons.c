/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "button_icons.h"
#include "input/in_actions.h"
#include "input/in_seat.h"
#include "motech/status.h"
#include "steel_caps.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static_assert((int)INPUT_FAMILY_KBM == (int)MOTECH_PROMPT_KEYBOARD && (int)INPUT_FAMILY_XBOX == (int)MOTECH_PROMPT_XBOX &&
                  (int)INPUT_FAMILY_PS4 == (int)MOTECH_PROMPT_PLAYSTATION,
              "the input families are the MoTech prompt families");
static_assert((int)INPUT_FAMILY_SWITCH == (int)MOTECH_PROMPT_NINTENDO &&
                  (int)INPUT_FAMILY_LEGACY == (int)MOTECH_PROMPT_CLASSIC &&
                  (int)INPUT_FAMILY_GENERIC == (int)MOTECH_PROMPT_GENERIC,
              "the input families are the MoTech prompt families");
static_assert((int)INPUT_FAMILY_COUNT == (int)MOTECH_PROMPT_FAMILY_COUNT,
              "the input families are the MoTech prompt families");
static_assert((int)PROMPT_CONFIRM == (int)MOTECH_GLYPH_CONFIRM &&
                  (int)PROMPT_BACK == (int)MOTECH_GLYPH_BACK &&
                  (int)PROMPT_OPTION == (int)MOTECH_GLYPH_OPTION,
              "the prompt glyphs are the MoTech prompt glyphs");
static_assert((int)PROMPT_ACTION == (int)MOTECH_GLYPH_ACTION &&
                  (int)PROMPT_START == (int)MOTECH_GLYPH_START &&
                  (int)PROMPT_RESPAWN == (int)MOTECH_GLYPH_RESPAWN,
              "the prompt glyphs are the MoTech prompt glyphs");
static_assert((int)PROMPT_BUMPER_L == (int)MOTECH_GLYPH_BUMPER_L &&
                  (int)PROMPT_BUMPER_R == (int)MOTECH_GLYPH_BUMPER_R &&
                  (int)PROMPT_COUNT == (int)MOTECH_GLYPH_COUNT,
              "the prompt glyphs are the MoTech prompt glyphs");

int input_player_family(int port, InputFamily *out) {
    const MoTechPromptFamily family = IN_SeatFamily(port);
    if (!out || family == MOTECH_PROMPT_FAMILY_COUNT)
        return MOTECH_ERR_INVALID;
    *out = (InputFamily)family;
    return MOTECH_OK;
}

int input_menu_family(InputFamily *out) {
    return input_player_family(0, out);
}

const char *input_family_name(InputFamily family) {
    return motech_prompt_family_name((MoTechPromptFamily)family);
}

int input_family_detect(int pad_type, unsigned vendor, unsigned product, int east_label_a, InputFamily *out) {
    MoTechPromptFamily family;
    const int status = motech_prompt_detect(pad_type, vendor, product, east_label_a != 0, &family);
    if (!out || status != MOTECH_OK)
        return MOTECH_ERR_INVALID;
    *out = (InputFamily)family;
    return MOTECH_OK;
}

/* The pack art of every cap MoTech names for a prompt glyph. A MoTech cap is "<family>.<button>" and the pack draws it
 * under its own icon name, so this table is the one place the two vocabularies meet. The generic family has no art. */
static const struct {
    const char *cap;
    const char *icon;
} k_pack_icons[] = {
    {"keyboard.enter", "kb_enter"}, {"keyboard.escape", "kb_escape"}, {"keyboard.tab", "kb_tab"},
    {"keyboard.e", "kb_e"},         {"keyboard.space", "kb_space"},   {"keyboard.q", "kb_q"},
    {"keyboard.r", "kb_r"},
    {"xbox.a", "xbox_a"},           {"xbox.b", "xbox_b"},             {"xbox.x", "xbox_x"},
    {"xbox.y", "xbox_y"},           {"xbox.menu", "xbox_menu"},       {"xbox.lb", "xbox_lb"},
    {"xbox.rb", "xbox_rb"},
    {"playstation.cross", "ps_cross"},       {"playstation.circle", "ps_circle"},
    {"playstation.square", "ps_square"},     {"playstation.triangle", "ps_triangle"},
    {"playstation.options", "ps_options"},   {"playstation.l1", "ps_l1"},
    {"playstation.r1", "ps_r1"},
    {"nintendo.a", "switch_a"},     {"nintendo.b", "switch_b"},       {"nintendo.x", "switch_x"},
    {"nintendo.y", "switch_y"},     {"nintendo.plus", "switch_plus"}, {"nintendo.l", "switch_l"},
    {"nintendo.r", "switch_r"},
    {"classic.a", "legacy_a"},      {"classic.b", "legacy_b"},        {"classic.c-up", "legacy_c_up"},
    {"classic.z", "legacy_z"},      {"classic.start", "legacy_start"}, {"classic.l", "legacy_l"},
    {"classic.r", "legacy_r"},
};

const char *button_icon_label(InputFamily family, PromptGlyph glyph) {
    return motech_prompt_label((MoTechPromptFamily)family, (MoTechPromptGlyph)glyph);
}

const char *button_icon_cap_name(InputFamily family, PromptGlyph glyph) {
    const char *cap = motech_prompt_cap((MoTechPromptFamily)family, (MoTechPromptGlyph)glyph);
    if (!cap || family == INPUT_FAMILY_GENERIC)
        return nullptr;
    for (size_t i = 0; i < sizeof k_pack_icons / sizeof *k_pack_icons; ++i)
        if (!strcmp(k_pack_icons[i].cap, cap))
            return k_pack_icons[i].icon;
    (void)fprintf(stderr, "button icons: the pack has no art for the MoTech cap %s\n", cap);
    abort();
}

PromptGlyph button_icon_glyph_for_layout(InputFamily family, MoTechSeatLayout layout, PromptGlyph glyph) {
    if (family != INPUT_FAMILY_XBOX && family != INPUT_FAMILY_PS4 && family != INPUT_FAMILY_SWITCH)
        return glyph;
    const MoTechSeatLayout native = family == INPUT_FAMILY_SWITCH ? MOTECH_SEAT_EAST_CONFIRM : MOTECH_SEAT_SOUTH_CONFIRM;
    if (layout == native)
        return glyph;
    if (glyph == PROMPT_CONFIRM || glyph == PROMPT_RESPAWN)
        return PROMPT_BACK;
    return glyph == PROMPT_BACK ? PROMPT_CONFIRM : glyph;
}

PromptGlyph button_icon_glyph_for_target(int target) {
    switch (target) {
    case IN_ACT_A:
        return PROMPT_CONFIRM;
    case IN_ACT_B:
        return PROMPT_BACK;
    case IN_ACT_CUP:
        return PROMPT_OPTION;
    case IN_ACT_Z:
        return PROMPT_ACTION;
    case IN_ACT_START:
        return PROMPT_START;
    case IN_ACT_L:
        return PROMPT_BUMPER_L;
    case IN_ACT_R:
        return PROMPT_BUMPER_R;
    default:
        return PROMPT_CONFIRM;
    }
}

PromptGlyph button_icon_glyph_for_menu_target(int target) {
    return target == IN_MENU_BACK ? PROMPT_BACK : PROMPT_CONFIRM;
}

/* ---- Steel caps (code/assets/ui/buttons): one cap per prompt, centred in the icon cell ---- */
void button_icon_size(InputFamily family, PromptGlyph glyph, int scale, int *w,
                           int *h) {
    SteelCap cap;
    int cw, ch;
    if (scale < 1)
        scale = 1;
    if (scale > BTN_ICON_MAX_SCALE)
        scale = BTN_ICON_MAX_SCALE;
    steel_cap_for_prompt(family, glyph, &cap);
    steel_cap_size(&cap, &cw, &ch);
    if (w)
        *w = cw * scale;
    if (h)
        *h = ch * scale;
}

/**
 * The image node of the steel cap a prompt draws for an input family.
 * @param family the input family
 * @param glyph the prompt glyph
 * @param node the node to fill
 * @param key the key storage, at least STEEL_CAP_KEY_MAX bytes, the node points at
 * @return 0 on success, -1 for a missing argument
 */
int button_icon_node(InputFamily family, PromptGlyph glyph, MwuiNode *node, char key[]) {
    SteelCap cap;
    steel_cap_for_prompt(family, glyph, &cap);
    return steel_cap_node(&cap, node, key);
}
