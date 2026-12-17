/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "client/in_public.h"
#include "../test_check.h"

int main(void) {
    In_State state;
    In_Init(&state);
    Test_Check(!In_Bind(&state, IN_ACTIONS, SYS_KEY_W) &&
                   !In_Bind(&state, IN_FORWARD, SYS_KEY_COUNT),
               "binding bounds");
    Sys_Input input = {.keys = {[SYS_KEY_W] = true}, .mouse_x = 3};
    In_Update(&state, &input);
    Test_Check(state.held[0][IN_FORWARD] && state.pressed[0][IN_FORWARD], "keyboard press");
    input.keys[SYS_KEY_W] = false;
    In_Update(&state, &input);
    Test_Check(!state.held[0][IN_FORWARD] && state.pressed[0][IN_FORWARD] && state.look_x == 6,
               "release before a tick preserves press edge and mouse motion");
    In_EndTick(&state);
    Test_Check(!state.pressed[0][IN_FORWARD] && state.look_x == 0, "edges clear after tick");
    input.pads[1].connected = true;
    input.pads[1].axes[0] = -0.8f;
    input.pads[1].buttons[SYS_PAD_JUMP] = true;
    In_Update(&state, &input);
    Test_Check(state.held[1][IN_LEFT] && state.pressed[1][IN_JUMP],
               "second player axes and buttons");
    In_EndTick(&state);
    In_Update(&state, &input);
    Test_Check(!state.pressed[1][IN_JUMP], "held action does not repeat edge");
    Test_Check(In_Bind(&state, IN_FORWARD, SYS_KEY_D), "rebind action");
    input.keys[SYS_KEY_D] = true;
    input.pads[1].connected = false;
    In_Update(&state, &input);
    Test_Check(state.held[0][IN_FORWARD] && !state.held[1][IN_JUMP] && !state.held[1][IN_LEFT],
               "binding and unplugged pad");
    return 0;
}
