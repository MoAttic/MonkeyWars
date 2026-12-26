/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_ui_shade.c
 * @brief The fade curve of the veil against the measured mockup, and the pictures made from it.
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "../../../tests/test_check.h"
#include "motech/status.h"
#include "../ui_shade.h"

/** The luminance of the stone a veil blends toward, and what is left of a luminance under it. */
static float veiled(float lum, float u) {
    const float a = UI_ShadeVeilAlpha(u);
    return lum * (1.0f - a) + 16.6f * a;
}

/** The change of a luminance under the veil, in parts of 100. */
static float change(float lum, float u) {
    return 100.0f * (veiled(lum, u) - lum) / lum;
}

static void check_veil_curve(void) {
    Test_Check(UI_ShadeVeilAlpha(0.0f) == 0.0f && UI_ShadeVeilAlpha(-1.0f) == 0.0f, "the veil is clear at the grid");
    Test_Check(UI_ShadeVeilAlpha(2.0f) == UI_ShadeVeilAlpha(1.0f), "a way past the console is the console");
    for (int i = 1; i <= 100; i++)
        Test_Check(UI_ShadeVeilAlpha((float)i / 100.0f) >= UI_ShadeVeilAlpha((float)(i - 1) / 100.0f),
                   "the veil never lightens on the way out");
    /* The amber bars the mockup was measured on: the middle of the bay and beside each console. */
    Test_Check(fabsf(change(51.2f, 0.26f) + 33.0f) <= 2.0f, "mid bay drops 33 in 100");
    Test_Check(change(47.3f, 0.82f) <= -49.0f && change(47.3f, 0.82f) >= -56.0f, "beside the left console drops 52 to 55");
    Test_Check(change(50.8f, 0.82f) <= -51.0f && change(50.8f, 0.82f) >= -56.0f, "beside the right console drops 52 to 55");
    Test_Check(veiled(47.3f, 1.0f) >= 0.45f * 47.3f && veiled(50.8f, 1.0f) >= 0.44f * 50.8f,
               "an amber border keeps 45 in 100 at the console itself");
}

static void check_pictures(void) {
    uint8_t *rgba = nullptr;
    uint32_t w = 0, h = 0;
    Test_Check(UI_ShadeCompose("shade/none", &rgba, &w, &h) == MOTECH_ERR_NOT_FOUND && rgba == nullptr,
               "an unknown key makes nothing");

    Test_Check(UI_ShadeCompose(UI_SHADE_VEIL_LEFT, &rgba, &w, &h) == MOTECH_OK && h == 1, "a veil is one row");
    /* The middle of the texel beside the grid is a half texel out, so it carries a few steps of alpha. */
    Test_Check(rgba[3] > 200 && rgba[4 * (w - 1) + 3] <= 4, "the left veil is all but clear at the grid");
    free(rgba);
    Test_Check(UI_ShadeCompose(UI_SHADE_VEIL_RIGHT, &rgba, &w, &h) == MOTECH_OK, "the right veil is made");
    Test_Check(rgba[3] <= 4 && rgba[4 * (w - 1) + 3] > 200, "the right veil mirrors the left");
    free(rgba);

}

/**
 * Runs the checks of the shades.
 * @return 0 when every check passed.
 */
int main(void) {
    check_veil_curve();
    check_pictures();
    return 0;
}
