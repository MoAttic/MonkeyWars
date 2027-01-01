/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Regressions of code/ui/mwui_menu.c (the row count of a grid) and code/ui/ui_text.c (a line
 * narrower than nothing). */
#include "test_check.h"
#include "ui/mwui_menu.h"
#include "ui/mwui_theme.h"
#include "ui/ui_text.h"
#include <limits.h>
#include <math.h>
#include <string.h>

static int near(float a, float b) {
    return fabsf(a - b) < 1e-3f;
}

static const MwuiNode k_cells[] = {
    {.kind = MWUI_BUTTON, .id = 1}, {.kind = MWUI_BUTTON, .id = 2}, {.kind = MWUI_BUTTON, .id = 3},
    {.kind = MWUI_BUTTON, .id = 4}, {.kind = MWUI_BUTTON, .id = 5},
};

static void grid_of_huge_columns_has_one_row(void) {
    const MwuiTheme *theme = mwui_theme_shared();
    const MwuiNode grid = {
        .kind = MWUI_GRID, .columns = INT_MAX, .children = k_cells, .child_count = 2};
    float width = 0.0f, height = 0.0f;
    Test_Check(mwui_measure(&grid, theme, 1.0f, &width, &height), "the grid measures");
    Test_Check(near(height, theme->spacing.row_h),
               "two cells of INT_MAX columns ask for one row of height");
    MwuiBox boxes[8];
    Test_Check(mwui_layout(&grid, theme, (MwuiRect){0, 0, 640, 480}, 1.0f, boxes, 8) == 3,
               "the grid lays out");
    for (int i = 1; i < 3; i++)
        Test_Check(near(boxes[i].rect.y0, 0.0f) && near(boxes[i].rect.y1, 480.0f),
                   "each cell has the height of the row");
}

static void grid_rows_round_up(void) {
    const MwuiTheme *theme = mwui_theme_shared();
    const float row = theme->spacing.row_h, gap = theme->spacing.gap;
    static const struct {
        int children, columns, rows;
    } k_cases[] = {{0, 2, 0}, {1, 1, 1},       {4, 2, 2},       {5, 2, 3},      {5, 5, 1},
                   {5, 1, 5}, {0, INT_MAX, 0}, {1, INT_MAX, 1}, {5, INT_MAX, 1}};
    for (size_t i = 0; i < sizeof k_cases / sizeof k_cases[0]; i++) {
        const MwuiNode grid = {.kind = MWUI_GRID,
                               .columns = k_cases[i].columns,
                               .children = k_cells,
                               .child_count = k_cases[i].children};
        const int rows = k_cases[i].rows;
        float width = 0.0f, height = 0.0f;
        Test_Check(mwui_measure(&grid, theme, 1.0f, &width, &height), "the grid measures");
        Test_Check(near(height, rows > 0 ? (float)rows * row + (float)(rows - 1) * gap : 0.0f),
                   "the rows are the children over the columns, rounded up");
    }
}

/* Every glyph one pixel wide, two pixels taken back between each pair. */
static UI_Font tight_font(void) {
    UI_Font font = {.cell_w = 8, .cell_h = 10};
    memset(font.metrics.widths, 1, sizeof font.metrics.widths);
    font.metrics.letter_spacing = -2;
    font.metrics.line_height = 10;
    font.metrics.bank_count = 1;
    return font;
}

static void line_narrower_than_nothing_is_valid(void) {
    const UI_Font font = tight_font();
    const UI_TextBox box = {10, 20, 110, 30};
    /* Three spaces sum to -1, the value of the error itself, and four to -2. */
    static const char *const k_lines[] = {"   ", "    "};
    for (size_t i = 0; i < 2; i++) {
        Test_Check(UI_TextMeasure(&font, k_lines[i], 10.0f) == 0.0f,
                   "a line of present characters measures 0 at least");
        static const struct {
            UI_TextAlign align;
            float left;
        } k_aligns[] = {{UI_TEXT_LEFT, 10}, {UI_TEXT_CENTRE, 60}, {UI_TEXT_RIGHT, 110}};
        for (size_t a = 0; a < 3; a++) {
            float left = 0, scale = 0, glyph_h = 0, top = 0;
            Test_Check(UI_TextLayout(&font, k_lines[i], box, k_aligns[a].align, &left, &scale,
                                     &glyph_h, &top) == MOTECH_OK,
                       "a line of present characters lays out");
            Test_Check(near(left, k_aligns[a].left),
                       "a line of no width stands where its align says");
        }
    }
}

static void missing_glyph_draws_and_bad_input_keeps_its_errors(void) {
    const UI_Font font = tight_font();
    const UI_TextBox box = {10, 20, 110, 30};
    float left, scale, glyph_h, top;
    static const char *const k_missing[][2] = {{"\x1f", "?"}, {"    \x1f", "    ?"}, {"caf\xC3\xA9", "cafe"}};
    for (size_t i = 0; i < 3; i++) {
        Test_Check(UI_TextMeasure(&font, k_missing[i][0], 10.0f) == UI_TextMeasure(&font, k_missing[i][1], 10.0f),
                   "a missing character is as wide as what stands for it");
        Test_Check(UI_TextLayout(&font, k_missing[i][0], box, UI_TEXT_LEFT, &left, &scale, &glyph_h,
                                 &top) == MOTECH_OK,
                   "a missing character is laid out");
    }
    Test_Check(UI_TextMeasure(&font, "    ", 0.0f) == -1.0f &&
                   UI_TextMeasure(nullptr, "A", 1.0f) == -1.0f &&
                   UI_TextMeasure(&font, nullptr, 1.0f) == -1.0f,
               "a bad input cannot be measured");
    Test_Check(UI_TextLayout(&font, "", box, UI_TEXT_LEFT, &left, &scale, &glyph_h, &top) ==
                   MOTECH_ERR_INVALID,
               "an empty line is invalid");
    Test_Check(UI_TextMeasure(&font, "A", 10.0f) == 1.0f,
               "a line of positive width keeps its width");
}

int main(int argc, char **argv) {
    Test_Check(argc == 2, "the part to run is named: grid or text");
    if (strcmp(argv[1], "grid") == 0) {
        grid_of_huge_columns_has_one_row();
        grid_rows_round_up();
    } else {
        Test_Check(strcmp(argv[1], "text") == 0, "the part is grid or text");
        missing_glyph_draws_and_bad_input_keeps_its_errors();
        line_narrower_than_nothing_is_valid();
    }
    return EXIT_SUCCESS;
}
