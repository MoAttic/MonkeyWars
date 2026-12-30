/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The flat badge and the plate of an award. See award_art.h.
 */
#include "assets/award_art.h"

#include <math.h>
#include <string.h>

#include "assets/builtin_art.h"
#include "motech/status.h"
#include "qcommon/com_format.h"

/** The names of the metals, their colour and the picture of the rim of the plate. */
static const struct {
    const char *name, *rim;
    uint8_t rgb[3];
} k_metals[AWARD_METAL_COUNT] = {
    [AWARD_METAL_BRONZE] = {"bronze", "textures/awards/bronze.png", {178, 104, 52}},
    [AWARD_METAL_STEEL] = {"steel", "textures/awards/steel.png", {158, 162, 170}},
    [AWARD_METAL_GOLD] = {"gold", "textures/awards/gold.png", {226, 172, 44}},
};
/** The enamel in the rim. */
static const uint8_t k_enamel[3] = {26, 27, 32};

/** The materials of the plate, in the order of its file. */
enum { PLATE_RIM, PLATE_ENAMEL, PLATE_PICTURE, PLATE_MATERIALS };

/** The octagon in pixels from the middle of the badge: its half side, how far a cut corner stands out along the diagonal, and the
 * width of the rim. */
static constexpr float HALF = 15.0f, CORNER = 20.0f, RIM = 3.0f;

/**
 * Finds a metal by its name.
 * @param name The name, which the contract has checked.
 * @return The metal.
 */
AwardMetal AwardArt_Metal(const char *name) {
    for (int i = 0; i < AWARD_METAL_COUNT; i++) {
        if (strcmp(k_metals[i].name, name) == 0) {
            return (AwardMetal)i;
        }
    }
    return AWARD_METAL_BRONZE;
}

/**
 * Measures how far a point is inside the octagon.
 * @param x From the middle, to the right.
 * @param y From the middle, down.
 * @return The distance to the nearest edge, below 0 outside.
 */
static float inside(float x, float y) {
    const float across = fabsf(x), down = fabsf(y);
    return fminf(HALF - fmaxf(across, down), (CORNER - across - down) * 0.70710678f);
}

/**
 * Gives the light on the rim: bright on the edges that face the upper left, dark on the others.
 * @param x From the middle, to the right.
 * @param y From the middle, down.
 * @return A factor of the colour of the metal.
 */
static float rim_light(float x, float y) {
    const float length = hypotf(x, y);
    return length > 0.0f ? 1.0f - 0.45f * (x + y) / (length * 1.41421356f) : 1.0f;
}

/**
 * Lays a colour over a pixel.
 * @param pixel The opaque pixel.
 * @param over The colour with its alpha.
 */
static void lay_over(uint8_t pixel[4], const uint8_t over[4]) {
    for (int i = 0; i < 3; i++) {
        pixel[i] = (uint8_t)((over[i] * over[3] + pixel[i] * (255 - over[3]) + 127) / 255);
    }
}

/**
 * Colours one pixel of a badge.
 * @param metal The rim.
 * @param picture The picture, or one with no pixels.
 * @param column The column.
 * @param row The row.
 * @param pixel Receives the colour, clear outside the octagon.
 */
static void draw_pixel(AwardMetal metal, const Pack_Image *picture, int column, int row, uint8_t pixel[4]) {
    static constexpr float MIDDLE = 0.5f * (float)AWARD_ART_SIDE;
    const float x = (float)column + 0.5f - MIDDLE, y = (float)row + 0.5f - MIDDLE, depth = inside(x, y);
    if (depth <= 0.0f) {
        return;
    }
    pixel[3] = 255;
    if (depth < RIM) {
        const float light = rim_light(x, y);
        for (int i = 0; i < 3; i++) {
            pixel[i] = (uint8_t)(fminf((float)k_metals[metal].rgb[i] * light, 255.0f));
        }
        return;
    }
    memcpy(pixel, k_enamel, sizeof k_enamel);
    if (picture->rgba != nullptr) {
        const size_t from_x = (size_t)column * picture->width / AWARD_ART_SIDE, from_y = (size_t)row * picture->height / AWARD_ART_SIDE;
        lay_over(pixel, &picture->rgba[4 * (from_y * picture->width + from_x)]);
    }
}

