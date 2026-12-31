/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Pack_ImageLoad and Pack_TextureLoad over a mounted .pk3 + mod stack: the key path, a missing file, a bad file,
 * and a mod layer overriding a .pk3 image through Pack_MountGame. */
#include "assets/pack_plugin.h"
#include "qcommon/com_game.h"
#include "assets/pack_texture.h"
#include "pack_fixture.h"
#include "packaging/native/inst_zip.h"

static size_t pixel(uint8_t *file, uint8_t red)
{
    const uint8_t scan[] = {0, red, 0, 0, 255};
    return fx_png(file, &(FxImage){1, 1, 8, 6, 0}, nullptr, 0, scan, sizeof scan);
}

static void test_load(void)
{
    char root[64];
    fx_tree(root, sizeof root);
    uint8_t file[512];
    size_t size = pixel(file, 11);
    fx_write(root, "base", "textures/world/00000000000000ab_0000000000000000.png", file, size);
    fx_write(root, "base", "textures/ui/bad.png", "not a png at all, just text", 27);
    MoTechVfs *vfs = fx_mount(root, nullptr);
    Pack_Image image;
    CHECK(Pack_TextureLoad(vfs, 0xab, 0, &image) == MOTECH_OK);
    CHECK(image.width == 1 && image.rgba[0] == 11 && image.rgba[3] == 255);
    Pack_ImageFree(&image);
    CHECK(Pack_TextureLoad(vfs, 0xac, 0, &image) == MOTECH_ERR_NOT_FOUND);
    CHECK(image.rgba == nullptr);
    CHECK(Pack_ImageLoad(vfs, "textures/ui/bad.png", &image) == MOTECH_ERR_FORMAT);
    CHECK(Pack_ImageLoad(nullptr, "textures/ui/bad.png", &image) == MOTECH_ERR_INVALID);
    CHECK(Pack_ImageLoad(vfs, nullptr, &image) == MOTECH_ERR_INVALID);
    CHECK(Pack_ImageLoad(vfs, "textures/ui/bad.png", nullptr) == MOTECH_ERR_INVALID);
    motech_vfs_destroy(vfs);
    fx_drop(root);
}

/** The map beside a texture is optional, a mod layer overrides it, and a broken one is an error. */
static void test_normal(void)
{
    char root[64];
    fx_tree(root, sizeof root);
    uint8_t file[512];
    size_t size = pixel(file, 21);
    fx_write(root, "base", "textures/world/ab_00_normal.png", file, size);
    fx_write(root, "base", "textures/world/ac_00_normal.png", "not a png at all, just text", 27);
    fx_write(root, "base", "textures/ui/skin_normal.png", file, size);
    size = pixel(file, 77);
    fx_write(root, "mods/relief", "textures/world/ab_00_normal.png", file, size);
    Pack_Image image;
    for (int mod = 0; mod < 2; ++mod) {
        MoTechVfs *vfs = fx_mount(root, mod ? "relief" : nullptr);
        CHECK(Pack_NormalLoad(vfs, "textures/world/ab_00.png", &image) == MOTECH_OK);
        CHECK(image.width == 1 && image.rgba[0] == (mod ? 77 : 21));
        Pack_ImageFree(&image);
        CHECK(Pack_NormalLoad(vfs, "textures/world/ad_00.png", &image) == MOTECH_ERR_NOT_FOUND && !image.rgba);
        CHECK(Pack_NormalLoad(vfs, "textures/world/ac_00.png", &image) == MOTECH_ERR_FORMAT && !image.rgba);
        CHECK(Pack_NormalLoad(vfs, "textures/ui/skin.png", &image) == MOTECH_ERR_NOT_FOUND);
        CHECK(Pack_NormalLoad(vfs, "textures/world/ab_00", &image) == MOTECH_ERR_NOT_FOUND);
        CHECK(Pack_NormalLoad(vfs, "", &image) == MOTECH_ERR_NOT_FOUND);
        CHECK(Pack_NormalLoad(vfs, nullptr, &image) == MOTECH_ERR_INVALID);
        CHECK(Pack_NormalLoad(nullptr, "textures/world/ab_00.png", &image) == MOTECH_ERR_INVALID);
        CHECK(Pack_NormalLoad(vfs, "textures/world/ab_00.png", nullptr) == MOTECH_ERR_INVALID);
        motech_vfs_destroy(vfs);
    }
    fx_drop(root);
}

static void test_mod_override(void)
{
    char root[64];
    fx_tree(root, sizeof root);
    char games_dir[256], pk3_path[300];
    CHECK(snprintf(games_dir, sizeof games_dir, "%s/games", root) > 0);
    mkdir(games_dir, 0700);
    CHECK(snprintf(games_dir, sizeof games_dir, "%s/games/ragewars", root) > 0);
    mkdir(games_dir, 0700);
    CHECK(snprintf(pk3_path, sizeof pk3_path, "%s/us-rev1.pk3", games_dir) > 0);

    uint8_t file[512];
    size_t size = pixel(file, 1);
    InstZipWriter *w = inst_zip_writer_create(pk3_path, nullptr, 0);
    CHECK(w != nullptr);
    CHECK(inst_zip_writer_add(w, "textures/ui/a.png", file, size) == 0);
    CHECK(inst_zip_writer_add(w, "textures/ui/b.png", file, size) == 0);
    CHECK(inst_zip_writer_finish(w, nullptr, 0) == 0);

    size = pixel(file, 99);
    fx_write(root, "mods/skin", "textures/ui/a.png", file, size);
    MoTechVfs *vfs = motech_vfs_create();
    CHECK(Pack_MountGame(vfs, root, COM_GAME_RAGEWARS, "skin") == MOTECH_OK);
    Pack_Image image;
    CHECK(Pack_ImageLoad(vfs, "textures/ui/a.png", &image) == MOTECH_OK && image.rgba[0] == 99);
    Pack_ImageFree(&image);
    CHECK(Pack_ImageLoad(vfs, "textures/ui/b.png", &image) == MOTECH_OK && image.rgba[0] == 1);
    Pack_ImageFree(&image);
    Pack_Unmount(vfs);
    motech_vfs_destroy(vfs);
    fx_drop(root);
}

int main(void)
{
    test_load();
    test_normal();
    test_mod_override();
    return failures ? 1 : 0;
}
