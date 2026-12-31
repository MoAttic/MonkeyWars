/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * Pack_MountGame over a generated user tree: base and a mod mount through motech_vfs_mount, a mod PNG overrides the
 * base PNG, the validator accepts the canonical files and names a damaged one, the mod list reads
 * <user>/mods, and the ROM zip reader refuses what is not a zip.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../test_check.h"
#include "assets/pack_additive.h"
#include "assets/pack_plugin.h"
#include "qcommon/com_format.h"
#include "qcommon/com_game.h"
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
    for (unsigned i = 0; i < 4; i++) {
        out[16 + i] = (uint8_t)(width >> (24U - 8U * i));
        out[20 + i] = (uint8_t)(height >> (24U - 8U * i));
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
    Test_Check(motech_fs_write_file(motech_fs_host(), root, rel, data, size) == MOTECH_OK, rel);
}

/**
 * Writes the canonical base files into an uncompressed STORE .pk3 pack under games/ragewars/.
 * @param user The user directory.
 */
static void write_base(const char *user)
{
    char dir[4096], pk3[4096], err[256] = "";
    Com_Text(dir, sizeof dir, "%s/games/ragewars", user);
    Test_Check(motech_fs_mkdirs(motech_fs_host(), dir) == MOTECH_OK, "games/ragewars dir");
    Com_Text(pk3, sizeof pk3,"%s/us-rev1.pk3", dir);
    InstZipWriter *w = inst_zip_writer_create(pk3, err, sizeof err);
    Test_Check(w != NULL, err);
    uint8_t png[33];
    make_png(png, 4, 4);
    Test_Check(inst_zip_writer_add(w, "textures/ui/0000.png", png, sizeof png) == 0, "add png");
    uint8_t wav[44] = {'R', 'I', 'F', 'F', 36, 0, 0, 0, 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ', 16, 0, 0, 0, 1, 0, 1, 0};
    Test_Check(inst_zip_writer_add(w, "audio/0000.wav", wav, sizeof wav) == 0, "add wav");
    const uint8_t mid[14] = {'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 1, 0, 1, 1, 0xe0};
    Test_Check(inst_zip_writer_add(w, "audio/music/0000.mid", mid, sizeof mid) == 0, "add mid");
    Test_Check(inst_zip_writer_add(w, "data/music/0000.json", "{\"tempo\": 120}", 14) == 0, "add json");
    Test_Check(inst_zip_writer_finish(w, err, sizeof err) == 0, err);
}

/**
 * Checks the mounts and overrides across the layered VFS.
 * @param user The user directory.
 */
static void mounts(const char *user)
{
    write_base(user);
    uint8_t mod_png[33];
    make_png(mod_png, 8, 8);
    put(user, "mods/over/textures/ui/0000.png", mod_png, sizeof mod_png);
    put(user, "mods/bad/mod.json", "{\"version\": \"1.0\"}", 18);
    put(user, "mods/Upper/data/x.json", "{}", 2);

    MoTechVfs *vfs = motech_vfs_create();
    Test_Check(vfs != NULL, "vfs");
    Test_Check(Pack_MountGame(vfs, user, COM_GAME_RAGEWARS, "nomod") == MOTECH_ERR_NOT_FOUND, "a missing mod fails the mount");
    Test_Check(motech_vfs_layer_count(vfs) == 0, "a failed mount leaves no layer");
    Test_Check(Pack_MountGame(vfs, user, COM_GAME_RAGEWARS, "over") == MOTECH_OK && motech_vfs_layer_count(vfs) == 1, "layered vfs mounts");

    void *data = NULL;
    size_t size = 0;
    Test_Check(motech_vfs_read(vfs, "textures/ui/0000.png", &data, &size) == MOTECH_OK && size == 33 &&
                   !memcmp(data, mod_png, 33),
               "a mod png override is the file that is read");
    motech_vfs_free(data);
    Test_Check(motech_vfs_exists(vfs, "audio/0000.wav"), "an untouched file comes from the pk3 pack");
    Pack_Unmount(vfs);
    motech_vfs_destroy(vfs);
}

/**
 * Checks that an additive pack is mounted over the editions from packs/ and stays through a reload, and that one in mods/
 * is neither a pack nor a mod.
 * @param user The user directory.
 */
static void additive(const char *user)
{
    char dir[4096], path[4200], error[256] = "";
    Com_Text(dir, sizeof dir, "%s/packs/fixture", user);
    Test_Check(motech_fs_mkdirs(motech_fs_host(), dir) == MOTECH_OK, "pack dir");
    Com_Text(path, sizeof path, "%s/fixture.rompack", dir);
    InstZipWriter *w = inst_zip_writer_create(path, error, sizeof error);
    Test_Check(w != NULL, error);
    static const char json[] = "{\"schema\":\"motech.pack/1\",\"id\":\"fixture\",\"kind\":\"rompack\","
                               "\"title\":\"Fixture\",\"content\":{\"characters\":[],\"arenas\":[],\"weapons\":[],\"ammo_pools\":[]}}";
    Test_Check(inst_zip_writer_add(w, "data/fixture/pack.json", json, sizeof json - 1) == 0, "add manifest");
    Test_Check(inst_zip_writer_finish(w, error, sizeof error) == 0, error);

    MoTechVfs *vfs = motech_vfs_create();
    Test_Check(vfs != NULL, "vfs");
    Test_Check(Pack_MountGame(vfs, user, COM_GAME_RAGEWARS, "fixture") == MOTECH_ERR_NOT_FOUND, "a pack is no mod");
    put(user, "mods/stray/stray.rompack", "never read", 10);
    Test_Check(Pack_MountGame(vfs, user, COM_GAME_RAGEWARS, "stray") == MOTECH_ERR_INVALID, "a pack in mods/ is refused");
    Test_Check(Pack_MountGame(vfs, user, COM_GAME_RAGEWARS, NULL) == MOTECH_OK && Pack_AdditiveCount() == 1, "the pack is read");
    Test_Check(motech_vfs_exists(vfs, "data/fixture/pack.json"), "and mounted");
    put(user, "packs/late/late.rompack", "not read", 8);
    Test_Check(Pack_Reload(vfs, user, "ragewars", "over") == MOTECH_OK && Pack_AdditiveCount() == 1 &&
                   motech_vfs_exists(vfs, "data/fixture/pack.json"),
               "a reload keeps the pack of the start and takes no new one");
    Pack_Unmount(vfs);
    Test_Check(Pack_AdditiveCount() == 0, "unmount drops the packs");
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
    Com_Text(path, sizeof path, "%s/junk.zip", user);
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
    Com_Text(user, sizeof user, "%s/user", argv[1]);
    Test_Check(motech_fs_host()->remove_all(motech_fs_host()->self, user) == MOTECH_OK, "clean work");
    Test_Check(motech_fs_mkdirs(motech_fs_host(), user) == MOTECH_OK, "work tree");
    mounts(user);
    mod_list(user);
    additive(user);
    zip_refusals(user);
    puts("pack mount: ok");
    return 0;
}
