/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_preview_bay.c
 * @brief The bay of every seat shows its part of the picture at every target size, narrow or wide, for a pack character, for a
 * page and for any other part.
 */
#include <math.h>

#include "../../../tests/test_check.h"
#include "../../../tests/test_matrix.h"
#include "../bay_extra.h"
#include "../preview_bay.h"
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

static const float k_identity[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};

/**
 * Finds where a point of the picture lands on the target.
 * @param bay the bay
 * @param x its place across, in picture heights
 * @param y its place down
 * @param at receives the target pixel
 */
static void land_of(const PreviewBay *bay, float x, float y, float at[2])
{
    float m[16];
    /* as clip coordinates of the camera, at a depth that needs the divide */
    const float point[4] = {(x / PREVIEW_PICTURE * 2.0f - 1.0f) * 3.0f, (1.0f - 2.0f * y) * 3.0f, 1.0f, 3.0f};
    Test_Check(motech_viewport_embed_project(&bay->fit, k_identity, m) == MOTECH_OK, "the fit folds into the projection");
    at[0] = land(m, point, (float)bay->target.width, 0);
    at[1] = land(m, point, (float)bay->target.height, 1);
}

/**
 * Checks the bays of a pack character at one target size: a narrow one shows its whole panel, and a wide one the part around the
 * head, as much closer as a fighter of the cartridge stands there.
 * @param width the target width
 * @param height the target height
 * @param share the width of the bay as a share of the target height
 */
static void check_size(uint32_t width, uint32_t height, float share)
{
    const float w = (float)width, h = (float)height, slack = 1e-3f * fmaxf(w, h);
    for (int p = 0; p < 4; ++p) {
        const MwuiRect box = {w * 0.1f, h * 0.2f, w * 0.1f + h * share, h * 0.55f};
        PreviewBay bay;
        Test_Check(PreviewBay_Open((MoTechViewportSize){width, height}, box, k_panels[p], &bay) == MOTECH_OK &&
                       PreviewBay_Show(&bay, &(PreviewSubject){.aside = 0.0f}) == MOTECH_OK,
                   "a bay with pixels shows a pack character");
        const float closer = PreviewBay_Closer(&bay), half = 0.5f * (bay.panel.x1 - bay.panel.x0) / closer;
        const float middle = 0.5f * (bay.panel.x0 + bay.panel.x1), floor = bay.panel.y0 + (bay.panel.y1 - bay.panel.y0) / closer;
        Test_Check(share < 0.2f ? closer == 1.0f : closer > 1.3f && closer < 1.42f, "a wide bay is closer by up to the root of two");
        float high[2], low[2];
        land_of(&bay, middle - half, bay.panel.y0, high);
        land_of(&bay, middle + half, floor, low);
        Test_Check(fabsf((high[0] + low[0]) - (box.x0 + box.x1)) < slack && fabsf((high[1] + low[1]) - (box.y0 + box.y1)) < slack,
                   "the middle of the part is the middle of the bay");
        Test_Check(high[0] >= box.x0 - slack && low[0] <= box.x1 + slack && high[1] >= box.y0 - slack && low[1] <= box.y1 + slack,
                   "the whole part is inside the bay");
        Test_Check(fabsf((low[1] - high[1]) - (box.y1 - box.y0)) < slack || fabsf((low[0] - high[0]) - (box.x1 - box.x0)) < slack,
                   "and fills it along one axis");
        Test_Check(fabsf((low[0] - high[0]) / (2.0f * half) - (low[1] - high[1]) / (floor - bay.panel.y0)) < 1e-2f * h,
                   "the picture keeps the shape the camera draws");
    }
}

/** A page shows the whole picture edge for edge, also in a box a pixel off its shape. */
static void check_page(void)
{
    static const MwuiRect boxes[] = {{240, 0, 1680, 1080}, {0, 0, 641, 480}, {-20, 30, 300, 270}};
    for (size_t i = 0; i < sizeof boxes / sizeof boxes[0]; ++i) {
        PreviewBay bay;
        float high[2], low[2];
        Test_Check(PreviewBay_OpenPage((MoTechViewportSize){1920, 1080}, boxes[i], &bay) == MOTECH_OK, "a page opens");
        land_of(&bay, 0.0f, 0.0f, high);
        land_of(&bay, PREVIEW_PICTURE, 1.0f, low);
        Test_Check(fabsf(high[0] - boxes[i].x0) < 0.1f && fabsf(high[1] - boxes[i].y0) < 0.1f && fabsf(low[0] - boxes[i].x1) < 0.1f &&
                       fabsf(low[1] - boxes[i].y1) < 0.1f,
                   "its edges are those of the picture");
    }
}

