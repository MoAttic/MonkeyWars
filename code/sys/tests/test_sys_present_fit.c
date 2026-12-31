/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The part of the window the render target is presented into (sys/sys_video_policy.h,
 * Sys_PresentFit): the target keeps its aspect on a window of 4:3, 16:9, 21:9, 32:9, 1:1, portrait
 * and the odd sizes, with centered bars and never a stretch. */
#include "sys/sys_video_policy.h"

#include <stdio.h>

#include "test_check.h"
#include "qcommon/com_format.h"

typedef struct {
    const char *name;
    uint32_t width, height;
} Shape;

static const Shape windows[] = {
    {"4:3", 640, 480},       {"16:9", 1920, 1080},    {"21:9", 2560, 1080},
    {"32:9", 3840, 1080},    {"1:1", 1080, 1080},     {"portrait", 1080, 1920},
    {"1337x777", 1337, 777}, {"419x1999", 419, 1999}, {"20000x10984", 20000, 10984},
};
static const Shape targets[] = {
    {"4:3", 640, 480},   {"16:9", 1920, 1080},    {"21:9", 2560, 1080},
    {"1:1", 1080, 1080}, {"1337x777", 1337, 777},
};

static uint64_t absdiff(uint64_t a, uint64_t b) {
    return a > b ? a - b : b - a;
}

static void every_shape_keeps_the_aspect(void) {
    int cases = 0;
    for (size_t t = 0; t < sizeof targets / sizeof targets[0]; ++t) {
        for (size_t w = 0; w < sizeof windows / sizeof windows[0]; ++w) {
            const Shape *src = &targets[t], *dst = &windows[w];
            Sys_PresentRect r;
            char what[160];
            Com_Text(what, sizeof what, "%s target into %s window gives a rect", src->name,
                     dst->name);
            Test_Check(Sys_PresentFit(src->width, src->height, dst->width, dst->height, &r), what);
            Com_Text(what, sizeof what, "%s into %s stays inside the window", src->name, dst->name);
            Test_Check(r.width >= 1 && r.height >= 1 && r.x + r.width <= dst->width &&
                           r.y + r.height <= dst->height,
                       what);
            Com_Text(what, sizeof what, "%s into %s fills one axis", src->name, dst->name);
            Test_Check(r.width == dst->width || r.height == dst->height, what);
            Com_Text(what, sizeof what, "%s into %s is centered", src->name, dst->name);
            Test_Check(r.x == dst->width - r.width - r.x || r.x + 1 == dst->width - r.width - r.x,
                       what);
            Test_Check(r.y == dst->height - r.height - r.y ||
                           r.y + 1 == dst->height - r.height - r.y,
                       what);
            /* one pixel of rounding on the cut axis, cross multiplied: |w * sh - h * sw| <= sw + sh
             */
            Com_Text(what, sizeof what, "%s into %s is not stretched", src->name, dst->name);
            Test_Check(absdiff((uint64_t)r.width * src->height, (uint64_t)r.height * src->width) <=
                           (uint64_t)src->width + src->height,
                       what);
            ++cases;
        }
    }
    Test_Check(cases == 45, "every target and window pair ran");
}

static void the_same_aspect_fills_the_window(void) {
    Sys_PresentRect r;
    Test_Check(Sys_PresentFit(640, 480, 640, 480, &r) && r.x == 0 && r.y == 0 && r.width == 640 &&
                   r.height == 480,
               "the same size is the whole window");
    Test_Check(Sys_PresentFit(640, 480, 1280, 960, &r) && r.x == 0 && r.y == 0 && r.width == 1280 &&
                   r.height == 960,
               "the same aspect at twice the size is the whole window");
    Test_Check(Sys_PresentFit(1920, 1080, 20000, 11250, &r) && r.width == 20000 &&
                   r.height == 11250,
               "a large window of the same aspect has no bars");
}

static void known_bars(void) {
    Sys_PresentRect r;
    Test_Check(Sys_PresentFit(640, 480, 2560, 1080, &r) && r.width == 1440 && r.height == 1080 &&
                   r.x == 560 && r.y == 0,
               "4:3 in 21:9 is pillarboxed to 1440x1080");
    Test_Check(Sys_PresentFit(640, 480, 3840, 1080, &r) && r.width == 1440 && r.height == 1080 &&
                   r.x == 1200,
               "4:3 in 32:9 is pillarboxed to 1440x1080");
    Test_Check(Sys_PresentFit(640, 480, 1080, 1080, &r) && r.width == 1080 && r.height == 810 &&
                   r.y == 135 && r.x == 0,
               "4:3 in 1:1 is letterboxed to 1080x810");
    Test_Check(Sys_PresentFit(640, 480, 1920, 1080, &r) && r.width == 1440 && r.height == 1080 &&
                   r.x == 240,
               "4:3 in 16:9 is pillarboxed to 1440x1080");
    Test_Check(Sys_PresentFit(640, 480, 1080, 1920, &r) && r.width == 1080 && r.height == 810 &&
                   r.y == 555,
               "4:3 in portrait is letterboxed to 1080x810");
}

static void empty_sizes_are_refused(void) {
    Sys_PresentRect r;
    Test_Check(!Sys_PresentFit(0, 480, 640, 480, &r) && !Sys_PresentFit(640, 0, 640, 480, &r) &&
                   !Sys_PresentFit(640, 480, 0, 480, &r) && !Sys_PresentFit(640, 480, 640, 0, &r),
               "a zero size is refused");
    Test_Check(!Sys_PresentFit(640, 480, 640, 480, NULL), "no rect is refused");
}

int main(void) {
    every_shape_keeps_the_aspect();
    the_same_aspect_fills_the_window();
    known_bars();
    empty_sizes_are_refused();
    puts("sys_present_fit ok");
    return 0;
}
