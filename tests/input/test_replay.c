/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "client/in_public.h"
#include "client/in_replay.h"
#include "../test_check.h"
int main(void) {
    In_Replay replay;
    Test_Check(In_ReplayParse(&replay, "# tick forward strafe dx dy jump fire\n"
                                       "0 1 0 20 -5 0 0\n2 0 -1 0 0 1 0\n3 0 0 0 0 0 1\n"),
               "parse ordered action samples");
    Sys_Input sample;
    In_State state;
    In_Init(&state);
    In_ReplayInput(&replay, 0, &sample);
    In_Update(&state, &sample);
    Test_Check(state.held[0][IN_FORWARD] && state.look_x == 20 && state.look_y == -5,
               "replay uses the same action binding path as physical input");
    In_EndTick(&state);
    In_ReplayInput(&replay, 1, &sample);
    In_Update(&state, &sample);
    Test_Check(state.held[0][IN_FORWARD] && !state.pressed[0][IN_FORWARD] && state.look_x == 0,
               "held input persists without repeating motion or press edges");
    In_EndTick(&state);
    In_ReplayInput(&replay, 2, &sample);
    In_Update(&state, &sample);
    Test_Check(state.pressed[0][IN_JUMP] && !state.pressed[0][IN_FIRE] &&
                   !state.held[0][IN_FORWARD] && state.held[0][IN_LEFT],
               "jump is independent of fire and new sample releases old movement");
    In_EndTick(&state);
    In_ReplayInput(&replay, 3, &sample);
    In_Update(&state, &sample);
    Test_Check(state.pressed[0][IN_FIRE] && !state.held[0][IN_JUMP], "fire edge");
    const char *invalid[] = {"",
                             "1 0 0 0 0 0 0",
                             "0 0 0 nan 0 0 0",
                             "0 0 0 0 0 0 0\n0 1 0 0 0 0 0",
                             "0 2 0 0 0 0 0",
                             "0 0 0 0 0 0.5 0",
                             "0 0 0 0 0 0 0 garbage",
                             "-1 0 0 0 0 0 0",
                             "0 1e100 0 0 0 0 0",
                             "0 0 0 0 0 0 0\n1.5 0 0 0 0 0 0"};
    for (size_t i = 0; i < sizeof(invalid) / sizeof(invalid[0]); ++i)
        Test_Check(!In_ReplayParse(&replay, invalid[i]), "reject malformed replay");
    return 0;
}
