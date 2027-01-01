/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Draws the steel of a solved page the way the renderer does, through a clamped linear filter, and checks the pixels along the edges
 * of an opening: whole steel up to the edge and none of it past the edge. A pixel between the two is the faint line around a bay.
 */
#ifndef UI_TESTS_STEEL_EDGE_H
#define UI_TESTS_STEEL_EDGE_H

#include <math.h>
#include <stdint.h>
#include <string.h>

#include "../archive_art.h"
#include "../screens/console_steel.h"
#include "test_check.h"

/** The size of the picture of a console. */
enum { STEEL_EDGE_WIDE = 100, STEEL_EDGE_HIGH = 217, STEEL_EDGE_SHADE = 160 };

/** The pictures of both consoles as the assets hold them. */
typedef struct SteelPictures {
    uint8_t rgba[CONSOLE_SIDES][4 * STEEL_EDGE_WIDE * STEEL_EDGE_HIGH];
} SteelPictures;

/** The key of the picture of each console. */
static const char *const k_steel_edge_keys[CONSOLE_SIDES] = {UI_ART_CONSOLE_LEFT, UI_ART_CONSOLE_RIGHT};

/** Tells whether a texel lies in an opening, measured on the pictures of the cartridge. */
static inline bool steel_edge_open(ConsoleSide side, int x, int y) {
    const int left = side == CONSOLE_SIDE_RIGHT ? STEEL_EDGE_WIDE - 1 - x : x;
    const bool rows = (y >= 13 && y < 92) || (y >= 126 && y < 204);
    return left >= 16 && left < 82 && rows;
}

/** Makes the picture of a console: solid steel with two openings of clear key green, as the archive has it. */
static inline void steel_edge_paint(uint8_t *rgba, ConsoleSide side) {
    for (int i = 0; i < STEEL_EDGE_WIDE * STEEL_EDGE_HIGH; i++) {
        const uint8_t steel[4] = {STEEL_EDGE_SHADE, STEEL_EDGE_SHADE, STEEL_EDGE_SHADE, 255}, green[4] = {49, 206, 41, 0};
        const bool open = steel_edge_open(side, i % STEEL_EDGE_WIDE, i / STEEL_EDGE_WIDE);
        memcpy(rgba + 4 * (size_t)i, open ? green : steel, 4);
    }
}

/** Makes both pictures and seals them as the assets do. */
static inline void steel_edge_load(SteelPictures *pictures) {
    for (int side = 0; side < CONSOLE_SIDES; side++) {
        steel_edge_paint(pictures->rgba[side], (ConsoleSide)side);
        ConsoleSteel_Seal(pictures->rgba[side], STEEL_EDGE_WIDE, STEEL_EDGE_HIGH, (ConsoleSide)side);
    }
}

/** Reads the alpha of a picture of a console at a place in texels, as a clamped linear filter does. */
static inline float steel_edge_sample(const uint8_t *rgba, float u, float v) {
    const float x = floorf(u - 0.5f), y = floorf(v - 0.5f), right = u - 0.5f - x, down = v - 0.5f - y;
    float alpha = 0.0f;
    for (int i = 0; i < 4; i++) {
        const int column = (int)fminf(fmaxf(x + (float)(i % 2), 0.0f), STEEL_EDGE_WIDE - 1);
        const int row = (int)fminf(fmaxf(y + (float)(i / 2), 0.0f), STEEL_EDGE_HIGH - 1);
        const float share = (i % 2 ? right : 1.0f - right) * (i / 2 ? down : 1.0f - down);
        alpha += share * (float)rgba[4 * (row * STEEL_EDGE_WIDE + column) + 3] / 255.0f;
    }
    return alpha;
}

/** Tells whether a key is the picture of a rack, which has no clear texel. */
static inline bool steel_edge_is_rack(const char *key) {
    static const char *const racks[] = {UI_ART_RACK_LEFT_UPPER, UI_ART_RACK_RIGHT_UPPER, UI_ART_RACK_LEFT_LOWER, UI_ART_RACK_RIGHT_LOWER};
    for (size_t i = 0; i < sizeof racks / sizeof racks[0]; i++) {
        if (strcmp(key, racks[i]) == 0) {
            return true;
        }
    }
    return false;
}

