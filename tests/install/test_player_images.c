/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Remove Everything over the descriptor of this build: the ROM and disc images of the player stay in the install and user
 * folders, and the game files beside them go. Every folder and OS location is under the work folder. */
#include "../test_check.h"
#include "packaging/native/inst_shimmy.h"
#include "shimmy/desktop.h"
#include "shimmy/uninstall.h"
#include <stdio.h>
#include <string.h>

static void join(char *out, size_t cap, const char *dir, const char *rel) {
    Test_Check(snprintf(out, cap, "%s/%s", dir, rel) < (int)cap, "the test path fits");
}

static void put(const char *dir, const char *rel) {
    char path[INST_PATH], parent[INST_PATH];
    join(path, sizeof path, dir, rel);
    memcpy(parent, path, sizeof parent);
    *strrchr(parent, '/') = '\0';
    Test_Check(shimmy_desktop_mkdir_p(parent, NULL, 0), "the parent folder is made");
    FILE *f = fopen(path, "wb");
    Test_Check(f && fputs("x", f) >= 0 && !fclose(f), "the file is written");
}

static bool has(const char *dir, const char *rel) {
    char path[INST_PATH];
    join(path, sizeof path, dir, rel);
    FILE *f = fopen(path, "rb");
    if (f)
        Test_Check(!fclose(f), "the file closes");
    return f != NULL;
}

static const char *const kept_install[] = {
    "roms/baserom.us.z64", "roms/Mixed Case.N64", "roms/swapped.v64",    "roms/cart.rom",
    "roms/disc.cue",       "roms/disc.bin",       "roms/rejected/a.Z64", "packs/extra/disc.iso",
    "downloads/disc.chd",  "downloads/disc.gdi",  "disc.img",
    "roms/zipped.zip",     "roms/Upper.ZIP",      "roms/packed.7z",      "roms/old/packed.rar",
};
static const char *const gone_install[] = {
    "version.txt",   "default.cfg",        "data/table.bin",  "games/rage/us.pk3", "saves/slot1.sav",
    "roms/note.txt", "packs/extra.modpak", "downloads/a.zip",
};

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))

int main(int argc, char **argv) {
    Test_Check(argc == 2, "usage: test_player_images WORK_DIR");
    char install[INST_PATH], home[INST_PATH];
    join(install, sizeof install, argv[1], "install");
    join(home, sizeof home, argv[1], "home");

    ShimmyGameDescriptor desc;
    inst_shimmy_describe(&inst_game, "1.2.0", &desc);
    const ShimmyUninstallEnv env = {.path_env = {.home = home, .local_app_data = home},
                                    .windows_desktop_dir = home,
                                    .windows_programs_dir = home};
    for (size_t i = 0; i < COUNT(kept_install); i++)
        put(install, kept_install[i]);
    for (size_t i = 0; i < COUNT(gone_install); i++)
        put(install, gone_install[i]);
    put(install, desc.executable_name);

    ShimmyPaths paths;
    char err[512];
    Test_Check(shimmy_paths_resolve_with(&desc, install, &env.path_env, &paths, err, sizeof err), "the paths resolve");
    put(paths.user_dir, "roms/user.z64");
    put(paths.user_dir, "library/user.iso");
    put(paths.user_dir, "config/game.cfg");

    static ShimmyUninstallPlan plan;
    Test_Check(shimmy_uninstall_plan(&desc, &paths, SHIMMY_UNINSTALL_REMOVE_EVERYTHING, &env, &plan, err, sizeof err),
               "the Remove Everything plan builds");
    ShimmyUninstallResult result;
    Test_Check(shimmy_uninstall_execute(&plan, &result) && !result.failed, "Remove Everything succeeds");

    for (size_t i = 0; i < COUNT(kept_install); i++)
        Test_Check(has(install, kept_install[i]), kept_install[i]);
    Test_Check(has(paths.user_dir, "roms/user.z64"), "a ROM in the user folder stays");
    Test_Check(has(paths.user_dir, "library/user.iso"), "a disc image in the user folder stays");
    for (size_t i = 0; i < COUNT(gone_install); i++)
        Test_Check(!has(install, gone_install[i]), gone_install[i]);
    Test_Check(!has(install, desc.executable_name), "the game program goes");
    Test_Check(!has(paths.user_dir, "config/game.cfg"), "user settings go");
    return 0;
}
