/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The registry of the modes and the chosen values of their rules.
 */
#include "modes/modes.h"

#include <stdio.h>
#include <stdlib.h>

/** The built in modes in the order of the menus. */
static const MoTechGameModeDef *const s_built_in[] = {&g_mode_golden_arrow, &g_mode_last_stand, &g_mode_color_tag,
                                                     &g_mode_arsenal_of_war};

static MoTechGameModes s_modes;
static int32_t s_values[MOTECH_GAME_MODES_MAX][MOTECH_GAME_RULES_MAX];

/**
 * Registers the built in modes at the first call. A table that MoTech refuses is a defect of this build and stops the game.
 * @return The modes.
 */
const MoTechGameModes *Modes_All(void) {
    for (uint32_t i = s_modes.count; i < sizeof s_built_in / sizeof s_built_in[0]; i++) {
        const int status = motech_game_modes_register(&s_modes, s_built_in[i]);
        if (status != MOTECH_OK) {
            (void)fprintf(stderr, "modes: table %u refused, status %d\n", i, status);
            abort();
        }
        for (uint32_t rule = 0; rule < s_built_in[i]->rule_count; rule++) {
            s_values[i][rule] = s_built_in[i]->rules[rule].initial;
        }
    }
    return &s_modes;
}

/**
 * Finds the mode of a match type.
 * @param kind The match type.
 * @return The mode, or nullptr.
 */
const MoTechGameModeDef *Modes_OfKind(int kind) {
    const MoTechGameModes *modes = Modes_All();
    if (kind < MODES_KIND_FIRST || (uint32_t)(kind - MODES_KIND_FIRST) >= modes->count) {
        return nullptr;
    }
    return modes->defs[kind - MODES_KIND_FIRST];
}

/**
 * Finds the match type of a mode.
 * @param id The id of the mode.
 * @return The kind, or -1.
 */
int Modes_KindOf(const char *id) {
    const MoTechGameModes *modes = Modes_All();
    const MoTechGameModeDef *def = motech_game_modes_find(modes, id);
    for (uint32_t i = 0; def != nullptr && i < modes->count; i++) {
        if (modes->defs[i] == def) {
            return MODES_KIND_FIRST + (int)i;
        }
    }
    return -1;
}

/**
 * Gives the chosen values of a mode.
 * @param kind The match type.
 * @return The values, or nullptr.
 */
const int32_t *Modes_Values(int kind) {
    return Modes_OfKind(kind) == nullptr ? nullptr : s_values[kind - MODES_KIND_FIRST];
}

/**
 * Steps the value of a rule.
 * @param kind The match type.
 * @param rule The place of the rule.
 * @param delta The direction.
 * @return MOTECH_OK or MOTECH_ERR_NOT_FOUND.
 */
int Modes_StepValue(int kind, uint32_t rule, int delta) {
    const MoTechGameModeDef *def = Modes_OfKind(kind);
    if (def == nullptr || rule >= def->rule_count) {
        return MOTECH_ERR_NOT_FOUND;
    }
    const MoTechGameRule *range = &def->rules[rule];
    int32_t *value = &s_values[kind - MODES_KIND_FIRST][rule];
    if (delta < 0) {
        *value = *value - range->min < range->step ? range->max : *value - range->step;
    } else {
        *value = range->max - *value < range->step ? range->min : *value + range->step;
    }
    return MOTECH_OK;
}
