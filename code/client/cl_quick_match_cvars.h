/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef RWE_QUICK_MATCH_CVARS_H
#define RWE_QUICK_MATCH_CVARS_H

#include "cl_quick_match.h"
#include "motech/cvar.h"
#include <stdio.h>

/* The archived Quick Match setting. The map, bots, weapons and win condition are drawn on every start. */
static const char quick_skill_cvar[] = "g_quickSkill";

static inline bool validate_quick_skill(void *context, const char *value) {
    (void)context;
    return QuickMatch_SkillValid(value);
}

static inline bool register_quick_match(MoTechCvarRegistry *vars) {
    QuickMatchChoices defaults;
    char skill[8];
    QuickMatch_Defaults(&defaults);
    snprintf(skill, sizeof skill, "%d", defaults.skill);
    return motech_cvar_register(vars, quick_skill_cvar, skill, MOTECH_CVAR_ARCHIVE) &&
           motech_cvar_set_validator(vars, quick_skill_cvar, validate_quick_skill, nullptr) == MOTECH_OK;
}

/* Reads the cvar into the choices the game side asks for. False when the cvar is missing or holds no valid rank. */
static inline bool load_quick_match(const MoTechCvarRegistry *vars, QuickMatchChoices *choices) {
    const MoTechCvar *skill = motech_cvar_find(vars, quick_skill_cvar);
    return skill && QuickMatch_FromText(choices, skill->string);
}

#endif
