/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A start that fails (sys/sys_frame.h) puts its cause on screen in an error dialog, and an offscreen start shows none.
 * The platform that refuses and the dialog are fakes linked over the real calls with --wrap. */
#include "motech/status.h"
#include "sys/sys_frame.h"
#include "sys/sys_live_apply.h"
#include "sys/sys_public.h"
#include "test_check.h"

#include <SDL3/SDL_messagebox.h>
#include <SDL3/SDL_stdinc.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static const char *cause_now;
static bool startup_ended;
static unsigned boxes;
static SDL_MessageBoxFlags box_flags;
static char box_title[64];
static char box_message[1024];

/* Defines fake_<symbol> under the name the linker gives the wrapped symbol, so no C identifier here is reserved. */
#define FAKE(type, symbol, ...)                                  \
    type fake_##symbol(__VA_ARGS__) __asm__("__wrap_" #symbol); \
    type fake_##symbol(__VA_ARGS__)

FAKE(bool, Sys_Init, const Sys_Config *config) {
    (void)config;
    return false;
}
FAKE(bool, Sys_VideoStartupEnded, void) {
    return startup_ended;
}
FAKE(void, Sys_GetLastError, char *buffer, size_t size) {
    SDL_strlcpy(buffer, cause_now, size);
}
FAKE(bool, SysLive_ReadDisplay, const MoTechCvarRegistry *cvars, SysDisplay *out) {
    (void)cvars;
    *out = (SysDisplay){.width = 640, .height = 480};
    return true;
}
FAKE(bool, SysLive_ReadPresentation, const MoTechCvarRegistry *cvars, SysPresentation *out) {
    (void)cvars;
    *out = (SysPresentation){0};
    return true;
}
FAKE(MoTechCvarRegistry *, motech_engine_cvars, MoTechEngine *engine) {
    (void)engine;
    return nullptr;
}
FAKE(bool, SDL_ShowSimpleMessageBox, SDL_MessageBoxFlags flags, const char *title, const char *message,
     SDL_Window *window) {
    (void)window;
    boxes++;
    box_flags = flags;
    SDL_strlcpy(box_title, title, sizeof box_title);
    SDL_strlcpy(box_message, message, sizeof box_message);
    return true;
}

int main(void) {
    static uint64_t engine_stand_in;
    MoTechEngine *engine = (MoTechEngine *)&engine_stand_in; /* only handed to the fakes */
    cause_now = "video: create GPU device: No supported SDL_GPU backend found!";

    Test_Check(Sys_FrameOpen(engine, false) == MOTECH_ERR_IO, "a start that fails says so");
    Test_Check(boxes == 1 && box_flags == SDL_MESSAGEBOX_ERROR && !strcmp(box_title, "MonkeyWars"),
               "one error dialog shows");
    Test_Check(strstr(box_message, "could not start") && strstr(box_message, cause_now) &&
                   strstr(box_message, "MonkeyWars needs"),
               "the dialog names the cause and what the game needs");

    Test_Check(Sys_FrameOpen(engine, true) == MOTECH_ERR_IO && boxes == 1, "an offscreen start shows no dialog");

    startup_ended = true;
    Test_Check(Sys_FrameOpen(engine, false) == MOTECH_ERR_IO && boxes == 1, "a start the player left shows no dialog");
    return 0;
}
