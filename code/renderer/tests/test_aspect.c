/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Perspective draws keep square world pixels on every surface shape and in every split screen panel. The cartridge's
 * projection is authored for 4:3. The test builds passes through R_NativeBuildPasses, projects two unit steps of the
 * world at equal depth through the pass matrix and measures them in pixels of the pass viewport. */
#include "renderer/r_native.h"
#include "test_check.h"
#include <math.h>
#include <stdint.h>
#include <string.h>

enum { kRefWidth = 320, kRefHeight = 240 };

/* Column major perspective, 45 degrees vertical, authored for the given aspect. */
static void perspective(float m[16], float aspect) {
    const float n = 1.0f, f = 100.0f, t = 1.0f / tanf(0.5f * 0.785398163f);
    memset(m, 0, 16 * sizeof(float));
    m[5] = t;
    m[0] = t / aspect;
    m[10] = -(f + n) / (f - n);
    m[11] = -1.0f;
    m[14] = -2.0f * f * n / (f - n);
}

/* Pixels per world unit along x and along y at depth 10, in the pixels of a viewport of vp_w by vp_h. */
static void pixel_scale(const float *matrix, double vp_w, double vp_h, double *px, double *py) {
    double o[4], x[4], y[4];
    const float p0[4] = {0, 0, -10, 1}, p1[4] = {1, 0, -10, 1}, p2[4] = {0, 1, -10, 1};
    for (int r = 0; r < 4; ++r) {
        o[r] = matrix[r] * p0[0] + matrix[4 + r] * p0[1] + matrix[8 + r] * p0[2] + matrix[12 + r];
        x[r] = matrix[r] * p1[0] + matrix[4 + r] * p1[1] + matrix[8 + r] * p1[2] + matrix[12 + r];
        y[r] = matrix[r] * p2[0] + matrix[4 + r] * p2[1] + matrix[8 + r] * p2[2] + matrix[12 + r];
    }
    *px = fabs(x[0] / x[3] - o[0] / o[3]) * vp_w * 0.5;
    *py = fabs(y[1] / y[3] - o[1] / o[3]) * vp_h * 0.5;
}

/* When set, the draw carries P * V as its projection, V a rotated and translated camera, and the draw's view is V inverse,
 * so the folded matrix is still P and the pixel measure stays valid. */
static bool g_camera;

static void camera(float v[16], float vi[16]) {
    const float c = cosf(0.5f), s = sinf(0.5f), tx = 3.0f, ty = -2.0f, tz = -7.0f;
    memset(v, 0, 16 * sizeof(float));
    memset(vi, 0, 16 * sizeof(float));
    v[0] = c; v[2] = -s; v[5] = 1.0f; v[8] = s; v[10] = c; v[12] = tx; v[13] = ty; v[14] = tz; v[15] = 1.0f;
    vi[0] = c; vi[2] = s; vi[5] = 1.0f; vi[8] = -s; vi[10] = c; vi[15] = 1.0f;
    vi[12] = -(c * tx - s * tz);
    vi[13] = -ty;
    vi[14] = -(s * tx + c * tz);
}

