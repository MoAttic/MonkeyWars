/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The shared progress bar (sys/sys_progress_bar.h): the fraction clamp, the border and fill of a track of any size, and the
 * track of the boot bar on targets of every size, each branch. */
#include "sys/sys_progress_bar.h"
#include <stdio.h>
#include <stdlib.h>

static int failures;
static void check(int ok, const char *what) {
    if (!ok) {
        (void)fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
}

int main(void) {
    /* the fraction is held to 0.0 through 1.0, and not a number is empty */
    check(sys_progress_clamp(0.25f) == 0.25f, "a fraction inside the range is kept");
    check(sys_progress_clamp(0.0f) == 0.0f && sys_progress_clamp(1.0f) == 1.0f, "the ends are kept");
    check(sys_progress_clamp(-0.5f) == 0.0f, "below 0.0 is empty");
    check(sys_progress_clamp(1.5f) == 1.0f, "above 1.0 is full");
    check(sys_progress_clamp(NAN) == 0.0f, "not a number is empty");

    /* a track of 100 by 20: border 4, inner 92, fill 12 high */
    const SysBarRect track = {10, 30, 100, 20};
    SysProgressBar bar = sys_progress_bar(track, 0.0f);
    check(bar.track.x == 10 && bar.track.y == 30 && bar.track.width == 100 && bar.track.height == 20, "the track is kept");
    check(bar.fill.x == 14 && bar.fill.y == 34 && bar.fill.height == 12, "the fill sits inside the border");
    check(bar.fill.width == 0, "0.0 is an empty fill");
    bar = sys_progress_bar(track, 0.5f);
    check(bar.fill.width == 46, "half fills half of the inner width");
    bar = sys_progress_bar(track, 1.0f);
    check(bar.fill.width == 92, "1.0 fills the inner width");
    bar = sys_progress_bar(track, 7.0f);
    check(bar.fill.width == 92, "past 1.0 is a full fill");
    bar = sys_progress_bar(track, -3.0f);
    check(bar.fill.width == 0, "below 0.0 is an empty fill");
    bar = sys_progress_bar(track, NAN);
    check(bar.fill.width == 0, "not a number is an empty fill");
    /* the fill grows by a pixel or so for each state of 63: smooth, never backwards, never past the track */
    uint32_t last = 0;
    for (int state = 0; state <= 63; ++state) {
        bar = sys_progress_bar((SysBarRect){0, 0, 768, 27}, (float)state / 63.0f);
        check(bar.fill.width >= last, "the fill never shrinks");
        check(bar.fill.x + (int32_t)bar.fill.width <= bar.track.x + (int32_t)bar.track.width, "the fill stays in the track");
        last = bar.fill.width;
    }
    check(last == 758, "the last state fills the inner width");

    /* a track with a border but no room inside it has no fill */
    bar = sys_progress_bar((SysBarRect){0, 0, 2, 2}, 1.0f);
    check(bar.track.width == 2 && bar.fill.width == 0 && bar.fill.height == 0, "a tiny track has no fill");
    bar = sys_progress_bar((SysBarRect){0, 0, 100, 2}, 1.0f);
    check(bar.fill.height == 0, "a track too short for a border has no fill");
    bar = sys_progress_bar((SysBarRect){0, 0, 2, 100}, 1.0f);
    check(bar.fill.width == 0, "a track too narrow for a border has no fill");
    bar = sys_progress_bar((SysBarRect){0, 0, 3, 3}, 1.0f);
    check(bar.fill.width == 1 && bar.fill.height == 1, "a border of one pixel leaves one pixel of fill");

    /* the boot track: an empty target has none */
    SysBarRect boot = sys_progress_boot_track(0, 1080);
    check(boot.width == 0 && boot.height == 0, "no width, no track");
    boot = sys_progress_boot_track(1920, 0);
    check(boot.width == 0 && boot.height == 0, "no height, no track");
    /* 1920 by 1080: 5.5 percent of side margin, 4 percent high, foot 18 percent up */
    boot = sys_progress_boot_track(1920, 1080);
    check(boot.width == 1710 && boot.height == 43, "the track is 1710 by 43 at 1080p");
    check(boot.x == 105 && boot.x + (int32_t)boot.width == 1920 - 105, "the margins are alike");
    check(boot.y == 1080 - 194 - 43, "the foot is 18 percent above the bottom");
    /* the same bar on the other window shapes */
    static const uint32_t shapes[][2] = {{1562, 947}, {1024, 768}, {2560, 1080}, {5120, 1440}, {1080, 1920}};
    for (size_t i = 0; i < sizeof shapes / sizeof *shapes; ++i) {
        boot = sys_progress_boot_track(shapes[i][0], shapes[i][1]);
        const uint32_t side = shapes[i][0] * 55u / 1000u;
        check(boot.width == shapes[i][0] - 2u * side && boot.x == (int32_t)side, "the track spans the width between the margins");
        check(boot.y + (int32_t)boot.height == (int32_t)(shapes[i][1] - shapes[i][1] * 18u / 100u),
              "the track's foot is 18 percent above the bottom");
    }
    /* a small target takes the minimum height and keeps its margins */
    boot = sys_progress_boot_track(200, 100);
    check(boot.width == 178 && boot.height == 14, "the small track is 178 by 14");
    check(boot.y == 100 - 18 - 14, "the small track keeps its foot");
    /* a target narrower than the minimum width takes the minimum, then the whole width */
    boot = sys_progress_boot_track(130, 100);
    check(boot.width == 120 && boot.x == 7, "a track never narrower than 120 pixels keeps its left margin");
    /* a target narrower than the minimum is filled edge to edge */
    boot = sys_progress_boot_track(80, 100);
    check(boot.width == 80 && boot.x == 0, "a narrow target is the whole width");
    /* a target shorter than the minimum track is covered by it */
    boot = sys_progress_boot_track(1920, 8);
    check(boot.height == 8 && boot.y == 0, "a short target clamps the height");

    /* the drawn bar: the lit frame, its shaded edge and bed inside it, then the fill's bands inside the border */
    SysBarQuad quads[SYS_BAR_QUADS];
    bar = sys_progress_bar(track, 0.5f);
    check(sys_progress_quads(&bar, quads) == SYS_BAR_QUADS, "a filled bar has every rectangle");
    check(quads[0].rgb == sys_progress_lit && quads[0].rect.width == track.width, "the frame is the whole track");
    check(quads[2].rgb == sys_progress_bed && quads[2].rect.x == track.x + 2 && quads[2].rect.width == track.width - 4u,
          "the bed stands inside the frame");
    check(quads[3].rgb == sys_progress_orange && quads[3].rect.width == bar.fill.width, "the fill is as wide as its fraction");
    check(quads[4].rgb == sys_progress_gold && quads[4].rect.height == bar.fill.height / 2u, "gold is its upper half");
    bar = sys_progress_bar(track, 0.0f);
    check(sys_progress_quads(&bar, quads) == 3u, "an empty bar is its frame and bed");
    bar = sys_progress_bar((SysBarRect){0, 0, 0, 0}, 1.0f);
    check(sys_progress_quads(&bar, quads) == 0u, "no track, no rectangle");

    if (failures)
        return EXIT_FAILURE;
    puts("sys_progress_bar: ok");
    return EXIT_SUCCESS;
}
