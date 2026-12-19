/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Machine Console Frame layout. See n64c_console_frame.h.
 *
 * The cell numbers below were measured on captures of the cartridge's own frame (the left rail from column 2 to 17.9,
 * the inner rail from 84.1 to 100, the OPTIONS opening from row 12 to 95, the lower opening from row 128.9 to the
 * bottom rail at 209.5, the right bar from column 272 to 282). They are grid cells, never pixels, and the only place the
 * frame's shape is written down. */
#include "n64c_console_frame.h"
#include "n64c_screens.h"
#include <math.h>

enum { COLUMNS = N64C_CONSOLE_FRAME_COLUMNS, ROWS = N64C_CONSOLE_FRAME_ROWS };

static const N64cConsoleCells k_empty = {0.0, 0.0, 0.0, 0.0};

/* The left console and what it holds. The right console of a symmetric frame mirrors these about the centre column. */
static const N64cConsoleCells k_frame = {2.0, 0.0, 282.0, ROWS};
static const N64cConsoleCells k_left_console = {2.0, 0.0, 100.0, ROWS};
static const N64cConsoleCells k_upper_bay = {18.0, 12.0, 84.1, 95.0};
static const N64cConsoleCells k_strap = {2.0, 95.0, 100.0, 128.9};
static const N64cConsoleCells k_lower_bay = {17.9, 128.9, 84.1, 209.5};
/* The narrow bar that closes the screen's right edge on an asymmetric frame. */
static const N64cConsoleCells k_right_bar = {272.0, 0.0, 282.0, ROWS};

/* Title and label bands, in rows. The text itself is 6 rows tall and sits inside its band. */
#define TITLE_TOP 7.0
#define TITLE_BOTTOM 15.0
#define LABEL_TOP 202.0
#define LABEL_BOTTOM 213.0

static N64cConsoleCells mirrored(N64cConsoleCells c)
{
    return (N64cConsoleCells){COLUMNS - c.right, c.top, COLUMNS - c.left, c.bottom};
}

static double min_double(double a, double b) { return a < b ? a : b; }
static double max_double(double a, double b) { return a > b ? a : b; }

bool n64c_console_frame_symmetric_for_needs(unsigned needs)
{
    return (needs & N64C_NEEDS_WIDE_RIGHT_BAR) != 0;
}

N64cConsoleCells n64c_console_frame_cells(bool symmetric, N64cConsolePart part)
{
    const double screen_left = k_left_console.right;
    const double screen_right = symmetric ? mirrored(k_left_console).left : k_right_bar.left;
    const double text_left = screen_left + N64C_CONSOLE_TEXT_MARGIN_COLUMNS;
    const double text_right = screen_right - N64C_CONSOLE_TEXT_MARGIN_COLUMNS;
    switch (part) {
    case N64C_CONSOLE_PART_FRAME: return k_frame;
    case N64C_CONSOLE_PART_LEFT_CONSOLE: return k_left_console;
    case N64C_CONSOLE_PART_RIGHT_CONSOLE: return symmetric ? mirrored(k_left_console) : k_right_bar;
    case N64C_CONSOLE_PART_SCREEN: return (N64cConsoleCells){screen_left, 0.0, screen_right, ROWS};
    case N64C_CONSOLE_PART_UPPER_BAY: return k_upper_bay;
    case N64C_CONSOLE_PART_STRAP: return k_strap;
    case N64C_CONSOLE_PART_LOWER_BAY: return k_lower_bay;
    case N64C_CONSOLE_PART_RIGHT_UPPER_BAY: return symmetric ? mirrored(k_upper_bay) : k_empty;
    case N64C_CONSOLE_PART_RIGHT_STRAP: return symmetric ? mirrored(k_strap) : k_empty;
    case N64C_CONSOLE_PART_RIGHT_LOWER_BAY: return symmetric ? mirrored(k_lower_bay) : k_empty;
    case N64C_CONSOLE_PART_TITLE: return (N64cConsoleCells){text_left, TITLE_TOP, text_right, TITLE_BOTTOM};
    case N64C_CONSOLE_PART_LABEL:
        /* The label never reaches the frame's bottom edge: its band ends the margin above it. */
        return (N64cConsoleCells){text_left, LABEL_TOP,
                                  text_right, min_double(LABEL_BOTTOM, ROWS - N64C_CONSOLE_LABEL_BOTTOM_MARGIN_ROWS)};
    case N64C_CONSOLE_PART_COUNT: break;
    }
    return k_empty;
}

