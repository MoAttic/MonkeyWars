/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Which team each fighter of the next match is on.
 *
 * The first half works on fighters the caller keeps, with no largest number of fighters or teams. The second half holds the
 * fighters of the match that is being set up: people first, then bots, each in the order of their seats. A mode whose teams
 * may be chosen reads it when the match starts. The team wheel of Team Blood Lust and Capture the Flag does not use it.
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

/** One fighter. The id names it for as long as it stays in the match. */
typedef struct TeamFighter {
    uint32_t id;
    uint32_t team; /* below the number of teams, or TEAM_ASSIGN_NONE while teams are off */
} TeamFighter;

/** The fighters of one match, in the caller's array, in the order they are dealt out. */
typedef struct TeamAssign {
    TeamFighter *fighters;
    uint32_t capacity;
    uint32_t count;
    uint32_t teams; /* 0 for off, else 2 to count */
} TeamAssign;

/* ---- the choice, for any number of fighters and teams ------------------------------------------------------------- */

/**
 * Takes the fighters that are in the match now. One that stays keeps its team, one that joins goes to the smallest team, the
 * first one on a tie. The number of teams falls to the number of fighters, and to off below 2. A fighter whose team is gone
 * with it joins the smallest one left.
 * @param assign The choice.
 * @param ids The ids in the order of the deal, no id twice.
 * @param count How many there are.
 * @return MOTECH_OK, or MOTECH_ERR_FULL with nothing changed when the array has no room for them.
 */
int TeamAssign_Follow(TeamAssign *assign, const uint32_t *ids, uint32_t count);

/** Deals the fighters out in turn: fighter n joins team n modulo the number of teams. */
void TeamAssign_Deal(TeamAssign *assign);

/** Turns the number of teams by one, off, 2, 3 up to one team each, around both ends, and deals again. */
void TeamAssign_TurnTeams(TeamAssign *assign, int delta);

/**
 * Turns the team of one fighter by one, around both ends.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a place without a fighter or while teams are off.
 */
int TeamAssign_TurnFighter(TeamAssign *assign, uint32_t place, int delta);

/** Tells whether teams are on and one of them holds every fighter. Such a match may not start. */
bool TeamAssign_OneHoldsAll(const TeamAssign *assign);

/** Gives the team of an id, TEAM_ASSIGN_NONE for an id that is not in the match or while teams are off. */
uint32_t TeamAssign_Find(const TeamAssign *assign, uint32_t id);

/* ---- the match being set up --------------------------------------------------------------------------------------- */

/** The choice of the match being set up. It lasts until the game ends, so a next match opens with the teams of the last. */
TeamAssign *G_Teams(void);

/** Takes the people and bots of the match being set up, after either changed. */
void G_TeamsFollow(void);

/** Gives the number of teams of the match being set up, 0 while teams are off. */
uint32_t G_TeamsCount(void);

/**
 * Gives the team of a seat, for the start of a match, once Join_SeatJoinRequests has seated the bots.
 * @param seat The place in g_gameSettings.playerSettings.
 * @return The team from 0, or TEAM_ASSIGN_NONE for an empty seat, a seat past the last one or while teams are off.
 */
uint32_t G_TeamOfSeat(uint32_t seat);

#ifdef __cplusplus
}
#endif

#endif
