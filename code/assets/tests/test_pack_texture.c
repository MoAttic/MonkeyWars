/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Pack_ImageLoad and Pack_TextureLoad over a mounted tree: the key path, a missing file, a bad file and a mod
 * layer that overrides a base image through Pack_Mount. */
#include "assets/pack_plugin.h"
#include "assets/pack_texture.h"
#include "pack_fixture.h"

/**
 * Encodes a 1x1 RGBA image of one color.
 * @param file The file buffer.
 * @param red The red byte.
 * @return The file size.
 */
static size_t pixel(uint8_t *file, uint8_t red)
{
    const uint8_t scan[] = {0, red, 0, 0, 255};
    return fx_png(file, 1, 1, 8, 6, 0, nullptr, 0, scan, sizeof scan);
}

/**
 * Loads by key, by path, a missing key and a corrupt file.
 */
static void test_load(void)
{
    char root[64];
    fx_tree(root, sizeof root);
    uint8_t file[512];
    size_t size = pixel(file, 11);
    fx_write(root, "base", "images/world/00000000000000ab_0000000000000000.png", file, size);
    fx_write(root, "base", "images/ui/bad.png", "not a png at all, just text", 27);
    MoTechVfs *vfs = fx_mount(root, nullptr);
    Pack_Image image;
    CHECK(Pack_TextureLoad(vfs, 0xab, 0, &image) == MOTECH_OK);
    CHECK(image.width == 1 && image.rgba[0] == 11 && image.rgba[3] == 255);
    Pack_ImageFree(&image);
    CHECK(Pack_TextureLoad(vfs, 0xac, 0, &image) == MOTECH_ERR_NOT_FOUND);
    CHECK(image.rgba == nullptr);
    CHECK(Pack_ImageLoad(vfs, "images/ui/bad.png", &image) == MOTECH_ERR_FORMAT);
    CHECK(Pack_ImageLoad(nullptr, "images/ui/bad.png", &image) == MOTECH_ERR_INVALID);
    CHECK(Pack_ImageLoad(vfs, nullptr, &image) == MOTECH_ERR_INVALID);
    CHECK(Pack_ImageLoad(vfs, "images/ui/bad.png", nullptr) == MOTECH_ERR_INVALID);
    motech_vfs_destroy(vfs);
    fx_drop(root);
}

/**
 * Checks that a mod file wins over the base file and that the base shows through where the mod is silent.
 */
static void test_mod_override(void)
{
    char root[64];
    fx_tree(root, sizeof root);
    uint8_t file[512];
    size_t size = pixel(file, 1);
    fx_write(root, "base", "images/ui/a.png", file, size);
    fx_write(root, "base", "images/ui/b.png", file, size);
    size = pixel(file, 99);
    fx_write(root, "mods/skin", "images/ui/a.png", file, size);
    MoTechVfs *vfs = motech_vfs_create();
    CHECK(Pack_Mount(vfs, root, "skin") == MOTECH_OK);
    Pack_Image image;
    CHECK(Pack_ImageLoad(vfs, "images/ui/a.png", &image) == MOTECH_OK && image.rgba[0] == 99);
    Pack_ImageFree(&image);
    CHECK(Pack_ImageLoad(vfs, "images/ui/b.png", &image) == MOTECH_OK && image.rgba[0] == 1);
    Pack_ImageFree(&image);
    motech_vfs_destroy(vfs);
    fx_drop(root);
}

/**
 * Runs the texture loader tests.
 * @return 0 when every check passed.
 */
int main(void)
{
    test_load();
    test_mod_override();
    return failures ? 1 : 0;
}
