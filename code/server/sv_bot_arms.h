/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module How the bots of a match use their weapons: how often each one swaps, how soon it puts a weapon
 * away again and how often it fires. It knows nothing of the game and takes one sample of a bot a tick.
 */
#ifndef SV_BOT_ARMS_H
#define SV_BOT_ARMS_H

#include <stdbool.h>
#include <stdint.h>

#include "qcommon/com_seat.h"

enum { SV_ARMS_QUICK = 120 /* two seconds */ };

/** One bot at one tick. */
typedef struct Sv_BotArmsSample {
    bool alive;
    int32_t weapon; /* in hand */
    int32_t shots;  /* counted since the round began */
} Sv_BotArmsSample;

/** The sums over all ticks and all bots. */
typedef struct Sv_BotArms {
    uint64_t alive; /* ticks of all bots */
    uint64_t swaps;
    uint64_t quick; /* of them, those that put a weapon away within SV_ARMS_QUICK ticks */
    uint64_t shots;
    uint32_t held[COM_SEAT_MAX]; /* ticks each bot holds its weapon */
    Sv_BotArmsSample last[COM_SEAT_MAX];
} Sv_BotArms;

/**
 * Takes one bot at one tick. A weapon that changes with a new life is no swap.
 *
 * @param arms The sums, all zero before the first tick.
 * @param seat The seat of the bot, 0 to COM_SEAT_MAX - 1.
 * @param now The bot.
 */
void Sv_BotArmsStep(Sv_BotArms *arms, int seat, Sv_BotArmsSample now);

#endif
