/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The fighters of a Trial while its matchup stands, before its match starts.
 *
 * The cartridge seats the rivals of a Trial as its match starts, and draws most of those of a Trial for two at random. The matchup shows
 * them first, so the same seating runs as it opens. As it closes, the seats and the random numbers go back to where they were. The match
 * start then seats the match as it always did and draws the very same rivals, and a player who goes back to the map leaves no trace.
 */
#ifndef PORT_TRIAL_MATCHUP_H
#define PORT_TRIAL_MATCHUP_H

struct Shared_PlayerSettingsRecord;

/** Seats the match of the chosen Trial for its matchup. A matchup that stands already makes room first. */
void Matchup_Seat(void);

/** Puts the seats, the match settings and the random numbers back to where they were before the matchup. Does nothing when none stands. */
void Matchup_Leave(void);

/**
 * Finds the fighter whose body stands in a corner of the matchup.
 * @param corner The corner (ui/screens/trial_matchup.h).
 * @return The seat, or nullptr for a window that is empty, is shared, or shows a portrait, and while no matchup stands.
 */
const struct Shared_PlayerSettingsRecord *Matchup_Fighter(int corner);

#endif
