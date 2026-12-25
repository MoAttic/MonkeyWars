/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The seven ways a match splits the screen and the two frames each one is tested on, with the extreme frames and
 * frame rates a layout test may add. The rectangles come from the
 * division the camera uses, com_split.c and com_viewport.c, with the insets the game ships, so a layout test reads the same
 * panels the game draws in.
 */
#ifndef SPLIT_COMBOS_H
#define SPLIT_COMBOS_H

#include <stddef.h>

#include "qcommon/com_split.h"
#include "qcommon/com_viewport.h"
#include "test_check.h"

enum { SPLIT_COMBO_MAX_VIEWS = 4 };

/** One way to split the screen. */
typedef struct SplitCombo {
    const char *name;
    int views;
    int layout;    /* g_twoPlayerLayout */
    int placement; /* g_threePlayerLayout, where the third view stands in the lower half */
} SplitCombo;

static const SplitCombo split_combos[] = {
    {"1P", 1, COM_SPLIT_LAYOUT_COLUMNS, COM_SPLIT_PLACE_LEFT},
    {"2P side by side", 2, COM_SPLIT_LAYOUT_COLUMNS, COM_SPLIT_PLACE_LEFT},
    {"2P stacked", 2, COM_SPLIT_LAYOUT_ROWS, COM_SPLIT_PLACE_LEFT},
    {"3P left", 3, COM_SPLIT_LAYOUT_COLUMNS, COM_SPLIT_PLACE_LEFT},
    {"3P center", 3, COM_SPLIT_LAYOUT_COLUMNS, COM_SPLIT_PLACE_CENTER},
    {"3P right", 3, COM_SPLIT_LAYOUT_COLUMNS, COM_SPLIT_PLACE_RIGHT},
    {"4P quad", 4, COM_SPLIT_LAYOUT_COLUMNS, COM_SPLIT_PLACE_LEFT},
};

/** One frame in target pixels. */
typedef struct SplitFrame {
    const char *name;
    float width, height;
} SplitFrame;

static const SplitFrame split_frames[] = {{"16:9", 1920.0f, 1080.0f}, {"4:3", 1440.0f, 1080.0f}};

/** Frames of extreme and uneven sizes, and the frame rates a layout must hold still at. */
static const SplitFrame split_dynamic_frames[] = {
    {"20000x10984", 20000.0f, 10984.0f}, {"1337x777", 1337.0f, 777.0f}, {"419x1999", 419.0f, 1999.0f}};
static const int split_rates[] = {984, 37};

/** One reference viewport: the match grid and the small one. */
typedef struct SplitGrid {
    float width, height;
} SplitGrid;

static const SplitGrid split_grids[] = {{480.0f, 360.0f}, {284.0f, 222.0f}};

#define SPLIT_COMBO_COUNT (sizeof split_combos / sizeof *split_combos)
#define SPLIT_FRAME_COUNT (sizeof split_frames / sizeof *split_frames)
#define SPLIT_GRID_COUNT (sizeof split_grids / sizeof *split_grids)

/**
 * Divides a reference viewport as a combo says.
 * @param combo The combo.
 * @param grid The reference viewport.
 * @param out Receives one rectangle for each view in reference pixels.
 */
static inline void Split_ComboRects(const SplitCombo *combo, const SplitGrid *grid, Com_ViewRect out[SPLIT_COMBO_MAX_VIEWS]) {
    Com_ViewportSpec spec = {.width = grid->width,
                             .height = grid->height,
                             .safe = {0.0f, 0.0f, 0.0f, 3.0f},
                             .ideal_cell_aspect = 4.0f / 3.0f,
                             .count = combo->views};
    unsigned char cells[COM_VIEWPORT_MAX_CELLS];
    Test_Check(Com_SplitApplyLayout(combo->layout, combo->views, &spec) == COM_SPLIT_OK, "the combo names a layout");
    Test_Check(Com_SplitApplyPlacement(combo->placement, &spec, cells) == COM_SPLIT_OK, "the combo names a placement");
    Test_Check(Com_ViewportDivide(&spec, out) == COM_VIEWPORT_OK, "the combo divides the screen");
}

#endif
