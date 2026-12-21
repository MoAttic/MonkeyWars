/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "client/in_controllers.h"
#include "../test_check.h"
#include <string.h>

/* Original64404 probes20261018T213447631806Z..20261018T213450914159Z:
 * five gate combinations,685 whole-profile word checks each,zero differences.
 * Dispatch alone is stubbed; it is reached four times only at active/input1. */
static void seed_profile(In_ControllerProfile *p, unsigned i) {
    *p = (In_ControllerProfile){0};
    p->port = (uint8_t)i;
    p->connected = i == 1;
    p->input_buttons = 0x80001000u + i;
    p->input_connection =
        (In_Connection){.reserved = 0x1234, .status = 0x80, .flags = (uint8_t)(0x42 + i)};
    p->input_history[0] = 0x100 + i;
    p->input_history[1] = 0x200 + i;
    p->input_history[2] = 0x300 + i;
    p->buttons = 0x400 + i;
    p->previous_buttons = 0xa5a5a5a5u;
    p->connection = (In_Connection){.reserved = 0xa5a5, .status = 0xa5, .flags = 0xa5};
    p->history[0] = p->history[1] = p->button_state = 0xa5a5a5a5u;
    p->stick_x = (int8_t)(-128 + (int)i);
    p->stick_y = (int8_t)(127 - (int)i);
    p->previous_stick_x = p->previous_stick_y = -91;
    p->mode = 9;
    p->processing_state = 13;
    p->accessory_result = -1;
    p->input_state[0] = 23;
    p->repeat_state[1] = 57;
    p->samples[31].flags = 0x85;
    p->feedback.base_level = 27;
}
static void seed(In_Controllers *state) {
    *state = (In_Controllers){.enabled = true, .lease_owner = -1, .poll_phase = 2};
    for (unsigned i = 0; i < SYS_PLAYERS; ++i)
        seed_profile(&state->profiles[i], i);
    seed_profile(&state->fallback, 4);
}
static void golden(In_ControllerProfile *out, const In_ControllerProfile *before, unsigned i) {
    memcpy(out, before, sizeof *out);
    out->previous_buttons = 0x400 + i;
    out->buttons = 0x80001000u + i;
    out->connection =
        (In_Connection){.reserved = 0x1234, .status = 0x80, .flags = (uint8_t)(0x42 + i)};
    out->history[0] = 0x100 + i;
    out->history[1] = 0x200 + i;
    out->button_state = 0x300 + i;
    out->previous_stick_x = (int8_t)(-128 + (int)i);
    out->previous_stick_y = (int8_t)(127 - (int)i);
    out->input_connection = (In_Connection){0};
    for (unsigned n = 0; n < 3; ++n)
        out->input_history[n] = 0;
}
typedef struct {
    In_Controllers *state;
    In_ControllerProfile before[SYS_PLAYERS], after[SYS_PLAYERS];
    int active;
    bool enabled, disable_after_dispatch;
    unsigned gates, dispatches;
} Context;
static bool gate(void *user) {
    Context *c = user;
    unsigned slot = c->gates++;
    Test_Check(slot < SYS_PLAYERS, "fallback must not query the frontend gate");
    for (unsigned i = 0; i < SYS_PLAYERS; ++i)
        Test_Check(!memcmp(&c->state->profiles[i], i <= slot ? &c->after[i] : &c->before[i],
                           sizeof c->before[i]),
                   "rollover precedes this gate and later profiles remain untouched");
    Test_Check(c->state->fallback.buttons == 0x404, "fallback rolls only after four profiles");
    return c->active == 1 && c->enabled;
}
static bool dispatch(const In_ControllerProfile *p, void *user) {
    Context *c = user;
    Test_Check(p == &c->state->profiles[c->gates - 1], "dispatch receives the just-rolled profile");
    ++c->dispatches;
    if (c->disable_after_dispatch)
        c->enabled = false;
    return true;
}
static bool disabled_gate(void *user) {
    (void)user;
    return false;
}
static void prepare(Context *c, In_Controllers *state, int active, bool enabled) {
    seed(state);
    *c = (Context){.state = state, .active = active, .enabled = enabled};
    memcpy(c->before, state->profiles, sizeof c->before);
    for (unsigned i = 0; i < SYS_PLAYERS; ++i)
        golden(&c->after[i], &c->before[i], i);
}
int main(void) {
    In_Controllers state, before;
    Context c;
    In_ControllerFrameHooks hooks = {.user = &c, .dispatch_enabled = gate, .dispatch = dispatch};
    for (unsigned scenario = 0; scenario < 4; ++scenario) {
        const int active[] = {0, 1, 2, 1};
        const bool enabled[] = {true, false, true, true};
        prepare(&c, &state, active[scenario], enabled[scenario]);
        In_ControllerProfile fallback;
        golden(&fallback, &state.fallback, 4);
        Test_Check(In_RolloverControllers(&state, &hooks) == IN_FRAME_OK,
                   "original gate case returns");
        Test_Check(c.gates == 4 && c.dispatches == (scenario == 3 ? 4u : 0u),
                   "exact frontend gate combinations");
        Test_Check(!memcmp(&state.fallback, &fallback, sizeof fallback),
                   "fallback golden including retained fields");
    }
    prepare(&c, &state, 1, true);
    state.enabled = false;
    memcpy(&before, &state, sizeof before);
    Test_Check(In_RolloverControllers(&state, NULL) == IN_FRAME_OK &&
                   !memcmp(&state, &before, sizeof state),
               "disabled controller owner leaves all five profiles untouched without hooks");
    prepare(&c, &state, 1, true);
    c.disable_after_dispatch = true;
    Test_Check(In_RolloverControllers(&state, &hooks) == IN_FRAME_OK && c.gates == 4 &&
                   c.dispatches == 1,
               "frontend gate is reread after dispatch changes input enable");
    prepare(&c, &state, 1, true);
    hooks.dispatch = NULL;
    Test_Check(
        In_RolloverControllers(&state, &hooks) == IN_FRAME_MISSING_DISPATCH && c.gates == 1 &&
            !memcmp(&state.profiles[0], &c.after[0], sizeof c.after[0]) &&
            !memcmp(&state.profiles[1], &c.before[1], sizeof c.before[1]) &&
            state.fallback.buttons == 0x404,
        "missing required dispatch stops after current rollover before later slots and fallback");
    prepare(&c, &state, 0, false);
    Test_Check(In_RolloverControllers(&state, &hooks) == IN_FRAME_OK,
               "dispatch may be absent while gated off");
    /* The second frame consumes cleared history but repeats persistent buttons. */
    memcpy(c.before, state.profiles, sizeof c.before);
    c.gates = 0;
    for (unsigned i = 0; i < SYS_PLAYERS; ++i) {
        memcpy(&c.after[i], &c.before[i], sizeof c.after[i]);
        c.after[i].previous_buttons = 0x80001000u + i;
        c.after[i].connection = (In_Connection){0};
        c.after[i].history[0] = c.after[i].history[1] = c.after[i].button_state = 0;
    }
    hooks.dispatch_enabled = disabled_gate;
    Test_Check(In_RolloverControllers(&state, &hooks) == IN_FRAME_OK, "second frame returns");
    for (unsigned i = 0; i < SYS_PLAYERS; ++i)
        Test_Check(!memcmp(&state.profiles[i], &c.after[i], sizeof c.after[i]),
                   "second frame clears consumed current history while buttons and sticks persist");
    for (unsigned i = 0; i < SYS_PLAYERS; ++i)
        Test_Check(state.profiles[i].input_buttons == 0x80001000u + i,
                   "staged buttons persist after first frame");
    return 0;
}
