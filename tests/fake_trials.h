/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module A list of eight Trials for two players, for the tests that draw the real Trials pages with no game behind them.
 * Include it in one source file of a test.
 */
#ifndef FAKE_TRIALS_H
#define FAKE_TRIALS_H

#include "../code/ui/screens/trials_screens.h"

int G_TrialsList(bool again, TrialsList *list) {
    (void)again;
    *list = (TrialsList){.count = 8};
    return 0;
}

int G_TrialsSeats(TrialsSeats *seats) {
    *seats = (TrialsSeats){.title = "ABCDEFGHIJKLMNOPQRSTUVWX", .limits = Headcount_TrialLimits(2), .count = {1, 1}};
    return 0;
}

const char *G_TrialsListTitle(int place) {
    static const char *const titles[] = {"THE ARENA",       "LOST LAND",     "SEEDS OF EVIL", "OBLIVION",
                                         "ABCDEFGHIJKLMNOPQRSTUVWX", "SECOND MAP", "THIRD MAP",  "THE CATACOMBS"};
    return place >= 0 && place < 8 ? titles[place] : nullptr;
}

TrialsNotice G_TrialsNotice(void) {
    return (TrialsNotice){"ABCDEFGHIJKLMNOPQRSTUVWX", "IS NOT IN THIS VERSION YET"};
}

#endif
