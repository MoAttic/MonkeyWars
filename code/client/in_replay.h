/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef IN_REPLAY_H
#define IN_REPLAY_H
#include "sys/sys_public.h"
enum { IN_REPLAY_SAMPLES = 4096 };
typedef struct {
    uint64_t tick;
    int forward, strafe;
    float look_x, look_y;
    bool jump, fire;
} In_ReplaySample;
typedef struct {
    In_ReplaySample samples[IN_REPLAY_SAMPLES];
    size_t count, next;
    In_ReplaySample current;
} In_Replay;
/* Lines: tick forward(-1..1) strafe(-1..1) mouse_dx mouse_dy jump(0/1) fire(0/1).
   Held values persist; mouse deltas apply only on the specified tick. */
bool In_ReplayParse(In_Replay *replay, const char *text);
void In_ReplayInput(In_Replay *replay, uint64_t tick, Sys_Input *input);
#endif
