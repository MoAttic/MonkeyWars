/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The weapons of the bots in a watch: a swap counts once, one within two seconds is quick, a
 * new life is no swap, and the shots of a new round start over.
 */
#include "server/sv_bot_arms.h"
#include "test_check.h"

static Sv_BotArms arms;

/**
 * Takes some ticks of one bot.
 * @param ticks The ticks.
 * @param seat Its seat.
 * @param now The bot.
 */
static void take(int ticks, int seat, Sv_BotArmsSample now) {
    for (int i = 0; i < ticks; ++i)
        Sv_BotArmsStep(&arms, seat, now);
}

/**
 * Runs the checks.
 * @return 0.
 */
int main(void) {
    take(1, 0, (Sv_BotArmsSample){.alive = true, .weapon = 3});
    Test_Check(arms.swaps == 0 && arms.alive == 0, "the first look at a bot is no swap");
    take(SV_ARMS_QUICK, 0, (Sv_BotArmsSample){.alive = true, .weapon = 3, .shots = 4});
    Test_Check(arms.alive == SV_ARMS_QUICK && arms.shots == 4, "the shots count once");
    take(1, 0, (Sv_BotArmsSample){.alive = true, .weapon = 5, .shots = 4});
    Test_Check(arms.swaps == 1 && arms.quick == 0, "a weapon held for two seconds is put away in good time");
    take(10, 0, (Sv_BotArmsSample){.alive = true, .weapon = 5, .shots = 4});
    take(2, 0, (Sv_BotArmsSample){.alive = true, .weapon = 64, .shots = 6});
    Test_Check(arms.swaps == 2 && arms.quick == 1 && arms.shots == 6, "one held for less is a quick swap");

    take(5, 0, (Sv_BotArmsSample){.weapon = 64, .shots = 6});
    take(5, 0, (Sv_BotArmsSample){.alive = true, .weapon = 7, .shots = 6});
    Test_Check(arms.swaps == 2, "a new life brings its own weapon");
    take(1, 0, (Sv_BotArmsSample){.alive = true, .weapon = 7});
    take(1, 0, (Sv_BotArmsSample){.alive = true, .weapon = 7, .shots = 2});
    Test_Check(arms.shots == 8, "a new round counts its shots from zero");

    take(3, COM_SEAT_MAX - 1, (Sv_BotArmsSample){.alive = true, .weapon = 1});
    Test_Check(arms.swaps == 2, "each seat has its own weapon");
    return 0;
}
