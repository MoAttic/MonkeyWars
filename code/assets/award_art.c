/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The flat medal and the coin of an award. See award_art.h.
 */
#include "assets/award_art.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "assets/builtin_art.h"
#include "motech/status.h"
#include "qcommon/com_format.h"

/** The names of the metals and the picture of each rim. */
static const struct {
    const char *name, *rim;
} k_metals[AWARD_METAL_COUNT] = {
    [AWARD_METAL_BRONZE] = {"bronze", "textures/awards/bronze.png"},
    [AWARD_METAL_STEEL] = {"steel", "textures/awards/steel.png"},
    [AWARD_METAL_GOLD] = {"gold", "textures/awards/gold.png"},
    [AWARD_METAL_DARK] = {"dark", "textures/awards/dark.png"},
};

/** The materials of the coin, in the order of its file. */
enum { COIN_RIM, COIN_ENAMEL, COIN_PICTURE, COIN_MATERIALS };

/** The outline of the 50 medals of the cartridge: the first column of each row and the one past its last. */
static const uint8_t k_outline[AWARD_ART_HIGH][2] = {{7, 9},  {5, 12}, {3, 13}, {2, 14}, {1, 15}, {1, 16}, {0, 16}, {0, 16}, {0, 16},
                                                     {0, 16}, {0, 16}, {0, 16}, {0, 16}, {1, 16}, {2, 15}, {2, 14}, {4, 13}, {6, 11}};

/** The steel of a ball with no colour of its own. */
static const uint8_t k_ball[3] = {158, 162, 170};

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
 * Darkens a colour.
 * @param pixel The colour.
 * @param light The light on it, 0 to 1.
 */
static void shade(uint8_t pixel[4], float light) {
    for (int i = 0; i < 3; i++) {
        pixel[i] = (uint8_t)((float)pixel[i] * light + 0.5f);
    }
}

/**
 * Gives the light on the ball. It comes from the upper right as on the medals of the cartridge.
 * @param column The column.
 * @param row The row.
 * @return The light, 0 to 1.
 */
static float ball_light(int column, int row) {
    static constexpr float TO_LIGHT[3] = {0.643f, -0.574f, 0.508f}, ROUND_X = 8.5f, ROUND_Y = 9.5f;
    static constexpr float LEAST = 0.07f, BASE = 0.12f, GAIN = 1.05f;
    const float x = ((float)column + 0.5f - 0.5f * (float)AWARD_ART_WIDE) / ROUND_X;
    const float y = ((float)row + 0.5f - 0.5f * (float)AWARD_ART_HIGH) / ROUND_Y;
    const float z = sqrtf(fmaxf(1.0f - x * x - y * y, 0.0f));
    const float facing = x * TO_LIGHT[0] + y * TO_LIGHT[1] + z * TO_LIGHT[2];
    return fminf(fmaxf(BASE + GAIN * facing, LEAST), 1.0f);
}

/**
 * Takes the mean colour of the part of a picture that one pixel of a medal covers.
 * @param picture The picture, which has pixels.
 * @param column The column of the medal.
 * @param row The row, from the first one the picture reaches.
 * @param out Receives the colour with its alpha.
 */
static void sample(const Pack_Image *picture, uint32_t column, uint32_t row, uint8_t out[4]) {
    const uint32_t x0 = column * picture->width / AWARD_ART_WIDE, x1 = (column + 1) * picture->width / AWARD_ART_WIDE;
    const uint32_t y0 = row * picture->height / AWARD_ART_WIDE, y1 = (row + 1) * picture->height / AWARD_ART_WIDE;
    uint64_t sum[3] = {0}, alpha = 0, texels = 0;
    for (uint32_t y = y0; y < y1 || y == y0; y++) {
        for (uint32_t x = x0; x < x1 || x == x0; x++) {
            const uint8_t *texel = &picture->rgba[4 * ((size_t)y * picture->width + x)];
            for (int i = 0; i < 3; i++) {
                sum[i] += (uint64_t)texel[i] * texel[3];
            }
            alpha += texel[3];
            texels++;
        }
    }
    for (int i = 0; i < 3; i++) {
        out[i] = alpha > 0 ? (uint8_t)(sum[i] / alpha) : 0;
    }
    out[3] = (uint8_t)(alpha / texels);
}

