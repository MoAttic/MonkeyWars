/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The shift every scrolling grid shares: its tween, the way it takes round a ring and when it is heard. */
#include <math.h>

#include "test_check.h"
#include "ui/grid_shift.h"

/** A shift starts where the grid stands, runs fast, settles on its column and goes on from there when sent further. */
static void progression(void) {
    GridShift shift = grid_shift_rest();
    Test_Check(grid_shift_at(&shift) == 0.0f && !grid_shift_step(&shift, 0.0), "a grid at rest does not move");
    grid_shift_move(&shift, 2);
    Test_Check(grid_shift_at(&shift) == 0.0f && grid_shift_step(&shift, GRID_SHIFT_SECONDS / 2), "a shift starts where it stands");
    const float half = grid_shift_at(&shift);
    Test_Check(half > 1.6f && half < 2.0f, "it is most of the way at half the time");
    grid_shift_move(&shift, 1);
    Test_Check(fabsf(grid_shift_at(&shift) - half) < 1e-5f, "a second shift does not jump");
    Test_Check(grid_shift_step(&shift, 1.0) && grid_shift_at(&shift) == 3.0f && !grid_shift_step(&shift, 1.0), "and lands");
}

/** A slide takes the time it is given, and the next shift takes its own again. */
static void slide(void) {
    static constexpr double LONG = 2.0 * GRID_SHIFT_SECONDS;
    GridShift shift = grid_shift_rest();
    grid_shift_slide(&shift, 1, LONG);
    (void)grid_shift_step(&shift, GRID_SHIFT_SECONDS);
    const float half = grid_shift_at(&shift);
    Test_Check(half == 0.875f && grid_shift_step(&shift, 0.0), "a slide of twice the time is half done after a shift");
    grid_shift_slide(&shift, -1, LONG);
    Test_Check(grid_shift_at(&shift) == half, "and turns back from where it stands");
    (void)grid_shift_step(&shift, LONG);
    Test_Check(grid_shift_at(&shift) == 0.0f && !grid_shift_step(&shift, 0.0), "to where it began");
    grid_shift_move(&shift, 1);
    (void)grid_shift_step(&shift, GRID_SHIFT_SECONDS);
    Test_Check(grid_shift_at(&shift) == 1.0f && !grid_shift_step(&shift, 0.0), "a page turn is as quick as before");
}

/** A ring turns by the shorter way, so a step across its end leads on and does not run back through every column. */
static void wrap(void) {
    Test_Check(grid_shift_way(1, 13) == 1 && grid_shift_way(12, 13) == -1, "one on and one back across the end");
    Test_Check(grid_shift_way(6, 13) == 6 && grid_shift_way(7, 13) == -6, "the shorter way");
    Test_Check(grid_shift_way(4, 8) == 4 && grid_shift_way(0, 8) == 0, "right for two ways as long, none for no way");
    GridShift shift = grid_shift_rest();
    grid_shift_move(&shift, grid_shift_way(12, 13));
    (void)grid_shift_step(&shift, GRID_SHIFT_SECONDS / 4);
    Test_Check(grid_shift_at(&shift) < 0.0f, "the columns slide to the left");
}

/** A shift is heard once, those that follow quickly are not, and a grid that does not move is silent. */
static void sound(void) {
    GridShift shift = grid_shift_rest();
    grid_shift_move(&shift, 0);
    Test_Check(!grid_shift_take_sound(&shift), "no column, no sound");
    grid_shift_move(&shift, -1);
    Test_Check(grid_shift_take_sound(&shift) && !grid_shift_take_sound(&shift), "a shift is heard once");
    (void)grid_shift_step(&shift, GRID_SHIFT_QUIET_SECONDS / 2);
    grid_shift_move(&shift, 1);
    Test_Check(!grid_shift_take_sound(&shift), "one that follows quickly is not heard");
    (void)grid_shift_step(&shift, GRID_SHIFT_QUIET_SECONDS);
    grid_shift_move(&shift, 1);
    Test_Check(grid_shift_take_sound(&shift), "a later one is");
}

/**
 * Runs the cases.
 * @return 0.
 */
int main(void) {
    progression();
    slide();
    wrap();
    sound();
    return 0;
}
