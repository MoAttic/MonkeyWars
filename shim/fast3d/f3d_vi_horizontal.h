/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef N64C_F3D_VI_HORIZONTAL_H
#define N64C_F3D_VI_HORIZONTAL_H

#include <stdint.h>

enum { N64C_VI_TICKS = 640, N64C_VI_X_ONE = 1024 };

typedef struct {
    uint32_t left, right;    /* Half-open interval in the VI's 640 horizontal sample ticks. */
    uint32_t source, step;   /* X sample at left and its increment, both with 10 fraction bits. */
} N64cF3dViHorizontal;

static inline int n64c_f3d_vi_is_pal(uint32_t v_sync)
{
    return (v_sync % 1024) > (525 + 25);
}

static inline uint32_t n64c_f3d_vi_raster_height(uint32_t v_sync, uint32_t control)
{
    const uint32_t field_lines = n64c_f3d_vi_is_pal(v_sync) ? 288 : 240;
    const unsigned serrate = control / 64 % 2;
    return field_lines << serrate;
}

static inline N64cF3dViHorizontal n64c_f3d_vi_horizontal(uint32_t h_start, uint32_t x_scale, uint32_t v_sync)
{
    /* The full VI aperture starts at a different timing tick for PAL. Unclipped edges are blanked. */
    const int zero = n64c_f3d_vi_is_pal(v_sync) ? 128 : 108;
    const int first = (int)((h_start >> 16) % 1024) - zero;
    const int last = (int)(h_start % 1024) - zero;
    const int left = first < 0 ? 0 : first + 8;
    const int right = last > N64C_VI_TICKS ? N64C_VI_TICKS : last - 7;
    const uint32_t step = x_scale % 4096;
    N64cF3dViHorizontal scanout = {0, 0, 0, 0};
    if (step && v_sync % 1024 && right > left) {
        scanout.left = left;
        scanout.right = right;
        scanout.source = (x_scale >> 16) % 4096 + (left - first) * step;
        scanout.step = step;
    }
    return scanout;
}

static inline N64cF3dViHorizontal n64c_f3d_vi_fit_horizontal(N64cF3dViHorizontal axis, uint32_t width)
{
    if (!axis.step)
        return axis;
    const uint64_t end = (uint64_t)width * N64C_VI_X_ONE;
    const uint64_t samples = axis.source < end ? (end - axis.source + axis.step - 1) / axis.step : 0;
    if (samples < axis.right - axis.left)
        axis.right = axis.left + (uint32_t)samples;
    return axis;
}

#endif
