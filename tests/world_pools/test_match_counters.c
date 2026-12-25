/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Confirming_InitMatchCounters starts a match from its rules. A duration that is not finite must not become the time
 * limit. The real unit runs. */
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "test_check.h"

#include <math.h>

typedef struct MatchRules {
    s32 mode;
    s32 fragTag;
    s32 teams;
    s32 captureTheFlag;
} MatchRules;

extern void Confirming_InitMatchCounters(f32 duration, const MatchRules *rules);

Shared_Game g_gameSettings;
float g_confirmationDialogTimeScale = 60.0f;
f32 g_confirmationDialogDefaultTimeLimit = 900.0f;

int main(void)
{
    const MatchRules rules = {2, 1, 1, 0};
    CGameStatus *state = &g_gameSettings.counters;

    state->round = 3;
    state->scores[4] = 9;
    Confirming_InitMatchCounters(5.0f, &rules);
    Test_Check(state->timeLimit == 300.0f && state->mode == 2 && state->teams == 1, "the rules are taken");
    Test_Check(state->round == 0 && state->scores[4] == 0, "a new match has no rounds and no scores");
    Confirming_InitMatchCounters(0.0f, &rules);
    Test_Check(state->timeLimit == 900.0f, "no duration takes the default");
    Confirming_InitMatchCounters(NAN, &rules);
    Test_Check(state->timeLimit == 900.0f, "a duration that is not a number takes the default");
    Confirming_InitMatchCounters(INFINITY, &rules);
    Test_Check(state->timeLimit == 900.0f, "an endless duration takes the default");
    puts("match_counters: ok");
    return 0;
}