/** A pack character of any size stands alike in its panel, narrow or wide, and its pack moves and zooms it. */
static void check_stand(void)
{
    static const float shares[] = {0.15f, 0.30f};
    for (size_t i = 0; i < 8; ++i) {
        const MwuiRect box = {100.0f, 100.0f, 100.0f + 1080.0f * shares[i / 4], 478.0f};
        PreviewBay bay;
        PreviewStand small, large, moved, near_by;
        Test_Check(PreviewBay_Open((MoTechViewportSize){1920, 1080}, box, k_panels[i % 4], &bay) == MOTECH_OK &&
                       PreviewBay_Show(&bay, &(PreviewSubject){.aside = 0.0f}) == MOTECH_OK,
                   "the bay opens");
        const PreviewFrame still = bay.frame;
        Test_Check(PreviewBay_Stand(&bay, &(PreviewFigure){.head = 1.6f, .crown = 0.2f, .zoom = 1.0f}, &small) == MOTECH_OK &&
                       PreviewBay_Stand(&bay, &(PreviewFigure){.head = 3.2f, .crown = 0.4f, .zoom = 1.0f}, &large) == MOTECH_OK &&
                       PreviewBay_Stand(&bay, &(PreviewFigure){1.6f, 0.2f, 1.0f, 0.25f, 0.125f}, &moved) == MOTECH_OK &&
                       PreviewBay_Stand(&bay, &(PreviewFigure){.head = 1.6f, .crown = 0.2f, .zoom = 1.5f}, &near_by) == MOTECH_OK,
                   "a character stands");
        const float across = bay.panel.x1 - bay.panel.x0, down = bay.panel.y1 - bay.panel.y0;
        Test_Check(fabsf(small.y - large.y) < 1e-5f && fabsf(small.metre - 2.0f * large.metre) < 1e-5f, "a giant shows as a man does");
        Test_Check(fabsf(small.x - 0.5f * (bay.panel.x0 + bay.panel.x1)) < 1e-5f && fabsf(moved.x - small.x - 0.25f * across) < 1e-5f &&
                       fabsf(small.y - moved.y - 0.125f * down) < 1e-5f,
                   "its pack moves it in shares of the panel");
        Test_Check(PreviewBay_Show(&bay, &(PreviewSubject){.aside = 0.25f, .up = 0.125f}) == MOTECH_OK, "the bay shows the moved one");
        const float closer = PreviewBay_Closer(&bay);
        Test_Check(fabsf((moved.x - bay.frame.x) - (small.x - still.x) - 0.25f * across / closer) < 1e-5f &&
                       fabsf((small.y - still.y) - (moved.y - bay.frame.y) - 0.125f * down / closer) < 1e-5f,
                   "and the move is as long in a wide bay as in a narrow one");
        const float top = small.y - 0.2f * small.metre;
        Test_Check(fabsf(top - bay.panel.y0 - 0.05f * down) < 1e-5f && fabsf(near_by.y - 0.2f * near_by.metre - top) < 1e-5f,
                   "a zoom keeps the room over it");
    }
    PreviewBay bay;
    PreviewStand kept = {7.0f, 7.0f, 7.0f};
    Test_Check(PreviewBay_Open((MoTechViewportSize){1920, 1080}, (MwuiRect){0, 0, 100, 200}, k_panels[0], &bay) == MOTECH_OK, "the bay opens");
    Test_Check(PreviewBay_Stand(&bay, &(PreviewFigure){.head = 0.0f, .zoom = 1.0f}, &kept) == MOTECH_ERR_INVALID &&
                   PreviewBay_Stand(&bay, &(PreviewFigure){.head = 1.6f}, &kept) == MOTECH_ERR_INVALID && kept.metre == 7.0f,
               "one with no height or no zoom is refused");
}

/**
 * Checks that a bay shows the part of the picture it is given, also a part that reaches past the picture, as the part of a wide
 * bay at the edge of the screen or of a short and wide bust does.
 */
