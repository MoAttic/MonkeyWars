/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The platform calls of the simulation without a window: the clocks, the log and a frame
 * target of a fixed size. It stands in for sys_core.c, sys_video.c and sys_crash.c, which open SDL
 * subsystems.
 */
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include "sys/sys_crash.h"
#include "sys/sys_public.h"

/** The size of the frames nobody sees: the 4:3 reference picture of the cartridge. */
enum { TARGET_WIDTH = 320, TARGET_HEIGHT = 240 };

/**
 * Gives the size of the frame target.
 *
 * @param width Receives the width.
 * @param height Receives the height.
 * @return True.
 */
bool Sys_RenderTargetSize(uint32_t *width, uint32_t *height) {
    *width = TARGET_WIDTH;
    *height = TARGET_HEIGHT;
    return true;
}

/**
 * Takes a fixed render size. Only the size of the target itself is there.
 *
 * @param width Wanted width, 0 for the target's.
 * @param height Wanted height, 0 for the target's.
 * @return True for the size of the target.
 */
bool Sys_SetRenderSize(uint32_t width, uint32_t height) {
    const bool targets = width == 0 && height == 0;
    const bool same = width == TARGET_WIDTH && height == TARGET_HEIGHT;
    return targets || same;
}

/**
 * Reads the monotonic clock of the loop and of the frame build timing.
 *
 * @return Nanoseconds from an arbitrary start.
 */
uint64_t Sys_Nanoseconds(void) {
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now) != 0)
        abort(); /* a host without the clock cannot step a simulation */
    return (uint64_t)now.tv_sec * UINT64_C(1000000000) + (uint64_t)now.tv_nsec;
}

/**
 * Reads the wall clock.
 *
 * @param milliseconds Receives the milliseconds since 1970.
 * @return False without a place to write to or when the clock cannot be read.
 */
bool Sys_WallMilliseconds(int64_t *milliseconds) {
    struct timespec now;
    if (!milliseconds || clock_gettime(CLOCK_REALTIME, &now) != 0)
        return false;
    *milliseconds = (int64_t)now.tv_sec * 1000 + now.tv_nsec / 1000000;
    return true;
}

/**
 * Writes one line of a refusal or a failure to stderr.
 *
 * @param message The line.
 */
void Sys_Warn(const char *message) {
    (void)fprintf(stderr, "%s\n", message);
}

/**
 * Takes the end of a piece of work inside a tick. A supervisor watches the server, so no hang
 * watchdog runs in it.
 */
void Sys_CrashProgress(void) {
}

/**
 * Tells whether the host has room for what it could do without. A server keeps no picture, so it never asks for any.
 *
 * @param bytes The bytes.
 * @return true
 */
bool Sys_MemoryHolds(uint64_t bytes) {
    (void)bytes;
    return true;
}
