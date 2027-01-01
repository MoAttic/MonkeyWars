/* SPDX-License-Identifier: GPL-3.0-or-later */
/* What main() hands to the uninstaller and to the crash helper before the game starts. sys_game_entry.c is included
 * ahead of this unit with its main renamed, and the uninstaller, Shimmy's crash helper, the install paths and SDL's
 * program folder are --wrap mocks, so no window, process or file is touched. */
#include "test_check.h"

#include <stdio.h>
#include <string.h>

/* The build renames main for the included unit alone. */
#undef main

int Test_EntryMain(int argc, char **argv);

enum { UNINSTALLER_CODE = 41, HELPER_CODE = 42 };

static const ShimmyGameDescriptor *descriptor;
static int uninstalls, helpers;
static ShimmyCrashConfig helper_config;
static char helper_crash_dir[256];
static const char *program_folder;

/* The names the linker's --wrap gives the replacements. */
const ShimmyGameDescriptor *fake_game(void) __asm__("__wrap_inst_shimmy_game");
int fake_uninstaller(const ShimmyGameDescriptor *desc, int argc, char **argv) __asm__("__wrap_inst_setup_uninstall");
int fake_helper(int argc, char **argv, const ShimmyCrashConfig *cfg) __asm__("__wrap_shimmy_crash_helper_main");
bool fake_paths(const char *user_option, ShimmyPaths *paths, char *err, size_t err_size)
    __asm__("__wrap_inst_shimmy_paths");
const char *fake_program_folder(void) __asm__("__wrap_SDL_GetBasePath");

const ShimmyGameDescriptor *fake_game(void) { return descriptor; }

#if MOTECH_PROFILE
/* The runs here end before the profiler starts: these stand in for its unit at the link. */
int Sys_ProfilerStart(const char *user_dir, const char *base_dir, const char *version) {
    (void)user_dir, (void)base_dir, (void)version;
    return MOTECH_OK;
}

void Sys_ProfilerStop(void) {}
#endif

/* The uninstaller answers a negative number when the command line asks for no uninstall. */
int fake_uninstaller(const ShimmyGameDescriptor *desc, int argc, char **argv) {
    (void)desc;
    for (int i = 1; i < argc; ++i)
        if (!strcmp(argv[i], "--uninstall")) {
            ++uninstalls;
            return UNINSTALLER_CODE;
        }
    return -1;
}

int fake_helper(int argc, char **argv, const ShimmyCrashConfig *cfg) {
    (void)argc, (void)argv;
    ++helpers;
    helper_config = *cfg;
    const int length = snprintf(helper_crash_dir, sizeof helper_crash_dir, "%s", cfg->crash_dir);
    Test_Check(length >= 0 && length < (int)sizeof helper_crash_dir, "the crash folder fits");
    return HELPER_CODE;
}

bool fake_paths(const char *user_option, ShimmyPaths *paths, char *err, size_t err_size) {
    (void)user_option, (void)err, (void)err_size;
    memset(paths, 0, sizeof *paths);
    const int length = snprintf(paths->user_dir, sizeof paths->user_dir, "/mock/user");
    Test_Check(length >= 0 && (size_t)length < sizeof paths->user_dir, "the user folder fits");
    return true;
}

const char *fake_program_folder(void) { return program_folder; }

/* Runs main over an uninstall of dir, or of the program folder when dir is null. */
static int uninstall(char *dir) {
    char program[] = "monkeywars", flag[] = "--uninstall", option[] = "--install-dir";
    char *argv[] = {program, flag, option, dir, nullptr};
    uninstalls = 0;
    return Test_EntryMain(dir ? 4 : 2, argv);
}

static void system_folder_is_left_to_apt(void) {
    char usr[] = "/usr/lib/games/monkeywars", bin[] = "/bin/monkeywars", sbin[] = "/sbin/monkeywars",
         lib[] = "/lib/monkeywars";
    char *const folders[] = {usr, bin, sbin, lib};
    for (size_t i = 0; i < sizeof folders / sizeof folders[0]; ++i)
        Test_Check(uninstall(folders[i]) == 1 && !uninstalls, folders[i]);
}

static void system_program_folder_is_left_to_apt(void) {
    program_folder = "/usr/lib/games/monkeywars/";
    Test_Check(uninstall(nullptr) == 1 && !uninstalls, "the deb's own program folder is not uninstalled");
}

static void player_folder_opens_the_uninstaller(void) {
    char folder[] = "/home/player/monkeywars";
    Test_Check(uninstall(folder) == UNINSTALLER_CODE && uninstalls == 1, "a player's folder is uninstalled");
}

static void helper_flag_runs_the_crash_helper(void) {
    char program[] = "monkeywars", flag[] = SHIMMY_CRASH_HELPER_FLAG, handle[] = "7", folder[] = "/mock/user/crashes";
    char *argv[] = {program, flag, handle, folder, nullptr};
    Test_Check(Test_EntryMain(4, argv) == HELPER_CODE && helpers == 1, "the crash helper runs and main returns");
    Test_Check(!strcmp(helper_crash_dir, "/mock/user/crashes") &&
                   helper_config.present == SHIMMY_CRASH_PRESENT_HELPER && !helper_config.headless,
               "the helper shows the report of the user's crash folder");
}

int main(void) {
    system_folder_is_left_to_apt();
    system_program_folder_is_left_to_apt();
    player_folder_opens_the_uninstaller();
    helper_flag_runs_the_crash_helper();
    puts("entry_routes: ok");
    return 0;
}
