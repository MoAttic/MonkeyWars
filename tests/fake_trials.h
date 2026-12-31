/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module A list of eight Trials, more than the page shows at once and the last of them disabled, for the tests that draw the real Trials pages with no game behind them.
 * Include it in one source file of a test.
 */
#ifndef FAKE_TRIALS_H
#define FAKE_TRIALS_H

#include "../code/ui/screens/trials_screens.h"

int G_TrialsList(TrialsList *list) {
    *list = (TrialsList){.count = 8};
    return 0;
}

const char *G_TrialsListTitle(int place) {
    static const char *const titles[] = {"THE ARENA", "SECOND TRIAL", "THIRD TRIAL", "FOURTH TRIAL",
                                         "ABCDEFGHIJKLMNOPQRSTUVWX", "SIXTH TRIAL", "SEVENTH TRIAL", "THE NETHERSCAPE"};
    return place >= 0 && place < 8 ? titles[place] : nullptr;
}

bool G_TrialsListDisabled(int place) {
    return place < 0 || place >= 7;
}

TrialsNotice G_TrialsNotice(void) {
    return (TrialsNotice){"ABCDEFGHIJKLMNOPQRSTUVWX", "HAS NO CONTROLLER CONNECTED"};
}

#endif
