/* SPDX-License-Identifier: GPL-3.0-or-later */
/* What the UI stress tests share: a counted check, the hostile floats, a fixed random stream, a
 * renderer that counts what it is handed and a set of borrowed pictures. */
#ifndef UI_STRESS_H
#define UI_STRESS_H

#include <float.h>
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../test_text.h"
#include "motech/render.h"
#include "test_matrix.h"
#include "ui/ui_assets.h"

static long g_checks;
static long g_failures;

/**
 * Counts a check and names it when it fails.
 * @param ok the condition
 * @param format the printf format of the description
 */
__attribute__((format(printf, 2, 3))) static void check(bool ok, const char *format, ...) {
    ++g_checks;
    if (ok)
        return;
    if (++g_failures > 40)
        return;
    char what[200];
    va_list args;
    va_start(args, format);
    Test_TextList(what, sizeof what, format, args);
    va_end(args);
    (void)fprintf(stderr, "FAIL: %s\n", what);
}

/**
 * Prints the count and answers the exit status.
 * @param name the name of the test
 * @return EXIT_SUCCESS when every check held
 */
static int finish(const char *name) {
    (void)printf("%s: %ld checks, %ld failures\n", name, g_checks, g_failures);
    return g_failures ? EXIT_FAILURE : EXIT_SUCCESS;
}

/* The floats no layout, scroll or spacing value should ever be, beside the edges of the ones it may
 * be. */
static const float k_hostile[] = {NAN,     INFINITY, -INFINITY, 1.0e-45f, -1.0e-45f, FLT_MIN,
                                  FLT_MAX, -FLT_MAX, 0.0f,      -0.0f,    1.0f,      -1.0f,
                                  0.5f,    20000.0f, -20000.0f, 1.0e30f};
#define HOSTILE_COUNT (sizeof k_hostile / sizeof k_hostile[0])

static uint32_t g_random = 0x9E3779B9u;

/**
 * The next number of a fixed stream, so a failure repeats.
 * @param below the bound, above zero
 * @return a number below the bound
 */
static uint32_t random_below(uint32_t below) {
    g_random ^= g_random << 13u;
    g_random ^= g_random >> 17u;
    g_random ^= g_random << 5u;
    return below ? g_random % below : 0u;
}

/** What the counting renderer was handed. */
typedef struct Drawn {
    long quads, slices, unfinite;
    long refuse_after; /* refuses every draw past this many, negative for never */
} Drawn;

static int drawn_one(Drawn *d, MoTechRect dst) {
    if (!isfinite(dst.x) || !isfinite(dst.y) || !isfinite(dst.w) || !isfinite(dst.h))
        ++d->unfinite;
    if (d->refuse_after >= 0 && d->quads + d->slices >= d->refuse_after)
        return MOTECH_ERR_FULL;
    return MOTECH_OK;
}

static int fake_quad(void *self, const MoTechQuad *quad) {
    Drawn *d = self;
    const int status = drawn_one(d, quad->dst);
    d->quads += status == MOTECH_OK;
    return status;
}

static int fake_slice(void *self, const MoTech9Slice *slice) {
    Drawn *d = self;
    const int status = drawn_one(d, slice->dst);
    d->slices += status == MOTECH_OK;
    return status;
}

static int fake_begin(void *self, uint32_t w, uint32_t h) {
    (void)self, (void)w, (void)h;
    return MOTECH_OK;
}

static int fake_clear(void *self, MoTechColor color) {
    (void)self, (void)color;
    return MOTECH_OK;
}

static int fake_viewport(void *self, MoTechViewport viewport) {
    (void)self, (void)viewport;
    return MOTECH_OK;
}

static int fake_camera(void *self, const MoTechCamera *camera) {
    (void)self, (void)camera;
    return MOTECH_OK;
}

static int fake_mesh(void *self, const MoTechMesh *mesh) {
    (void)self, (void)mesh;
    return MOTECH_OK;
}

static int fake_end(void *self) {
    (void)self;
    return MOTECH_OK;
}

static int fake_readback(void *self, uint8_t *out, size_t capacity, uint32_t *width,
                         uint32_t *height) {
    (void)self, (void)out, (void)capacity, (void)width, (void)height;
    return MOTECH_ERR_FULL;
}

static MoTechRendererApi fake_renderer(Drawn *drawn) {
    *drawn = (Drawn){.refuse_after = -1};
    return (MoTechRendererApi){.self = drawn,
                               .begin_frame = fake_begin,
                               .clear = fake_clear,
                               .set_viewport = fake_viewport,
                               .set_camera = fake_camera,
                               .draw_quad = fake_quad,
                               .draw_9slice = fake_slice,
                               .draw_mesh = fake_mesh,
                               .end_frame = fake_end,
                               .readback_rgba = fake_readback};
}

/* A menu font of 8 by 10 cells and two banks, every glyph 6 wide. */
static uint8_t g_font_pixels[16 * 8 * 6 * 10 * 4];
static const MoTechImage g_font_image = {16 * 8, 6 * 10, g_font_pixels};
static const MoTechImage *const g_font_banks[2] = {&g_font_image, &g_font_image};

static UI_FontMetrics font_metrics(void) {
    UI_FontMetrics m = {
        .letter_spacing = 1, .line_height = 10, .vertical_offset = 0, .bank_count = 2};
    for (unsigned i = 0; i < UI_FONT_COUNT; ++i)
        m.widths[i] = 6;
    return m;
}

/** Builds assets over small opaque pictures, or stops the test. */
static UI_Assets *borrowed_assets(void) {
    static uint8_t pixels[8 * 8 * 4];
    memset(pixels, 0xFF, sizeof pixels);
    static MoTechImage skins[MWUI_SKIN_COUNT];
    static MoTechImage art[UI_ART_COUNT];
    for (int i = 0; i < MWUI_SKIN_COUNT; ++i)
        skins[i] = (MoTechImage){8, 8, pixels};
    for (int i = 0; i < UI_ART_COUNT; ++i)
        art[i] = (MoTechImage){8, 8, pixels};
    const UI_FontMetrics metrics = font_metrics();
    UI_Assets *assets = nullptr;
    if (UI_AssetsBorrow(skins, g_font_banks, &metrics, art, &assets) != MOTECH_OK) {
        (void)fprintf(stderr, "FAIL: borrowed assets\n");
        exit(EXIT_FAILURE);
    }
    return assets;
}

#endif
