/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Frag Tag of the cartridge. A marked seat is the monkey that the others hunt. The game chooses the monkey, counts the
 * tags and ends the match, so the table has no rule and decides nothing. mode_roles.c marks the seats.
 */
#include "modes/modes.h"

/**
 * Starts the match, with no monkey yet.
 * @param step The step of the match.
 * @return MOTECH_OK.
 */
static int frag_tag_start(MoTechGameStep *step) {
    (void)step;
    return MOTECH_OK;
}

/**
 * Leaves the match in play. The game ends it at its tag limit or without time.
 * @param step The step of the match.
 * @return MOTECH_OK.
 */
static int frag_tag_decide(MoTechGameStep *step) {
    (void)step;
    return MOTECH_OK;
}

const MoTechGameModeDef g_mode_frag_tag = {
    .table = MOTECH_TABLE_HEADER(MoTechGameModeDef),
    .id = "frag-tag",
    .title = "mode_frag_tag",
    .summary = "mode_frag_tag",
    .markers = MOTECH_GAME_MARKER_SPAWN_FFA,
    .participants_min = 1,
    .participants_max = MOTECH_GAME_UNCAPPED,
    .match_start = frag_tag_start,
    .decide = frag_tag_decide,
};