static bool square(uint32_t w, uint32_t h, bool use_viewport, R_Viewport design_vp) {
    R_Vertex v[3] = {{{0, 0, 0}, {1, 1, 1, 1}, {0, 0}}, {{1, 0, 0}, {1, 1, 1, 1}, {1, 0}}, {{0, 1, 0}, {1, 1, 1, 1}, {0, 1}}};
    const uint32_t idx[3] = {0, 1, 2};
    R_NativeDraw d;
    R_NativeDrawInit(&d);
    d.vertices = v;
    d.vertex_count = 3;
    d.indices = idx;
    d.index_count = 3;
    d.material = R_RegisterMaterial(&(R_MaterialDef){.texture = R_TEXTURE_NONE, .state = R_MaterialDefault(R_TEXTURE_NONE).state});
    d.ref_width = kRefWidth;
    d.ref_height = kRefHeight;
    if (use_viewport)
        d.viewport = design_vp;
    const float ref_aspect = use_viewport ? design_vp.width / design_vp.height : (float)kRefWidth / kRefHeight;
    perspective(d.projection, ref_aspect);
    if (g_camera) {
        float p[16], v[16], vi[16];
        memcpy(p, d.projection, sizeof(p));
        camera(v, vi);
        R_MatrixMultiply(d.projection, p, v);
        memcpy(d.view, vi, sizeof(d.view));
        if (d.projection[15] == 0.0f || !R_NativeIsPerspective(d.projection))
            return false;
    }
    const R_NativeDraw *ptrs[1] = {&d};
    R_CommandList list = {0};
    R_NativeBuild build = {0};
    R_Begin(&list, NULL);
    if (!R_NativeBuildPasses(&list, &build, ptrs, 1, w, h, NULL, R_TEXFILTER_THREE_POINT) || list.pass_count != 1)
        return false;
    const R_Pass *pass = &list.passes[0];
    const double vw = pass->viewport.enabled ? pass->viewport.width : w;
    const double vh = pass->viewport.enabled ? pass->viewport.height : h;
    double px, py;
    pixel_scale(pass->projection.matrix, vw, vh, &px, &py);
    R_NativeBuildRelease(&build);
    R_Free(&list);
    return px > 0.0 && fabs(px / py - 1.0) < 1e-4;
}

/* A menu preview: a sub viewport and a scissor of the 320 by 240 design, fit into the centred 4:3 frame the menu's 2D panels
 * sit in. Checks the pass puts both inside that frame at the frame's own scale, with square world pixels. */
static bool framed(uint32_t w, uint32_t h, bool with_viewport) {
    R_Vertex v[3] = {{{0, 0, 0}, {1, 1, 1, 1}, {0, 0}}, {{1, 0, 0}, {1, 1, 1, 1}, {1, 0}}, {{0, 1, 0}, {1, 1, 1, 1}, {0, 1}}};
    const uint32_t idx[3] = {0, 1, 2};
    R_NativeDraw d;
    R_NativeDrawInit(&d);
    d.vertices = v;
    d.vertex_count = 3;
    d.indices = idx;
    d.index_count = 3;
    d.material = R_RegisterMaterial(&(R_MaterialDef){.texture = R_TEXTURE_NONE, .state = R_MaterialDefault(R_TEXTURE_NONE).state});
    d.ref_width = kRefWidth;
    d.ref_height = kRefHeight;
    d.fit_frame = true;
    d.scissor = (R_Scissor){40, 30, 100, 120, true};
    if (with_viewport)
        d.viewport = (R_Viewport){40, 30, 100, 120, 0, 1, true};
    perspective(d.projection, with_viewport ? 100.0f / 120.0f : 4.0f / 3.0f);
    const R_NativeDraw *ptrs[1] = {&d};
    R_CommandList list = {0};
    R_NativeBuild build = {0};
    R_Begin(&list, NULL);
    if (!R_NativeBuildPasses(&list, &build, ptrs, 1, w, h, NULL, R_TEXFILTER_THREE_POINT) || list.pass_count != 1)
        return false;
    const R_Pass *pass = &list.passes[0];
    /* The frame is the largest 4:3 rectangle that fits, centred. */
    const double design = (double)kRefWidth / kRefHeight;
    const double fw = (double)w / h > design ? h * design : w, fh = (double)w / h > design ? h : w / design;
    const double fx = (w - fw) * 0.5, fy = (h - fh) * 0.5, s = fw / kRefWidth;
    const bool vp_ok = pass->viewport.enabled && fabs(pass->viewport.x - (fx + (with_viewport ? 40 : 0) * s)) < 0.01 * s + 1e-3 &&
                       fabs(pass->viewport.y - (fy + (with_viewport ? 30 : 0) * s)) < 0.01 * s + 1e-3 &&
                       fabs(pass->viewport.width - (with_viewport ? 100 : kRefWidth) * s) < 0.01 * s + 1e-3 &&
                       fabs(pass->viewport.height - (with_viewport ? 120 : kRefHeight) * s) < 0.01 * s + 1e-3;
    const bool sc_ok = pass->scissor.enabled && pass->scissor.x >= (int32_t)floor(fx) &&
                       (double)pass->scissor.x + pass->scissor.width <= fx + fw + 1.0 &&
                       pass->scissor.y >= (int32_t)floor(fy) && (double)pass->scissor.y + pass->scissor.height <= fy + fh + 1.0;
    double px, py;
    pixel_scale(pass->projection.matrix, pass->viewport.width, pass->viewport.height, &px, &py);
    R_NativeBuildRelease(&build);
    R_Free(&list);
    return vp_ok && sc_ok && px > 0.0 && fabs(px / py - 1.0) < 1e-4;
}

