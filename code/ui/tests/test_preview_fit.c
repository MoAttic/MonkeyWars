/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_preview_fit.c
 * @brief A character portrait lands in its bay at every target size, whatever side of the menu camera its panel was on.
 */
#include <math.h>

#include "../../../tests/test_check.h"
#include "../../../tests/test_matrix.h"
#include "../preview_fit.h"

/** The cartridge's four player panels, in cells of its 284 by 222 grid. */
static const MwuiRect k_panels[4] = {{18, 15, 52, 94}, {232, 15, 267, 94}, {18, 128, 52, 206}, {232, 128, 267, 206}};

/**
 * Where a clip point of the fitted camera lands on the target.
 * @param projection the fitted projection
 * @param point the point in the camera's clip space, before the fit
 * @param size the target width or height
 * @param axis 0 for x, 1 for y
 * @return the target pixel
 */
static float land(const float projection[16], const float point[4], float size, int axis)
{
    float clip = 0.0f, w = 0.0f;
    for (int c = 0; c < 4; ++c) {
        clip += projection[c * 4 + axis] * point[c];
        w += projection[c * 4 + 3] * point[c];
    }
    const float ndc = clip / w;
    return axis == 0 ? (ndc + 1.0f) * 0.5f * size : (1.0f - ndc) * 0.5f * size;
}

/**
 * Checks that the centre and the edges of a panel land on the bay, with one uniform scale, at one target size.
 * @param w the target width
 * @param h the target height
 */
