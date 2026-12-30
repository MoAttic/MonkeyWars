/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The flat badge and the plate of an award. See award_art.h.
 */
#include "assets/award_art.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "assets/builtin_art.h"
#include "assets/pack_texture.h"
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
 * Measures how far a point is inside the padlock: a body with square corners and a shackle over it, whose legs run down into the body.
 * @param x From the middle of the badge, to the right.
 * @param y From the middle, down.
 * @return The distance to the nearest edge, below 0 outside.
 */
static float inside_padlock(float x, float y) {
    static constexpr float BODY_Y = 3.5f, BODY_W = 6.0f, BODY_H = 4.5f, BOW_Y = -3.5f, BOW = 3.6f, BOW_HALF = 1.1f;
    const float across = fabsf(x);
    const float body = fminf(BODY_W - across, BODY_H - fabsf(y - BODY_Y));
    const float ring = y < BOW_Y ? hypotf(x, y - BOW_Y) : across;
    const float shackle = fminf(BOW_HALF - fabsf(ring - BOW), BODY_Y - y);
    return fmaxf(body, shackle);
}

/**
 * Measures how far a point is inside the keyhole of the padlock.
 * @param x From the middle of the badge, to the right.
 * @param y From the middle, down.
 * @return The distance to the nearest edge, below 0 outside.
 */
static float inside_keyhole(float x, float y) {
    static constexpr float EYE_Y = 2.5f, EYE = 1.5f, SLOT_HALF = 0.7f, SLOT_END = 6.0f;
    const float slot = fminf(SLOT_HALF - fabsf(x), fminf(y - EYE_Y, SLOT_END - y));
    return fmaxf(EYE - hypotf(x, y - EYE_Y), slot);
}

/**
 * Draws the picture of every award that is not earned.
 * @param out Receives the pixels.
 */
