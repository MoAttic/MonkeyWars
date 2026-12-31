/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module How a scrolling grid shifts by columns, for every grid that does: the way the columns take and when the shift is heard.
 *
 * A page keeps one GridShift for its grid. It moves it by columns, steps it by time, draws the columns where grid_shift_at has them
 * and raises MWUI_EVENT_SHIFT (menu_transition.h) for a shift that is due to be heard, so every grid sounds the same cue.
 * Pure C: no clock, no audio and no renderer. Time is in seconds.
 */
#ifndef UI_GRID_SHIFT_H
#define UI_GRID_SHIFT_H

#include <math.h>

#ifdef __cplusplus
extern "C" {
#endif

/** How long a shift takes, and how long after a shift the next one is heard. */
#define GRID_SHIFT_SECONDS (12.0 / 60.0)
#define GRID_SHIFT_QUIET_SECONDS (6.0 / 60.0)

/** The way of the columns from where they stood to where they go. */
typedef struct GridShift {
    float from, to; /* in columns, counted on past the end of a ring */
    double at;      /* seconds since the last shift */
    double over;    /* how long that shift takes, 0 for GRID_SHIFT_SECONDS */
    bool due;       /* a shift that is to be heard and was not yet */
} GridShift;

/** A grid that stands at its first column, whose next shift is heard. */
static inline GridShift grid_shift_rest(void) {
    return (GridShift){.at = GRID_SHIFT_SECONDS};
}

/** How long the shift under way takes. */
static inline double grid_shift_length(const GridShift *shift) {
    return shift->over > 0.0 ? shift->over : GRID_SHIFT_SECONDS;
}

/** The column at the left edge of the glass now. It starts fast and settles. */
static inline float grid_shift_at(const GridShift *shift) {
    const float t = (float)fmin(shift->at / grid_shift_length(shift), 1.0), left = 1.0f - t;
    return shift->from + (shift->to - shift->from) * (1.0f - left * left * left);
}

/**
 * The columns that lead round a ring by the shorter way, the right one for two ways as long.
 * @param ahead The columns to the right, 0 to one less than the ring has.
 * @param columns Columns of the ring.
 * @return Below 0 for the left.
 */
static inline int grid_shift_way(int ahead, int columns) {
    return 2 * ahead <= columns ? ahead : ahead - columns;
}

/**
 * Sends the columns some further in a time of its own. A shift under way goes on from where it stands. Shifts that follow each
 * other quickly are heard once.
 * @param shift The shift.
 * @param columns How many, below 0 to the left. 0 changes nothing.
 * @param seconds How long it takes, 0 for GRID_SHIFT_SECONDS.
 */
static inline void grid_shift_slide(GridShift *shift, int columns, double seconds) {
    if (columns == 0) {
        return;
    }
    shift->due = shift->due || shift->at >= GRID_SHIFT_QUIET_SECONDS;
    shift->from = grid_shift_at(shift);
    shift->to += (float)columns;
    shift->at = 0.0;
    shift->over = seconds;
}

/** Sends the columns some further in the time of a page that is turned. See grid_shift_slide. */
static inline void grid_shift_move(GridShift *shift, int columns) {
    grid_shift_slide(shift, columns, 0.0);
}

/** Tells once whether a shift is to be heard. */
static inline bool grid_shift_take_sound(GridShift *shift) {
    const bool due = shift->due;
    shift->due = false;
    return due;
}

/** Moves the shift by a time. True while the picture changes. */
static inline bool grid_shift_step(GridShift *shift, double seconds) {
    const bool moves = shift->at < grid_shift_length(shift);
    shift->at += seconds;
    return moves;
}

#ifdef __cplusplus
}
#endif

#endif
