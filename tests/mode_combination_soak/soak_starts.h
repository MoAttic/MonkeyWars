/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The ways a match starts: Quickmatch, Create Match with one arena, the random arenas and the Gauntlet, the console, the
 * demo behind the title and the Trials. Each seats the fighters and starts the match through the code of the game and fills the
 * plan with what it asked for.
 */
#ifndef SOAK_STARTS_H
#define SOAK_STARTS_H

#include "soak_match.h"

/** How a Create Match deals its teams. */
typedef enum SoakSplit {
    SOAK_SPLIT_TURNS,    /* each fighter takes the next team */
    SOAK_SPLIT_ONE_SIDE, /* everybody is on one team */
    SOAK_SPLIT_UNEVEN,   /* one fighter stands against the rest */
    SOAK_SPLITS
} SoakSplit;

/** The choices of a Create Match that the plan does not hold. */
typedef struct SoakCreate {
    int skill;       /* of the bots, 0 to 4 */
    int minutes;     /* 0 for no limit */
    int teams;       /* 2 to 5, for a match type with teams */
    SoakSplit split;
} SoakCreate;

/** Opens the main menu, which every match here starts from but the demo and the next arena of a rotation. */
void Soak_MainMenu(void);

/** Seats the people and the bots of the plan for a Create Match, with its goal and its teams. */
void Soak_SeatCreate(SoakPlan *plan, const SoakCreate *choice);

/** Starts the match that Soak_SeatCreate seated on the arena at a place of its match type. */
void Soak_StartCreate(SoakPlan *plan, int place);

/** Starts the match that Soak_SeatCreate seated on the next arena of the rotation that runs. False past the last one. */
bool Soak_StartNext(SoakPlan *plan);

/** Draws and starts a Quickmatch for the people and the bots of the plan. */
void Soak_StartQuickmatch(SoakPlan *plan);

/** Starts the match of the plan as the console asks for it: with people a Quickmatch, without them a demo. Every seat is asked to
 * hold a weapon. */
void Soak_StartConsole(SoakPlan *plan, const SoakCreate *choice, int weapon);

/** Starts the demo behind the title. */
void Soak_StartDemo(SoakPlan *plan);

/**
 * Starts a Trial of the cartridge.
 * @param plan Its play_mode is 1 for one player, 2 for two, 3 and 4 for the other lists.
 * @param trial The place in the catalogue.
 * @param partner True when a bot plays Player 2.
 * @return False for an arena without a Trial of that mode.
 */
bool Soak_StartTrial(SoakPlan *plan, int trial, bool partner);

/** Begins a climb of The Netherscape for one or two people. */
void Soak_BeginClimb(SoakPlan *plan, int people);

/** Starts the room of the climb under the cursor, with an ally when asked. False when the climb is over. */
bool Soak_StartRoom(SoakPlan *plan, bool ally);

/** Takes the result of the room into the climb and moves the cursor to an open room. */
void Soak_FinishRoom(const SoakPlan *plan, bool won);

/** Checks that the weapons of the seats are the ones that the match in play asked for, and no others. */
void Soak_CheckWeapons(const SoakPlan *plan, int weapon);

#endif
