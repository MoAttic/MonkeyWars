/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The port's descriptor driving Shimmy's shortcuts and cleanup inside a private home folder.
 * usage: test_shortcuts WORK_DIR */
#include "packaging/native/inst_shimmy.h"
#include "shimmy/desktop.h"
#include "support.h"

/* Whether the file holds needle, which names a whole line by its newlines. */
static bool contains(const char *path, const char *needle) {
    FILE *f = fopen(path, "rb");
    if (!f)
        return false;
    static char text[2 * INST_PATH];
    memset(text, 0, sizeof text);
    CHECK(fread(text, 1, sizeof text - 1, f) > 0);
    CHECK(fclose(f) == 0);
    return strstr(text, needle) != NULL;
}

static void refusals(void) {
    char err[256] = "";
    static const char *const bad[] = {"/opt/a\"b", "/opt/$HOME/game", "/opt/game --user-dir", "",
                                      "/opt/a;b"};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        err[0] = '\0';
        CHECK(!inst_shimmy_clean_shortcut(bad[i], err, sizeof err));
        CHECK(!strncmp(err, "shortcut refused: ", 18));
        CHECK(!inst_shimmy_clean_shortcut(bad[i], NULL, 0));
    }
    CHECK(inst_shimmy_clean_shortcut("/opt/Monkey Wars/monkeywars", err, sizeof err));
}

static void create_and_remove(const ShimmyGameDescriptor *desc) {
    char err[256] = "";
    const char *home = folder(path_of("%s/home", work));
    folder(path_of("%s/Desktop", home));
    const char *data = path_of("%s/data", work);
    CHECK(setenv("HOME", home, 1) == 0 && setenv("XDG_DATA_HOME", data, 1) == 0);

    const char *install = folder(path_of("%s/install", work));
    const char *binary = path_of("%s/monkeywars", install);
    spill_text(binary, "synthetic program");
    const char *menu = path_of("%s/applications/monkeywars.desktop", data);
    const char *desktop = path_of("%s/Desktop/monkeywars.desktop", home);

    CHECK(!shimmy_desktop_register_shortcuts(desc, install, path_of("%s --flag", binary), NULL,
                                             true, true, err, sizeof err));
    CHECK(!exists(menu) && !exists(desktop));
    CHECK(shimmy_desktop_register_shortcuts(desc, install, binary, NULL, false, false, err,
                                            sizeof err));
    CHECK(!exists(menu) && !exists(desktop));

    CHECK(shimmy_desktop_register_shortcuts(desc, install, binary, NULL, true, true, err,
                                            sizeof err));
    CHECK(contains(menu, path_of("\nExec=%s\n", binary)));
    CHECK(contains(desktop, path_of("\nExec=%s\n", binary)));
    CHECK(exists(path_of("%s/icons/hicolor/256x256/apps/monkeywars.png", data)));

    /* Removing the install keeps the player's data, and a second removal of the same folder is
     * clean. */
    folder(path_of("%s/roms", install));
    folder(path_of("%s/saves", install));
    folder(path_of("%s/cache", install));
    spill_text(path_of("%s/roms/us-rev1.z64", install), "synthetic");
    spill_text(path_of("%s/saves/slot.mpk", install), "synthetic");
    spill_text(path_of("%s/cache/c", install), "synthetic");
    for (int round = 0; round < 2; ++round) {
        CHECK(shimmy_desktop_uninstall(install, desc->preserved_user_paths,
                                       desc->preserved_user_path_count, false, err, sizeof err));
        CHECK(!exists(binary) && !exists(path_of("%s/cache", install)));
        CHECK(exists(path_of("%s/roms/us-rev1.z64", install)) &&
              exists(path_of("%s/saves/slot.mpk", install)));
    }
    CHECK(shimmy_desktop_uninstall(install, desc->preserved_user_paths,
                                   desc->preserved_user_path_count, true, err, sizeof err));
    CHECK(!exists(install));
}

int main(int argc, char **argv) {
    work_open(argc, argv, "shortcuts");
    ShimmyGameDescriptor desc;
    memset(&desc, 0xA5, sizeof desc);
    inst_shimmy_describe(&inst_game, "1.2.3", &desc);
    CHECK(!strcmp(desc.id, inst_game.package) && !strcmp(desc.executable_name, inst_game.game));
    CHECK(!strcmp(desc.version, "1.2.3") && desc.multi_media && desc.roms_inbox);
    CHECK(desc.validate_media == NULL && desc.install_binary == NULL);
    CHECK(desc.installer_icon_png != NULL && desc.game_icon_png_size > 8);
    CHECK(shimmy_path_is_preserved("saves/slot.mpk", desc.preserved_user_paths,
                                   desc.preserved_user_path_count));
    CHECK(!shimmy_path_is_preserved("savesold", desc.preserved_user_paths,
                                    desc.preserved_user_path_count));
    inst_shimmy_setup(&desc, NULL);
    CHECK(desc.validate_media == inst_shimmy_validate_media && desc.install_binary == NULL);

    refusals();
    create_and_remove(&desc);
    work_close();
    return 0;
}
