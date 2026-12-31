/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "sys_play_clock.h"

#include <math.h>
#include <stdint.h>

#include "sys_public.h"

static uint64_t play_ns;  /* what the clock shows */
static uint64_t began_ns; /* when the last picture began, 0 before the first */
static bool loaded;       /* that picture loaded something */

double Sys_PlaySeconds(void *user) {
    (void)user;
    return (double)play_ns / 1e9;
}

void Sys_PlayClockLoaded(void) {
    loaded = true;
}

void Sys_PlayClockPicture(double period_ns) {
    const uint64_t now = Sys_Nanoseconds();
    const uint64_t period = (uint64_t)llround(period_ns);
    const uint64_t passed = began_ns != 0 ? now - began_ns : 0;
    play_ns += loaded && passed > period ? period : passed;
    loaded = false;
    began_ns = now;
}
