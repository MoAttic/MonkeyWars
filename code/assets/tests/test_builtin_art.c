/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_builtin_art.c
 * @brief The question mark and the veiled totem load from the program when no layer holds them, and a layer that holds one
 *        of their paths takes its place.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#include "../../../tests/test_check.h"
#include "assets/award_art.h"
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
        Test_Check(Builtin_HasImage(cuts[i]), "the program says that it carries the skin of a cut");
        Test_Check(Builtin_ImageLoad(vfs, cuts[i], &picture) == MOTECH_OK && picture.width == 128 && picture.height == 128,
                   "the skin of a cut is 128 by 128");
        Pack_ImageFree(&picture);
    }
    Test_Check(!Builtin_HasImage("textures/gibs/none.png") && !Builtin_HasImage(nullptr), "and no other");
}

/** Checks the coin of a map medal: a gold rim as wide as the plate, round, with the picture of the medal on it. */
static void check_coin(MoTechVfs *vfs)
{
    Pack_Model model;
    Test_Check(AwardArt_Coin(vfs, "textures/ui/0107.png", &model) == MOTECH_OK && model.material_count == 3,
               "the coin loads with a rim, an enamel and a picture");
    Test_Check(strcmp(model.materials[0].images[0], "textures/awards/gold.png") == 0 &&
                   strcmp(model.materials[2].images[0], "textures/ui/0107.png") == 0,
               "its rim is gold and its face the picture of the medal");
    float widest = 0.0f, narrowest = 1000.0f;
    for (uint32_t i = 0; i < model.vertex_count; ++i) {
        const float *at = model.vertices[i].position;
        const float out = hypotf(hypotf(at[0], at[1]), at[2]);
        widest = fmaxf(widest, out);
        narrowest = out > 20.0f ? fminf(narrowest, out) : narrowest;
    }
    Test_Check(widest < 28.0f && narrowest > 24.0f, "every point of its rim is as far out as the next: it is round");
    Pack_ModelFree(&model);
    Test_Check(AwardArt_Coin(vfs, nullptr, &model) == MOTECH_ERR_INVALID, "a coin has a picture");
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
    check_coin(vfs);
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
