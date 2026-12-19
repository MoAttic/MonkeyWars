/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The platform's audio opened and shut down on the SDL dummy audio driver: open, let the device pull, close, and shut the
 * platform down, twice over. A double free or a stream destroyed after the driver is gone aborts the process. */
#include "sys/sys_public.h"
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static SDL_AtomicInt pulled;

static void mixer(void *context, float *stereo, size_t frames) {
    (void)context;
    memset(stereo, 0, frames * 2 * sizeof *stereo);
    SDL_AddAtomicInt(&pulled, 1);
}

int main(void) {
    for (int round = 0; round < 2; ++round) {
        const Sys_Config config = {.application_id = "sys-audio-exit-test",
                                   .window_title = "test",
                                   .width = 320,
                                   .height = 240,
                                   .headless = false};
        if (!Sys_Init(&config)) {
            fprintf(stderr, "sys_audio_exit: Sys_Init failed in round %d: %s\n", round, SDL_GetError());
            return EXIT_FAILURE;
        }
        SDL_SetAtomicInt(&pulled, 0);
        if (!Sys_AudioOpen(mixer, NULL)) {
            fprintf(stderr, "sys_audio_exit: Sys_AudioOpen failed in round %d\n", round);
            Sys_Shutdown();
            return EXIT_FAILURE;
        }
        for (int i = 0; i < 100 && !SDL_GetAtomicInt(&pulled); ++i)
            SDL_Delay(10);
        if (!SDL_GetAtomicInt(&pulled)) {
            fprintf(stderr, "sys_audio_exit: the device never pulled in round %d\n", round);
            Sys_Shutdown();
            return EXIT_FAILURE;
        }
        Sys_AudioClose();
        Sys_Shutdown();
    }
    puts("sys_audio_exit: open, pull, close and shutdown twice on the dummy driver");
    return EXIT_SUCCESS;
}
