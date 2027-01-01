/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module A matchup of two players with two rivals, a list of eight Trials, more than the page shows at once and the last of them disabled, and the map of a run, for the tests
 * that draw the real Trials pages with no game behind them.
 * Include it in one source file of a test.
 */
#ifndef FAKE_TRIALS_H
#define FAKE_TRIALS_H

#include "../code/ui/screens/trial_map.h"
#include "../code/ui/screens/trial_matchup.h"
#include "../code/ui/screens/trials_screens.h"

int G_TrialMatchup(TrialMatchup *matchup) {
    *matchup = (TrialMatchup){.side = {{2, {{"TUROK", 35, 1, true}, {"MANTID DRONE", 36, 2, true}}}, {2, {{"JUGGERNAUT", 37, 0, true}, {"LORD OF THE DEAD", 38, 0, true}}}}};
    return 0;
}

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

/** Gives the map of a run whose first room is won: two open rooms over it, the cursor on the left one, and a shut one over both. */
[[maybe_unused]] static const TrialMap *fake_run_map(void) {
    static const TrialMap map = {
        .climb = 1, .frontier = 1, .focus = 2, .tally = {.floor = 2, .best = 24, .lives = 3}, .rooms = 4, .links = 4,
        .room = {{.number = 1, .floor = 0, .column = 1, .stage = TRIAL_STAGE_FINISHED, .next = {-1, -1, -1, -1}},
                 {.number = 2, .floor = 1, .column = 0, .stage = TRIAL_STAGE_PENDING, .next = {3, -1, -1, -1}},
                 {.number = 3, .floor = 1, .column = 2, .stage = TRIAL_STAGE_PENDING, .next = {-1, 2, -1, -1}},
                 {.number = 4, .floor = 2, .column = 1, .stage = TRIAL_STAGE_SHUT, .next = {-1, -1, -1, -1}}},
        .link = {{0, 1}, {0, 2}, {1, 3}, {2, 3}}};
    return &map;
}

#endif
