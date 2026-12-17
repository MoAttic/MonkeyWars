/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "in_public.h"
#include <string.h>

void In_Init(In_State *state) {
    *state = (In_State){
        .bindings = {SYS_KEY_W, SYS_KEY_S, SYS_KEY_A, SYS_KEY_D, SYS_KEY_SPACE, SYS_KEY_CONTROL}};
}
bool In_Bind(In_State *state, In_Action action, Sys_Key key) {
    if ((unsigned)action >= IN_ACTIONS || (unsigned)key >= SYS_KEY_COUNT)
        return false;
    state->bindings[action] = key;
    return true;
}
void In_Update(In_State *state, const Sys_Input *input) {
    for (size_t p = 0; p < SYS_PLAYERS; ++p) {
        for (size_t a = 0; a < IN_ACTIONS; ++a) {
            bool held = input->pads[p].connected && input->pads[p].buttons[a];
            if (input->pads[p].connected) {
                if (a == IN_FORWARD)
                    held |= input->pads[p].axes[1] < -0.25f;
                if (a == IN_BACK)
                    held |= input->pads[p].axes[1] > 0.25f;
                if (a == IN_LEFT)
                    held |= input->pads[p].axes[0] < -0.25f;
                if (a == IN_RIGHT)
                    held |= input->pads[p].axes[0] > 0.25f;
            }
            if (p == 0)
                held |= input->keys[state->bindings[a]] || (a == IN_FIRE && input->mouse[0]);
            state->pressed[p][a] |= held && !state->held[p][a];
            state->held[p][a] = held;
        }
    }
    state->look_x += input->mouse_x;
    state->look_y += input->mouse_y;
}
void In_EndTick(In_State *state) {
    memset(state->pressed, 0, sizeof(state->pressed));
    state->look_x = state->look_y = 0;
}
