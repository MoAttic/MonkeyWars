/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_bay_fit.c
 * @brief A panel of the cartridge lands in its bay at every target size, whatever side of the menu camera the panel was on and
 * however wide the bay is.
 */
#include <math.h>

#include "../../../tests/test_check.h"
#include "../../../tests/test_matrix.h"
#include "../bay_fit.h"
#include "motech/status.h"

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
 * @param width the target width
 * @param height the target height
 * @param share the width of the bay as a share of the target height
 */
static void check_size(uint32_t width, uint32_t height, float share)
{
    static const float identity[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    const float w = (float)width, h = (float)height;
    for (int p = 0; p < 4; ++p) {
        const MwuiRect panel = k_panels[p];
        const MwuiRect bay = {w * 0.1f, h * 0.2f, w * 0.1f + h * share, h * 0.55f};
        const MoTechSubViewportCamera camera = bay_camera(panel);
        MoTechSubViewportFit fit;
        float m[16];
        Test_Check(motech_viewport_embed_fit((MoTechViewportSize){width, height}, bay_of_box(bay), &camera, &fit) == MOTECH_OK &&
                       motech_viewport_embed_project(&fit, identity, m) == MOTECH_OK,
                   "a bay with pixels fits");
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

/**
 * Checks that a bay shows the part of the picture it is given, also a part that reaches past the picture, as the part of a wide
 * bay at the edge of the screen or of a short and wide bust does.
 */
static void check_show(void)
{
    static const float identity[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    const MoTechViewportSize target = {1920, 1080};
    static const MoTechViewportRect bays[] = {{138, 85, 165, 372}, {138, 85, 330, 372}, {138, 85, 744, 372}};
    static const PortraitFrame frames[] = {{0.164f, 0.25f, 0.3f}, {0.164f, 0.1f, 0.4f}, {1.2f, 0.9f, 0.5f}, {0.164f, -0.05f, 0.9f}, {-0.3f, 0.5f, 0.2f}};
    for (size_t b = 0; b < sizeof bays / sizeof bays[0]; ++b) {
        for (size_t f = 0; f < sizeof frames / sizeof frames[0]; ++f) {
            const MoTechViewportRect bay = bays[b];
            const PortraitFrame part = frames[f];
            MoTechSubViewportFit fit;
            float m[16];
            Test_Check(bay_show(target, bay, &part, &fit) == MOTECH_OK && motech_viewport_embed_project(&fit, identity, m) == MOTECH_OK,
                       "a bay shows any part, also one with its middle outside the picture");
            const float width = part.height * bay.w / bay.h;
            const float corner[4] = {(part.x - 0.5f * width) / BAY_PICTURE * 2.0f - 1.0f, 1.0f - 2.0f * (part.y - 0.5f * part.height), 0, 1};
            const float middle[4] = {part.x / BAY_PICTURE * 2.0f - 1.0f, 1.0f - 2.0f * part.y, 0, 1};
            Test_Check(fabsf(land(m, corner, 1920, 0) - bay.x) < 0.1f && fabsf(land(m, corner, 1080, 1) - bay.y) < 0.1f,
                       "its corner is the corner of the bay");
            Test_Check(fabsf(land(m, middle, 1920, 0) - bay.x - 0.5f * bay.w) < 0.1f && fabsf(land(m, middle, 1080, 1) - bay.y - 0.5f * bay.h) < 0.1f,
                       "and its middle the middle of the bay");
        }
    }
    MoTechSubViewportFit kept = {7, 7, 7, 7};
    Test_Check(bay_show(target, bays[0], &(PortraitFrame){NAN, 0.5f, 0.2f}, &kept) == MOTECH_ERR_INVALID &&
                   bay_show(target, bays[0], &(PortraitFrame){0.2f, 0.5f, 0.0f}, &kept) == MOTECH_ERR_INVALID &&
                   bay_show(target, (MoTechViewportRect){0, 0, 10, 0}, &frames[0], &kept) == MOTECH_ERR_INVALID &&
                   bay_show(target, bays[0], nullptr, &kept) == MOTECH_ERR_INVALID && kept.scale_x == 7.0f,
               "a part at no place or with no size is refused and writes nothing");
}

/**
 * Runs the checks over the size matrix, for a bay as wide as the cartridge's and for one twice as wide.
 * @return 0 when every check passed
 */
int main(void)
{
    for (size_t i = 0; i < TEST_MATRIX_SIZE_COUNT; ++i) {
        check_size((uint32_t)test_matrix_sizes[i].width, (uint32_t)test_matrix_sizes[i].height, 0.15f);
        check_size((uint32_t)test_matrix_sizes[i].width, (uint32_t)test_matrix_sizes[i].height, 0.30f);
    }
    check_show();
    return 0;
}
