/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The lines of the display that more than one mode shows.
 */
#ifndef MODES_MODE_HUD_H
#define MODES_MODE_HUD_H

#include "motech/gamemode.h"

/** The time left of the match, or of the round in a mode with rounds. The limit is 0 without a time limit. */
static inline MoTechGameHudItem ModeHud_Clock(const MoTechGameMatch *match) {
    const int32_t time = motech_game_rule(match, MOTECH_GAME_RULE_SECONDS);
    return (MoTechGameHudItem){
        .kind = MOTECH_GAME_HUD_CLOCK, .value = time > 0 ? time - (int32_t)match->round_ticks : 0, .limit = time};
}

/** Tells whether a seat takes part and is not out. */
static inline bool ModeHud_StillIn(const MoTechGameSeat *seat) {
    return (seat->flags & (MOTECH_GAME_SEAT_PRESENT | MOTECH_GAME_SEAT_OUT)) == MOTECH_GAME_SEAT_PRESENT;
}

/** The teams that are still in, or the seats of a match without teams. */
static inline MoTechGameHudItem ModeHud_Remaining(const MoTechGameMatch *match) {
    int32_t left = 0;
    for (uint32_t i = 0; i < match->seat_count; i++) {
        const MoTechGameSeat *seat = &match->seats[i];
        bool counts = ModeHud_StillIn(seat);
        /* A team counts once, with its first seat. */
        for (uint32_t k = 0; counts && seat->team != MOTECH_GAME_TEAM_NONE && k < i; k++) {
            counts = match->seats[k].team != seat->team || !ModeHud_StillIn(&match->seats[k]);
        }
        left += counts ? 1 : 0;
    }
    return (MoTechGameHudItem){.kind = MOTECH_GAME_HUD_REMAINING, .value = left};
}

#endif
