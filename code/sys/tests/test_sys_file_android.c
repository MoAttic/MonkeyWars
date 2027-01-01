/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The start on Android (sys/sys_file.c built with __ANDROID__ beside __linux__, as the NDK does, in place of the one in the
 * engine library): an app has neither HOME nor an XDG folder, so the user folders stand in the storage SDL names, and a
 * missing storage ends the start with its reason. */
#include "sys/sys_local.h"
#include "test_check.h"

#include <string.h>

#ifndef __linux__
#error "the test needs a compiler that defines __linux__, as the one of Android does"
#endif
#ifdef SDL_PLATFORM_LINUX
#error "SDL takes an Android build for the Linux desktop"
#endif

static const char *storage;

/* The linker names the wrapped call with a reserved name, so the symbol is stated beside the name. */
char *fake_pref_path(const char *org, const char *app) __asm__("__wrap_SDL_GetPrefPath");
char *fake_pref_path(const char *org, const char *app) {
    Test_Check(org && app && !strcmp(app, "monkeywars"), "the program is named");
    if (storage)
        return SDL_strdup(storage);
    (void)SDL_SetError("no app storage");
    return nullptr;
}

int main(void) {
    SDL_Environment *environment = SDL_GetEnvironment();
    Test_Check(SDL_UnsetEnvironmentVariable(environment, "RECOMPLAUNCHER_DATA") &&
                   SDL_UnsetEnvironmentVariable(environment, "XDG_DATA_HOME") &&
                   SDL_UnsetEnvironmentVariable(environment, "HOME"),
               "an app process has no home");
    const Sys_Config config = {.application_id = "monkeywars", .window_title = "MonkeyWars", .headless = true};

    storage = "sys_test_android_files/";
    Test_Check(Sys_Init(&config), "the platform starts without a home");
    Test_Check(!strcmp(Sys_UserPath(SYS_PATH_DATA), "sys_test_android_files") &&
                   !strcmp(Sys_UserPath(SYS_PATH_CONFIG), "sys_test_android_files/config"),
               "the user folders stand in the app storage");
    Sys_Shutdown();

    environment = SDL_GetEnvironment(); /* the shutdown freed the one before */
    Test_Check(SDL_SetEnvironmentVariable(environment, "HOME", "/", true) && Sys_PathsInit("monkeywars") &&
                   !strcmp(Sys_UserPath(SYS_PATH_DATA), "sys_test_android_files"),
               "a home names nothing on Android");

    storage = nullptr;
    char cause[256];
    Test_Check(!Sys_Init(&config) && !Sys_UserPath(SYS_PATH_DATA) && !Sys_UserPath(SYS_PATH_CONFIG),
               "no storage ends the start and leaves no path behind");
    Sys_GetLastError(cause, sizeof cause);
    Test_Check(strstr(cause, "user folder") && strstr(cause, "no app storage"), "the cause is the storage");
    Test_Check(!Sys_GpuNeed(), "and the GPU device is not blamed");

    Test_Check(SDL_RemovePath("sys_test_android_files/config") && SDL_RemovePath("sys_test_android_files"), "removed");
    return 0;
}
