/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Runs the one case named by the first argument. */
#include <string.h>

#include "results_fixture.h"

int main(int argc, char **argv) {
    static const struct {
        const char *name;
        void (*run)(void);
    } cases[] = {
        {"solo_order", Case_SoloOrder},
        {"objective_order", Case_ObjectiveOrder},
        {"team_order", Case_TeamOrder},
        {"medal_boundaries", Case_MedalBoundaries},
        {"medal_refusals", Case_MedalRefusals},
        {"win_record", Case_WinRecord},
        {"result_actions", Case_ResultActions},
        {"trial_presentation", Case_TrialPresentation},
        {"trial_map", Case_TrialMap},
        {"match_saves", Case_MatchSaves},
        {"sweep", Case_Sweep},
        {"poisoned_matrix", Case_PoisonedMatrix},
        {"round_isolation", Case_RoundIsolation},
    };
    Test_Check(argc == 2, "one case name");
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        if (strcmp(argv[1], cases[i].name) == 0) {
            cases[i].run();
            return 0;
        }
    }
    Test_Check(false, "a known case name");
    return 1;
}