/* The clip x and y a pass puts the world point that the 4:3 picture's right edge and bottom edge show at depth 10 on. A weapon
 * draw keeps both edges where they are, a world draw compresses them about the middle. */
static bool edge_clip(uint32_t w, uint32_t h, bool weapon, float *cx, float *cy) {
    R_Vertex v[3] = {{{0, 0, 0}, {1, 1, 1, 1}, {0, 0}}, {{1, 0, 0}, {1, 1, 1, 1}, {1, 0}}, {{0, 1, 0}, {1, 1, 1, 1}, {0, 1}}};
    const uint32_t idx[3] = {0, 1, 2};
    R_NativeDraw d;
    R_NativeDrawInit(&d);
    d.vertices = v;
    d.vertex_count = 3;
    d.indices = idx;
    d.index_count = 3;
    d.material = R_RegisterMaterial(&(R_MaterialDef){.texture = R_TEXTURE_NONE, .state = R_MaterialDefault(R_TEXTURE_NONE).state});
    d.ref_width = kRefWidth;
    d.ref_height = kRefHeight;
    d.weapon = weapon;
    perspective(d.projection, 4.0f / 3.0f);
    const R_NativeDraw *ptrs[1] = {&d};
    R_CommandList list = {0};
    R_NativeBuild build = {0};
    R_Begin(&list, NULL);
    if (!R_NativeBuildPasses(&list, &build, ptrs, 1, w, h, NULL, R_TEXFILTER_THREE_POINT) || list.pass_count != 1)
        return false;
    const float *m = list.passes[0].projection.matrix;
    const float t = 1.0f / tanf(0.5f * 0.785398163f);
    const float px = 10.0f * (4.0f / 3.0f) / t, py = -10.0f / t, pz = -10.0f;
    const float x = m[0] * px + m[8] * pz + m[12], y = m[1] * px + m[5] * py + m[9] * pz + m[13];
    const float wv = m[3] * px + m[7] * py + m[11] * pz + m[15];
    *cx = x / wv;
    *cy = y / wv;
    R_NativeBuildRelease(&build);
    R_Free(&list);
    return true;
}

