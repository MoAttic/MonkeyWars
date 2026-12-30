/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Frag Tag of the cartridge. A marked seat is the monkey that the others hunt. Killing it gives a tag beside the frag,
 * and the seat at the tag limit wins. The game chooses the monkey, and mode_roles.c marks the seat.
 */
#include "modes/mode_cartridge.h"
#include "modes/modes.h"

static const MoTechGameRule s_rules[] = {
    {MOTECH_GAME_RULE_OBJECTIVE, 0, INT32_MAX, 10, 1, "mode_rule_tags"},
    {MOTECH_GAME_RULE_SECONDS, 0, CARTRIDGE_SECONDS_MAX, 600, 60, "mode_rule_match_time"},
};

/**
 * Counts a fall, with a tag when the monkey fell by one of another side.
 * @param step The step of the match.
 * @param victim The seat that fell.
 * @param credited The seat that caused it.
 * @return MOTECH_OK or the refusal of MoTech.
 */
static int frag_tag_eliminated(MoTechGameStep *step, uint32_t victim, uint32_t credited) {
    const bool caught = (step->match->seats[victim].flags & MOTECH_GAME_SEAT_MARKED) != 0;
    if (caught && credited != MOTECH_GAME_SEAT_NONE && !Cartridge_AreTogether(step->match, credited, victim)) {
        return motech_game_score(step, credited, 1, 1);
    }
    return Cartridge_FallAlone(step, victim, credited);
}

const MoTechGameModeDef g_mode_frag_tag = {
    .table = MOTECH_TABLE_HEADER(MoTechGameModeDef),
    .id = "frag-tag",
    .title = "mode_frag_tag",
    .summary = "mode_frag_tag",
    .markers = MOTECH_GAME_MARKER_SPAWN_FFA,
    .participants_min = 1,
    .participants_max = MOTECH_GAME_UNCAPPED,
    .rules = s_rules,
    .rule_count = sizeof s_rules / sizeof s_rules[0],
    .match_start = Cartridge_Start,
    .tick = Cartridge_Tick,
    .eliminated = frag_tag_eliminated,
    .decide = Cartridge_Decide,
};