static void check_show(void)
{
    const MoTechViewportSize target = {1920, 1080};
    static const MwuiRect boxes[] = {{138, 85, 303, 457}, {138, 85, 468, 457}, {138, 85, 882, 457}};
    static const PreviewFrame frames[] = {{0.164f, 0.25f, 0.3f}, {0.164f, 0.1f, 0.4f}, {1.2f, 0.9f, 0.5f}, {0.164f, -0.05f, 0.9f}, {-0.3f, 0.5f, 0.2f}};
    PreviewBay bay;
    for (size_t b = 0; b < sizeof boxes / sizeof boxes[0]; ++b) {
        for (size_t f = 0; f < sizeof frames / sizeof frames[0]; ++f) {
            const MwuiRect box = boxes[b];
            const PreviewFrame part = frames[f];
            Test_Check(PreviewBay_Open(target, box, k_panels[0], &bay) == MOTECH_OK && PreviewBay_ShowFrame(&bay, part) == MOTECH_OK,
                       "a bay shows any part, also one with its middle outside the picture");
            const float width = part.height * bay.box.w / bay.box.h;
            float corner[2], middle[2];
            land_of(&bay, part.x - 0.5f * width, part.y - 0.5f * part.height, corner);
            land_of(&bay, part.x, part.y, middle);
            Test_Check(fabsf(corner[0] - box.x0) < 0.1f && fabsf(corner[1] - box.y0) < 0.1f, "its corner is the corner of the bay");
            Test_Check(fabsf(middle[0] - 0.5f * (box.x0 + box.x1)) < 0.1f && fabsf(middle[1] - 0.5f * (box.y0 + box.y1)) < 0.1f,
                       "and its middle the middle of the bay");
        }
    }
    bay.fit.scale_x = 7.0f;
    bay.frame.height = 7.0f;
    Test_Check(PreviewBay_ShowFrame(&bay, (PreviewFrame){NAN, 0.5f, 0.2f}) == MOTECH_ERR_INVALID &&
                   PreviewBay_ShowFrame(&bay, (PreviewFrame){0.2f, 0.5f, 0.0f}) == MOTECH_ERR_INVALID &&
                   PreviewBay_ShowFrame(nullptr, frames[0]) == MOTECH_ERR_INVALID && PreviewBay_Show(&bay, nullptr) == MOTECH_ERR_INVALID &&
                   bay.fit.scale_x == 7.0f && bay.frame.height == 7.0f,
               "a part at no place or with no size is refused and writes nothing");
    Test_Check(PreviewBay_Open(target, (MwuiRect){0, 0, 10, 0}, k_panels[0], &bay) == MOTECH_ERR_INVALID &&
                   PreviewBay_Open(target, boxes[0], (MwuiRect){0, 0, 0, 10}, &bay) == MOTECH_ERR_INVALID &&
                   PreviewBay_Open((MoTechViewportSize){0, 1080}, boxes[0], k_panels[0], &bay) == MOTECH_ERR_INVALID &&
                   PreviewBay_OpenPage(target, (MwuiRect){0, 0, NAN, 10}, &bay) == MOTECH_ERR_INVALID && bay.fit.scale_x == 7.0f,
               "and so is a bay with no size");
}

/** The cells a bay beside a rack gains in windows of every shape, with one console and with two. */
static void check_extra(void)
{
    static const struct {
        float w, h;
        int one, two;
    } shapes[] = {
        {1080, 1920, 0, 0},   {1000, 1000, 0, 0},   {1280, 1024, 0, 0},   {640, 480, 0, 0},     {1024, 768, 0, 0},
        {1440, 1080, 0, 0},   {1600, 1200, 0, 0},   {1420, 1000, 19, 9},  {1620, 1080, 34, 18}, {1920, 1200, 34, 29},
        {2560, 1600, 34, 29}, {1920, 1080, 34, 34}, {3840, 2160, 34, 34}, {2520, 1080, 34, 34}, {3440, 1440, 34, 34},
        {20000, 10984, 34, 34},
    };
    static const MwuiWiden any = {0}, console = {.most = MWUI_PAGE_ROWS * 16.0f / 9.0f}, slim = {.most = 300.0f};
    for (size_t i = 0; i < sizeof shapes / sizeof shapes[0]; ++i) {
        const float w = shapes[i].w, h = shapes[i].h;
        Test_Check(bay_extra_columns(w, h, &any, 1, BAY_EXTRA_MOST) == shapes[i].one &&
                       bay_extra_columns(w, h, &console, 1, BAY_EXTRA_MOST) == shapes[i].one,
                   "one console takes every whole column past 4:3");
        Test_Check(bay_extra_columns(w, h, &any, 2, BAY_EXTRA_MOST) == shapes[i].two, "two consoles share them");
    }
    int before = 0;
    for (int w = 300; w < 3000; ++w) {
        const int now = bay_extra_columns((float)w, 1000.0f, &any, 2, BAY_EXTRA_MOST);
        Test_Check(now >= before && now - before <= 1, "a bay widens by one column at a time as the window does");
        before = now;
    }
    Test_Check(before == BAY_EXTRA_MOST, "up to its most");
    Test_Check(bay_extra_columns(1920, 1080, &slim, 1, BAY_EXTRA_MOST) == 4, "a page that stops widening gives what it has");
    Test_Check(bay_extra_columns(1920, 1080, &any, 0, BAY_EXTRA_MOST) == 0 && bay_extra_columns(1920, 1080, &any, 1, 0) == 0 &&
                   bay_extra_columns(0, 1080, &any, 1, BAY_EXTRA_MOST) == 0 && bay_extra_columns(1920, 0, &any, 1, BAY_EXTRA_MOST) == 0 &&
                   bay_extra_columns(NAN, 1080, &any, 1, BAY_EXTRA_MOST) == 0,
               "a page with no console and a window with no size give nothing");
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
    check_extra();
    check_show();
    check_page();
    check_stand();
    return 0;
}
