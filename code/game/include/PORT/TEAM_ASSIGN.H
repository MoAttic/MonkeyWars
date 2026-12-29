/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The team each fighter of the next match was given on character select. It holds the people first, then the bots, each in the
 * order of their seats, and the start of the match reads it.
 */
#ifndef PORT_TEAM_ASSIGN_H
#define PORT_TEAM_ASSIGN_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** The team of a fighter without one, the value MOTECH_GAME_TEAM_NONE has. */
#define TEAM_ASSIGN_NONE UINT32_MAX

/** Forgets every team, for a match that has none or whose teams nobody chose. */
void G_TeamsClear(void);

/**
 * Takes the teams of the match being set up.
 * @param teams The team of each fighter, from 0.
 * @param people How many of them are people, who come first.
 * @param count How many fighters there are, 0 to COM_SEAT_MAX.
 */
void G_TeamsTake(const uint32_t *teams, uint32_t people, uint32_t count);

/** Gives the number of teams: one more than the highest that was chosen, at least two, or 0 while there are none. */
uint32_t G_TeamsCount(void);

/** Tells whether there are teams and one of them holds every fighter. Such a match may not start. */
bool G_TeamsOneHoldsAll(void);

/**
 * Gives the team of a seat, for the start of a match, once Join_SeatJoinRequests has seated the bots.
 * @param seat The place in g_gameSettings.playerSettings.
 * @return The team from 0, or TEAM_ASSIGN_NONE for an empty seat, a seat past the last one or while there are no teams.
 */
uint32_t G_TeamOfSeat(uint32_t seat);

#ifdef __cplusplus
}
#endif

#endif
