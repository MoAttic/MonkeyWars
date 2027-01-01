/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The fighters of a Trial while its matchup stands, before its match starts.
 *
 * The cartridge seats the rivals of a Trial as its match starts, and draws most of those of a Trial for two at random. The matchup shows
 * them first, so the same seating runs as it opens. As it closes, the seats and the random numbers go back to where they were, so a player
 * who goes back to the map leaves no trace. A match that is entered seats itself as it always did and draws the very same rivals. Much runs
 * between the two, and the level that loads behind the menus as the arena goes starts actors that draw too. So the numbers of an entered
 * matchup wait until the match start takes them, right before it seats.
 */
#ifndef PORT_TRIAL_MATCHUP_H
#define PORT_TRIAL_MATCHUP_H

struct Shared_PlayerSettingsRecord;

/** Seats the match of the chosen Trial for its matchup. A matchup that stands already makes room first. */
void Matchup_Seat(void);

/** Enters the match of the matchup that stands: its random numbers now wait for Matchup_TakeDraws. Does nothing when none stands. */
void Matchup_Enter(void);

/** Puts the seats, the match settings and, unless its match was entered, the random numbers back to where they were before the matchup. Does
 * nothing when none stands. */
void Matchup_Leave(void);

/** Puts the random numbers back to those the matchup drew its rivals from, for a match that was entered from one. The match start calls it
 * right before it seats the match. Does nothing for any other match. */
void Matchup_TakeDraws(void);

/**
 * Finds the fighter whose body stands in a corner of the matchup.
 * @param corner The corner (ui/screens/trial_matchup.h).
 * @return The seat, or nullptr for a window that is empty, is shared, or shows a portrait, and while no matchup stands.
 */
const struct Shared_PlayerSettingsRecord *Matchup_Fighter(int corner);

#endif
