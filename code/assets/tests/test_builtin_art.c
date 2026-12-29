/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_builtin_art.c
 * @brief The question mark and the veiled totem load from the program when no layer holds them, and a layer that holds one
 *        of their paths takes its place.
 */
#include <stdio.h>
#include <sys/stat.h>

#include "../../../tests/test_check.h"
#include "assets/builtin_art.h"
#include "assets/pack_texture.h"
#include "motech/status.h"

/** Checks the model and picture of the port as they load through a vfs. */
static void check_shipped(MoTechVfs *vfs)
{
    Pack_Model model;
    Test_Check(Builtin_ModelLoad(vfs, BUILTIN_MARK_MODEL, &model) == MOTECH_OK && model.index_count == 296 * 3 &&
                   model.vertex_count == 300,
               "the question mark has its 296 triangles");
    Test_Check(model.part_count == 1 && (model.parts[0].flags & (uint32_t)PACK_PART_UNSHADED) != 0u,
               "no light darkens the question mark, as none darkens the cartridge emblems");
    Pack_ModelFree(&model);
    Pack_Image picture;
    Test_Check(Builtin_ImageLoad(vfs, BUILTIN_MARK_PICTURE, &picture) == MOTECH_OK && picture.width == 128 &&
                   picture.height == 128,
               "its picture is 128 by 128");
    Pack_ImageFree(&picture);
    Test_Check(Builtin_ImageLoad(vfs, BUILTIN_TOTEM_PICTURE, &picture) == MOTECH_OK && picture.width == 256 &&
                   picture.height == 256,
               "the veiled totem is 256 by 256");
    Pack_ImageFree(&picture);
    static const char *const cuts[] = {BUILTIN_FLESH_PICTURE, BUILTIN_METAL_PICTURE, BUILTIN_EMBER_PICTURE};
    for (size_t i = 0; i < sizeof cuts / sizeof cuts[0]; ++i) {
        Test_Check(Builtin_ImageLoad(vfs, cuts[i], &picture) == MOTECH_OK && picture.width == 128 && picture.height == 128,
                   "the skin of a cut is 128 by 128");
        Pack_ImageFree(&picture);
    }
}

/** Writes a file that is neither a model nor a picture. */
static void spoil(const char *path)
{
    FILE *file = fopen(path, "wb");
    Test_Check(file && fputs("not art", file) >= 0 && fclose(file) == 0, "the override is written");
}

/**
 * Runs the checks of the art in the program.
 * @return 0 when every check passed.
 */
int main(void)
{
    MoTechVfs *vfs = motech_vfs_create();
    Test_Check(vfs != nullptr, "a vfs");
    check_shipped(vfs);
    Pack_Model model;
    Pack_Image picture;
    Test_Check(Builtin_ModelLoad(vfs, "models/none.glb", &model) == MOTECH_ERR_NOT_FOUND &&
                   Builtin_ImageLoad(vfs, "textures/ui/none.png", &picture) == MOTECH_ERR_NOT_FOUND,
               "no other path has a copy in the program");

    (void)mkdir("art_override", 0755);
    (void)mkdir("art_override/models", 0755);
    (void)mkdir("art_override/textures", 0755);
    (void)mkdir("art_override/textures/ui", 0755);
    spoil("art_override/" BUILTIN_MARK_MODEL);
    spoil("art_override/" BUILTIN_MARK_PICTURE);
    spoil("art_override/" BUILTIN_TOTEM_PICTURE);
    Test_Check(motech_vfs_add_layer(vfs, "mod", "art_override") == MOTECH_OK, "a layer over the program");
    Test_Check(Builtin_ModelLoad(vfs, BUILTIN_MARK_MODEL, &model) != MOTECH_OK &&
                   Builtin_ImageLoad(vfs, BUILTIN_MARK_PICTURE, &picture) != MOTECH_OK &&
                   Builtin_ImageLoad(vfs, BUILTIN_TOTEM_PICTURE, &picture) != MOTECH_OK,
               "the files of a layer are read in place of the copies, even when they are bad");
    motech_vfs_destroy(vfs);
    return 0;
}
