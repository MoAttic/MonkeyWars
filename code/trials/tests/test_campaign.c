/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The list of the Trials: The Arena and The Netherscape in this order, who plays each, and nothing outside the two. */
#include <string.h>

#include "test_check.h"
#include "trials/trials_campaign.h"

/**
 * Checks both entries of the list and its ends.
 * @return 0. A failed check ends the program.
 */
int main(void) {
    Test_Check(TrialsCampaign_Count() == 2, "the list holds two Trials");

    const TrialsCampaign *arena = TrialsCampaign_At(0);
    Test_Check(arena != nullptr && strcmp(arena->title, "THE ARENA") == 0 && arena->roster == TRIALS_ROSTER_CARTRIDGE,
               "The Arena is first and is played with the fighters of the cartridge");
    Test_Check(arena->graph[0] == '\0' && arena->pack[0] == '\0' && arena->seats == 2, "it climbs no map, needs no pack and seats two");

    const TrialsCampaign *netherscape = TrialsCampaign_At(1);
    Test_Check(netherscape != nullptr && strcmp(netherscape->title, "THE NETHERSCAPE") == 0 && netherscape->roster == TRIALS_ROSTER_ANY,
               "The Netherscape is second and is played with any fighter");
    Test_Check(strcmp(netherscape->graph, TRIALS_ENDLESS_KEY) == 0 && netherscape->pack[0] == '\0' && netherscape->seats == 2,
               "they climb the endless map, need no pack and seat two");

    Test_Check(!arena->disabled && netherscape->disabled, "The Arena can be chosen and The Netherscape is greyed");

    Test_Check(TrialsCampaign_At(-1) == nullptr && TrialsCampaign_At(2) == nullptr, "no Trial stands outside the list");
    return 0;
}
