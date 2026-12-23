/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef PORT_CINEMA_MESSAGE_FIT_H
#define PORT_CINEMA_MESSAGE_FIT_H
/**
 * @module Layout of the tutorial messages over any reference viewport.
 *
 * The messages are authored on two layouts: the small one for a reference under 223 rows, 284 by 222, and the large one
 * from there up, 480 by 360. Each layout puts its first line at the middle of its height. The fit scales the authored
 * sizes by the real ratio of the reference to its layout, as a real number, so the text grows with the viewport in
 * smooth steps and a reference of any shape keeps the authored look at the authored sizes.
 */
#include <stdbool.h>

/** Rows from which the large layout applies. */
#define CINEMA_MESSAGE_LARGE_ROWS 223

/** Width of the small layout in reference pixels. */
#define CINEMA_MESSAGE_SMALL_WIDTH 284.0f
/** Height of the small layout in reference pixels. */
#define CINEMA_MESSAGE_SMALL_HEIGHT 222.0f
/** Width of the large layout in reference pixels. */
#define CINEMA_MESSAGE_LARGE_WIDTH 480.0f
/** Height of the large layout in reference pixels. */
#define CINEMA_MESSAGE_LARGE_HEIGHT 360.0f

/** The placement of the message block in a reference viewport. */
typedef struct {
    bool large;    /**< the large layout applies */
    float scale_x; /**< width ratio of the reference to its layout */
    float scale_y; /**< height ratio of the reference to its layout */
    float first_y; /**< row of the first line, the middle of the reference */
} CinemaMessageFit;

/**
 * Fits the message block to a reference viewport.
 *
 * @param width Reference width in pixels, over 0.
 * @param height Reference height in pixels, over 0.
 * @return The ratios and the first row. A size under 1 gives ratios of 0.
 */
static inline CinemaMessageFit Cinema_MessageFit(int width, int height)
{
    CinemaMessageFit fit = {false, 0.0f, 0.0f, 0.0f};
    if (width < 1 || height < 1)
        return fit;
    fit.large = height >= CINEMA_MESSAGE_LARGE_ROWS;
    fit.scale_x = (float)width / (fit.large ? CINEMA_MESSAGE_LARGE_WIDTH : CINEMA_MESSAGE_SMALL_WIDTH);
    fit.scale_y = (float)height / (fit.large ? CINEMA_MESSAGE_LARGE_HEIGHT : CINEMA_MESSAGE_SMALL_HEIGHT);
    fit.first_y = (float)height * 0.5f;
    return fit;
}

#endif
