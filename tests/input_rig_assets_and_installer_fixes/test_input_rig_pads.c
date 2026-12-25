/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The input rig plugs and pulls a virtual pad at the frames its script names. SDL's joystick
 * subsystem is started for real and looks for the pads of the host, so this is a slice test. */
#include "input/in_keymap.h"
#include "input/in_rig.h"
#include "input/in_sdl.h"
#include "test_check.h"

#include <SDL3/SDL.h>

#include <stdio.h>
#include <stdlib.h>

static const char *const pad_file = "rig_pads_slice.txt";

static void tick(void) {
    IN_RigTick();
    MoTechInputEvent event;
    while (IN_SdlPop(&event) == 1) {
    }
}

static int joysticks(void) {
    int count = 0;
    SDL_free(SDL_GetJoysticks(&count));
    return count;
}

int main(void) {
    Test_Check(IN_KeymapInit() == MOTECH_OK, "the key map starts");
    (void)SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI, "0");
    Test_Check(SDL_Init(SDL_INIT_JOYSTICK), "SDL joystick init");
    const int before = joysticks();
    FILE *f = fopen(pad_file, "wb");
    if (!f || fputs("2 1 unplug\n1 1 plug xbox\n", f) < 0 || fclose(f) != 0)
        exit(2);
    Test_Check(IN_RigLoad(pad_file, nullptr) == MOTECH_OK, "the pad script loads");
    tick();
    Test_Check(joysticks() == before + 1, "the pad is plugged at its frame");
    tick();
    Test_Check(joysticks() == before, "the pad is pulled at its frame");
    IN_RigStop();
    SDL_Quit();
    return 0;
}
