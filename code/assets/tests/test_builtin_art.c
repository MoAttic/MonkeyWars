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
#include "qcommon/com_format.h"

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
    Test_Check(Builtin_ImageLoad(vfs, BUILTIN_RANDOM_PICTURE, &picture) == MOTECH_OK && picture.width == 128 && picture.height == 148 &&
                   picture.rgba[3] == 0,
               "the question mark of a random arena is 128 by 148 with nothing in its corners");
    Pack_ImageFree(&picture);
    static const char *const cuts[] = {BUILTIN_FLESH_PICTURE, BUILTIN_METAL_PICTURE, BUILTIN_EMBER_PICTURE};
    for (size_t i = 0; i < sizeof cuts / sizeof cuts[0]; ++i) {
        Test_Check(Builtin_HasImage(cuts[i]), "the program says that it carries the skin of a cut");
        Test_Check(Builtin_ImageLoad(vfs, cuts[i], &picture) == MOTECH_OK && picture.width == 128 && picture.height == 128,
                   "the skin of a cut is 128 by 128");
        Pack_ImageFree(&picture);
    }
    static const char *const weapons[] = {
        "assault_rifle", "mag_60",        "minigun",        "shotgun",          "boomerang",          "chest_burster",
        "emaciator",     "flare_gun",     "freeze_gun",     "inflator",         "plasma_rifle",       "tek_crossbow",
        "grenades",      "napalm_gel",    "scorpion",       "base-warhammer",   "turok1-knife",       "turok2-raptor_claw",
        "turok2-talon",  "turok2-war_blade", "turok3-blade", "turok3-claw",     "turok3-spear",       "turok3-tomahawk"};
    for (size_t i = 0; i < sizeof weapons / sizeof weapons[0]; ++i) {
        char path[64];
        Com_Text(path, sizeof path, "%s%s.png", BUILTIN_WEAPON_PICTURES, weapons[i]);
        Test_Check(Builtin_HasImage(path) && Builtin_ImageLoad(vfs, path, &picture) == MOTECH_OK && picture.width == 78 &&
                       picture.height == 30,
                   "an engraved weapon is 78 by 30");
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
                   strcmp(model.materials[2].images[0], AWARD_ART_FACE "textures/ui/0107.png") == 0,
               "its rim is gold and its face the picture of the medal");
    Test_Check(model.materials[2].wrap_u == PACK_WRAP_CLAMP && model.materials[2].wrap_v == PACK_WRAP_CLAMP,
               "the filter does not fetch the far side of the picture at the rim");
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

/** The side of the picture of a face case. */
enum { FACE_SIDE = 8 };

/** Tells whether a texel has a colour and an alpha. */
static bool texel_is(const uint8_t *rgba, int x, int y, const uint8_t want[4])
{
    return memcmp(&rgba[(size_t)4 * (size_t)(y * FACE_SIDE + x)], want, 4) == 0;
}

/**
 * Checks a face of the coin: a stepped red art with a hole in it, in a clear green surround as the archive keeps one. The surround
 * turns into opaque red, so no filter finds green and no enamel shows inside the rim, and the hole stays clear with the red around it.
 */
