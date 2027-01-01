/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The user folders and whole file calls (sys/sys_public.h): a refused start leaves no path, bounded reads at odd sizes
 * and every missing argument. The folders sit in the test's own working directory. */
#include "sys/sys_local.h"
#include "test_check.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static void user_data(const char *root) {
    Test_Check(SDL_SetEnvironmentVariable(SDL_GetEnvironment(), "RECOMPLAUNCHER_DATA", root, true), "environment");
}

static void check_paths(void) {
    user_data("sys_test_file_data///");
    Test_Check(Sys_PathsInit("test-sys-file"), "the folders are made");
    Test_Check(!strcmp(Sys_UserPath(SYS_PATH_DATA), "sys_test_file_data") &&
                   !strcmp(Sys_UserPath(SYS_PATH_CONFIG), "sys_test_file_data/config"),
               "trailing separators are cut");
    Test_Check(!Sys_PathsInit(nullptr) && !Sys_PathsInit("") && !Sys_UserPath(SYS_PATH_DATA), "no application name");

    static char long_root[SYS_PATH_SIZE + 64];
    memset(long_root, 'a', sizeof long_root - 1);
    user_data(long_root);
    Test_Check(!Sys_PathsInit("test-sys-file") && !Sys_UserPath(SYS_PATH_DATA), "a root past the path size");

    Test_Check(Sys_WriteFile("sys_test_file_plain", "x", 1), "a plain file");
    user_data("sys_test_file_plain");
    Test_Check(!Sys_PathsInit("test-sys-file") && !Sys_UserPath(SYS_PATH_DATA) && !Sys_UserPath(SYS_PATH_CONFIG),
               "a root that is a file leaves no path behind");
    Sys_PathsShutdown();
}

#ifdef SDL_PLATFORM_LINUX
/* A desktop with no home says so, and the text reaches the error dialog of the start. */
static void check_no_home(void) {
    SDL_Environment *environment = SDL_GetEnvironment();
    Test_Check(SDL_UnsetEnvironmentVariable(environment, "RECOMPLAUNCHER_DATA") &&
                   SDL_UnsetEnvironmentVariable(environment, "XDG_DATA_HOME") &&
                   SDL_UnsetEnvironmentVariable(environment, "HOME"),
               "no home in the environment");
    Test_Check(!Sys_PathsInit("test-sys-file") && !Sys_UserPath(SYS_PATH_DATA) && strstr(SDL_GetError(), "HOME"),
               "no home names no folder and says why");
    const Sys_Config config = {.application_id = "test-sys-file", .window_title = "no home", .headless = true};
    char cause[256];
    Test_Check(!Sys_Init(&config), "the platform does not start without a user folder");
    Sys_GetLastError(cause, sizeof cause);
    Test_Check(strstr(cause, "user folder") && strstr(cause, "HOME"), "the cause outlives the shutdown");
    Test_Check(!Sys_GpuNeed(), "and the GPU device is not blamed");
}
#endif

static void check_round_trip(size_t length) {
    uint8_t *bytes = malloc(length), *back = malloc(length);
    Test_Check(bytes && back, "buffers");
    for (size_t i = 0; i < length; ++i)
        bytes[i] = (uint8_t)(i * 31u + i / 419u);
    size_t size = 0;
    Test_Check(Sys_WriteFile("sys_test_file_bytes", bytes, length), "written");
    Test_Check(Sys_ReadFile("sys_test_file_bytes", back, length, &size) && size == length &&
                   !memcmp(bytes, back, length),
               "read back");
    Test_Check(!Sys_ReadFile("sys_test_file_bytes", back, length - 1, &size) && size == 0, "one byte short");
    void *loaded = Sys_LoadFile("sys_test_file_bytes", length, &size);
    Test_Check(loaded && size == length && !memcmp(loaded, bytes, length), "loaded at the bound");
    Sys_Free(loaded);
    Test_Check(!Sys_LoadFile("sys_test_file_bytes", length - 1, &size) && size == 0, "over the bound");
    free(bytes);
    free(back);
}

int main(void) {
    check_paths();
#ifdef SDL_PLATFORM_LINUX
    check_no_home();
#endif
    check_round_trip((size_t)419 * 1999);
    check_round_trip((size_t)1337 * 777);

    char byte = 0;
    size_t size = 7;
    Test_Check(!Sys_ReadFile("sys_test_file_plain", &byte, 1, nullptr), "no room for the size");
    Test_Check(!Sys_ReadFile(nullptr, &byte, 1, &size) && size == 0, "no path to read");
    Test_Check(!Sys_ReadFile("sys_test_file_plain", nullptr, 1, &size), "no buffer");
    Test_Check(!Sys_LoadFile(nullptr, 1, &size) && !Sys_LoadFile("sys_test_file_missing", 1, &size), "no file");
    Test_Check(!Sys_WriteFile("sys_test_file_plain", nullptr, 1), "no bytes to write");
    Test_Check(Sys_ReadFile("sys_test_file_plain", &byte, 1, &size) && size == 1 && byte == 'x', "the file is kept");
    Test_Check(Sys_WriteFile("sys_test_file_plain", nullptr, 0) && Sys_ReadFile("sys_test_file_plain", nullptr, 0, &size) &&
                   size == 0,
               "an empty file");
    Test_Check(!Sys_LoadFile("sys_test_file_plain", 1, &size), "an empty file has nothing to load");

    Test_Check(SDL_RemovePath("sys_test_file_plain") && SDL_RemovePath("sys_test_file_bytes") &&
                   SDL_RemovePath("sys_test_file_data/config") && SDL_RemovePath("sys_test_file_data"),
               "removed");
    return 0;
}