void AwardArt_Locked(uint8_t out[AWARD_ART_LOCKED_BYTES]) {
    static const uint8_t steel[3] = {92, 95, 102}, lock[3] = {196, 199, 206};
    static constexpr float MIDDLE = 0.5f * (float)AWARD_ART_SIDE, WHOLE = 255.0f;
    static constexpr float FINER = (float)AWARD_ART_LOCKED_SIDE / (float)AWARD_ART_SIDE;
    for (size_t row = 0; row < AWARD_ART_LOCKED_SIDE; row++) {
        for (size_t column = 0; column < AWARD_ART_LOCKED_SIDE; column++) {
            const float x = ((float)column + 0.5f) / FINER - MIDDLE, y = ((float)row + 0.5f) / FINER - MIDDLE;
            const float depth = inside(x, y), light = rim_light(x, y);
            /* How much of the pixel each shape covers, so that no edge has steps. */
            const float badge = fminf(fmaxf(depth * FINER + 0.5f, 0.0f), 1.0f);
            const float enamel = fminf(fmaxf((depth - RIM) * FINER + 0.5f, 0.0f), 1.0f);
            const float padlock = fminf(fmaxf(inside_padlock(x, y) * FINER + 0.5f, 0.0f), 1.0f);
            const float keyhole = fminf(fmaxf(inside_keyhole(x, y) * FINER + 0.5f, 0.0f), 1.0f);
            uint8_t *pixel = &out[4 * (row * AWARD_ART_LOCKED_SIDE + column)];
            for (int i = 0; i < 3; i++) {
                pixel[i] = (uint8_t)(fminf((float)steel[i] * light, WHOLE));
            }
            lay_over(pixel, (const uint8_t[4]){k_enamel[0], k_enamel[1], k_enamel[2], (uint8_t)(WHOLE * enamel)});
            lay_over(pixel, (const uint8_t[4]){lock[0], lock[1], lock[2], (uint8_t)(WHOLE * padlock)});
            lay_over(pixel, (const uint8_t[4]){k_enamel[0], k_enamel[1], k_enamel[2], (uint8_t)(WHOLE * keyhole)});
            pixel[3] = (uint8_t)(WHOLE * badge);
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
    char face[PACK_IMAGE_PATH_BYTES];
    if (picture == nullptr || !Com_Format(face, sizeof face, "%s%s", AWARD_ART_FACE, picture)) {
        return MOTECH_ERR_INVALID;
    }
    return dress(vfs, AWARD_ART_COIN, AWARD_METAL_GOLD, face, out);
}

/** An alpha from this on is an opaque texel. */
static constexpr uint8_t OPAQUE_FROM = 128;

/** The texels a fill has reached, in the order it reached them. */
typedef struct Reached {
    uint32_t *at;
    size_t most; /* the room, one for each texel */
    size_t count;
} Reached;

/**
 * Gives each clear texel the colour of the nearest opaque one, by a fill that starts from all of those at once.
 * @param picture The picture.
 * @param coloured One flag for each texel, all false, which receive true for a texel that has its colour.
 * @param queue Room for every texel.
 */
static void bleed_colours(Pack_Image *picture, bool *coloured, Reached queue) {
    const long width = (long)picture->width, height = (long)picture->height;
    for (size_t i = 0; i < (size_t)width * (size_t)height; i++) {
        if (picture->rgba[4 * i + 3] >= OPAQUE_FROM) {
            coloured[i] = true;
            queue.at[queue.count++] = (uint32_t)i;
        }
    }
    for (size_t read = 0; read < queue.count; read++) {
        const long from = (long)queue.at[read], x = from % width, y = from / width;
        for (long dy = -1; dy <= 1; dy++) {
            for (long dx = -1; dx <= 1; dx++) {
                const long next_x = x + dx, next_y = y + dy;
                const bool in_row = next_x >= 0 && next_x < width, in_column = next_y >= 0 && next_y < height;
                if (!in_row || !in_column || coloured[next_y * width + next_x]) {
                    continue;
                }
                const long next = next_y * width + next_x;
                memcpy(&picture->rgba[4 * next], &picture->rgba[4 * from], 3);
                coloured[next] = true;
                queue.at[queue.count++] = (uint32_t)next;
            }
        }
    }
}

/**
 * Makes a clear texel opaque and queues it.
 * @param picture The picture.
 * @param i The texel.
 * @param queue The fill.
 */
static void close_texel(Pack_Image *picture, size_t i, Reached *queue) {
    if (picture->rgba[4 * i + 3] < OPAQUE_FROM && queue->count < queue->most) {
        picture->rgba[4 * i + 3] = 255;
        queue->at[queue->count++] = (uint32_t)i;
    }
}

/**
 * Makes the clear area that reaches the edge of the picture opaque.
 * @param picture The picture, whose clear texels have their colours.
 * @param queue Room for every texel.
 */
static void close_outside(Pack_Image *picture, Reached queue) {
    const size_t width = picture->width, height = picture->height;
    if (width == 0 || height == 0) {
        return;
    }
    for (size_t x = 0; x < width; x++) {
        close_texel(picture, x, &queue);
        close_texel(picture, (height - 1) * width + x, &queue);
    }
    for (size_t y = 0; y < height; y++) {
        close_texel(picture, y * width, &queue);
        close_texel(picture, y * width + width - 1, &queue);
    }
    for (size_t read = 0; read < queue.count; read++) {
        const size_t from = queue.at[read], x = from % width, y = from / width;
        if (x > 0) {
            close_texel(picture, from - 1, &queue);
        }
        if (x + 1 < width) {
            close_texel(picture, from + 1, &queue);
        }
        if (y > 0) {
            close_texel(picture, from - width, &queue);
        }
        if (y + 1 < height) {
            close_texel(picture, from + width, &queue);
        }
    }
}

/**
 * Makes a picture fit a round face.
 * @param picture The picture.
 * @return MOTECH_OK, MOTECH_ERR_INVALID or MOTECH_ERR_NOMEM.
 */
int AwardArt_Face(Pack_Image *picture) {
    const bool held = picture != nullptr && picture->rgba != nullptr;
    if (!held || picture->width == 0 || picture->height == 0) {
        return MOTECH_ERR_INVALID;
    }
    const size_t texels = (size_t)picture->width * picture->height;
    bool *coloured = calloc(texels, sizeof *coloured);
    uint32_t *queue = malloc(texels * sizeof *queue);
    const bool room = coloured != nullptr && queue != nullptr;
    if (room) {
        bleed_colours(picture, coloured, (Reached){queue, texels, 0});
        bool drawn = false;
        for (size_t i = 0; i < texels && !drawn; i++) {
            drawn = coloured[i];
        }
        if (drawn) {
            close_outside(picture, (Reached){queue, texels, 0});
        }
    }
    free(coloured);
    free(queue);
    return room ? MOTECH_OK : MOTECH_ERR_NOMEM;
}

/**
 * Loads an image of a model.
 * @param vfs The mounted layers.
 * @param path The pack path.
 * @param out Receives the pixels.
 * @return The statuses of Builtin_ImageLoad and AwardArt_Face.
 */
int AwardArt_ImageLoad(MoTechVfs *vfs, const char *path, Pack_Image *out) {
    static constexpr size_t PREFIX = sizeof AWARD_ART_FACE - 1;
    if (path == nullptr || strncmp(path, AWARD_ART_FACE, PREFIX) != 0) {
        return Builtin_ImageLoad(vfs, path, out);
    }
    int status = Builtin_ImageLoad(vfs, path + PREFIX, out);
    if (status != MOTECH_OK) {
        return status;
    }
    status = AwardArt_Face(out);
    if (status != MOTECH_OK) {
        Pack_ImageFree(out);
    }
    return status;
}