void n64c_console_frame_init(N64cConsoleFrame *frame, double window_w, double window_h, bool symmetric)
{
    *frame = (N64cConsoleFrame){0};
    frame->symmetric = symmetric;
    if (!(window_w > 0.0 && window_h > 0.0) || !isfinite(window_w) || !isfinite(window_h))
        return;
    /* One uniform scale fits the 4:3 rect in the window: the narrower axis decides. */
    const double unit = min_double(window_w / 4.0, window_h / 3.0);
    frame->window_w = window_w;
    frame->window_h = window_h;
    frame->fit_w = 4.0 * unit;
    frame->fit_h = 3.0 * unit;
    frame->fit_x = (window_w - frame->fit_w) / 2.0;
    frame->fit_y = (window_h - frame->fit_h) / 2.0;
    frame->pitch_x = frame->fit_w / COLUMNS;
    frame->pitch_y = frame->fit_h / ROWS;
    frame->valid = true;
}

void n64c_console_frame_fit_rect(double target_w, double target_h, float out[4])
{
    N64cConsoleFrame frame;
    n64c_console_frame_init(&frame, target_w, target_h, false);
    out[0] = (float)frame.fit_x;
    out[1] = (float)frame.fit_y;
    out[2] = (float)frame.fit_w;
    out[3] = (float)frame.fit_h;
}

/* One edge, rounded to the nearest pixel and held inside the window. Every edge goes through here, so two boxes that
 * share a cell edge share the pixel edge. */
static int64_t edge(double pixels, double limit)
{
    const double held = max_double(0.0, min_double(pixels, limit));
    return (int64_t)floor(held + 0.5);
}

N64cConsoleBox n64c_console_frame_cells_box(const N64cConsoleFrame *frame, N64cConsoleCells cells)
{
    const N64cConsoleBox none = {0, 0, 0, 0};
    if (!frame->valid || cells.right <= cells.left || cells.bottom <= cells.top)
        return none;
    const int64_t x0 = edge(frame->fit_x + frame->pitch_x * cells.left, frame->window_w);
    const int64_t x1 = edge(frame->fit_x + frame->pitch_x * cells.right, frame->window_w);
    const int64_t y0 = edge(frame->fit_y + frame->pitch_y * cells.top, frame->window_h);
    const int64_t y1 = edge(frame->fit_y + frame->pitch_y * cells.bottom, frame->window_h);
    if (x1 <= x0 || y1 <= y0)
        return none;
    return (N64cConsoleBox){x0, y0, x1, y1};
}

N64cConsoleBox n64c_console_frame_box(const N64cConsoleFrame *frame, N64cConsolePart part)
{
    return n64c_console_frame_cells_box(frame, n64c_console_frame_cells(frame->symmetric, part));
}

double n64c_console_frame_pillar(const N64cConsoleFrame *frame)
{
    return frame->valid ? frame->fit_x : 0.0;
}

double n64c_console_frame_letterbox(const N64cConsoleFrame *frame)
{
    return frame->valid ? frame->fit_y : 0.0;
}

N64cConsoleCover n64c_console_frame_cover(const N64cConsoleFrame *frame)
{
    N64cConsoleCover cover = {0.0, 0.0, 0.0, 0.0, 0.0};
    if (!frame->valid)
        return cover;
    const double unit = max_double(frame->window_w / 4.0, frame->window_h / 3.0);
    cover.w = 4.0 * unit;
    cover.h = 3.0 * unit;
    cover.x = (frame->window_w - cover.w) / 2.0;
    cover.y = (frame->window_h - cover.h) / 2.0;
    cover.scale = cover.w / COLUMNS;
    return cover;
}