enum { STEEL_LAYERS = 256, STEEL_LAYER_RACK = -1 };

/** A picture of the steel on a solved page: where it lies, which console it shows or that it is a rack, and its part. */
typedef struct SteelLayer {
    MwuiRect at;
    MwuiCells part;
    int side;
} SteelLayer;

/** Finds the consoles and racks of a solved page, once for all of the pixels a check reads. */
static inline int steel_edge_layers(const MwuiBox *boxes, int count, SteelLayer layers[STEEL_LAYERS]) {
    int found = 0;
    for (int i = 0; i < count; i++) {
        const MwuiNode *node = boxes[i].node;
        if (node->kind != MWUI_IMAGE) {
            continue;
        }
        const MwuiCells part = node->part.w > 0.0f ? node->part : (MwuiCells){0, 0, STEEL_EDGE_WIDE, STEEL_EDGE_HIGH};
        if (steel_edge_is_rack(node->text_key)) {
            Test_Check(found < STEEL_LAYERS, "the pictures of the steel fit");
            layers[found++] = (SteelLayer){boxes[i].rect, part, STEEL_LAYER_RACK};
            continue;
        }
        for (int side = 0; side < CONSOLE_SIDES; side++) {
            if (strcmp(node->text_key, k_steel_edge_keys[side]) == 0) {
                Test_Check(found < STEEL_LAYERS, "the pictures of the steel fit");
                layers[found++] = (SteelLayer){boxes[i].rect, part, side};
            }
        }
    }
    return found;
}

/** Finds how much of a pixel the steel and the racks of a solved page cover, 0 to 1. */
static inline float steel_edge_cover(const SteelPictures *pictures, const SteelLayer *layers, int count, float px, float py) {
    float clear = 1.0f;
    for (int i = 0; i < count; i++) {
        const MwuiRect at = layers[i].at;
        if (!(px > at.x0 && px < at.x1 && py > at.y0 && py < at.y1)) {
            continue;
        }
        if (layers[i].side == STEEL_LAYER_RACK) {
            return 1.0f;
        }
        const MwuiCells part = layers[i].part;
        const float u = part.x + (px - at.x0) / (at.x1 - at.x0) * part.w, v = part.y + (py - at.y0) / (at.y1 - at.y0) * part.h;
        clear *= 1.0f - steel_edge_sample(pictures->rgba[layers[i].side], u, v);
    }
    return 1.0f - clear;
}

/**
 * Checks the pixels along all four edges of an opening: the two next to the edge and two half a cell further on each side of it.
 * @param pictures The pictures.
 * @param boxes The solved page.
 * @param count How many boxes it has.
 * @param hole The opening in target pixels.
 * @param cell The side of a cell in pixels.
 */
static inline void steel_edge_check(const SteelPictures *pictures, const MwuiBox *boxes, int count, MwuiRect hole, float cell) {
    const int wide = (int)(hole.x1 - hole.x0), high = (int)(hole.y1 - hole.y0), around = 2 * (wide + high);
    Test_Check(wide > 2 && high > 2, "the opening has a size");
    SteelLayer layers[STEEL_LAYERS];
    const int drawn = steel_edge_layers(boxes, count, layers);
    for (int step = 0; step < 2; step++) {
        const float off = 0.5f + (step == 0 ? 0.0f : floorf(0.5f * cell));
        for (int i = 0; i < around; i++) {
            /* along the top, the foot, the left edge and the right one */
            const bool level = i < 2 * wide;
            const int along = level ? i % wide : (i - 2 * wide) % high;
            const bool far = level ? i >= wide : i - 2 * wide >= high;
            const float at = (float)along + 0.5f, out = far ? off : -off;
            const float edge_x = far ? hole.x1 : hole.x0, edge_y = far ? hole.y1 : hole.y0;
            const float x = level ? hole.x0 + at : edge_x + out, y = level ? edge_y + out : hole.y0 + at;
            const float in_x = level ? x : edge_x - out, in_y = level ? edge_y - out : y;
            Test_Check(steel_edge_cover(pictures, layers, drawn, x, y) > 0.999f, "the steel is whole up to the edge of the bay");
            Test_Check(steel_edge_cover(pictures, layers, drawn, in_x, in_y) < 0.001f, "and none of it lies over the 3D");
        }
    }
}

#endif
