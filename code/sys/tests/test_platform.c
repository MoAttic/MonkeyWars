/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "sys/sys_public.h"
#include "test_check.h"
#include <limits.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static void signal_probe(int number) {
    _Exit(128 + number);
}
static bool signal_handler_is_preserved(int number) {
    struct sigaction current;
    return sigaction(number, NULL, &current) == 0 && current.sa_handler == signal_probe;
}
int main(void) {
    /* XDG base directories must be absolute: a relative TMPDIR or "." is resolved. */
    char root[SYS_PATH_SIZE], cwd[SYS_PATH_SIZE];
    const char *temporary = getenv("TMPDIR");
    if (!temporary || !*temporary)
        temporary = ".";
    Test_Check(temporary[0] == '/' || getcwd(cwd, sizeof(cwd)) != NULL,
               "resolve the working directory");
    int root_length =
        temporary[0] == '/'
            ? snprintf(root, sizeof(root), "%s/platform-lifecycle-test-XXXXXX", temporary)
            : snprintf(root, sizeof(root), "%s/%s/platform-lifecycle-test-XXXXXX", cwd, temporary);
    Test_Check(root_length > 0 && (size_t)root_length < sizeof(root),
               "temporary directory fits without truncation");
    Test_Check(mkdtemp(root) != NULL, "create isolated home");
    char config_home[SYS_PATH_SIZE], data_home[SYS_PATH_SIZE];
    char legacy_config_path[SYS_PATH_SIZE], config_path[SYS_PATH_SIZE], data_path[SYS_PATH_SIZE];
    char file_path[SYS_PATH_SIZE];
    const char *app_id = "platform-lifecycle-test";
    Test_Check(snprintf(config_home, sizeof(config_home), "%s/config", root) > 0 &&
                   snprintf(data_home, sizeof(data_home), "%s/data", root) > 0 &&
                   snprintf(legacy_config_path, sizeof(legacy_config_path), "%s/config/%s", root, app_id) > 0 &&
                   snprintf(data_path, sizeof(data_path), "%s/data/%s", root, app_id) > 0 &&
                   snprintf(config_path, sizeof(config_path), "%s/config", data_path) > 0 &&
                   snprintf(file_path, sizeof(file_path), "%s/state.txt", data_path) > 0,
               "format isolated paths");
    Test_Check(unsetenv("RECOMPLAUNCHER_DATA") == 0 &&
                   setenv("XDG_CONFIG_HOME", config_home, 1) == 0 &&
                   setenv("XDG_DATA_HOME", data_home, 1) == 0,
               "set isolated XDG paths");
    Sys_Config config = {.application_id = app_id,
                         .window_title = "Platform lifecycle test",
                         .width = 320,
                         .height = 240,
                         .headless = true};
    Test_Check(!Sys_Init(NULL), "reject null configuration");
    const char *bad_ids[] = {"", ".", "..", "a/b", "a\\b", "a b", "a:drive"};
    for (size_t i = 0; i < sizeof(bad_ids) / sizeof(bad_ids[0]); ++i) {
        config.application_id = bad_ids[i];
        Test_Check(!Sys_Init(&config), "reject unsafe application ID");
    }
    config.application_id = app_id;
    config.window_title = NULL;
    Test_Check(!Sys_Init(&config), "reject null title");
    config.window_title = "";
    Test_Check(!Sys_Init(&config), "reject empty title");
    config.window_title = "Platform lifecycle test";
    config.width = 0;
    Test_Check(!Sys_Init(&config), "reject zero width");
    config.width = 320;
    config.height = -1;
    Test_Check(!Sys_Init(&config), "reject negative height");
    config.height = 240;
    Test_Check(Sys_UserPath(SYS_PATH_CONFIG) == NULL && Sys_UserPath(SYS_PATH_DATA) == NULL &&
                   access(config_path, F_OK) != 0,
               "invalid configs have no path side effects");
    const int signals[] = {SIGSEGV, SIGABRT, SIGFPE};
    struct sigaction old_handlers[sizeof(signals) / sizeof(signals[0])];
    struct sigaction probe = {.sa_handler = signal_probe};
    Test_Check(sigemptyset(&probe.sa_mask) == 0, "prepare signal probe");
    for (size_t i = 0; i < sizeof(signals) / sizeof(signals[0]); ++i)
        Test_Check(sigaction(signals[i], &probe, &old_handlers[i]) == 0, "install signal probe");
    Test_Check(Sys_Init(&config), "initialize headless platform");
    for (size_t i = 0; i < sizeof(signals) / sizeof(signals[0]); ++i)
        Test_Check(signal_handler_is_preserved(signals[i]),
                   "initialization preserves fatal signal handler");
    Test_Check(strcmp(Sys_UserPath(SYS_PATH_CONFIG), config_path) == 0 &&
                   strcmp(Sys_UserPath(SYS_PATH_DATA), data_path) == 0,
               "application ID selects unified user directories");
    Test_Check(access(config_path, F_OK) == 0 && access(data_path, F_OK) == 0 &&
                   access(legacy_config_path, F_OK) != 0,
               "unified user directories are created without split XDG_CONFIG_HOME");
    const char content[] = "lifecycle";
    char actual[sizeof(content)] = {0};
    size_t size = 0;
    Test_Check(Sys_WriteFile(file_path, content, sizeof(content)) &&
                   Sys_ReadFile(file_path, actual, sizeof(actual), &size) &&
                   size == sizeof(content) && memcmp(actual, content, size) == 0,
               "headless platform file I/O works");
    void *loaded = Sys_LoadFile(file_path, sizeof(content), &size);
    Test_Check(loaded && size == sizeof(content) && memcmp(loaded, content, size) == 0,
               "bounded allocated file load returns exact bytes");
    Sys_Free(loaded);
    Test_Check(!Sys_LoadFile(file_path, sizeof(content) - 1, &size) && size == 0,
               "oversized file rejected before allocation");
    Test_Check(!Sys_LoadFile(file_path, sizeof(content), NULL), "null size rejected");
    Sys_ControllerDevices devices;
    memset(&devices, 0xff, sizeof(devices));
    Test_Check(Sys_DiscoverControllers(&devices), "headless device discovery succeeds");
    for (size_t i = 0; i < SYS_PLAYERS; ++i)
        Test_Check(!devices.connected[i] && !devices.accessory_present[i],
                   "headless discovery clears controller and physical accessory presence");
    Test_Check(!Sys_DiscoverControllers(NULL), "reject null discovery output");
    Test_Check(!Sys_Init(&config), "reject duplicate initialization");
    Sys_Shutdown();
    Test_Check(Sys_UserPath(SYS_PATH_CONFIG) == NULL && Sys_UserPath(SYS_PATH_DATA) == NULL,
               "shutdown clears user paths");
    Test_Check(Sys_Init(&config), "reinitialize after shutdown");
    Sys_Shutdown();
    static const int sizes[][2] = {{1337, 777}, {419, 1999}, {20000, 10984}};
    for (size_t i = 0; i < sizeof(sizes) / sizeof(sizes[0]); ++i) {
        config.width = sizes[i][0];
        config.height = sizes[i][1];
        Test_Check(Sys_Init(&config), "a headless platform takes any positive size");
        Sys_Shutdown();
    }
    config.width = INT_MIN;
    Test_Check(!Sys_Init(&config), "reject the most negative width");
    config.width = 320;
    config.height = 0;
    Test_Check(!Sys_Init(&config), "reject zero height");
    config.height = 240;
    char rl_home[SYS_PATH_SIZE], rl_config[SYS_PATH_SIZE], rl_trailing[SYS_PATH_SIZE];
    Test_Check(snprintf(rl_home, sizeof(rl_home), "%s/recomp-data", root) > 0 &&
                   snprintf(rl_config, sizeof(rl_config), "%s/recomp-data/config", root) > 0 &&
                   snprintf(rl_trailing, sizeof(rl_trailing), "%s/recomp-data/", root) > 0 &&
                   setenv("RECOMPLAUNCHER_DATA", rl_trailing, 1) == 0,
               "configure RECOMPLAUNCHER_DATA override");
    Test_Check(Sys_Init(&config), "initialize with RECOMPLAUNCHER_DATA");
    Test_Check(strcmp(Sys_UserPath(SYS_PATH_DATA), rl_home) == 0 &&
                   strcmp(Sys_UserPath(SYS_PATH_CONFIG), rl_config) == 0 &&
                   access(rl_home, F_OK) == 0 && access(rl_config, F_OK) == 0,
               "RECOMPLAUNCHER_DATA overrides XDG data and config paths");
    Sys_Shutdown();
    Test_Check(unsetenv("RECOMPLAUNCHER_DATA") == 0 &&
                   rmdir(rl_config) == 0 && rmdir(rl_home) == 0,
               "cleanup RECOMPLAUNCHER_DATA test directories");
    for (size_t i = 0; i < sizeof(signals) / sizeof(signals[0]); ++i) {
        Test_Check(signal_handler_is_preserved(signals[i]),
                   "shutdown preserves fatal signal handler");
        Test_Check(sigaction(signals[i], &old_handlers[i], NULL) == 0, "restore signal handler");
    }
    Test_Check(unlink(file_path) == 0 && rmdir(config_path) == 0 && rmdir(data_path) == 0 &&
                   rmdir(data_home) == 0 && rmdir(root) == 0,
               "remove isolated test directories");
    return 0;
}