/**
 * Draws a flat medal.
 * @param picture The picture, one with no pixels for none.
 * @param out Receives the pixels.
 */
void AwardArt_Medal(const Pack_Image *picture, uint8_t out[AWARD_ART_BYTES]) {
    static constexpr float EMBLEM_LEAST = 0.65f; /* the light on an emblem that faces away */
    static constexpr int ABOVE = 1;              /* the picture is square, so a row of the ball is left above it and one under it */
    const bool drawn = picture->rgba != nullptr && picture->width > 0 && picture->height > 0;
    if (drawn && picture->width == AWARD_ART_WIDE && picture->height == AWARD_ART_HIGH) {
        memcpy(out, picture->rgba, AWARD_ART_BYTES);
        return;
    }
    memset(out, 0, AWARD_ART_BYTES);
    for (int row = 0; row < AWARD_ART_HIGH; row++) {
        for (int column = k_outline[row][0]; column < k_outline[row][1]; column++) {
            uint8_t *pixel = &out[4 * ((size_t)row * AWARD_ART_WIDE + (size_t)column)];
            const float light = ball_light(column, row);
            memcpy(pixel, k_ball, sizeof k_ball);
            shade(pixel, light);
            pixel[3] = 255;
            if (drawn && row >= ABOVE && row < AWARD_ART_HIGH - ABOVE) {
                uint8_t emblem[4];
                sample(picture, (uint32_t)column, (uint32_t)(row - ABOVE), emblem);
                shade(emblem, EMBLEM_LEAST + (1.0f - EMBLEM_LEAST) * light);
                lay_over(pixel, emblem);
            }
        }
    }
}

/**
 * Turns a medal into that of an award that is not earned.
 * @param medal The medal.
 */
void AwardArt_Lock(uint8_t medal[AWARD_ART_BYTES]) {
    /* The steel is a third as bright as the medal, never quite black, and a little blue. */
    static constexpr float DARKEST = 6.2f, SHARE = 0.324f / 3.0f, STEEL[3] = {0.98f, 1.0f, 1.085f};
    for (size_t at = 0; at < AWARD_ART_BYTES; at += 4) {
        const float grey = DARKEST + SHARE * (float)(medal[at] + medal[at + 1] + medal[at + 2]);
        for (size_t i = 0; i < 3; i++) {
            medal[at + i] = (uint8_t)(grey * STEEL[i] + 0.5f);
        }
    }
}

/**
 * Draws the light behind a new award.
 * @param out Receives the pixels.
 */
void AwardArt_Glow(uint8_t out[AWARD_ART_GLOW_BYTES]) {
    static const uint8_t gold[3] = {255, 196, 48};
    static constexpr float MIDDLE = 0.5f * (float)AWARD_ART_GLOW_SIDE, CORE = 7.0f, WHOLE = 255.0f;
    for (size_t row = 0; row < AWARD_ART_GLOW_SIDE; row++) {
        for (size_t column = 0; column < AWARD_ART_GLOW_SIDE; column++) {
            const float x = (float)column + 0.5f - MIDDLE, y = (float)row + 0.5f - MIDDLE;
            const float out_of_core = fmaxf(hypotf(x, y) - CORE, 0.0f) / (MIDDLE - CORE);
            const float left = fmaxf(1.0f - out_of_core, 0.0f);
            uint8_t *pixel = &out[4 * (row * AWARD_ART_GLOW_SIDE + column)];
            memcpy(pixel, gold, sizeof gold);
            pixel[3] = (uint8_t)(WHOLE * left * left);
        }
    }
}

/**
 * Gives a material of the coin an image for each face.
 * @param material The material.
 * @param images The paths, which the material owns from then on.
 * @param count How many.
 */
static void put_images(R_MaterialDef *material, char (*images)[PACK_IMAGE_PATH_BYTES], uint32_t count) {
    free(material->images);
    material->images = images;
    material->image_count = count;
    material->frame_ticks = 1; /* several images need a time to show, though every draw of a coin names its own */
}

/**
 * Loads a coin with one or more faces.
 * @param vfs The mounted layers.
 * @param faces The faces.
 * @param count How many.
 * @param out Receives the model.
 * @return MOTECH_OK or why there is none.
 */
