/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The measured menu motion. See menu_motion.h. */
#include "menu_motion.h"

#include <math.h>

/** A rect of the main menu glass in percent of the 4:3 picture. */
typedef struct {
    float left, right, top, bottom;
} PictureRect;

static const MenuScale k_row_enter[MENU_ENTER_TICKS] = {
    {0.667f, 0.063f}, {1.0f, 0.063f}, {1.0f, 0.385f}, {1.0f, 0.714f}, {1.0f, 1.2f}, {1.0f, 1.0f}};
static const MenuScale k_row_exit[MENU_EXIT_TICKS] = {
    {1.0f, 0.667f}, {1.0f, 0.333f}, {1.0f, 0.046f}, {0.667f, 0.046f}, {0.333f, 0.046f}};

/* The main glass does not scale about its own centre, so its measured rects are kept as they are. */
static const PictureRect k_main_enter[MENU_ENTER_TICKS] = {
    {35.9f, 63.2f, 49.8f, 53.4f}, {29.4f, 69.6f, 49.8f, 53.4f}, {29.4f, 69.6f, 41.0f, 69.5f},
    {29.4f, 69.6f, 31.3f, 80.5f}, {29.4f, 69.6f, 23.1f, 80.5f}, {29.4f, 69.6f, 23.1f, 80.3f}};
static const PictureRect k_main_exit[MENU_EXIT_TICKS] = {
    {29.4f, 69.6f, 32.8f, 80.5f}, {29.4f, 69.6f, 42.2f, 66.8f}, {29.4f, 69.6f, 50.2f, 53.8f},
    {36.3f, 62.8f, 49.8f, 53.8f}, {42.9f, 56.3f, 49.8f, 53.6f}};

/* The length of one entry of the sweep tables: the original was measured one picture of 1/30 s at a time. */
static const double k_sweep_entry_seconds = 1.0 / 30.0;

/* Taken off a time that is compared: far under any step, far over the rounding of a sum of steps. */
static const double k_sweep_rounding_seconds = 1e-6;

/* The sweep picture each entry holds, so the darkening takes the frames measured on the original. */
static const unsigned char k_sweep_match[] = {0, 0, 0, 2, 2, 3, 3, 4, 4, 4, 5};
static const unsigned char k_sweep_trials[] = {0, 0, 0, 0, 0, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 5};
static const unsigned char k_sweep_pause[] = {0, 1, 1, 2, 3, 4, 4, 4, 5, 6};

static const struct {
    const unsigned char *pictures;
    int entries;
} k_sweeps[MENU_SWEEP_KINDS] = {
    [MENU_SWEEP_MATCH] = {k_sweep_match, (int)sizeof k_sweep_match},
    [MENU_SWEEP_TRIALS] = {k_sweep_trials, (int)sizeof k_sweep_trials},
    [MENU_SWEEP_PAUSE] = {k_sweep_pause, (int)sizeof k_sweep_pause},
};

static const MenuGlass k_glass_rest = {0.0f, 0.0f, 1.0f, 1.0f};
static const MenuGlass k_glass_gone = {0.5f, 0.5f, 0.5f, 0.5f};

MenuScale menu_rows(bool entering, int tick)
{
    if (entering) {
        if (tick < 0)
            return (MenuScale){0.0f, 0.0f};
        return k_row_enter[tick < MENU_ENTER_TICKS ? tick : MENU_ENTER_TICKS - 1];
    }
    if (tick < 0)
        return (MenuScale){1.0f, 1.0f};
    return tick < MENU_EXIT_TICKS ? k_row_exit[tick] : (MenuScale){0.0f, 0.0f};
}

/** A measured rect of the main glass as fractions of its rest rect. */
static MenuGlass of_rest(PictureRect rect)
{
    const PictureRect rest = k_main_enter[MENU_ENTER_TICKS - 1];
    const float w = rest.right - rest.left, h = rest.bottom - rest.top;
    return (MenuGlass){(rect.left - rest.left) / w, (rect.top - rest.top) / h, (rect.right - rest.left) / w,
                       (rect.bottom - rest.top) / h};
}

/** A pane scaled about its own centre. */
static MenuGlass about_centre(MenuScale scale)
{
    return (MenuGlass){0.5f - scale.x * 0.5f, 0.5f - scale.y * 0.5f, 0.5f + scale.x * 0.5f, 0.5f + scale.y * 0.5f};
}

MenuGlass menu_glass(MenuGlassKind kind, bool entering, int tick)
{
    if (entering && tick < 0)
        return k_glass_gone;
    if (entering && tick >= MENU_ENTER_TICKS - 1)
        return k_glass_rest;
    if (!entering && tick < 0)
        return k_glass_rest;
    if (!entering && tick >= MENU_EXIT_TICKS)
        return k_glass_gone;
    if (kind == MENU_GLASS_MAIN)
        return of_rest(entering ? k_main_enter[tick] : k_main_exit[tick]);
    MenuScale scale = menu_rows(entering, tick);
    if (kind == MENU_GLASS_CALM && scale.y > 1.0f)
        scale.y = 1.0f;
    return about_centre(scale);
}

float menu_door_offset(bool entering, int tick)
{
    if (entering) {
        if (tick < 0)
            return 1.0f;
        return tick >= MENU_DOOR_ENTER_TICKS - 1
                   ? 0.0f
                   : (float)(MENU_DOOR_ENTER_TICKS - 1 - tick) / (float)MENU_DOOR_ENTER_TICKS;
    }
    if (tick < 0)
        return 0.0f;
    return tick >= MENU_DOOR_EXIT_TICKS ? 1.0f : (float)(tick + 1) / (float)MENU_DOOR_EXIT_TICKS;
}

float menu_late_alpha(int ticks_after_shut)
{
    const int step = ticks_after_shut - MENU_LATE_WAIT_TICKS;
    if (step <= 0)
        return 0.0f;
    return step >= MENU_LATE_STEPS ? 1.0f : (float)step / (float)MENU_LATE_STEPS;
}

float menu_band_rise(MenuGlassKind kind, float pane_height, double ticks)
{
    const float start = kind == MENU_GLASS_CALM ? MENU_BAND_CALM_RISE : 0.0f;
    /* Reduced in double, so the band stays smooth however long the pane has stood. */
    return (float)fmod((double)start + ticks * (double)MENU_BAND_SPEED,
                       (double)(pane_height + MENU_BAND_HEIGHT + MENU_BAND_EDGE));
}

float menu_band_strength(float depth)
{
    const float from_edge = fminf(depth, MENU_BAND_HEIGHT - depth) + 0.5f * MENU_BAND_EDGE;
    return fminf(fmaxf(from_edge / MENU_BAND_EDGE, 0.0f), 1.0f);
}

double menu_sweep_dark_seconds(MenuSweep sweep)
{
    return k_sweeps[sweep].entries * k_sweep_entry_seconds;
}

double menu_sweep_seconds(MenuSweep sweep)
{
    return menu_sweep_dark_seconds(sweep) + MENU_SWEEP_HOLD_SECONDS;
}

bool menu_sweep_done(MenuSweep sweep, double elapsed)
{
    return elapsed >= menu_sweep_seconds(sweep) - k_sweep_rounding_seconds;
}

int menu_sweep_picture(MenuSweep sweep, double elapsed)
{
    if (elapsed >= menu_sweep_dark_seconds(sweep) - k_sweep_rounding_seconds)
        return MENU_SWEEP_SOLID;
    const int entry = elapsed > 0.0 ? (int)((elapsed + k_sweep_rounding_seconds) / k_sweep_entry_seconds) : 0;
    return k_sweeps[sweep].pictures[entry];
}
