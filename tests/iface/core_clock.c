/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Compile the real core against a deterministic SDL clock only in iface tests.
 * Other SDL interfaces (events, semaphores, threads) remain real. No timer thread
 * or host timestamp participates in the cadence oracle. */
#include "sys/sys_local.h"
#include "core_clock.h"

static uint64_t clock_now, timer_interval;
static uint32_t sleep_request;
static SDL_NSTimerCallback timer_callback;
static void *timer_user;

void Iface_ClockSet(uint64_t nanoseconds) {
    clock_now = nanoseconds;
}
uint32_t Iface_ClockSleep(void) {
    return sleep_request;
}
uint64_t Iface_ClockInterval(void) {
    return timer_interval;
}
bool Iface_ClockTick(void) {
    if (!timer_callback || SDL_GetSemaphoreValue(timer_user) != 0)
        return false;
    clock_now += timer_interval;
    timer_interval = timer_callback(timer_user, 1, timer_interval);
    return SDL_GetSemaphoreValue(timer_user) == 1;
}
static Uint64 SDLCALL clock_ticks(void) {
    return Sys_IfaceFault("core-clock") ? clock_now / 1000000 : clock_now;
}
static void SDLCALL clock_delay(Uint32 milliseconds) {
    sleep_request = milliseconds + (Sys_IfaceFault("core-sleep") ? 1 : 0);
    clock_now += (uint64_t)milliseconds * 1000000;
}
static SDL_TimerID SDLCALL clock_add(Uint64 interval, SDL_NSTimerCallback callback, void *user) {
    timer_interval = interval;
    timer_callback = callback;
    timer_user = user;
    return 1;
}
static bool SDLCALL clock_remove(SDL_TimerID id) {
    (void)id;
    timer_callback = NULL;
    timer_user = NULL;
    timer_interval = 0;
    return true;
}
#define SDL_GetTicksNS clock_ticks
#define SDL_Delay clock_delay
#define SDL_AddTimerNS clock_add
#define SDL_RemoveTimer clock_remove
#include "../../code/sys/sys_core.c"
