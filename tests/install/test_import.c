/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * The ROM importer on the real ROMs: extraction writes WAV files below audio, MIDI files below music, JSON files
 * below data/music and PNG files below images/ui beside base/rom.z64, the install check accepts the result, and
 * the MoTech validator refuses
 * only the two files that are not pack assets (the cartridge image and pack.json). The first argument is a
 * folder holding baserom.<id>.z64 for each ROM. A ROM that is not there is skipped, and none at all skips the
 * test.
 */
#define _XOPEN_SOURCE 700
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../test_check.h"
#include "motech/fs.h"
#include "motech/pack.h"
#include "packaging/native/inst.h"

enum { SKIPPED = 77 };

/** The refused paths the validator reported. */
typedef struct {
    size_t problems;
    size_t expected;
} Refused;

/**
 * Receives one refused file. Only the cartridge image and pack.json may be refused.
 * @param user The Refused counter.
 * @param path The refused pack path.
 * @param layer The layer that holds it.
 * @param status The refusal status.
 */
static void refused(void *user, const char *path, size_t layer, int status)
{
    (void)layer;
    (void)status;
    Refused *r = user;
    r->problems++;
    r->expected += !strcmp(path, "rom.z64") || !strcmp(path, "pack.json");
}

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
 * Imports one ROM and checks the files.
 * @param dump The supported dump.
 * @param path The ROM file.
 * @param work The work directory.
 */
static void import_one(const InstDump *dump, const char *path, const char *work)
{
    char user[INST_PATH], err[512] = "", base[INST_PATH];
    snprintf(user, sizeof user, "%s/user-%s", work, dump->id);
    snprintf(base, sizeof base, "%s/base", user);
    Test_Check(motech_fs_posix()->remove_all(motech_fs_posix()->self, user) == MOTECH_OK, "clean work");
    Test_Check(!inst_user_prepare(user), "user tree");
    InstRom rom;
    Test_Check(inst_rom_load(&rom, &inst_game, path) == INST_ROM_SUPPORTED, "a supported ROM");
    Test_Check(!inst_assets_extract(&inst_game, user, &rom, NULL, err, sizeof err), err);
    inst_rom_free(&rom);
    InstAssets assets;
    Test_Check(inst_assets_check(&assets, &inst_game, user, NULL) == INST_ASSETS_OK, assets.message);

    MoTechVfs *vfs = motech_vfs_create();
    Test_Check(vfs && motech_vfs_add_layer(vfs, MOTECH_PACK_BASE_DIR, base) == MOTECH_OK, "mount the base pack");
    const char *const prefixes[] = {"audio/sfx/", "audio/music/", "data/music/", "images/ui/", "images/world/", "models/", "levels/",
                                    "data/world/"};
    for (size_t i = 0; i < sizeof prefixes / sizeof prefixes[0]; i++) {
        size_t files = 0;
        Test_Check(motech_vfs_list(vfs, prefixes[i], count, &files) == MOTECH_OK && files > 0, prefixes[i]);
    }
    Test_Check(motech_vfs_exists(vfs, "images/world/index.txt"), "the world texture key index is written");
    Test_Check(motech_vfs_exists(vfs, "data/audio/cues.json"), "the cue table is written");
    Test_Check(motech_vfs_exists(vfs, "levels/0000/level.json") && motech_vfs_exists(vfs, "levels/0036/level.json") &&
                   !motech_vfs_exists(vfs, "levels/0037/level.json"),
               "the 37 levels are written");
    Test_Check(motech_vfs_exists(vfs, "models/0000.glb") || motech_vfs_exists(vfs, "models/0001.glb"),
               "the models are written under their object index");
    for (const char *const *name = (const char *const[]){"objects_index", "levels_index", "textures_index", nullptr}; *name; ++name) {
        char file[96];
        snprintf(file, sizeof file, "data/world/%s.bin", *name);
        Test_Check(motech_vfs_exists(vfs, file), file);
    }
    Test_Check(motech_vfs_exists(vfs, "rom.z64"), "the cartridge image is a plain file of the base pack");
    Refused r = {0, 0};
    size_t problems = 0;
    Test_Check(motech_vfs_validate(vfs, refused, &r, &problems) == MOTECH_OK && problems == 2 && r.problems == 2 &&
                   r.expected == 2,
               "the validator refuses only rom.z64 and pack.json");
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
        snprintf(path, sizeof path, "%s/baserom.%s.z64", argv[1], dump->id);
        FILE *file = dump->supported ? fopen(path, "rb") : NULL;
        if (!file) continue;
        fclose(file);
        import_one(dump, path, argv[2]);
        ran++;
    }
    if (!ran) return SKIPPED;
    puts("import: ok");
    return 0;
}
