/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The tutorial message layout follows the reference viewport as real ratios, for the authored sizes and for odd ones
 * (20000x10984, 1337x777, 419x1999): no whole step jumps, always finite, always growing with the viewport. */
#include "game/include/PORT/CINEMA_MESSAGE_FIT.H"
#include "qcommon/com_format.h"
#include "test_check.h"

#include <math.h>
#include <stdio.h>

/**
 * Checks the fit of one reference viewport.
 *
 * @param width Reference width.
 * @param height Reference height.
 */
static void check_size(int width, int height)
{
    const CinemaMessageFit fit = Cinema_MessageFit(width, height);
    char what[128];
    Com_Text(what, sizeof what, "%dx%d fit is finite and positive", width, height);
    Test_Check(isfinite(fit.scale_x) && isfinite(fit.scale_y) && fit.scale_x > 0.0f && fit.scale_y > 0.0f, what);
    Com_Text(what, sizeof what, "%dx%d first line stands at the middle", width, height);
    Test_Check(fabsf(fit.first_y - (float)height * 0.5f) < 1e-3f * (float)height, what);
    Com_Text(what, sizeof what, "%dx%d ratios are the real ratios, not whole steps", width, height);
    const float base_w = fit.large ? CINEMA_MESSAGE_LARGE_WIDTH : CINEMA_MESSAGE_SMALL_WIDTH;
    const float base_h = fit.large ? CINEMA_MESSAGE_LARGE_HEIGHT : CINEMA_MESSAGE_SMALL_HEIGHT;
    Test_Check(fabsf(fit.scale_x - (float)width / base_w) < 1e-4f * fit.scale_x &&
                   fabsf(fit.scale_y - (float)height / base_h) < 1e-4f * fit.scale_y,
               what);
}

/**
 * Runs the checks.
 *
 * @return 0 when every check holds.
 */
int main(void)
{
    /* the two authored layouts keep their authored size and first line */
    const CinemaMessageFit small = Cinema_MessageFit(284, 222);
    Test_Check(!small.large && small.scale_x == 1.0f && small.scale_y == 1.0f && small.first_y == 111.0f,
               "the small authored layout is unscaled");
    const CinemaMessageFit large = Cinema_MessageFit(480, 360);
    Test_Check(large.large && large.scale_x == 1.0f && large.scale_y == 1.0f && large.first_y == 180.0f,
               "the large authored layout is unscaled, its first line at 180");
    Test_Check(!Cinema_MessageFit(222, 222).large && Cinema_MessageFit(222, 223).large, "the large layout starts at 223 rows");

    /* a viewport with no area gives no ratio, never a divide by zero */
    const CinemaMessageFit none = Cinema_MessageFit(0, 240);
    Test_Check(none.scale_x == 0.0f && none.scale_y == 0.0f, "an empty viewport gives no scale");

    const int sizes[][2] = {{320, 240}, {640, 480}, {640, 360}, {1920, 1080}, {7680, 4320},
                            {1337, 777}, {419, 1999}, {20000, 10984}, {1, 1}, {1, 4000}};
    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; i++)
        check_size(sizes[i][0], sizes[i][1]);

    /* the scale rises smoothly with the height: one more row never drops it or jumps it by more than a row's worth */
    float last = Cinema_MessageFit(1337, 223).scale_y;
    for (int h = 224; h < 4000; h++) {
        const float s = Cinema_MessageFit(1337, h).scale_y;
        Test_Check(s > last && s - last < 1.5f / CINEMA_MESSAGE_LARGE_HEIGHT, "the scale grows a row at a time");
        last = s;
    }
    puts("cinema_message_fit: ok");
    return 0;
}
