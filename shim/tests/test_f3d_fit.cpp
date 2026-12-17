// SPDX-License-Identifier: GPL-3.0-or-later
// The picture fit rule (f3d_fit.h): every non-empty window renders at its full drawable size across portrait, square,
// 4:3, 16:9, ultrawide, and super-ultrawide aspects with zero letterbox or pillarbox black bars.
#include "../fast3d/f3d_fit.h"
#include <cstdint>
#include <cstdio>
#include <initializer_list>

namespace {
int failures = 0;
void check(bool ok, const char* what)
{
    if (!ok) {
        std::printf("FAIL %s\n", what);
        failures++;
    }
}
void expect(uint32_t window_w, uint32_t window_h, uint32_t width, uint32_t height, const char* what)
{
    const auto fit = N64c::FitRenderSize(window_w, window_h);
    if (fit.width != width || fit.height != height)
        std::printf("got %ux%u want %ux%u\n", fit.width, fit.height, width, height);
    check(fit.width == width && fit.height == height, what);
}
} // namespace

int main()
{
    expect(1280, 720, 1280, 720, "landscape 16:9 keeps its full drawable size");
    expect(2400, 1080, 2400, 1080, "landscape 20:9 keeps its full drawable size");
    expect(2560, 1080, 2560, 1080, "ultrawide 21:9 keeps its full drawable size");
    expect(3840, 1080, 3840, 1080, "super-ultrawide 32:9 keeps its full drawable size");
    expect(1440, 1080, 1440, 1080, "classic 4:3 keeps its full drawable size");
    expect(1024, 768, 1024, 768, "exactly 4:3 keeps its full drawable size");
    expect(1080, 2400, 1080, 2400, "portrait 9:20 renders full viewport with zero bars");
    expect(720, 1280, 720, 1280, "portrait 9:16 renders full viewport with zero bars");
    expect(540, 960, 540, 960, "portrait 540x960 renders full viewport with zero bars");
    expect(768, 1024, 768, 1024, "portrait 3:4 renders full viewport with zero bars");
    expect(1000, 1000, 1000, 1000, "square 1:1 renders full viewport with zero bars");
    expect(800, 800, 800, 800, "square 800x800 renders full viewport with zero bars");
    expect(1, 1000, 1, 1000, "a one pixel wide window keeps its full height");
    expect(0, 100, 0, 100, "an empty window passes through");
    for (const uint32_t width : {320u, 541u, 1079u}) {
        const auto fit = N64c::FitRenderSize(width, 4000);
        check(fit.width == width && fit.height == 4000, "arbitrary portrait window keeps full width and height");
    }
    if (failures)
        return 1;
    std::printf("PASS f3d_fit\n");
    return 0;
}