static void check_face(MoTechVfs *vfs)
{
    static const uint8_t green[4] = {161, 249, 160, 0}, red[4] = {200, 0, 0, 255}, hole[4] = {200, 0, 0, 0};
    uint8_t rgba[FACE_SIDE * FACE_SIDE * 4];
    for (int y = 0; y < FACE_SIDE; ++y) {
        for (int x = 0; x < FACE_SIDE; ++x) {
            const bool art = x >= 2 && x <= 5 && y >= 1 && y <= 6;
            memcpy(&rgba[(size_t)4 * (size_t)(y * FACE_SIDE + x)], art && !(x == 3 && y == 3) ? red : green, 4);
        }
    }
    Pack_Image picture = {.width = FACE_SIDE, .height = FACE_SIDE, .rgba = rgba};
    Test_Check(AwardArt_Face(&picture) == MOTECH_OK, "a face is made");
    for (int y = 0; y < FACE_SIDE; ++y) {
        for (int x = 0; x < FACE_SIDE; ++x) {
            Test_Check(texel_is(rgba, x, y, x == 3 && y == 3 ? hole : red), "no green is left and only the hole is clear");
        }
    }

    static const uint8_t blue[4] = {0, 0, 200, 255};
    for (int i = 0; i < FACE_SIDE * FACE_SIDE; ++i) {
        memcpy(&rgba[(size_t)4 * (size_t)i], i == 0 ? red : i == FACE_SIDE * FACE_SIDE - 1 ? blue : green, 4);
    }
    Test_Check(AwardArt_Face(&picture) == MOTECH_OK && texel_is(rgba, 1, 1, red) && texel_is(rgba, 6, 6, blue),
               "a clear texel takes the colour of the nearest art");

    for (int i = 0; i < FACE_SIDE * FACE_SIDE; ++i) {
        memcpy(&rgba[(size_t)4 * (size_t)i], green, 4);
    }
    Test_Check(AwardArt_Face(&picture) == MOTECH_OK && texel_is(rgba, 0, 0, green) && texel_is(rgba, 4, 4, green),
               "a picture with no art is left as it is");
    Pack_Image none = {0};
    Test_Check(AwardArt_Face(&none) == MOTECH_ERR_INVALID && AwardArt_Face(nullptr) == MOTECH_ERR_INVALID, "a face has pixels");

    Pack_Image loaded;
    Test_Check(AwardArt_ImageLoad(vfs, AWARD_ART_FACE BUILTIN_MARK_PICTURE, &loaded) == MOTECH_OK && loaded.width == 128,
               "a face path loads the picture behind it");
    for (uint32_t i = 0; i < loaded.width * loaded.height; ++i) {
        Test_Check(loaded.rgba[4 * i + 3] != 0, "as a face, with no clear surround");
    }
    Pack_ImageFree(&loaded);
    Test_Check(AwardArt_ImageLoad(vfs, BUILTIN_MARK_PICTURE, &loaded) == MOTECH_OK && loaded.width == 128,
               "any other path loads as it is");
    Pack_ImageFree(&loaded);
    Test_Check(AwardArt_ImageLoad(vfs, AWARD_ART_FACE "textures/ui/none.png", &loaded) == MOTECH_ERR_NOT_FOUND,
               "and a face of no picture does not load");
}

/**
 * Checks the picture of an award that is not earned: the octagon of a badge with clear corners, a light padlock with a dark keyhole in
 * dark enamel, the same on both sides of the middle but for the light on the rim, and nothing half clear inside.
 */
static void check_locked(void)
{
    enum { SIDE = AWARD_ART_LOCKED_SIDE, HALF = SIDE / 2, REACH = 22, CORNER = 30 }; /* the enamel inside the rim */
    static uint8_t rgba[AWARD_ART_LOCKED_BYTES];
    AwardArt_Locked(rgba);
    int light = 0;
    for (int y = 0; y < SIDE; ++y) {
        for (int x = 0; x < SIDE; ++x) {
            const uint8_t *at = &rgba[(size_t)4 * (size_t)(y * SIDE + x)];
            const int across = x < HALF ? HALF - x : x - HALF + 1, down = y < HALF ? HALF - y : y - HALF + 1;
            const bool inner = across <= REACH && down <= REACH && across + down <= CORNER;
            Test_Check(!inner || at[3] == 255, "the badge is whole inside its rim");
            Test_Check(!inner || memcmp(at, &rgba[(size_t)4 * (size_t)(y * SIDE + SIDE - 1 - x)], 4) == 0, "the padlock stands in the middle");
            light += inner && at[0] > 150;
        }
    }
    Test_Check(rgba[3] == 0 && rgba[4 * (SIDE - 1) + 3] == 0 && rgba[4 * (SIDE * SIDE - 1) + 3] == 0, "its corners are clear");
    Test_Check(light > 300 && light < 1000, "the padlock is light and leaves dark enamel around it");
    Test_Check(rgba[(size_t)4 * (size_t)((HALF + 5) * SIDE + HALF)] < 60, "and has a dark keyhole");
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
    check_face(vfs);
    check_locked();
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
