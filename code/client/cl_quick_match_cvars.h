/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef RWE_QUICK_MATCH_CVARS_H
#define RWE_QUICK_MATCH_CVARS_H

#include "cl_quick_match.h"
#include "qcommon/com_public.h"
#include <stdio.h>

/* The archived Quick Match setting. The map, bots, weapons and win condition are drawn on every start. */
static const char quick_skill_cvar[] = "g_quickSkill";

static inline bool validate_quick_skill(void *context, const char *value) {
    (void)context;
    return QuickMatch_SkillValid(value);
}

static inline bool register_quick_match(Com_Cvars *vars) {
    QuickMatchChoices defaults;
    char skill[8];
    QuickMatch_Defaults(&defaults);
    snprintf(skill, sizeof skill, "%d", defaults.skill);
    return Com_CvarRegister(vars, quick_skill_cvar, skill, COM_CVAR_ARCHIVE) &&
           Com_CvarSetValidator(vars, quick_skill_cvar, validate_quick_skill, NULL);
}

/* Reads the cvar into the choices the game side asks for. */
static inline void load_quick_match(const Com_Cvars *vars, QuickMatchChoices *choices) {
    const Com_Cvar *skill = Com_CvarFind(vars, quick_skill_cvar);
    QuickMatch_FromText(choices, skill ? skill->value : NULL);
}

#endif