static void check_size(float w, float h)
{
    static const float identity[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    for (int p = 0; p < 4; ++p) {
        const MwuiRect panel = k_panels[p];
        const MwuiRect bay = {w * 0.1f, h * 0.2f, w * 0.1f + h * 0.3f, h * 0.55f};
        PreviewFit fit;
        float m[16];
        Test_Check(preview_fit(w, h, panel, bay, &fit), "a bay with pixels fits");
        preview_fit_project(&fit, identity, m);
        /* a point of the cartridge picture as clip coordinates of its camera, at a depth that needs the divide */
        const float x0 = (panel.x0 / 284.0f * 2.0f - 1.0f) * 3.0f, x1 = (panel.x1 / 284.0f * 2.0f - 1.0f) * 3.0f;
        const float y0 = (1.0f - panel.y0 / 222.0f * 2.0f) * 3.0f, y1 = (1.0f - panel.y1 / 222.0f * 2.0f) * 3.0f;
        const float top_left[4] = {x0, y0, 1.0f, 3.0f}, bottom_right[4] = {x1, y1, 1.0f, 3.0f};
        const float left = land(m, top_left, w, 0), right = land(m, bottom_right, w, 0);
        const float top = land(m, top_left, h, 1), bottom = land(m, bottom_right, h, 1);
        const float slack = 1e-3f * fmaxf(w, h);
        Test_Check(fabsf((left + right) - (bay.x0 + bay.x1)) < slack && fabsf((top + bottom) - (bay.y0 + bay.y1)) < slack,
                   "the panel's centre is the bay's centre");
        Test_Check(left >= bay.x0 - slack && right <= bay.x1 + slack && top >= bay.y0 - slack && bottom <= bay.y1 + slack,
                   "the whole panel is inside the bay");
        Test_Check(fabsf((bottom - top) - (bay.y1 - bay.y0)) < slack || fabsf((right - left) - (bay.x1 - bay.x0)) < slack,
                   "the panel fills the bay along one axis");
        const float cell_w = (right - left) / (panel.x1 - panel.x0), cell_h = (bottom - top) / (panel.y1 - panel.y0);
        Test_Check(fabsf(cell_w / cell_h - (4.0f / 3.0f) * 222.0f / 284.0f) < 1e-2f,
                   "the picture keeps the 4:3 shape the camera draws");
    }
}

/** Checks that only clip x and y change and that a size with no area is refused. */
static void check_edges(void)
{
    const MwuiRect panel = k_panels[0], bay = {10, 10, 110, 210};
    PreviewFit fit = {7, 7, 7, 7};
    Test_Check(!preview_fit(0.0f, 480.0f, panel, bay, &fit) && !preview_fit(640.0f, 480.0f, panel, (MwuiRect){5, 5, 5, 9}, &fit) &&
                   !preview_fit(640.0f, 480.0f, (MwuiRect){5, 5, 9, 5}, bay, &fit) && !preview_fit(640.0f, 480.0f, panel, bay, NULL),
               "a target, a bay or a panel with no area is refused");
    static const float sides[] = {NAN, -INFINITY, -640.0f, 0.0f};
    for (size_t i = 0; i < sizeof sides / sizeof sides[0]; ++i) {
        const MwuiRect broken = {0, 0, sides[i], 100};
        Test_Check(!preview_fit(sides[i], 480.0f, panel, bay, &fit) && !preview_fit(640.0f, sides[i], panel, bay, &fit) &&
                       !preview_fit(640.0f, 480.0f, broken, bay, &fit) && !preview_fit(640.0f, 480.0f, panel, broken, &fit),
                   "a negative or nonfinite side is refused");
    }
    Test_Check(fit.scale_x == 7.0f && fit.offset_y == 7.0f, "a refusal writes nothing");
    float in[16], out[16];
    for (int i = 0; i < 16; ++i)
        in[i] = (float)(i + 1);
    Test_Check(preview_fit(640.0f, 480.0f, panel, bay, &fit), "the bay fits");
    preview_fit_project(&fit, in, out);
    for (int c = 0; c < 4; ++c)
        Test_Check(out[c * 4 + 2] == in[c * 4 + 2] && out[c * 4 + 3] == in[c * 4 + 3], "depth and w stand as they were");
}

/** Checks that a pull back shrinks the picture about its anchor, that 1 changes nothing and what it refuses. */
static void check_pull_back(void)
{
    const MwuiRect panel = k_panels[0], bay = {100, 50, 265, 434};
    const float w = 1920.0f, h = 1080.0f;
    PreviewFit fitted, pulled;
    Test_Check(preview_fit(w, h, panel, bay, &fitted), "the bay fits");
    pulled = fitted;
    Test_Check(preview_fit_pull_back(&pulled, w, h, bay, 1.0f, 0.4f) && fabsf(pulled.scale_x - fitted.scale_x) < 1e-6f &&
                   fabsf(pulled.offset_x - fitted.offset_x) < 1e-6f && fabsf(pulled.offset_y - fitted.offset_y) < 1e-6f,
               "a scale of 1 leaves the fit");
    pulled = fitted;
    Test_Check(preview_fit_pull_back(&pulled, w, h, bay, 0.5f, 0.25f), "a bay with pixels pulls back");
    const float still_x = (bay.x0 + bay.x1) / w - 1.0f, still_y = 1.0f - 2.0f * (bay.y0 + 0.25f * (bay.y1 - bay.y0)) / h;
    /* the clip point the fit put on the anchor stays on it, and a step from it is half as long */
    const float x = (still_x - fitted.offset_x) / fitted.scale_x, y = (still_y - fitted.offset_y) / fitted.scale_y;
    Test_Check(fabsf(pulled.scale_x * x + pulled.offset_x - still_x) < 1e-5f &&
                   fabsf(pulled.scale_y * y + pulled.offset_y - still_y) < 1e-5f,
               "the anchor stays where it is");
    Test_Check(pulled.scale_x == fitted.scale_x * 0.5f && pulled.scale_y == fitted.scale_y * 0.5f, "both axes shrink alike");

    PreviewFit kept = fitted;
    Test_Check(!preview_fit_pull_back(&kept, w, h, bay, 0.0f, 0.0f) && !preview_fit_pull_back(&kept, w, h, bay, 1.1f, 0.0f) &&
                   !preview_fit_pull_back(&kept, w, h, bay, 0.5f, -0.1f) && !preview_fit_pull_back(&kept, w, h, bay, 0.5f, 1.6f) &&
                   !preview_fit_pull_back(&kept, 0.0f, h, bay, 0.5f, 0.0f) &&
                   !preview_fit_pull_back(&kept, w, h, (MwuiRect){5, 5, 5, 9}, 0.5f, 0.0f) &&
                   !preview_fit_pull_back(NULL, w, h, bay, 0.5f, 0.0f),
               "a factor out of range or a size with no area is refused");
    Test_Check(kept.scale_x == fitted.scale_x && kept.offset_y == fitted.offset_y, "a refused pull back writes nothing");
}

/**
 * Runs the fit checks over the size matrix.
 * @return 0 when every check passed
 */
int main(void)
{
    for (size_t s = 0; s < TEST_MATRIX_SIZE_COUNT; ++s)
        check_size((float)test_matrix_sizes[s].width, (float)test_matrix_sizes[s].height);
    check_edges();
    check_pull_back();
    return 0;
}
