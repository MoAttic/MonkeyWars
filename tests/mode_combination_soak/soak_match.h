/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module One match of the combination soak: what was asked for, the round that plays it with hits, flags, monkeys and ends, and
 * the promises that hold in every frame of it.
 */
#ifndef SOAK_MATCH_H
#define SOAK_MATCH_H

#include <stdint.h>

#include "TYPES.H"
#include "qcommon/com_seat.h"

/** How a match stops. A match that nobody can win stops at any of them too. */
typedef enum SoakEnd {
    SOAK_END_GOAL,  /* the players reach the goal, or the console ends the match when they are too slow */
    SOAK_END_CLOCK, /* the time of the match runs out */
    SOAK_END_QUIT   /* somebody leaves in the middle of it */
} SoakEnd;

/** What was asked for. A value below zero was left to a draw, so nothing is promised about it. */
typedef struct SoakPlan {
    const char *start; /* the way it was started, for the words of a failure */
    int kind, level;
    int people, bots;
    int goal;          /* frags, tags or captures, 0 for none */
    int play_mode;     /* g_gameSettings.controllerMode, 0 outside a Trial */
    int hz;            /* the ticks of a second */
    int ticks;         /* the most game time to play, in fifteenths of a second */
    SoakEnd end;
    uint64_t seed;     /* of the hits */
    bool friendly;     /* teammates hurt each other */
    uint8_t teams[COM_SEAT_MAX]; /* the team of each seat in a match with teams */
    bool teamed;       /* the teams above were asked for */
} SoakPlan;

/** What a match left behind. Two matches from one plan leave the same. */
typedef struct SoakResult {
    uint64_t digest; /* of the places, the health and the scores of every frame */
    int falls;
    bool at_goal;
    bool people_won;
} SoakResult;

/** Ends the program with the words of a broken promise and the plan that broke it. */
void Soak_Require(const SoakPlan *plan, bool kept, const char *promise);

/**
 * Plays a match that the game has just started, from the load of its round to its end.
 * @param plan What was asked for.
 * @return What it left behind.
 */
SoakResult Soak_Play(const SoakPlan *plan);

/** Tells whether teams play a match type. */
bool Soak_HasTeams(int kind);

#endif
