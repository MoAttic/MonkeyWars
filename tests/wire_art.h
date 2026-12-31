/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file wire_art.h
 * @brief The sizes of the sloped wires of the archive, and the rule the renderer draws a part of a picture by.
 */
#ifndef TESTS_WIRE_ART_H
#define TESTS_WIRE_ART_H

#include <stddef.h>
#include <string.h>

#include "ui/mwui_menu.h"

/** Tells whether a node is a sloped wire of the archive. Receives the size of its picture. */
static inline bool WireArt_Size(const MwuiNode *node, float *w, float *h) {
    static const struct {
        const char *key;
        float w, h;
    } slopes[] = {{"0017", 35, 72}, {"0018", 35, 58}, {"0039", 35, 42}, {"0040", 35, 32}, {"0050", 34, 30},
                  {"0064", 34, 17}, {"0065", 35, 17}, {"0066", 35, 15}, {"0076", 35, 14}};
    for (size_t i = 0; node->kind == MWUI_IMAGE && i < sizeof slopes / sizeof slopes[0]; i++) {
        if (strcmp(node->text_key, slopes[i].key) == 0) {
            *w = slopes[i].w;
            *h = slopes[i].h;
            return true;
        }
    }
    return false;
}

/** Tells whether the renderer draws the part of a node: it refuses one that leaves its picture by the last bit of a float, and the words
 * of the page with it. A node that is no slope is drawn. */
static inline bool WireArt_Draws(const MwuiNode *node) {
    float w = 0.0f, h = 0.0f;
    if (!WireArt_Size(node, &w, &h)) {
        return true;
    }
    const MwuiCells part = node->part;
    const bool starts = part.x >= 0.0f && part.y >= 0.0f, ends = part.x + part.w <= w && part.y + part.h <= h;
    return starts && ends && part.w > 0.0f && part.h > 0.0f;
}

#endif
