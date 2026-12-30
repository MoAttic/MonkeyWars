/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "server/sv_bot_arms.h"

/**
 * Counts a weapon that a bot put away.
 *
 * @param arms The sums.
 * @param seat The seat of the bot.
 */
static void take_swap(Sv_BotArms *arms, int seat) {
    ++arms->swaps;
    if (arms->held[seat] < SV_ARMS_QUICK)
        ++arms->quick;
    arms->held[seat] = 0;
}

void Sv_BotArmsStep(Sv_BotArms *arms, int seat, Sv_BotArmsSample now) {
    const Sv_BotArmsSample last = arms->last[seat];
    arms->last[seat] = now;
    if (now.shots > last.shots)
        arms->shots += (uint64_t)(now.shots - last.shots);
    if (!now.alive || !last.alive) {
        arms->held[seat] = 0;
        return;
    }
    ++arms->alive;
    if (now.weapon != last.weapon)
        take_swap(arms, seat);
    else
        ++arms->held[seat];
}
