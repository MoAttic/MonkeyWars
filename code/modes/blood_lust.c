/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Blood Lust and Team Blood Lust of the cartridge. A kill gives a frag and a suicide takes one. In the team mode the
 * team counts with its player, and killing a teammate costs a frag too. The side at the frag limit wins.
 */
#include "modes/mode_cartridge.h"
#include "modes/modes.h"

static const MoTechGameRule s_rules[] = {
    {MOTECH_GAME_RULE_SCORE, 0, INT32_MAX, 10, 1, "mode_rule_frags"},
    {MOTECH_GAME_RULE_SECONDS, 0, CARTRIDGE_SECONDS_MAX, 600, 60, "mode_rule_match_time"},
};

const MoTechGameModeDef g_mode_blood_lust = {
    .table = MOTECH_TABLE_HEADER(MoTechGameModeDef),
    .id = "blood-lust",
    .title = "mode_blood_lust",
    .summary = "mode_blood_lust",
    .markers = MOTECH_GAME_MARKER_SPAWN_FFA,
    .participants_min = 1,
    .participants_max = MOTECH_GAME_UNCAPPED,
    .rules = s_rules,
    .rule_count = sizeof s_rules / sizeof s_rules[0],
    .match_start = Cartridge_Start,
    .tick = Cartridge_Tick,
    .eliminated = Cartridge_FallAlone,
    .decide = Cartridge_Decide,
};

const MoTechGameModeDef g_mode_team_blood_lust = {
    .table = MOTECH_TABLE_HEADER(MoTechGameModeDef),
    .id = "team-blood-lust",
    .title = "mode_team_blood_lust",
    .summary = "mode_team_blood_lust",
    .traits = MOTECH_GAME_TRAIT_TEAMS,
    .markers = MOTECH_GAME_MARKER_SPAWN_FFA,
    .participants_min = 1,
    .participants_max = MOTECH_GAME_UNCAPPED,
    .teams_max = MOTECH_GAME_UNCAPPED,
    .rules = s_rules,
    .rule_count = sizeof s_rules / sizeof s_rules[0],
    .match_start = Cartridge_Start,
    .tick = Cartridge_Tick,
    .eliminated = Cartridge_FallOfTeams,
    .decide = Cartridge_Decide,
};
