/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef UI_PREVIEW_BLINK_H
#define UI_PREVIEW_BLINK_H
/* The blink a portrait gives when its fighter is locked in: a cool light that swells over him twice, the second time weaker, and leaves
 * him as he was. He breathes on under it. It is a light and no step of the match, so it runs by the time of the menu.
 * Pure C: the caller holds the time that is left. */
#include <math.h>

/* How long it lasts. It ends before the page of ready fighters leads on (MENU_READY_SECONDS). */
#define PREVIEW_BLINK_SECONDS 0.36

/* The colour of the light and its strongest alpha, 0 to 255. */
#define PREVIEW_BLINK_RED 206.0f
#define PREVIEW_BLINK_GREEN 224.0f
#define PREVIEW_BLINK_BLUE 240.0f
#define PREVIEW_BLINK_ALPHA 150.0f

/* The strength of the second swell. */
#define PREVIEW_BLINK_SECOND 0.45f

/* Gives the alpha of the light with some seconds of the blink left, 0 for none left. */
static inline float preview_blink_alpha(double left)
{
    if (!(left > 0.0) || left >= PREVIEW_BLINK_SECONDS)
        return 0.0f;
    const float at = 2.0f * (float)(1.0 - left / PREVIEW_BLINK_SECONDS); /* a swell for each whole number */
    const float swell = sinf((at - floorf(at)) * 3.14159265f);
    return PREVIEW_BLINK_ALPHA * swell * swell * (at < 1.0f ? 1.0f : PREVIEW_BLINK_SECOND);
}

/* Runs a blink on by a step and gives what is left of it, 0 for one that is over. */
static inline double preview_blink_step(double left, double seconds)
{
    return left > seconds ? left - seconds : 0.0;
}

#endif
