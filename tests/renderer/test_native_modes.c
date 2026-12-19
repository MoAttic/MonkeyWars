/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The GPU backend's shading and presentation modes, read back from the frame: blends, alpha compare, tile shift with
 * wrap, mirror and clamp, the N64 combiner, fog mix, render scale, MSAA and the armed capture. Every expected pixel is
 * worked out by hand from the draws. Needs a device, like test_native_gpu. */
#include "renderer/r_native.h"
#include "sys/sys_public.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { SIZE = 128 };

static int failures;
static void check(bool ok, const char *what) {
    if (!ok) {
        fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
}

typedef struct {
    R_Vertex vertices[4];
    uint32_t indices[6];
} Quad;

/* A quad of clip extent [x0,x1] x [y0,y1] at clip depth z, uv over the whole texture, v = 0 on the top row. */
static void make_quad(Quad *q, float x0, float y0, float x1, float y1, float z, const float c[4]) {
    const float px[4][2] = {{x0, y1}, {x1, y1}, {x1, y0}, {x0, y0}};
    const float uv[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
    for (int i = 0; i < 4; ++i) {
        q->vertices[i] = (R_Vertex){.position = {px[i][0], px[i][1], z}, .uv = {uv[i][0], uv[i][1]}};
        memcpy(q->vertices[i].color, c, sizeof(q->vertices[i].color));
    }
    const uint32_t order[6] = {0, 1, 2, 0, 2, 3};
    memcpy(q->indices, order, sizeof(order));
}
static void fill_draw(R_NativeDraw *draw, const Quad *q, R_MaterialHandle material) {
    R_NativeDrawInit(draw);
    draw->vertices = q->vertices;
    draw->vertex_count = 4;
    draw->indices = q->indices;
    draw->index_count = 6;
    draw->material = material;
}

typedef struct {
    unsigned char *rgb;
    uint32_t w, h;
} Shot;

static R_NativeBuild build;

/* Draws in order into a cleared target and reads the frame back from memory. */
static Shot shoot(const R_NativeDraw *const *draws, size_t count) {
    Shot shot = {0};
    R_CommandList list = {0};
    const float clear[4] = {0, 0, 0, 1};
    R_Begin(&list, clear);
    uint32_t w = 0, h = 0;
    bool ok = Sys_RenderTargetSize(&w, &h);
    ok = ok && R_NativeBuildPasses(&list, &build, draws, count, w, h, clear, R_TEXFILTER_HARDWARE);
    if (ok && build.table_changed) {
        R_Mesh resources = R_NativeBuildResources(&build);
        ok = Sys_UpdateRenderResources(&resources, build.first_new);
    }
    ok = ok && Sys_Render(&list) && Sys_CaptureFrameToMemory(&shot.rgb, &shot.w, &shot.h);
    R_Free(&list);
    check(ok, "the draws render and the frame reads back");
    if (!ok)
        shot.rgb = NULL;
    return shot;
}
static void release(Shot *shot) {
    if (shot->rgb)
        Sys_FreeCapture(shot->rgb);
    shot->rgb = NULL;
}
/* The pixel at a fraction of the whole frame. */
static void expect(const Shot *s, float fx, float fy, int r, int g, int b, int tolerance, const char *what) {
    if (!s->rgb)
        return;
    const unsigned x = (unsigned)(fx * (float)s->w), y = (unsigned)(fy * (float)s->h);
    const unsigned char *p = s->rgb + ((size_t)y * s->w + x) * 3u;
    const bool ok = abs(p[0] - r) <= tolerance && abs(p[1] - g) <= tolerance && abs(p[2] - b) <= tolerance;
    if (!ok)
        fprintf(stderr, "  %s at (%u,%u): got %02x%02x%02x, want %02x%02x%02x\n", what, x, y, p[0], p[1], p[2], r, g, b);
    check(ok, what);
}
/* The frame fraction of a point at fraction f across the quad that runs -0.75 to 0.75 in clip space. */
static float in_quad(float f) { return 0.125f + 0.75f * f; }

static R_MaterialDef flat_def(void) {
    R_MaterialDef def = R_MaterialDefault(R_TEXTURE_NONE);
    def.state.depth_test = false;
    def.state.depth_write = false;
    return def;
}

static void test_blends(void) {
    const float grey[4] = {0.5f, 0.5f, 0.5f, 1.0f};
    Quad back, over;
    make_quad(&back, -1.0f, -1.0f, 1.0f, 1.0f, 0.0f, grey);
    R_MaterialDef base = flat_def();
    const R_MaterialHandle base_material = R_RegisterMaterial(&base);
    R_NativeDraw back_draw, over_draw;
    fill_draw(&back_draw, &back, base_material);
    struct {
        uint32_t mode;
        float src[4];
        int want[3];
        const char *what;
    } cases[] = {
        {R_BLEND_MULTIPLY, {1.0f, 0.5f, 0.0f, 1.0f}, {128, 64, 0}, "multiply blend scales the destination by the source"},
        {R_BLEND_MODULATE2X, {0.5f, 0.25f, 1.0f, 1.0f}, {128, 64, 255}, "2x modulate doubles source times destination"},
        {R_BLEND_SCREEN, {0.5f, 0.5f, 0.5f, 1.0f}, {191, 191, 191}, "screen blend brightens the destination"},
        {R_BLEND_ADDITIVE, {0.5f, 0.0f, 0.0f, 1.0f}, {255, 128, 128}, "additive blend adds the source"},
        {R_BLEND_ALPHA, {1.0f, 0.0f, 0.0f, 0.5f}, {191, 64, 64}, "alpha blend mixes by the source alpha"},
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        R_MaterialDef def = flat_def();
        def.state.blend_mode = cases[i].mode;
        make_quad(&over, -0.5f, -0.5f, 0.5f, 0.5f, 0.0f, cases[i].src);
        fill_draw(&over_draw, &over, R_RegisterMaterial(&def));
        const R_NativeDraw *draws[2] = {&back_draw, &over_draw};
        Shot s = shoot(draws, 2);
        expect(&s, 0.5f, 0.5f, cases[i].want[0], cases[i].want[1], cases[i].want[2], 3, cases[i].what);
        expect(&s, 0.1f, 0.1f, 128, 128, 128, 2, "the background is untouched outside the blended quad");
        release(&s);
    }
}

static unsigned count_lit(const Shot *s, float x0, float y0, float x1, float y1, unsigned *total) {
    unsigned lit = 0, all = 0;
    if (!s->rgb)
        return 0;
    for (unsigned y = (unsigned)(y0 * (float)s->h); y < (unsigned)(y1 * (float)s->h); ++y)
        for (unsigned x = (unsigned)(x0 * (float)s->w); x < (unsigned)(x1 * (float)s->w); ++x, ++all)
            lit += s->rgb[((size_t)y * s->w + x) * 3u] > 128;
    *total = all;
    return lit;
}

static void test_alpha_compare(void) {
    const float low[4] = {1, 1, 1, 0.3f}, high[4] = {1, 1, 1, 0.7f}, none[4] = {1, 1, 1, 0.0f}, full[4] = {1, 1, 1, 1.0f},
                half[4] = {1, 1, 1, 0.5f};
    struct {
        uint32_t compare;
        const float *color;
        bool drawn;
        const char *what;
    } cases[] = {
        {R_ALPHA_COMPARE_THRESHOLD, low, false, "threshold drops alpha below the cutoff"},
        {R_ALPHA_COMPARE_THRESHOLD, high, true, "threshold keeps alpha above the cutoff"},
        {R_ALPHA_COMPARE_LESS, low, true, "less keeps alpha below the cutoff"},
        {R_ALPHA_COMPARE_LESS, high, false, "less drops alpha above the cutoff"},
        {R_ALPHA_COMPARE_DITHER, full, true, "dither keeps full alpha"},
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        R_MaterialDef def = flat_def();
        def.state.alpha_compare = cases[i].compare;
        def.state.alpha_cutoff = 0.5f;
        Quad quad;
        make_quad(&quad, -0.75f, -0.75f, 0.75f, 0.75f, 0.0f, cases[i].color);
        R_NativeDraw draw;
        fill_draw(&draw, &quad, R_RegisterMaterial(&def));
        const R_NativeDraw *draws[1] = {&draw};
        Shot s = shoot(draws, 1);
        expect(&s, 0.5f, 0.5f, cases[i].drawn ? 255 : 0, cases[i].drawn ? 255 : 0, cases[i].drawn ? 255 : 0, 2, cases[i].what);
        release(&s);
    }
    /* The noise compare keeps about alpha of the pixels: none of them at alpha 0, about half at 0.5. */
    R_MaterialDef dither = flat_def();
    dither.state.alpha_compare = R_ALPHA_COMPARE_DITHER;
    const R_MaterialHandle dither_material = R_RegisterMaterial(&dither);
    Quad quad;
    R_NativeDraw draw;
    const R_NativeDraw *draws[1] = {&draw};
    unsigned total = 0;
    make_quad(&quad, -0.75f, -0.75f, 0.75f, 0.75f, 0.0f, none);
    fill_draw(&draw, &quad, dither_material);
    Shot s = shoot(draws, 1);
    unsigned lit = count_lit(&s, 0.2f, 0.2f, 0.8f, 0.8f, &total);
    check(total && lit * 20u < total, "dither at alpha 0 keeps almost no pixel");
    release(&s);
    make_quad(&quad, -0.75f, -0.75f, 0.75f, 0.75f, 0.0f, half);
    fill_draw(&draw, &quad, dither_material);
    s = shoot(draws, 1);
    lit = count_lit(&s, 0.2f, 0.2f, 0.8f, 0.8f, &total);
    check(total && lit * 100u > total * 30u && lit * 100u < total * 70u, "dither at alpha 0.5 keeps about half the pixels");
    release(&s);
}

static void test_tile_shift(void) {
    const float white[4] = {1, 1, 1, 1};
    const uint8_t texels[16] = {255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 255, 255, 0, 255};
    const R_TextureHandle texture = R_RegisterTexture(2, 2, texels);
    Quad quad;
    make_quad(&quad, -0.75f, -0.75f, 0.75f, 0.75f, 0.0f, white);
    struct {
        uint32_t wrap, shift;
        float f;
        int want[3];
        const char *what;
    } cases[] = {
        {R_WRAP_CLAMP, 0, 0.75f, {0, 255, 0}, "no shift reads the green texel at three quarters"},
        {R_WRAP_CLAMP, 1, 0.75f, {255, 0, 0}, "a right shift of one halves the coordinate to the red texel"},
        {R_WRAP_REPEAT, 15, 0.375f, {0, 255, 0}, "a left shift of one doubles the coordinate to the green texel"},
        {R_WRAP_REPEAT, 15, 0.875f, {0, 255, 0}, "repeat wraps a doubled coordinate of 1.75 to the green texel"},
        {R_WRAP_MIRROR, 15, 0.875f, {255, 0, 0}, "mirror folds a doubled coordinate of 1.75 to the red texel"},
        {R_WRAP_CLAMP, 15, 0.875f, {0, 255, 0}, "clamp holds a doubled coordinate of 1.75 on the green texel"},
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        R_MaterialDef def = R_MaterialDefault(texture);
        def.state.depth_test = false;
        def.state.sampler.wrap_u = def.state.sampler.wrap_v = cases[i].wrap;
        def.state.tile_shift_s = cases[i].shift;
        R_NativeDraw draw;
        fill_draw(&draw, &quad, R_RegisterMaterial(&def));
        const R_NativeDraw *draws[1] = {&draw};
        Shot s = shoot(draws, 1);
        expect(&s, in_quad(cases[i].f), in_quad(0.25f), cases[i].want[0], cases[i].want[1], cases[i].want[2], 2, cases[i].what);
        release(&s);
    }
}

static void test_combiner(void) {
    const float shade[4] = {0.2f, 0.4f, 0.6f, 1.0f};
    Quad quad;
    make_quad(&quad, -0.75f, -0.75f, 0.75f, 0.75f, 0.0f, shade);
    R_MaterialDef def = flat_def();
    def.state.combiner_mode = R_COMBINER_N64;
    def.state.prim_color[0] = 1.0f;
    def.state.prim_color[1] = 0.5f;
    def.state.prim_color[3] = 1.0f;
    def.state.env_color[0] = def.state.env_color[1] = def.state.env_color[2] = 0.1f;
    def.state.env_color[3] = 1.0f;
    /* One cycle: (texel - 0) * prim + 0 with the white fallback texture, so the colour is the primitive colour. */
    def.state.combine[R_COMBINE_SLOT(0, 0, 0)] = R_CI_TEXEL;
    def.state.combine[R_COMBINE_SLOT(0, 0, 1)] = R_CI_ZERO;
    def.state.combine[R_COMBINE_SLOT(0, 0, 2)] = R_CI_PRIM;
    def.state.combine[R_COMBINE_SLOT(0, 0, 3)] = R_CI_ZERO;
    def.state.combine[R_COMBINE_SLOT(0, 1, 0)] = R_CI_ONE;
    def.state.combine[R_COMBINE_SLOT(0, 1, 1)] = R_CI_ZERO;
    def.state.combine[R_COMBINE_SLOT(0, 1, 2)] = R_CI_ONE;
    def.state.combine[R_COMBINE_SLOT(0, 1, 3)] = R_CI_ZERO;
    R_NativeDraw draw;
    fill_draw(&draw, &quad, R_RegisterMaterial(&def));
    const R_NativeDraw *draws[1] = {&draw};
    Shot s = shoot(draws, 1);
    expect(&s, 0.5f, 0.5f, 255, 128, 0, 3, "one cycle combiner gives texel times primitive colour");
    release(&s);
    /* Two cycles: shade first, then (combined - 0) * prim + env. */
    R_MaterialDef two = def;
    two.state.two_cycle = true;
    two.state.combine[R_COMBINE_SLOT(0, 0, 0)] = R_CI_SHADE;
    two.state.combine[R_COMBINE_SLOT(0, 0, 1)] = R_CI_ZERO;
    two.state.combine[R_COMBINE_SLOT(0, 0, 2)] = R_CI_ONE;
    two.state.combine[R_COMBINE_SLOT(0, 0, 3)] = R_CI_ZERO;
    two.state.combine[R_COMBINE_SLOT(1, 0, 0)] = R_CI_COMBINED;
    two.state.combine[R_COMBINE_SLOT(1, 0, 1)] = R_CI_ZERO;
    two.state.combine[R_COMBINE_SLOT(1, 0, 2)] = R_CI_PRIM;
    two.state.combine[R_COMBINE_SLOT(1, 0, 3)] = R_CI_ENV;
    two.state.combine[R_COMBINE_SLOT(1, 1, 0)] = R_CI_COMBINED;
    two.state.combine[R_COMBINE_SLOT(1, 1, 1)] = R_CI_ZERO;
    two.state.combine[R_COMBINE_SLOT(1, 1, 2)] = R_CI_ONE;
    two.state.combine[R_COMBINE_SLOT(1, 1, 3)] = R_CI_ZERO;
    fill_draw(&draw, &quad, R_RegisterMaterial(&two));
    s = shoot(draws, 1);
    expect(&s, 0.5f, 0.5f, 77, 77, 26, 3, "two cycle combiner reads the first cycle as combined");
    release(&s);
}

static void test_fog_mix(void) {
    const float red[4] = {1, 0, 0, 1}, grey[4] = {0.5f, 0.5f, 0.5f, 1.0f};
    Quad back, quad;
    make_quad(&back, -1.0f, -1.0f, 1.0f, 1.0f, 0.5f, grey);
    make_quad(&quad, -0.5f, -0.5f, 0.5f, 0.5f, 0.0f, red);
    R_MaterialDef backdef = flat_def();
    R_NativeDraw back_draw, draw;
    fill_draw(&back_draw, &back, R_RegisterMaterial(&backdef));
    struct {
        uint32_t mix;
        bool blend;
        int want[3];
        const char *what;
    } cases[] = {
        {R_FOG_MIX_COLOR, false, {128, 0, 128}, "colour fog mixes red toward the blue fog colour"},
        {R_FOG_MIX_TO_BLACK, false, {128, 0, 0}, "to black fog fades red toward black"},
        {R_FOG_MIX_ALPHA, true, {191, 64, 64}, "alpha fog fades the alpha and keeps the colour"},
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        R_MaterialDef def = flat_def();
        if (cases[i].blend)
            def.state.blend_mode = R_BLEND_ALPHA;
        fill_draw(&draw, &quad, R_RegisterMaterial(&def));
        /* Clip depth 0 encodes to 0.5, so linear fog from 0 to 1 is a factor of one half. */
        draw.fog = (R_FogState){.enabled = true, .mode = R_FOG_LINEAR_DEPTH, .color = {0, 0, 1, 1}, .near_plane = 0.0f,
                                .far_plane = 1.0f, .mix = cases[i].mix};
        const R_NativeDraw *draws[2] = {&back_draw, &draw};
        Shot s = shoot(draws, 2);
        expect(&s, 0.5f, 0.5f, cases[i].want[0], cases[i].want[1], cases[i].want[2], 4, cases[i].what);
        release(&s);
    }
}

static unsigned count_between(const Shot *s) {
    unsigned n = 0;
    if (!s->rgb)
        return 0;
    for (size_t i = 0; i < (size_t)s->w * s->h; ++i) {
        const unsigned char v = s->rgb[i * 3u];
        n += v > 20 && v < 235;
    }
    return n;
}

static void test_scale_and_msaa(void) {
    const float white[4] = {1, 1, 1, 1};
    R_MaterialDef def = flat_def();
    const R_MaterialHandle material = R_RegisterMaterial(&def);
    Quad quad;
    make_quad(&quad, -0.5f, -0.5f, 0.5f, 0.5f, 0.0f, white);
    R_NativeDraw draw;
    fill_draw(&draw, &quad, material);
    const R_NativeDraw *draws[1] = {&draw};
    uint32_t base_w = 0, base_h = 0;
    check(Sys_RenderTargetSize(&base_w, &base_h), "the render target size reads");
    check(Sys_SetRenderScale(2.0f) && Sys_GetRenderScale() == 2.0f, "a render scale of two is taken");
    uint32_t w = 0, h = 0;
    check(Sys_RenderTargetSize(&w, &h) && w == base_w * 2u && h == base_h * 2u, "the target is twice the window");
    Shot s = shoot(draws, 1);
    check(s.rgb && s.w == w && s.h == h, "the capture is the scaled target");
    expect(&s, 0.5f, 0.5f, 255, 255, 255, 2, "the quad draws at the scaled size");
    expect(&s, 0.1f, 0.1f, 0, 0, 0, 2, "the clear colour shows outside the quad at the scaled size");
    release(&s);
    check(Sys_SetRenderSize(160, 90), "a fixed render size is taken");
    check(Sys_RenderTargetSize(&w, &h) && w == 160 && h == 90, "the fixed size wins over the scale");
    s = shoot(draws, 1);
    check(s.rgb && s.w == 160 && s.h == 90, "the capture is the fixed size");
    expect(&s, 0.5f, 0.5f, 255, 255, 255, 2, "the quad draws at the fixed size");
    release(&s);
    check(!Sys_SetRenderScale(0.0f) && !Sys_SetRenderScale(NAN), "a zero or non finite scale is refused");
    check(!Sys_SetRenderSize(10, 0), "half a fixed size is refused");
    check(Sys_SetRenderScale(1.0f), "the scale goes back to one");
    check(Sys_RenderTargetSize(&w, &h) && w == base_w && h == base_h, "scale one follows the window again");

    /* A slanted triangle: its edge pixels are pure without MSAA and partial with it. */
    const R_Vertex tri[3] = {{.position = {-0.8f, -0.8f, 0.0f}, .color = {1, 1, 1, 1}},
                             {.position = {0.8f, -0.5f, 0.0f}, .color = {1, 1, 1, 1}},
                             {.position = {-0.2f, 0.8f, 0.0f}, .color = {1, 1, 1, 1}}};
    const uint32_t order[3] = {0, 1, 2};
    R_NativeDraw tri_draw;
    R_NativeDrawInit(&tri_draw);
    tri_draw.vertices = tri;
    tri_draw.vertex_count = 3;
    tri_draw.indices = order;
    tri_draw.index_count = 3;
    tri_draw.material = material;
    const R_NativeDraw *tri_draws[1] = {&tri_draw};
    s = shoot(tri_draws, 1);
    check(count_between(&s) == 0, "without MSAA the triangle edge is pure");
    release(&s);
    if (Sys_MsaaSupported(4)) {
        check(Sys_SetMsaa(4) && Sys_GetMsaa() == 4, "four samples are taken");
        s = shoot(tri_draws, 1);
        check(count_between(&s) > 0, "with MSAA the triangle edge has partial pixels");
        release(&s);
        check(Sys_SetMsaa(1) && Sys_GetMsaa() == 1, "MSAA goes back to off");
    } else {
        puts("test_native_modes: 4 samples not supported here, MSAA edge check skipped");
    }
    check(!Sys_SetMsaa(3), "a sample count of three is refused");
}

static void test_armed_capture(void) {
    const float blue[4] = {0, 0, 1, 1};
    R_MaterialDef def = flat_def();
    Quad quad;
    make_quad(&quad, -0.75f, -0.75f, 0.75f, 0.75f, 0.0f, blue);
    R_NativeDraw draw;
    fill_draw(&draw, &quad, R_RegisterMaterial(&def));
    const R_NativeDraw *draws[1] = {&draw};
    check(Sys_ArmCapture() && Sys_CapturePending(), "a capture arms");
    Shot s = shoot(draws, 1);
    unsigned char *armed = NULL;
    uint32_t aw = 0, ah = 0;
    bool got = false;
    for (unsigned tries = 0; tries < 2000 && !got; ++tries) {
        got = Sys_ReadArmedCapture(&armed, &aw, &ah);
        if (!got)
            Sys_Sleep(1);
    }
    check(got && aw == s.w && ah == s.h, "the armed capture reads once the frame is done and has the frame size");
    if (got && s.rgb)
        check(memcmp(armed, s.rgb, (size_t)aw * ah * 3u) == 0, "the armed capture equals the direct readback");
    if (armed)
        Sys_FreeCapture(armed);
    check(!Sys_CapturePending(), "nothing is pending after the read");
    release(&s);
}

static void test_tint_and_overrides(void) {
    const float red[4] = {1, 0, 0, 1}, white[4] = {1, 1, 1, 1};
    Quad quad;
    make_quad(&quad, -0.75f, -0.75f, 0.75f, 0.75f, 0.0f, red);
    R_MaterialDef tinted = flat_def();
    tinted.state.tint_color[2] = 1.0f;
    tinted.state.tint_amount = 0.5f;
    R_NativeDraw draw;
    fill_draw(&draw, &quad, R_RegisterMaterial(&tinted));
    const R_NativeDraw *draws[1] = {&draw};
    Shot s = shoot(draws, 1);
    expect(&s, 0.5f, 0.5f, 128, 0, 128, 3, "a half tint toward blue mixes red with blue");
    release(&s);
    R_MaterialDef bad = tinted;
    bad.state.tint_amount = 1.5f;
    check(!R_ValidateDrawState(&bad.state), "a tint amount past one is refused");

    /* Animated combiner colours ride on the draw and register no new material. */
    make_quad(&quad, -0.75f, -0.75f, 0.75f, 0.75f, 0.0f, white);
    R_MaterialDef n64 = flat_def();
    n64.state.combiner_mode = R_COMBINER_N64;
    n64.state.combine[R_COMBINE_SLOT(0, 0, 0)] = R_CI_TEXEL;
    n64.state.combine[R_COMBINE_SLOT(0, 0, 1)] = R_CI_ZERO;
    n64.state.combine[R_COMBINE_SLOT(0, 0, 2)] = R_CI_PRIM;
    n64.state.combine[R_COMBINE_SLOT(0, 0, 3)] = R_CI_ENV;
    n64.state.combine[R_COMBINE_SLOT(0, 1, 0)] = R_CI_ONE;
    n64.state.combine[R_COMBINE_SLOT(0, 1, 2)] = R_CI_ONE;
    fill_draw(&draw, &quad, R_RegisterMaterial(&n64));
    const size_t materials = R_RegistryMaterialCount();
    draw.override_colors = true;
    draw.prim_color[1] = 1.0f;
    draw.prim_color[3] = 1.0f;
    s = shoot(draws, 1);
    expect(&s, 0.5f, 0.5f, 0, 255, 0, 3, "a per draw primitive colour of green gives green");
    release(&s);
    for (unsigned frame = 0; frame < 8; ++frame) {
        draw.prim_color[0] = (float)frame / 8.0f;
        draw.env_color[2] = 0.25f;
        s = shoot(draws, 1);
        release(&s);
    }
    draw.prim_color[0] = 1.0f;
    draw.prim_color[1] = 0.0f;
    draw.env_color[0] = draw.env_color[1] = draw.env_color[2] = 0.0f;
    s = shoot(draws, 1);
    expect(&s, 0.5f, 0.5f, 255, 0, 0, 3, "the last animated colour is the one drawn");
    release(&s);
    check(R_RegistryMaterialCount() == materials, "animated colours on the draw register no new material");
    draw.prim_color[0] = NAN;
    check(!R_ValidateNativeDraw(&draw), "a non finite override colour is refused");
}

/* Nothing here depends on the frame rate or the resolution. A target the device cannot make fails the
 * frame cleanly and the same size is not tried again every frame, and thousands of frames in a row change nothing. */
static void test_limits(void) {
    const float white[4] = {1, 1, 1, 1};
    R_MaterialDef def = flat_def();
    Quad quad;
    make_quad(&quad, -0.5f, -0.5f, 0.5f, 0.5f, 0.0f, white);
    R_NativeDraw draw;
    fill_draw(&draw, &quad, R_RegisterMaterial(&def));
    const R_NativeDraw *draws[1] = {&draw};
    check(Sys_SetRenderSize(100000, 64), "a render size of 100000 by 64 is taken as a request");
    R_CommandList list = {0};
    const float clear[4] = {0, 0, 0, 1};
    bool any_ok = false;
    for (unsigned frame = 0; frame < 50; ++frame) {
        R_BeginKeep(&list, clear);
        uint32_t w = 0, h = 0;
        if (Sys_RenderTargetSize(&w, &h) && R_NativeBuildPasses(&list, &build, draws, 1, w, h, clear, R_TEXFILTER_HARDWARE) &&
            Sys_Render(&list))
            any_ok = true;
    }
    check(!any_ok || Sys_RenderTargetSize(&(uint32_t){0}, &(uint32_t){0}), "an oversize target neither crashes nor wedges");
    check(Sys_SetRenderSize(0, 0), "the fixed size clears");
    check(Sys_SetRenderScale(1.0f), "the scale is one");
    /* Many frames in a row, as a loop at a very high frame rate runs them. The list keeps its pass array, so after the
     * first frame the loop allocates nothing of its own. */
    unsigned drawn = 0;
    for (unsigned frame = 0; frame < 2000; ++frame) {
        R_BeginKeep(&list, clear);
        uint32_t w = 0, h = 0;
        if (Sys_RenderTargetSize(&w, &h) && R_NativeBuildPasses(&list, &build, draws, 1, w, h, clear, R_TEXFILTER_HARDWARE) &&
            Sys_Render(&list))
            ++drawn;
        if (frame == 0)
            check(list.pass_capacity > 0, "the first frame grew the pass array");
    }
    check(drawn == 2000, "two thousand frames in a row all draw");
    const R_Pass *kept = list.passes;
    R_BeginKeep(&list, clear);
    check(list.passes == kept && list.pass_count == 0, "R_BeginKeep keeps the pass array and empties the list");
    R_Free(&list);
    Shot s = shoot(draws, 1);
    expect(&s, 0.5f, 0.5f, 255, 255, 255, 2, "the frame after the long run still draws right");
    release(&s);
}

static void test_sys_calls(void) {
    Sys_MonitorInfo monitors[4];
    size_t count = 0;
    char renderer[64] = "", adapter[64] = "";
    check(Sys_GetTopology(monitors, 4, &count, renderer, sizeof(renderer), adapter, sizeof(adapter)) && count >= 1,
          "the topology lists at least one monitor");
    check(Sys_GetTopology(NULL, 0, &count, NULL, 0, NULL, 0) && count >= 1, "the monitor count reads with no array");
    float applied = 0.0f;
    char error[256] = "";
    check(!Sys_ApplyDisplay(&(Sys_DisplayRequest){.scale = -1.0f}, &applied, error, sizeof(error)) && error[0],
          "a bad scale is refused with error text");
    check(applied == Sys_GetRenderScale(), "a refused change reports the scale still in force");
    uint32_t w0 = 0, h0 = 0, w1 = 0, h1 = 0;
    check(Sys_VideoSize(&w0, &h0), "the window size reads");
    const bool applied_ok = Sys_ApplyDisplay(&(Sys_DisplayRequest){.width = 96, .height = 96, .scale = 1.0f}, &applied,
                                             error, sizeof(error));
    check(Sys_VideoSize(&w1, &h1), "the window size reads after the change");
    if (applied_ok)
        check(w1 == 96 && h1 == 96 && applied == 1.0f, "an applied display has the asked size");
    else
        check(w1 == w0 && h1 == h0 && error[0], "a failed display change keeps the old window and says why");
    char text[64] = "x";
    Sys_GetLastError(text, sizeof(text));
    Sys_SetAudioDeviceHook(NULL, NULL);
    (void)Sys_Present(); /* an offscreen target has no swapchain to show, so this may be false */
}

int main(void) {
    const Sys_Config config = {.application_id = "rage-renderer-modes-test",
                               .window_title = "Native modes device test",
                               .width = SIZE,
                               .height = SIZE};
    if (!Sys_Init(&config))
        return EXIT_FAILURE;
    R_RegistryClear();
    test_blends();
    test_alpha_compare();
    test_tile_shift();
    test_combiner();
    test_fog_mix();
    test_scale_and_msaa();
    test_armed_capture();
    test_tint_and_overrides();
    test_limits();
    test_sys_calls();
    R_NativeBuildRelease(&build);
    Sys_Shutdown();
    if (failures) {
        fprintf(stderr, "native modes device test: %d failures\n", failures);
        return EXIT_FAILURE;
    }
    puts("native modes device test: all modes read back as expected");
    return EXIT_SUCCESS;
}
