/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_arrow_centering.c
 * @brief Every < > arrow of an option row stands in the middle of the height of its row, on a
 * standard row and on a tall one, in windows of several sizes: a graphic row, a tab selector and
 * the bar of the glass panel.
 */
#include <math.h>
#include <string.h>

#include "../../../tests/test_check.h"
#include "../glass_shade.h"
#include "../menu_transition.h"
#include "../mwui_theme.h"
#include "../screens/glass_panel.h"
#include "../screens/graphic_row.h"

/** The windows every row is solved in. */
static const struct {
    float w, h;
} k_windows[] = {{640.0f, 480.0f},   {1280.0f, 720.0f},  {1920.0f, 1080.0f},
                 {2560.0f, 1440.0f}, {3440.0f, 1440.0f}, {3840.0f, 2160.0f}};
enum { WINDOWS = sizeof k_windows / sizeof k_windows[0] };

/** A standard option row and a tall one, as the rows of the humans and the bots are, in cells. */
static const float k_heights[] = {12.0f, 44.0f, 91.0f};
enum { HEIGHTS = sizeof k_heights / sizeof k_heights[0] };

enum { ROW = 7, MOST_BOXES = 8 };

static float middle_of(MwuiRect rect) {
    return 0.5f * (rect.y0 + rect.y1);
}

/** The arrows of a graphic row, whose graphic is not in the middle of it. The layout puts every edge on a whole pixel, so a
 * middle is right to one pixel. */
static void check_graphic_row(float high, float window_w, float window_h) {
    static const MwuiStep step = {0};
    static MwuiNode nodes[GRAPHIC_ROW_NODES];
    static MwuiNode root;
    const GraphicRow row = {.id = ROW,
                            .step = &step,
                            .box = {40.0f, 30.0f, 200.0f, high},
                            .graphic = {90.0f, 30.0f, 100.0f, 0.5f * high},
                            .left = 44.0f,
                            .right = 230.0f,
                            .arrow_w = 4.0f,
                            .arrow_h = 10.0f};
    GraphicRow_Build(&row, nodes);
    root = (MwuiNode){.kind = MWUI_PAGE, .children = nodes, .child_count = GRAPHIC_ROW_NODES};
    MwuiBox boxes[MOST_BOXES];
    const float scale = window_h / 240.0f;
    const int n = mwui_layout(&root, mwui_theme_shared(),
                              (MwuiRect){0.0f, 0.0f, window_w, window_h}, scale, boxes, MOST_BOXES);
    Test_Check(n == 1 + GRAPHIC_ROW_NODES, "the row solves");
    const MwuiRect whole = boxes[1].rect;
    for (int right = 0; right < 2; right++) {
        MwuiRect arrow;
        Test_Check(mwui_arrow_box(boxes, n, mwui_theme_shared(), scale, ROW, right != 0, &arrow),
                   "the row shows both arrows");
        Test_Check(fabsf(middle_of(arrow) - middle_of(whole)) <= 1.0f,
                   "an arrow of a graphic row stands in the middle of its height");
    }
}

/** The arrows of a tab selector, as the scene draws them at the height of a line and presses them
 * at the height of the row. */
static void check_tab_row(float high, float window_h) {
    const float scale = window_h / 240.0f;
    const MwuiRect row = {10.0f, 50.0f, 900.0f, 50.0f + high * scale};
    const float lines[] = {8.0f * scale, row.y1 - row.y0};
    for (int i = 0; i < 2; i++) {
        for (int right = 0; right < 2; right++) {
            const MwuiRect arrow =
                mwui_tab_arrow(mwui_theme_shared(), scale, row, lines[i], right != 0);
            Test_Check(fabsf(middle_of(arrow) - middle_of(row)) < 0.01f,
                       "an arrow of a tab selector stands in the middle of its row");
        }
    }
}

static bool is_arrow(const MwuiNode *node) {
    static const char *const keys[] = {GLASS_SHADE_ARROW_LEFT, GLASS_SHADE_ARROW_RIGHT,
                                       GLASS_SHADE_ARROW_LIT_LEFT, GLASS_SHADE_ARROW_LIT_RIGHT};
    bool found = false;
    for (size_t i = 0; node->kind == MWUI_IMAGE && i < sizeof keys / sizeof keys[0]; i++) {
        found = found || strcmp(node->text_key, keys[i]) == 0;
    }
    return found;
}

/** The four arrows of a panel of character select, both as they rest and as they light, stand in
 * the middle of its bar. */
static void check_glass_panel(bool large) {
    static const BayView bay = {.cells = {232.0f, 128.0f, 70.0f, 79.0f}, .hold = MWUI_HOLD_RIGHT};
    static const GlassPanelRow row = {.heading = "head.level", .value = "=HARD"};
    static GlassPanelPage nodes;
    GlassPanel panel = {0};
    GlassPanel_Show(&panel, 1, large);
    for (int i = 0; i < 60; i++) {
        (void)GlassPanel_Step(&panel, 1.0 / 60.0);
    }
    const GlassPanelPlace place = {
        .bay = &bay, .window = &bay, .row = ROW, .take = ROW + 1, .hand = true};
    const MwuiNode page = GlassPanel_Build(&panel, &place, &row, &row, &nodes);
    float bar = 0.0f;
    int arrows = 0;
    for (int i = 0; i < page.child_count; i++) {
        for (int k = 0; k < page.children[i].child_count; k++) {
            const MwuiNode *node = &page.children[i].children[k];
            if (node->kind == MWUI_IMAGE && strcmp(node->text_key, GLASS_SHADE_BAR) == 0) {
                bar = node->cells.y + 0.5f * node->cells.h;
            }
            if (is_arrow(node)) {
                Test_Check(bar > 0.0f && fabsf(node->cells.y + 0.5f * node->cells.h - bar) < 1e-3f,
                           "an arrow of the panel stands in the middle of its bar");
                arrows++;
            }
        }
    }
    Test_Check(arrows == 4, "the panel has two arrows and their lights");
}

int main(void) {
    for (int h = 0; h < HEIGHTS; h++) {
        for (int w = 0; w < WINDOWS; w++) {
            check_graphic_row(k_heights[h], k_windows[w].w, k_windows[w].h);
            check_tab_row(k_heights[h], k_windows[w].h);
        }
    }
    check_glass_panel(false);
    check_glass_panel(true);
    return 0;
}
