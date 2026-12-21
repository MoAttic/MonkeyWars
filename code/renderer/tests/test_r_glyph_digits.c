/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The digits 0 to 9 and the numbers of the HUD (health, ammo, the score line): a glyph the native draw takes is placed by
 * its exact rectangle, so the digits of one number sit one advance apart and keep one width at every picture size and
 * text scale. The guest's rectangle is rounded to quarter pixels, which moves a glyph by up to an eighth of a pixel and
 * makes the spacing of a line of digits uneven (the owner's kerning report). */
#include "renderer/r_glyph.h"
#include "renderer/r_render.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static int failed;
static void check(int ok, const char *what) {
    if (!ok) {
        fprintf(stderr, "FAIL: %s\n", what);
        failed = 1;
    }
}

/* The pen of a line: the cell of a digit is TILE texels wide at the text scale, and a digit advances one cell. */
enum { TILE = 24, CELLS = 12 };

static void line(const char *number, float x, float y, float scale, int exact, float *left, float *width, int *count) {
    int n = 0;
    float pen = x;
    for (const char *c = number; *c; ++c) {
        R_GlyphSubmitFn glyph;
        memset(&glyph, 0, sizeof glyph);
        const float cell = (float)TILE * scale;
        /* the guest's rectangle: the pen and the cell rounded to quarter pixels, the way OnScreen_DrawScaledIntensityTexture does */
        glyph.xl = (int32_t)floorf(pen * 4.0f + 0.5f);
        glyph.xh = (int32_t)floorf((pen + cell) * 4.0f + 0.5f);
        glyph.yl = (int32_t)floorf(y * 4.0f + 0.5f);
        glyph.yh = (int32_t)floorf((y + cell) * 4.0f + 0.5f);
        if (exact) {
            glyph.fx = pen;
            glyph.fy = y;
            glyph.fw = cell;
            glyph.fh = cell;
        }
        float rect[4];
        R_GlyphQuadRect(&glyph, rect);
        left[n] = rect[0];
        width[n] = rect[2];
        ++n;
        pen += cell;
    }
    *count = n;
}

static float spread(const float *v, int n) {
    float lo = v[1] - v[0], hi = lo;
    for (int i = 1; i + 1 < n; ++i) {
        const float d = v[i + 1] - v[i];
        if (d < lo) lo = d;
        if (d > hi) hi = d;
    }
    return hi - lo;
}

static float widths_spread(const float *w, int n) {
    float lo = w[0], hi = w[0];
    for (int i = 1; i < n; ++i) {
        if (w[i] < lo) lo = w[i];
        if (w[i] > hi) hi = w[i];
    }
    return hi - lo;
}

/* The digits of a number submitted to the renderer on the picture the HUD runs on, widescreen or not: the vertex x of each digit
 * is its pen in the colour image's design space, so the digits are one advance apart whatever the picture's aspect. */
static void native_line(const char *number, float ref_w, float ref_h, float scale, int widescreen) {
    static const uint8_t texels[8] = {0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F};
    const float cell = (float)TILE * scale;
    float x_left[CELLS], x_right[CELLS];
    int n = 0;
    R_RenderSetWidescreen(widescreen != 0);
    for (const char *c = number; *c; ++c) {
        const float pen = ref_w * 0.0731f + 0.37f + (float)n * cell;
        R_GlyphSubmitFn glyph;
        memset(&glyph, 0, sizeof glyph);
        glyph.texels = texels;
        glyph.width = 8;
        glyph.height = 2;
        glyph.xl = (int32_t)floorf(pen * 4.0f + 0.5f);
        glyph.xh = (int32_t)floorf((pen + cell) * 4.0f + 0.5f);
        glyph.yl = 40;
        glyph.yh = 120;
        glyph.dsdx = 1024;
        glyph.dtdy = 1024;
        glyph.env_alpha = 255;
        glyph.ref_width = (int32_t)ref_w;
        glyph.ref_height = (int32_t)ref_h;
        glyph.fx = pen;
        glyph.fy = 10.0f;
        glyph.fw = cell;
        glyph.fh = cell;
        check(R_GlyphSubmit != NULL, "the renderer installs the glyph submit");
        const uint64_t id = R_GlyphSubmit ? R_GlyphSubmit(&glyph) : 0;
        check(id != 0, "a digit is drawn natively, widescreen or not");
        const R_Draw *draw = id ? R_RenderDrawAcquire(id) : NULL;
        check(draw != NULL && draw->vertex_count == 4, "a digit is one quad");
        if (draw && draw->vertex_count == 4 && n < CELLS) {
            x_left[n] = (draw->vertices[0].position[0] + 1.0f) * 0.5f * ref_w;
            x_right[n] = (draw->vertices[1].position[0] + 1.0f) * 0.5f * ref_w;
            n++;
        }
        if (id) R_RenderDrawPut(id);
    }
    for (int i = 0; i < n; ++i) {
        const float want = ref_w * 0.0731f + 0.37f + (float)i * cell;
        check(fabsf(x_left[i] - want) < 2e-3f, "the quad starts at the exact pen");
        check(fabsf((x_right[i] - x_left[i]) - cell) < 2e-3f, "the quad keeps the cell width");
    }
    check(n < 3 || spread(x_left, n) < 2e-3f, "the native digits sit one advance apart");
    R_RenderSetWidescreen(false);
}

int main(void) {
    /* the colour images of the pictures the HUD runs on: 4:3 match, 16:9, ultrawide and a split screen quarter */
    static const float pictures[][2] = {{480, 360}, {640, 360}, {840, 360}, {240, 180}};
    static const float scales[] = {0.7f, 0.8333f, 1.0f, 1.1f, 1.3333f};
    static const char *const numbers[] = {"0123456789", "9876543210", "100", "9999", "0", "1234567890", "5050"};
    int uneven_quarter = 0;
    for (size_t p = 0; p < sizeof pictures / sizeof pictures[0]; ++p) {
        for (size_t s = 0; s < sizeof scales / sizeof scales[0]; ++s) {
            for (size_t k = 0; k < sizeof numbers / sizeof numbers[0]; ++k) {
                float left[CELLS], width[CELLS], qleft[CELLS], qwidth[CELLS];
                int n = 0, qn = 0;
                const float x = pictures[p][0] * 0.0731f + 0.37f, y = pictures[p][1] * 0.0917f + 0.11f;
                line(numbers[k], x, y, scales[s], 1, left, width, &n);
                line(numbers[k], x, y, scales[s], 0, qleft, qwidth, &qn);
                check(n == (int)strlen(numbers[k]) && qn == n, "a glyph for every digit");
                for (int i = 0; i < n; ++i) {
                    const float want = x + (float)i * (float)TILE * scales[s];
                    check(fabsf(left[i] - want) < 1e-3f, "an exact glyph sits at its pen");
                    check(fabsf(width[i] - (float)TILE * scales[s]) < 1e-4f, "an exact glyph keeps its cell width");
                }
                if (n > 2) {
                    check(spread(left, n) < 1e-3f, "the exact digits sit one advance apart");
                    check(widths_spread(width, n) < 1e-4f, "the exact digits have one width");
                    if (spread(qleft, n) > 0.1f || widths_spread(qwidth, n) > 0.1f) uneven_quarter++;
                }
            }
        }
    }
    for (size_t p = 0; p < sizeof pictures / sizeof pictures[0]; ++p)
        for (size_t s = 0; s < sizeof scales / sizeof scales[0]; ++s)
            for (size_t k = 0; k < sizeof numbers / sizeof numbers[0]; ++k) {
                native_line(numbers[k], pictures[p][0], pictures[p][1], scales[s], 0);
                native_line(numbers[k], pictures[p][0], pictures[p][1], scales[s], 1);
            }
    /* the quarter pixel edges are what made the spacing uneven: some line must show it, or this test says nothing */
    check(uneven_quarter > 0, "the guest's quarter pixel edges move digits unevenly at some size");
    if (!failed) puts("glyph_digits: ok");
    return failed;
}
