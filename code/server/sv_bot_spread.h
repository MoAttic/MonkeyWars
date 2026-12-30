/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module How far the fighters of a match keep apart: who is nearest to whom, how many crowd in one
 * cluster, how many zones they fill and how long two bodies block each other. It knows nothing of
 * the game and takes the places of all fighters once a tick.
 */
#ifndef SV_BOT_SPREAD_H
#define SV_BOT_SPREAD_H

#include <stdbool.h>
#include <stdint.h>

#include "qcommon/com_seat.h"

/** One fighter at one tick. */
typedef struct Sv_BotPlace {
    bool alive;
    float at[3]; /* game units */
} Sv_BotPlace;

/** The sums over all ticks. */
typedef struct Sv_BotSpread {
    uint64_t ticks;    /* ticks with two fighters alive or more */
    uint64_t fighters; /* fighters alive, summed over those ticks */
    uint64_t packed;   /* of them, those in a cluster of SV_SPREAD_PACK or more */
    uint64_t largest;  /* the size of the largest cluster, summed */
    uint64_t zones;    /* the zones with a fighter in them, summed */
    double nearest;    /* the distance of each fighter to the nearest other one, summed */
    uint64_t contact;  /* ticks of all pairs that touch */
    uint64_t blocks;   /* spells of a pair in touch that lasted SV_SPREAD_BLOCK ticks */
    uint64_t deaths;
    uint32_t touch[COM_SEAT_MAX][COM_SEAT_MAX]; /* ticks each pair is in touch now */
    bool lived[COM_SEAT_MAX];
} Sv_BotSpread;

/** The numbers of a watch, each a mean over its time. */
typedef struct Sv_BotSpreadMeans {
    double fighters; /* alive at a time */
    double nearest;  /* metres to the nearest other fighter */
    double largest;  /* fighters in the largest cluster */
    double packed;   /* share of the fighters that stand in a pack, 0 to 1 */
    double zones;    /* zones with a fighter in them */
} Sv_BotSpreadMeans;

enum {
    SV_SPREAD_PACK = 5,   /* the fighters that make a cluster a pack: one more than a match of the cartridge has */
    SV_SPREAD_BLOCK = 120 /* two seconds */
};

/**
 * Takes one tick.
 *
 * @param spread The sums, all zero before the first tick.
 * @param places One place for each seat. A seat without a fighter is not alive.
 */
void Sv_BotSpreadStep(Sv_BotSpread *spread, const Sv_BotPlace places[COM_SEAT_MAX]);

/**
 * Gives the means of the ticks taken so far.
 *
 * @param spread The sums.
 * @return The means, all zero before two fighters were alive.
 */
Sv_BotSpreadMeans Sv_BotSpreadRead(const Sv_BotSpread *spread);

#endif
