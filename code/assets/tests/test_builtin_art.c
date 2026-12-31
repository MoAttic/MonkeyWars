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

/** Checks the coin: round, with a face for every badge of a grid, each with its own rim and its own picture. */
static void check_coin(MoTechVfs *vfs)
{
    static AwardFace faces[AWARD_ART_FACES + 1];
    static const char *const rims[] = {"bronze", "steel", "gold", "dark"};
    Pack_Model model;
    for (uint32_t i = 0; i < AWARD_ART_FACES + 1; ++i) {
        faces[i].metal = (AwardMetal)(i % AWARD_METAL_COUNT);
        Com_Text(faces[i].picture, sizeof faces[i].picture, "%stextures/ui/%04u.png", AWARD_ART_FACE, i);
    }
    Test_Check(AwardArt_Coin(vfs, faces, AWARD_ART_FACES, &model) == MOTECH_OK && model.material_count == 3,
               "the coin loads with a rim, an enamel and a picture");
    Test_Check(model.materials[0].image_count == AWARD_ART_FACES && model.materials[2].image_count == AWARD_ART_FACES &&
                   model.materials[1].image_count == 1 && model.materials[0].frame_ticks > 0 && model.materials[2].frame_ticks > 0,
               "with one face for each badge over the same enamel");
    for (uint32_t i = 0; i < AWARD_ART_FACES; ++i) {
        char rim[64];
        Com_Text(rim, sizeof rim, "textures/awards/%s.png", rims[i % AWARD_METAL_COUNT]);
        Test_Check(strcmp(model.materials[0].images[i], rim) == 0 && Builtin_HasImage(rim) && strcmp(model.materials[2].images[i], faces[i].picture) == 0,
                   "each has its metal and its picture");
    }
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
    Test_Check(AwardArt_Coin(vfs, faces, 1, &model) == MOTECH_OK && model.materials[2].image_count == 1, "a badge of the bay has one face");
    Pack_ModelFree(&model);
    Test_Check(AwardArt_Coin(vfs, nullptr, 1, &model) == MOTECH_ERR_INVALID && AwardArt_Coin(vfs, faces, 0, &model) == MOTECH_ERR_INVALID &&
                   AwardArt_Coin(vfs, faces, AWARD_ART_FACES + 1, &model) == MOTECH_ERR_INVALID,
               "a coin has a face and not too many");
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

/** Reads a pixel of a medal. */
static const uint8_t *medal_pixel(const uint8_t *medal, int x, int y)
{
    return &medal[(size_t)4 * (size_t)(y * AWARD_ART_WIDE + x)];
}

/** Tells whether two medals have the same outline, with no pixel half clear. */
static bool same_outline(const uint8_t *a, const uint8_t *b)
{
    int solid = 0;
    for (size_t i = 3; i < AWARD_ART_BYTES; i += 4) {
        if (a[i] != b[i] || (a[i] != 0 && a[i] != 255))
            return false;
        solid += a[i] == 255;
    }
    return solid == 226; /* as many pixels as each of the 50 medals of the cartridge has */
}

/**
 * Checks the medals of the awards: the four the program carries are whole medals of the size and the outline of those of the cartridge,
 * with no more than its 16 colours. A picture of a mod of any other size lies on a steel ball of the same outline.
 */
static void check_medals(MoTechVfs *vfs)
{
    static const char *const shipped[] = {"platinum", "packed_arena", "four_pads", "world_tour"};
    static uint8_t ball[AWARD_ART_BYTES], medal[AWARD_ART_BYTES];
    const Pack_Image none = {0};
    AwardArt_Medal(&none, ball);
    Test_Check(same_outline(ball, ball), "the bare ball is as large and as round as a medal of the cartridge");
    Test_Check(medal_pixel(ball, 13, 5)[0] > 2 * medal_pixel(ball, 2, 12)[0], "its light comes from the upper right");
    for (size_t i = 0; i < sizeof shipped / sizeof shipped[0]; ++i) {
        char path[64];
        Pack_Image picture;
        uint8_t colours[AWARD_ART_WIDE * AWARD_ART_HIGH][4];
        int count = 0;
        Com_Text(path, sizeof path, "textures/awards/%s.png", shipped[i]);
        Test_Check(Builtin_ImageLoad(vfs, path, &picture) == MOTECH_OK && picture.width == AWARD_ART_WIDE && picture.height == AWARD_ART_HIGH,
                   "an award of the program is 16 by 18");
        AwardArt_Medal(&picture, medal);
        Test_Check(memcmp(medal, picture.rgba, AWARD_ART_BYTES) == 0 && same_outline(medal, ball), "and is taken as it is, with the same outline");
        for (size_t at = 0; at < AWARD_ART_BYTES; at += 4) {
            bool known = medal[at + 3] == 0;
            for (int c = 0; c < count && !known; ++c)
                known = memcmp(colours[c], &medal[at], 4) == 0;
            if (!known)
                memcpy(colours[count++], &medal[at], 4);
        }
        Test_Check(count <= 16, "with 16 colours at most");
        Pack_ImageFree(&picture);
    }

    /* A picture of 32 by 32 with a red middle and nothing around it. */
    enum { SIDE = 32 };
    static uint8_t rgba[SIDE * SIDE * 4];
    for (int y = 0; y < SIDE; ++y) {
        for (int x = 0; x < SIDE; ++x) {
            const bool art = x >= 10 && x < 22 && y >= 10 && y < 22;
            memcpy(&rgba[(size_t)4 * (size_t)(y * SIDE + x)], art ? (const uint8_t[4]){200, 0, 0, 255} : (const uint8_t[4]){0, 255, 0, 0}, 4);
        }
    }
    const Pack_Image picture = {.width = SIDE, .height = SIDE, .rgba = rgba};
    AwardArt_Medal(&picture, medal);
    const uint8_t *middle = medal_pixel(medal, 8, 9);
    Test_Check(same_outline(medal, ball) && middle[0] > 120 && middle[1] == 0, "the picture of a mod lies on the ball");
    Test_Check(memcmp(medal_pixel(medal, 2, 9), medal_pixel(ball, 2, 9), 4) == 0, "which shows where the picture is clear");
}

/** Checks a medal that is not earned: the same picture in dark steel, darker everywhere it was light, with the outline left alone. */
static void check_locked(MoTechVfs *vfs)
{
    static const uint8_t white[4] = {87, 89, 96, 255}; /* measured on the approved picture */
    static uint8_t earned[AWARD_ART_BYTES], locked[AWARD_ART_BYTES];
    Pack_Image picture;
    Test_Check(Builtin_ImageLoad(vfs, "textures/awards/platinum.png", &picture) == MOTECH_OK, "the trophy loads");
    AwardArt_Medal(&picture, earned);
    Pack_ImageFree(&picture);
    memcpy(locked, earned, sizeof locked);
    AwardArt_Lock(locked);
    int whites = 0;
    for (size_t at = 0; at < AWARD_ART_BYTES; at += 4) {
        const uint8_t *was = &earned[at], *is = &locked[at];
        Test_Check(is[3] == was[3], "the outline stays");
        if (was[3] == 0)
            continue;
        Test_Check(is[0] <= is[1] && is[1] <= is[2] && is[2] < 100, "every pixel is dark steel");
        if (was[0] == 255 && was[1] == 255 && was[2] == 255) {
            ++whites;
            for (int i = 0; i < 3; ++i)
                Test_Check(is[i] + 1 >= white[i] && is[i] <= white[i] + 1, "white is the lightest steel");
        }
    }
    Test_Check(whites > 0, "the trophy is white");

    Pack_Image face, dark;
    Test_Check(AwardArt_ImageLoad(vfs, AWARD_ART_MEDAL "textures/awards/platinum.png", &face) == MOTECH_OK &&
                   AwardArt_ImageLoad(vfs, AWARD_ART_LOCKED "textures/awards/platinum.png", &dark) == MOTECH_OK && face.width == AWARD_ART_WIDE &&
                   dark.height == AWARD_ART_HIGH,
               "both are faces of the coin");
    const size_t middle = (size_t)4 * (size_t)(6 * AWARD_ART_WIDE + 8);
    Test_Check(memcmp(&face.rgba[middle], &earned[middle], 4) == 0 && memcmp(&dark.rgba[middle], &locked[middle], 4) == 0 && face.rgba[3] == 255,
               "with the picture of the medal out to the rim");
    Pack_ImageFree(&face);
    Pack_ImageFree(&dark);
    Test_Check(AwardArt_ImageLoad(vfs, AWARD_ART_MEDAL "textures/none.png", &face) == MOTECH_OK &&
                   AwardArt_ImageLoad(vfs, AWARD_ART_MEDAL, &dark) == MOTECH_OK && memcmp(face.rgba, dark.rgba, AWARD_ART_BYTES) == 0,
               "a picture that does not read leaves the bare ball of an award with none");
    Pack_ImageFree(&face);
    Pack_ImageFree(&dark);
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
    check_medals(vfs);
    check_locked(vfs);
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
