/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The spread of a match: a cluster joins fighters over others between them, a pack starts at
 * five, a zone counts once, a pair in touch blocks after two seconds and a death counts once.
 */
#include <math.h>

#include "server/sv_bot_spread.h"
#include "test_check.h"

static Sv_BotSpread spread;
static Sv_BotPlace places[COM_SEAT_MAX];

/**
 * Lays living fighters on a line and forgets the sums.
 * @param count The fighters.
 * @param gap The game units from one to the next.
 */
static void lay(int count, float gap) {
    spread = (Sv_BotSpread){0};
    for (int i = 0; i < COM_SEAT_MAX; ++i)
        places[i] = (Sv_BotPlace){.alive = i < count, .at = {gap * (float)i, 0.0F, 0.0F}};
}

/**
 * Tells whether two numbers are as good as equal.
 * @param a One number.
 * @param b The other.
 * @return True when they are.
 */
static bool same(double a, double b) {
    return fabs(a - b) < 0.001;
}

/**
 * Takes some ticks.
 * @param ticks The ticks.
 * @return The means.
 */
static Sv_BotSpreadMeans take(int ticks) {
    for (int i = 0; i < ticks; ++i)
        Sv_BotSpreadStep(&spread, places);
    return Sv_BotSpreadRead(&spread);
}

/**
 * Runs the checks.
 * @return 0.
 */
int main(void) {
    lay(1, 0.0F);
    Test_Check(same(take(3).fighters, 0.0), "one fighter has no spread");

    lay(16, 250.0F);
    Sv_BotSpreadMeans means = take(2);
    Test_Check(same(means.largest, 16.0) && same(means.packed, 1.0), "a chain of near fighters is one pack");
    Test_Check(same(means.nearest, 5.0) && same(means.zones, 8.0), "the nearest is five metres off, two share a zone");

    lay(16, 600.0F);
    means = take(2);
    Test_Check(same(means.largest, 1.0) && same(means.packed, 0.0), "far fighters form no cluster");
    Test_Check(same(means.zones, 16.0) && same(means.nearest, 12.0), "each has a zone of its own");

    lay(4, 250.0F);
    means = take(1);
    Test_Check(same(means.largest, 4.0) && same(means.packed, 0.0), "four together are no pack");

    lay(2, 90.0F);
    (void)take(SV_SPREAD_BLOCK - 1);
    Test_Check(spread.blocks == 0 && spread.contact == SV_SPREAD_BLOCK - 1, "a short touch is no block");
    (void)take(SV_SPREAD_BLOCK * 2);
    Test_Check(spread.blocks == 1, "a long one is one block");
    places[1].at[0] = 900.0F;
    (void)take(1);
    places[1].at[0] = 90.0F;
    (void)take(SV_SPREAD_BLOCK);
    Test_Check(spread.blocks == 2, "the next touch blocks anew");

    places[1].alive = false;
    (void)take(5);
    Test_Check(spread.deaths == 1, "a death counts once");
    return 0;
}