int AwardArt_Coin(const MoTechVfs *vfs, const AwardFace *faces, uint32_t count, Pack_Model *out) {
    if (faces == nullptr || count == 0 || count > AWARD_ART_FACES) {
        return MOTECH_ERR_INVALID;
    }
    const int status = Builtin_ModelLoad(vfs, AWARD_ART_COIN, out);
    if (status != MOTECH_OK) {
        return status;
    }
    bool known = out->material_count == COIN_MATERIALS;
    for (uint32_t i = 0; known && i < out->material_count; i++) {
        known = out->materials[i].image_count == 1;
    }
    if (!known) {
        Pack_ModelFree(out);
        return MOTECH_ERR_FORMAT;
    }
    char(*rims)[PACK_IMAGE_PATH_BYTES] = calloc(count, sizeof *rims), (*pictures)[PACK_IMAGE_PATH_BYTES] = calloc(count, sizeof *pictures);
    if (rims == nullptr || pictures == nullptr) {
        free(rims);
        free(pictures);
        Pack_ModelFree(out);
        return MOTECH_ERR_NOMEM;
    }
    for (uint32_t i = 0; i < count; i++) {
        Com_Text(rims[i], sizeof rims[i], "%s", k_metals[faces[i].metal].rim);
        Com_Text(pictures[i], sizeof pictures[i], "%s", faces[i].picture);
    }
    put_images(&out->materials[COIN_RIM], rims, count);
    put_images(&out->materials[COIN_PICTURE], pictures, count);
    return MOTECH_OK;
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
 * Loads the medal of an award as an image.
 * @param vfs The mounted layers.
 * @param path The pack path of its picture, empty for none.
 * @param locked The award is not earned.
 * @param out Receives the pixels.
 * @return MOTECH_OK or MOTECH_ERR_NOMEM. A picture that does not read is named on stderr and leaves the bare ball.
 */
static int load_medal(MoTechVfs *vfs, const char *path, bool locked, Pack_Image *out) {
    Pack_Image picture = {0};
    *out = (Pack_Image){0};
    uint8_t *medal = malloc(AWARD_ART_BYTES);
    if (medal == nullptr) {
        return MOTECH_ERR_NOMEM;
    }
    if (path[0] != '\0') {
        const int status = Builtin_ImageLoad(vfs, path, &picture);
        if (status != MOTECH_OK) {
            (void)fprintf(stderr, "awards: the picture %s does not read: %s\n", path, motech_status_name(status));
            picture = (Pack_Image){0};
        }
    }
    AwardArt_Medal(&picture, medal);
    Pack_ImageFree(&picture);
    if (locked) {
        AwardArt_Lock(medal);
    }
    *out = (Pack_Image){.width = AWARD_ART_WIDE, .height = AWARD_ART_HIGH, .rgba = medal};
    return MOTECH_OK;
}

/**
 * Loads an image of a model.
 * @param vfs The mounted layers.
 * @param path The pack path.
 * @param out Receives the pixels.
 * @return The statuses of Builtin_ImageLoad and AwardArt_Face.
 */
int AwardArt_ImageLoad(MoTechVfs *vfs, const char *path, Pack_Image *out) {
    static constexpr size_t FACE = sizeof AWARD_ART_FACE - 1, MEDAL = sizeof AWARD_ART_MEDAL - 1, LOCKED = sizeof AWARD_ART_LOCKED - 1;
    int status = MOTECH_OK;
    if (path != nullptr && strncmp(path, AWARD_ART_FACE, FACE) == 0) {
        status = Builtin_ImageLoad(vfs, path + FACE, out);
    } else if (path != nullptr && strncmp(path, AWARD_ART_MEDAL, MEDAL) == 0) {
        status = load_medal(vfs, path + MEDAL, false, out);
    } else if (path != nullptr && strncmp(path, AWARD_ART_LOCKED, LOCKED) == 0) {
        status = load_medal(vfs, path + LOCKED, true, out);
    } else {
        return Builtin_ImageLoad(vfs, path, out);
    }
    if (status != MOTECH_OK) {
        return status;
    }
    status = AwardArt_Face(out);
    if (status != MOTECH_OK) {
        Pack_ImageFree(out);
    }
    return status;
}
