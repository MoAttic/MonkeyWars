/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The stalls of a bot: a spell in one place counts from the least length on, a move or a
 * death ends it, a hop does not but is counted, and height counts for a bot that climbs, swims or rides.
 */
#include "server/sv_bot_track.h"
#include "test_check.h"

enum { LEAST = 10 };

static Sv_BotTrack track;
static Sv_BotStall stall;

/**
 * Lets the bot be at one place for some ticks.
 * @param sample The bot.
 * @param ticks The ticks.
 * @return The stalls that ended.
 */
static int stay(Sv_BotSample sample, int ticks) {
    int ended = 0;
    for (int i = 0; i < ticks; ++i)
        ended += Sv_BotTrackStep(&track, &sample, LEAST, &stall);
    return ended;
}

/**
 * Runs the checks.
 * @return 0.
 */
int main(void) {
    const Sv_BotSample here = {.alive = true, .from = 1, .to = 2, .goal = 3, .link = 8};
    Sv_BotSample there = here, over = here, dead = here, held = here;
    there.at[0] = 101.0F;
    over.at[1] = 101.0F;
    dead.alive = false;
    held.deed = SV_BOT_WAITS;

    Test_Check(stay(here, LEAST - 1) == 0 && stay(there, 1) == 0, "a short stand is no stall");
    Test_Check(stay(there, LEAST - 1) == 0, "a stall counts once it ended");
    Test_Check(stay(here, 1) == 1 && stall.ticks == LEAST, "a move ends it");
    Test_Check(stall.at[0] > 100.0F && stall.from == 1 && stall.to == 2 && stall.goal == 3 &&
                   stall.link == 8,
               "the stall names its place and its link");

    Test_Check(stay(over, LEAST) == 0, "a hop is no move");
    over.rises = true;
    Test_Check(stay(over, 1) == 1 && stall.ticks == LEAST + 1, "a climb is one");

    Test_Check(stay(dead, 1) == 0 && stay(here, LEAST) == 0 && stay(dead, 3) == 1,
               "a death ends a stall, once");

    Test_Check(stay(here, 4) == 0 && stay(held, 7) == 0 && stay(there, 1) == 1 &&
                   Sv_BotStallDeed(&stall) == SV_BOT_WAITS,
               "the longest deed names the stall");

    Sv_BotSample jumps = here;
    jumps.airborne = true;
    Test_Check(stay(dead, 1) == 0 && stay(here, 3) == 0 && stay(jumps, 4) == 0 && stay(here, 3) == 0 &&
                   stay(jumps, 4) == 0 && stay(there, 1) == 1 && stall.hops == 2,
               "each time it leaves the ground is one hop");
    Test_Check(stay(there, LEAST) == 0 && stay(dead, 1) == 1 && stall.hops == 0, "the next stall starts at none");
    return 0;
}