int main(void) {
    R_RegistryClear();
    /* Through the pass builder: the weapon's right edge stays on the surface's right edge on every shape, the world's does
     * not move off the middle frame. */
    const uint32_t surfaces[][2] = {{640, 480}, {1920, 1080}, {2560, 1080}, {3840, 540}, {7680, 4320}, {1024, 1024}};
    for (unsigned i = 0; i < sizeof surfaces / sizeof surfaces[0]; ++i) {
        float wx = 0, wy = 0, gx = 0, gy = 0;
        Test_Check(edge_clip(surfaces[i][0], surfaces[i][1], true, &wx, &wy), "weapon pass builds");
        Test_Check(edge_clip(surfaces[i][0], surfaces[i][1], false, &gx, &gy), "world pass builds");
        const double k = fmax(1.0, ((double)surfaces[i][0] / surfaces[i][1]) / (4.0 / 3.0));
        Test_Check(fabs(wx - 1.0f) < 1e-4f, "the weapon's right edge stays on the surface's right edge");
        Test_Check(fabs(gx - 1.0 / k) < 1e-4, "the world's right edge compresses toward the middle");
        const double ky = fmin(1.0, ((double)surfaces[i][0] / surfaces[i][1]) / (4.0 / 3.0));
        Test_Check(fabs(wy + 1.0f) < 1e-4f, "the weapon's bottom edge stays on the surface's bottom edge");
        Test_Check(fabs(gy + ky) < 1e-4, "the world's bottom edge compresses toward the middle under Vert+");
    }
    const R_Viewport none = {0};
    /* Menu previews map into the centred 4:3 frame on every shape of surface. */
    for (int vp = 0; vp < 2; ++vp) {
        Test_Check(framed(640, 480, vp), "framed preview 4:3");
        Test_Check(framed(1920, 1080, vp), "framed preview 16:9 sits in the centred 4:3 frame");
        Test_Check(framed(2520, 1080, vp), "framed preview 21:9");
        Test_Check(framed(3840, 540, vp), "framed preview 64:9");
        Test_Check(framed(1024, 1024, vp), "framed preview 1:1");
        Test_Check(framed(400, 1422, vp), "framed preview 9:32 sits in the centred frame");
    }
    /* Full view on every surface shape, 100K resolution included. */
    Test_Check(square(640, 480, false, none), "4:3 is square");
    Test_Check(square(1920, 1080, false, none), "16:9 is square");
    Test_Check(square(2520, 1080, false, none), "21:9 is square");
    Test_Check(square(3840, 540, false, none), "64:9 is square, past any 4x scale cap");
    Test_Check(square(1024, 1024, false, none), "1:1 is square");
    Test_Check(square(400, 1422, false, none), "9:32 is square");
    Test_Check(square(100000, 56250, false, none), "100K wide is square");
    /* The viewport alone, covering the full design surface. */
    Test_Check(square(1920, 1080, true, (R_Viewport){0, 0, kRefWidth, kRefHeight, 0, 1, true}), "full viewport 16:9 is square");
    /* 4P split: each panel is a quarter of the design surface and keeps the 4:3 authored aspect. */
    for (int panel = 0; panel < 4; ++panel) {
        const R_Viewport vp = {(panel & 1) * 160.0f, (panel >> 1) * 120.0f, 160.0f, 120.0f, 0.0f, 1.0f, true};
        Test_Check(square(1920, 1080, true, vp), "4P panel on 16:9 is square");
        Test_Check(square(3840, 540, true, vp), "4P panel on 64:9 is square");
        Test_Check(square(400, 1422, true, vp), "4P panel on 9:32 is square");
        Test_Check(square(1024, 1024, true, vp), "4P panel on 1:1 is square");
    }
    /* 2P split panels, one above the other and side by side, with their own authored aspect. */
    Test_Check(square(1920, 1080, true, (R_Viewport){0, 0, 320, 120, 0, 1, true}), "2P stacked panel is square");
    Test_Check(square(1920, 1080, true, (R_Viewport){0, 0, 160, 240, 0, 1, true}), "2P side by side panel is square");

    /* The live camera: P * V with a rotated, translated V has a nonzero element 15 and must still be corrected. */
    g_camera = true;
    Test_Check(square(640, 480, false, none), "camera P*V 4:3 is square");
    Test_Check(square(1920, 1080, false, none), "camera P*V 16:9 is square");
    Test_Check(square(3840, 540, false, none), "camera P*V 64:9 is square");
    Test_Check(square(400, 1422, false, none), "camera P*V 9:32 is square");
    Test_Check(square(1024, 1024, false, none), "camera P*V 1:1 is square");
    Test_Check(square(3840, 540, true, (R_Viewport){160, 120, 160, 120, 0, 1, true}), "camera P*V 4P panel on 64:9 is square");
    g_camera = false;

    /* The correction itself: identity at the reference, Hor+ narrows x, Vert+ narrows y, no cap, no effect on ortho. */
    float p[16], a[16], ortho[16];
    perspective(p, 4.0f / 3.0f);
    Test_Check(R_NativeAspectCorrection(a, p, 4.0f / 3.0f, 4.0f / 3.0f) && a[0] == 1.0f && a[5] == 1.0f, "reference is identity");
    Test_Check(R_NativeAspectCorrection(a, p, 4.0f / 3.0f, 64.0f / 9.0f) && fabsf(a[0] - (4.0f / 3.0f) / (64.0f / 9.0f)) < 1e-6f &&
                   a[5] == 1.0f,
               "Hor+ scales x by ref over vp with no cap");
    Test_Check(R_NativeAspectCorrection(a, p, 4.0f / 3.0f, 9.0f / 32.0f) && a[0] == 1.0f &&
                   fabsf(a[5] - (9.0f / 32.0f) / (4.0f / 3.0f)) < 1e-6f,
               "Vert+ scales y by vp over ref with no cap");
    /* The weapon anchor: identity at the reference, the right edge (x = w) fixed under Hor+, the bottom edge (y = -w) fixed
     * under Vert+, the same scale as the plain correction, and the gun's distance from the right edge in square world
     * pixels equal to the 4:3 picture's on every surface. */
    float wa[16];
    Test_Check(R_NativeWeaponAnchor(wa, p, 4.0f / 3.0f, 4.0f / 3.0f) && wa[0] == 1.0f && wa[5] == 1.0f && wa[12] == 0.0f &&
                   wa[13] == 0.0f,
               "weapon anchor is identity at the reference");
    const float shapes[][2] = {{1920, 1080}, {2560, 1080}, {3840, 540}, {7680, 4320}, {1024, 1024}, {400, 1422}, {640, 480}};
    for (unsigned i = 0; i < sizeof shapes / sizeof shapes[0]; ++i) {
        const float vp = shapes[i][0] / shapes[i][1];
        Test_Check(R_NativeWeaponAnchor(wa, p, 4.0f / 3.0f, vp) && R_NativeAspectCorrection(a, p, 4.0f / 3.0f, vp), "anchor builds");
        Test_Check(wa[0] == a[0] && wa[5] == a[5] && wa[10] == 1.0f && wa[15] == 1.0f, "anchor scales as the plain correction");
        /* Clip x of the right edge (x = w = 1) stays 1 and clip y of the bottom edge (y = -w) stays -1. */
        Test_Check(fabsf(wa[0] * 1.0f + wa[12] * 1.0f - 1.0f) < 1e-6f, "the right edge stays at the right edge");
        Test_Check(fabsf(wa[5] * -1.0f + wa[13] * 1.0f + 1.0f) < 1e-6f, "the bottom edge stays at the bottom edge");
        /* A gun at clip x = 0.4 of the 4:3 picture sits (1 - 0.4) * (H * 4/3) / 2 pixels from the right edge. After the
         * anchor, the pixel distance is the same whatever the width. */
        const float x = 0.4f, moved = wa[0] * x + wa[12];
        const double dist = (1.0 - moved) * shapes[i][0] * 0.5;
        if (vp >= 4.0f / 3.0f)
            Test_Check(fabs(dist - 0.6 * shapes[i][1] * (4.0 / 3.0) * 0.5) < 1e-3 * shapes[i][0], "gun keeps its hand side distance");
        if (vp > 4.0f / 3.0f)
            Test_Check(moved > wa[0] * x, "the gun sits right of where the plain compression leaves it");
    }
    memset(ortho, 0, sizeof(ortho));
    ortho[0] = ortho[5] = ortho[10] = ortho[15] = 1.0f;
    Test_Check(!R_NativeAspectCorrection(a, ortho, 4.0f / 3.0f, 64.0f / 9.0f) && a[0] == 1.0f && a[5] == 1.0f &&
                   !R_NativeIsPerspective(ortho) && R_NativeIsPerspective(p),
               "orthographic projections are left alone");
    Test_Check(!R_NativeWeaponAnchor(wa, ortho, 4.0f / 3.0f, 64.0f / 9.0f) && wa[0] == 1.0f && wa[12] == 0.0f,
               "the weapon anchor leaves an orthographic projection alone");
    Test_Check(!R_NativeWeaponAnchor(wa, p, 0.0f, 16.0f / 9.0f) && !R_NativeWeaponAnchor(wa, p, 4.0f / 3.0f, 0.0f),
               "the weapon anchor refuses a bad aspect");
    return 0;
}
