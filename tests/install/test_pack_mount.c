/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * Pack_Mount over a generated user tree: base and a mod mount through motech_vfs_mount, a mod PNG overrides the
 * base PNG, the validator accepts the canonical files and names a damaged one, the mod list reads
 * <user>/mods, and the ROM zip reader refuses what is not a zip.
 */
#define _XOPEN_SOURCE 700
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../test_check.h"
#include "assets/pack_plugin.h"
#include "motech/fs.h"
#include "motech/pack.h"
#include "packaging/native/inst_zip.h"
#include "qcommon/pack_mods.h"

/**
 * Builds the smallest PNG the pack validator accepts: signature, IHDR of the given size, no image data.
 * @param out Receives 33 bytes.
 * @param width Pixel width.
 * @param height Pixel height.
 */
static void make_png(uint8_t out[33], uint32_t width, uint32_t height)
{
    static const uint8_t head[16] = {0x89, 'P', 'N', 'G', 0x0d, 0x0a, 0x1a, 0x0a, 0, 0, 0, 13, 'I', 'H', 'D', 'R'};
    memset(out, 0, 33);
    memcpy(out, head, sizeof head);
    for (int i = 0; i < 4; i++) {
        out[16 + i] = (uint8_t)(width >> (24 - 8 * i));
        out[20 + i] = (uint8_t)(height >> (24 - 8 * i));
    }
}

/**
 * Stores a file below a root.
 * @param root The root folder.
 * @param rel The path below the root.
 * @param data The bytes.
 * @param size Their count.
 */
static void put(const char *root, const char *rel, const void *data, size_t size)
{
    Test_Check(motech_fs_write_file(motech_fs_posix(), root, rel, data, size) == MOTECH_OK, rel);
}

/** Counts what the validator refuses. */
static void count_problem(void *user, const char *path, size_t layer, int status)
{
    (void)path;
    (void)layer;
    (void)status;
    ++*(size_t *)user;
}

/**
 * Writes the canonical base files of every kind.
 * @param user The user directory.
 */
static void write_base(const char *user)
{
    uint8_t png[33];
    make_png(png, 4, 4);
    put(user, "base/images/ui/0000.png", png, sizeof png);
    uint8_t wav[44] = {'R', 'I', 'F', 'F', 36, 0, 0, 0, 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ', 16, 0, 0, 0, 1, 0, 1, 0};
    put(user, "base/audio/0000.wav", wav, sizeof wav);
    const uint8_t mid[14] = {'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 1, 0, 1, 1, 0xe0};
    put(user, "base/music/0000.mid", mid, sizeof mid);
    put(user, "base/data/music/0000.json", "{\"tempo\": 120}", 14);
}

/**
 * Checks the mounts, the override and the validator.
 * @param user The user directory.
 */
static void mounts(const char *user)
{
    write_base(user);
    uint8_t mod_png[33];
    make_png(mod_png, 8, 8);
    put(user, "mods/over/images/ui/0000.png", mod_png, sizeof mod_png);
    put(user, "mods/bad/mod.json", "{\"version\": \"1.0\"}", 18);
    put(user, "mods/Upper/data/x.json", "{}", 2);

    MoTechVfs *vfs = motech_vfs_create();
    Test_Check(vfs != NULL, "vfs");
    Test_Check(Pack_Mount(vfs, user, "nomod") == MOTECH_ERR_NOT_FOUND, "a missing mod fails the mount");
    Test_Check(motech_vfs_layer_count(vfs) == 0, "a failed mount leaves no layer");
    Test_Check(Pack_Mount(vfs, user, "over") == MOTECH_OK && motech_vfs_layer_count(vfs) == 2, "base and mod mount");

    void *data = NULL;
    size_t size = 0, layer = 99;
    Test_Check(motech_vfs_resolve(vfs, "images/ui/0000.png", NULL, 0, &layer) == MOTECH_OK && layer == 1,
               "the mod layer wins the png");
    Test_Check(motech_vfs_read(vfs, "images/ui/0000.png", &data, &size) == MOTECH_OK && size == 33 &&
                   !memcmp(data, mod_png, 33),
               "a mod png override is the file that is read");
    motech_vfs_free(data);
    Test_Check(motech_vfs_resolve(vfs, "audio/0000.wav", NULL, 0, &layer) == MOTECH_OK && layer == 0,
               "an untouched file comes from base");

    size_t problems = 99;
    Test_Check(motech_vfs_validate(vfs, NULL, NULL, &problems) == MOTECH_OK && problems == 0, "canonical files validate");
    put(user, "mods/over/images/ui/broken.png", "not a png at all, only text bytes", 33);
    size_t reported = 0;
    Test_Check(motech_vfs_validate(vfs, count_problem, &reported, &problems) == MOTECH_OK && problems == 1 &&
                   reported == 1,
               "a damaged png is reported once");
    motech_vfs_destroy(vfs);
}

/**
 * Checks the mod list.
 * @param user The user directory.
 */
static void mod_list(const char *user)
{
    Test_Check(Mods_Open(user, "", NULL) == MOTECH_OK && Mods_Count() == 2 && Mods_Current() == 0,
               "vanilla and the one valid mod are listed");
    Test_Check(!strcmp(Mods_Name(0), "Vanilla") && !strcmp(Mods_Name(1), "over") && !Mods_Name(2),
               "names are the mod ids, an index past the list has none");
    Test_Check(Mods_Follow("over") == MOTECH_OK && Mods_Current() == 1, "follow selects the mod");
    Test_Check(Mods_Follow("nomod") == MOTECH_ERR_NOT_FOUND && Mods_Current() == 1, "an unknown mod changes nothing");
    Test_Check(Mods_Follow("") == MOTECH_OK && Mods_Current() == 0, "an empty name is vanilla");
    Test_Check(Mods_Open(user, "over", NULL) == MOTECH_OK && Mods_Current() == 1, "fs_game selects at open");
    Test_Check(Mods_Open(user, "nomod", NULL) == MOTECH_ERR_NOT_FOUND && Mods_Count() == 0,
               "an fs_game that names no mod fails the open and leaves no list");
    Test_Check(Mods_Open(NULL, "", NULL) == MOTECH_ERR_INVALID, "no user directory");
    Mods_Close();
}

/**
 * Checks that the ROM zip reader refuses what is not a zip.
 * @param user The user directory.
 */
static void zip_refusals(const char *user)
{
    put(user, "junk.zip", "this is not a zip file, just text that is long enough", 52);
    char path[4096], error[160] = "";
    snprintf(path, sizeof path, "%s/junk.zip", user);
    Test_Check(!inst_zip_open(path, error, sizeof error) && *error, "junk is not a zip");
    Test_Check(!inst_zip_open("/no/such/file.zip", error, sizeof error), "a missing file is not a zip");
}

/**
 * Runs the checks in the work directory the arguments name.
 * @param argc The argument count.
 * @param argv The program name and the work directory.
 * @return 0 when every check passed.
 */
int main(int argc, char **argv)
{
    Test_Check(argc == 2, "usage: test_pack_mount WORK");
    char user[4096];
    snprintf(user, sizeof user, "%s/user", argv[1]);
    Test_Check(motech_fs_posix()->remove_all(motech_fs_posix()->self, user) == MOTECH_OK, "clean work");
    Test_Check(motech_fs_mkdirs(motech_fs_posix(), user) == MOTECH_OK, "work tree");
    mounts(user);
    mod_list(user);
    zip_refusals(user);
    puts("pack mount: ok");
    return 0;
}
