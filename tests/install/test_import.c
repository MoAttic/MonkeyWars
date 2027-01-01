/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * The ROM importer on the real ROMs: extraction writes WAV files below audio, MIDI files below music, JSON files
 * below data/music and PNG files below images/ui beside base/rom.z64, the install check accepts the result, and
 * the MoTech validator refuses
 * only the two files that are not pack assets (the cartridge image and pack.json). The first argument is a
 * folder holding baserom.<id>.z64 for each ROM. A ROM that is not there is skipped, and none at all skips the
 * test.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../test_check.h"
#include "../test_text.h"
#include "motech/pack_archive.h"
#include "assets/pack_plugin.h"
#include "motech/fs.h"
#include "motech/pack.h"
#include "packaging/native/inst.h"
#include "packaging/native/inst_import.h"

enum { SKIPPED = 77 };

/**
 * Counts the files below a prefix.
 * @param user A size_t counter.
 * @param path The pack path.
 * @param layer The layer that holds it.
 */
static void count(void *user, const char *path, size_t layer)
{
    (void)path;
    (void)layer;
    ++*(size_t *)user;
}

/**
 * Imports one ROM and checks the atomic .pk3 pack through the layered VFS.
 * @param dump The supported dump.
 * @param path The ROM file.
 * @param work The work directory.
 */
static void import_one(const InstDump *dump, const char *path, const char *work)
{
    char user[INST_PATH], err[512] = "";
    Test_Text(user, sizeof user, "%s/user-%s", work, dump->id);
    Test_Check(motech_fs_host()->remove_all(motech_fs_host()->self, user) == MOTECH_OK, "clean work");
    Test_Check(!inst_user_prepare(user), "user tree");
    InstRom rom;
    Test_Check(inst_rom_load(&rom, &inst_game, path) == INST_ROM_SUPPORTED, "a supported ROM");
    Test_Check(!inst_assets_extract_pk3(&inst_game, user, &rom, NULL, NULL, NULL, NULL, 0, err, sizeof err), err);
    inst_rom_free(&rom);
    InstAssets assets;
    Test_Check(inst_assets_check(&assets, &inst_game, user, NULL) == INST_ASSETS_OK, assets.message);

    MoTechArchive *pk3 = nullptr;
    Test_Check(motech_archive_open_file(assets.cart, true, &pk3) == MOTECH_OK, assets.cart);
    Test_Check(!motech_archive_holds(pk3, "rom.z64"), "zero rom.z64 retained in pk3");
    motech_archive_close(pk3);
    Test_Check(inst_import_validate_pk3(assets.cart, NULL, NULL, NULL, err, sizeof err) == 0, err);

    MoTechVfs *vfs = motech_vfs_create();
    Test_Check(vfs && Pack_MountGame(vfs, user, inst_game.game_id, NULL) == MOTECH_OK, "mount games pk3 stack");
    const char *const prefixes[] = {"audio/sfx/", "audio/music/", "data/music/", "fonts/", "textures/ui/",
                                    "textures/world/", "models/", "levels/", "data/world/"};
    for (size_t i = 0; i < sizeof prefixes / sizeof prefixes[0]; i++) {
        size_t files = 0;
        Test_Check(motech_vfs_list(vfs, prefixes[i], count, &files) == MOTECH_OK && files > 0, prefixes[i]);
    }
    Test_Check(motech_vfs_exists(vfs, "fonts/menu_font.png") && motech_vfs_exists(vfs, "data/ui_menu_font.bin"),
               "the archive menu font and its metrics are written");
    Test_Check(motech_vfs_exists(vfs, "fonts/prompt_font.png") && motech_vfs_exists(vfs, "data/ui_prompt_font.bin"),
               "the archive prompt font and its metrics are written");
    Test_Check(motech_vfs_exists(vfs, "fonts/hud_font.png") && motech_vfs_exists(vfs, "data/ui_hud_font_widths.bin"),
               "the HUD font and its widths are written");
    Test_Check(!motech_vfs_exists(vfs, "fonts/font.png") && !motech_vfs_exists(vfs, "data/ui_font_widths.bin"),
               "the superseded game font is gone");
    for (const char *const *name = (const char *const[]){"0020", "0036", "0095", "0099", nullptr}; *name; ++name) {
        char file[96];
        const int length = snprintf(file, sizeof file, "textures/ui/%s.png", *name);
        Test_Check(length >= 0 && length < (int)sizeof file, "the texture path fits");
        Test_Check(motech_vfs_exists(vfs, file), "the portraits and team badges of the results table are written");
    }
    Test_Check(motech_vfs_exists(vfs, "textures/world/index.txt"), "the world texture key index is written");
    Test_Check(motech_vfs_exists(vfs, "data/audio/cues.json"), "the cue table is written");
    Test_Check(motech_vfs_exists(vfs, "levels/0000/level.json") && motech_vfs_exists(vfs, "levels/0036/level.json") &&
                   !motech_vfs_exists(vfs, "levels/0037/level.json"),
               "the 37 levels are written");
    Test_Check(motech_vfs_exists(vfs, "models/0000.glb") || motech_vfs_exists(vfs, "models/0001.glb"),
               "the models are written under their object index");
    for (const char *const *name = (const char *const[]){"objects_index", "levels_index", "textures_index", nullptr}; *name; ++name) {
        char file[96];
        Test_Text(file, sizeof file, "data/world/%s.bin", *name);
        Test_Check(motech_vfs_exists(vfs, file), file);
    }
    Test_Check(!motech_vfs_exists(vfs, "rom.z64"), "rom.z64 is absent from the VFS");
    Pack_Unmount(vfs);
    motech_vfs_destroy(vfs);
}

/**
 * Runs the importer on every ROM of the folder.
 * @param argc The argument count.
 * @param argv The program name, the ROM folder and the work directory.
 * @return 0 on success, 77 when no ROM is present.
 */
int main(int argc, char **argv)
{
    Test_Check(argc == 3, "usage: test_import ROM_DIR WORK");
    size_t ran = 0;
    for (size_t i = 0; i < inst_game.dump_count; i++) {
        const InstDump *dump = &inst_game.dumps[i];
        char path[INST_PATH];
        Test_Text(path, sizeof path, "%s/baserom.%s.z64", argv[1], dump->id);
        FILE *file = dump->supported ? fopen(path, "rb") : NULL;
        if (!file) continue;
        Test_Close(file);
        import_one(dump, path, argv[2]);
        ran++;
    }
    if (!ran) return SKIPPED;
    puts("import: ok");
    return 0;
}
