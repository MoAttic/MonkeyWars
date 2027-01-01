/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "sys_play_clock.h"

#include <math.h>
#include <stdint.h>

#include "sys_public.h"

/* A menu picture this late is a hitch. A display that draws 20 pictures a second or more never is. */
static const uint64_t HITCH_NS = 50000000;

static uint64_t play_ns;  /* what the clock shows */
static uint64_t began_ns; /* when the last picture began, 0 before the first */
static bool loaded;       /* that picture loaded something */
static bool menu;         /* that picture was a menu with no match behind it */

double Sys_PlaySeconds(void *user) {
    (void)user;
    return (double)play_ns / 1e9;
}

void Sys_PlayClockLoaded(void) {
    loaded = true;
}

void Sys_PlayClockMenu(void) {
    menu = true;
}

void Sys_PlayClockPicture(double period_ns) {
    const uint64_t now = Sys_Nanoseconds();
    const uint64_t period = (uint64_t)llround(period_ns);
    const uint64_t passed = began_ns != 0 ? now - began_ns : 0;
    const bool hitch = menu && passed > HITCH_NS;
    const bool left_out = loaded || hitch;
    play_ns += left_out && passed > period ? period : passed;
    loaded = false;
    menu = false;
    began_ns = now;
}
