/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The registry of the modes and the chosen values of their rules.
 */
#include "modes/modes.h"

/** The match types of the cartridge by their kind. */
static const MoTechGameModeDef *const s_cartridge[] = {
    [MODES_KIND_CAPTURE_THE_FLAG] = &g_mode_capture_the_flag,
    [MODES_KIND_FRAG_TAG] = &g_mode_frag_tag,
    [MODES_KIND_BLOOD_LUST] = &g_mode_blood_lust,
    [MODES_KIND_TEAM_BLOOD_LUST] = &g_mode_team_blood_lust,
};
static_assert(sizeof s_cartridge / sizeof s_cartridge[0] == MODES_KIND_FIRST, "every kind of the cartridge has a table");

static MoTechGameModes s_modes;
static int32_t s_values[MOTECH_GAME_MODES_MAX][MOTECH_GAME_RULES_MAX];

/**
 * Gives the registered modes.
 * @return The modes.
 */
const MoTechGameModes *Modes_All(void) {
    return &s_modes;
}

/**
 * Registers a mode, whose rules start at their initial values.
 * @param mode The table of the mode.
 * @return MOTECH_OK or the refusal of MoTech.
 */
int Modes_Register(const MoTechGameModeDef *mode) {
    const uint32_t place = s_modes.count;
    const int status = motech_game_modes_register(&s_modes, mode);
    for (uint32_t rule = 0; status == MOTECH_OK && rule < mode->rule_count; rule++) {
        s_values[place][rule] = mode->rules[rule].initial;
    }
    return status;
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
 * Finds the table of a match type of the cartridge.
 * @param kind The match type.
 * @return The table, or nullptr.
 */
const MoTechGameModeDef *Modes_Cartridge(int kind) {
    return kind >= 0 && kind < MODES_KIND_FIRST ? s_cartridge[kind] : nullptr;
}

/**
 * Tells what a match type is played for, as its first rule says it.
 * @param kind The match type.
 * @return The goal.
 */
ModesGoal Modes_GoalOf(int kind) {
    const MoTechGameModeDef *mode = Modes_Cartridge(kind);
    if (mode == nullptr) {
        return MODES_GOAL_OWN;
    }
    if (mode->rules[0].kind == MOTECH_GAME_RULE_SCORE) {
        return MODES_GOAL_FRAGS;
    }
    return (mode->traits & MOTECH_GAME_TRAIT_CARRY) != 0 ? MODES_GOAL_FLAGS : MODES_GOAL_TAGS;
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