/**
 * Draws a flat badge: the rim, the enamel in it and the picture over the enamel.
 * @param metal The rim.
 * @param picture The picture, one with no pixels for none.
 * @param out Receives the pixels.
 */
void AwardArt_Draw(AwardMetal metal, const Pack_Image *picture, uint8_t out[AWARD_ART_BYTES]) {
    memset(out, 0, AWARD_ART_BYTES);
    for (int row = 0; row < AWARD_ART_SIDE; row++) {
        for (int column = 0; column < AWARD_ART_SIDE; column++) {
            draw_pixel(metal, picture, column, row, &out[4 * ((size_t)row * AWARD_ART_SIDE + (size_t)column)]);
        }
    }
}

/**
 * Draws the light behind a new award.
 * @param out Receives the pixels.
 */
void AwardArt_Glow(uint8_t out[AWARD_ART_BYTES]) {
    static const uint8_t gold[3] = {255, 196, 48};
    static constexpr float MIDDLE = 0.5f * (float)AWARD_ART_SIDE, CORE = 7.0f, WHOLE = 255.0f;
    for (size_t row = 0; row < AWARD_ART_SIDE; row++) {
        for (size_t column = 0; column < AWARD_ART_SIDE; column++) {
            const float x = (float)column + 0.5f - MIDDLE, y = (float)row + 0.5f - MIDDLE;
            const float out_of_core = fmaxf(hypotf(x, y) - CORE, 0.0f) / (MIDDLE - CORE);
            const float left = fmaxf(1.0f - out_of_core, 0.0f);
            uint8_t *pixel = &out[4 * (row * AWARD_ART_SIDE + column)];
            memcpy(pixel, gold, sizeof gold);
            pixel[3] = (uint8_t)(WHOLE * left * left);
        }
    }
}

/**
 * Loads a badge model with a metal and a picture.
 * @param vfs The mounted layers.
 * @param path The model, the plate or the coin.
 * @param metal The rim.
 * @param picture The path of the picture, or nullptr.
 * @param out Receives the model.
 * @return MOTECH_OK or why there is none.
 */
static int dress(const MoTechVfs *vfs, const char *path, AwardMetal metal, const char *picture, Pack_Model *out) {
    const int status = Builtin_ModelLoad(vfs, path, out);
    if (status != MOTECH_OK) {
        return status;
    }
    bool known = out->material_count == PLATE_MATERIALS;
    for (uint32_t i = 0; known && i < out->material_count; i++) {
        known = out->materials[i].image_count == 1;
    }
    if (known) {
        known = Com_Format(out->materials[PLATE_RIM].images[0], PACK_IMAGE_PATH_BYTES, "%s", k_metals[metal].rim);
    }
    if (known && picture != nullptr) {
        known = Com_Format(out->materials[PLATE_PICTURE].images[0], PACK_IMAGE_PATH_BYTES, "%s", picture);
    }
    if (!known) {
        Pack_ModelFree(out);
        return MOTECH_ERR_FORMAT;
    }
    return MOTECH_OK;
}

/**
 * Loads the plate with a metal and a picture.
 * @param vfs The mounted layers.
 * @param metal The rim.
 * @param picture The path of the picture, or nullptr.
 * @param out Receives the model.
 * @return MOTECH_OK or why there is none.
 */
int AwardArt_Plate(const MoTechVfs *vfs, AwardMetal metal, const char *picture, Pack_Model *out) {
    return dress(vfs, AWARD_ART_PLATE, metal, picture, out);
}

/**
 * Loads the coin of a map medal.
 * @param vfs The mounted layers.
 * @param picture The path of the picture of the medal.
 * @param out Receives the model.
 * @return MOTECH_OK or why there is none.
 */
int AwardArt_Coin(const MoTechVfs *vfs, const char *picture, Pack_Model *out) {
    return picture != nullptr ? dress(vfs, AWARD_ART_COIN, AWARD_METAL_GOLD, picture, out) : MOTECH_ERR_INVALID;
}
