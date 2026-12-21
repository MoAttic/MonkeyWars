/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef R_TEXRECT_H
#define R_TEXRECT_H
#include <stdint.h>

/* Native textured rectangles use quarter pixels and signed texture coordinates. */
enum { R_RECT_FILTER_LINEAR = 1 };
typedef struct {
    uint32_t texture;
    uint32_t left, top, right, bottom;
    int32_t s, t, dsdx, dtdy;
    uint32_t rgba, flags, role;
} R_TexRect;
#endif
