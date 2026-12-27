/* SPDX-License-Identifier: GPL-3.0-or-later */
/* One to four views at odd surface sizes: the panes tile the surface, and each pane's projection
 * and frustum are built for its own shape and hold still from frame to frame. */
#include "camera_view.h"

static const int k_sizes[][2] = {{20000, 10984}, {1337, 777}, {419, 1999}, {640, 480}};

static void frame(void) {
    Camera_UpdateViewportLayoutAndBounds(&g_gameSession.players[0]);
    for (int i = 0; i < g_gameSession.players[0].active.count; i++)
        Camera_UpdateViewProjectionAndEffects(&view_cams[i]);
}

static void check_panes(int count, int width, int height) {
    float area = 0.0f;
    for (int i = 0; i < count; i++) {
        const GameplayCamera *a = &view_cams[i];
        EXPECT(a->viewWidth > 0.0f && a->viewHeight > 0.0f && a->viewLeft >= 0.0f &&
                   a->viewTop >= 0.0f && a->viewLeft + a->viewWidth <= (float)width + 0.01f &&
                   a->viewTop + a->viewHeight <= (float)height + 0.01f,
               "%d views %dx%d: pane %d is %g,%g %gx%g", count, width, height, i, a->viewLeft,
               a->viewTop, a->viewWidth, a->viewHeight);
        area += a->viewWidth * a->viewHeight;
        for (int j = i + 1; j < count; j++) {
            const GameplayCamera *b = &view_cams[j];
            const bool apart = a->viewLeft + a->viewWidth <= b->viewLeft + 0.01f ||
                               b->viewLeft + b->viewWidth <= a->viewLeft + 0.01f ||
                               a->viewTop + a->viewHeight <= b->viewTop + 0.01f ||
                               b->viewTop + b->viewHeight <= a->viewTop + 0.01f;
            EXPECT(apart, "%d views %dx%d: panes %d and %d overlap", count, width, height, i, j);
        }
    }
    /* The grid cell nearest 4:3 wins, so a grid may leave cells empty: three views on two by two,
     * and four views on three by two of a wide surface. A 4:3 surface takes the full two by two. */
    const float covered = area / ((float)width * (float)height);
    const bool four_by_three = width * 3 == height * 4;
    const float least = count == 3 ? 0.70f : four_by_three ? 0.96f : 0.65f;
    EXPECT(covered >= least && covered <= 1.0001f, "%d views %dx%d cover %g of the surface", count,
           width, height, covered);
    for (int i = 1; i < count; i++)
        EXPECT(close_to(view_cams[i].viewWidth, view_cams[0].viewWidth, 0.01f) &&
                   close_to(view_cams[i].viewHeight, view_cams[0].viewHeight, 0.01f),
               "%d views %dx%d: pane %d differs in size", count, width, height, i);
}

static void check_lens(int count, int width, int height, int i) {
    const GameplayCamera *camera = &view_cams[i];
    EXPECT(all_finite(camera->viewProjection, 16) && all_finite(camera->viewOrient, 16) &&
               all_finite(camera->worldToView, 16),
           "%d views %dx%d: view %d has a matrix that is not finite", count, width, height, i);
    for (int corner = 0; corner < 5; corner++)
        EXPECT(finite_point(camera->corners[corner]),
               "%d views %dx%d: view %d corner %d is not finite", count, width, height, i, corner);
    for (int bound = 0; bound < 2; bound++)
        EXPECT(finite_point(camera->volumeBounds[bound]),
               "%d views %dx%d: view %d bound %d is not finite", count, width, height, i, bound);
    EXPECT(camera->fovY > 0.0f && camera->fovY < 180.0f && camera->aspect > 0.0f,
           "%d views %dx%d: view %d lens %g by %g", count, width, height, i, camera->fovY,
           camera->aspect);
    /* The far extents and the aspect describe one lens. */
    const float shape = camera->farHalfWidth / camera->farHalfHeight;
    EXPECT(close_to(shape / camera->aspect, 1.0f, 1e-4f),
           "%d views %dx%d: view %d extents %g against aspect %g", count, width, height, i, shape,
           camera->aspect);
    EXPECT(camera->volumeBounds[0].x < camera->volumeBounds[1].x &&
               camera->volumeBounds[0].y < camera->volumeBounds[1].y &&
               camera->volumeBounds[0].z < camera->volumeBounds[1].z,
           "%d views %dx%d: view %d has an empty volume", count, width, height, i);
}

static bool same_matrix(const float *a, const float *b) {
    for (int i = 0; i < 16; i++)
        if (a[i] != b[i])
            return false;
    return true;
}

static void test_layouts(void) {
    for (size_t s = 0; s < sizeof k_sizes / sizeof *k_sizes; s++) {
        const int width = k_sizes[s][0], height = k_sizes[s][1];
        for (int count = 1; count <= VIEW_PLAYERS; count++) {
            view_world(count, (ViewSurface){width, height}, 1.0f);
            frame();
            check_panes(count, width, height);
            for (int i = 0; i < count; i++) {
                check_lens(count, width, height, i);
                EXPECT(view_cams[i].aspect == view_cams[0].aspect,
                       "%d views %dx%d: view %d has its own aspect", count, width, height, i);
            }
            float first[VIEW_PLAYERS][16];
            for (int i = 0; i < count; i++)
                memcpy(first[i], view_cams[i].viewProjection, sizeof first[i]);
            for (int tick = 0; tick < 8; tick++)
                frame();
            for (int i = 0; i < count; i++)
                EXPECT(same_matrix(first[i], view_cams[i].viewProjection),
                       "%d views %dx%d: view %d projection drifts", count, width, height, i);
        }
    }
}

/* A pane twice as wide as it is tall keeps the lens width and narrows the height, and the reverse
 * for a tall pane. */
static void test_aspect_compensation(void) {
    view_world(1, (ViewSurface){640, 480}, 1.0f);
    frame();
    const float single_width = view_cams[0].farHalfWidth,
                single_height = view_cams[0].farHalfHeight;
    for (int count = 2; count <= VIEW_PLAYERS; count++) {
        view_world(count, (ViewSurface){640, 480}, 1.0f);
        frame();
        const float aspect = view_cams[0].aspect;
        EXPECT(close_to(view_cams[0].farHalfWidth / single_width, 1.0f, 1e-5f),
               "%d views changed the lens width", count);
        EXPECT(close_to(view_cams[0].farHalfHeight / single_height, (4.0f / 3.0f) / aspect, 1e-4f),
               "%d views: height %g for aspect %g", count, view_cams[0].farHalfHeight, aspect);
    }
}

/* The clip point of a camera space position under a column major matrix. */
static void clip_of(const float m[16], float x, float y, float z, float out[4]) {
    for (int row = 0; row < 4; row++)
        out[row] = m[row] * x + m[4 + row] * y + m[8 + row] * z + m[12 + row];
}

/* The width over height a camera's lens draws, read from the matrix it hands the renderer. */
static float projected_aspect(const GameplayCamera *camera) {
    const float *m = camera->viewProjection;
    const float x = sqrtf(m[0] * m[0] + m[4] * m[4] + m[8] * m[8]);
    const float y = sqrtf(m[1] * m[1] + m[5] * m[5] + m[9] * m[9]);
    return y / x;
}

static void check_surface(const char *choice, uint32_t width, uint32_t height, int count,
                          float want) {
    EXPECT(motech_cvar_set(motech_engine_cvars(view_engine), SYS_CVAR_ASPECT_RATIO, choice) ==
               MOTECH_OK,
           "r_aspectRatio %s is refused", choice);
    view_target_width = width;
    view_target_height = height;
    view_world(count, (ViewSurface){320, 240}, 1.0f);
    frame();
    for (int i = 0; i < count; i++) {
        EXPECT(close_to(view_cams[i].aspect, want, 1e-4f),
               "choice %s on %ux%u, %d views: aspect %g, want %g", choice, width, height, count,
               view_cams[i].aspect, want);
        EXPECT(close_to(projected_aspect(&view_cams[i]), want, 2e-3f),
               "choice %s on %ux%u, %d views: matrix draws %g, want %g", choice, width, height,
               count, projected_aspect(&view_cams[i]), want);
    }
}

static void test_surface_aspect(void) {
    check_surface("0", 1024, 768, 1, 4.0f / 3.0f);
    check_surface("0", 1920, 1080, 1, 16.0f / 9.0f);
    check_surface("0", 1000, 1000, 1, 1.0f);
    check_surface("1", 1920, 1080, 1, 4.0f / 3.0f);
    check_surface("2", 1920, 1080, 1, 16.0f / 9.0f);
    check_surface("2", 1024, 768, 1, 16.0f / 9.0f);
    check_surface("3", 1920, 1080, 1, 16.0f / 10.0f);
    check_surface("4", 1920, 1080, 1, 21.0f / 9.0f);
    /* Two views divide the 4:3 frame into columns of 2:3, or with the stacked layout into rows of
     * 8:3. */
    check_surface("0", 1024, 768, 2, 2.0f / 3.0f);
    check_surface("0", 1920, 1080, 2, 8.0f / 9.0f);
    EXPECT(motech_cvar_set(motech_engine_cvars(view_engine), "g_twoPlayerLayout", "1") == MOTECH_OK,
           "the stacked layout is refused");
    check_surface("0", 1024, 768, 2, 8.0f / 3.0f);
    check_surface("0", 1920, 1080, 2, 32.0f / 9.0f);
    EXPECT(motech_cvar_set(motech_engine_cvars(view_engine), "g_twoPlayerLayout", "0") == MOTECH_OK,
           "the column layout is refused");
    check_surface("0", 1920, 1080, 4, 16.0f / 9.0f);

    /* The preview camera has no owner and stays on the authored frame whatever the surface is. */
    view_world(1, (ViewSurface){320, 240}, 1.0f);
    Camera_UpdateViewProjectionAndEffects(&g_gameSession.players[0].rendering);
    EXPECT(close_to(g_gameSession.players[0].rendering.aspect, 4.0f / 3.0f, 1e-4f),
           "the preview camera is %g", g_gameSession.players[0].rendering.aspect);
    EXPECT(motech_cvar_set(motech_engine_cvars(view_engine), SYS_CVAR_ASPECT_RATIO, "0") ==
               MOTECH_OK,
           "r_aspectRatio 0 is refused");
    view_target_width = 640;
    view_target_height = 480;
}

/* The tangents of the half angles a camera's lens draws across and up, read from the matrix it
 * hands the renderer. */
static void drawn_reach(const GameplayCamera *camera, float *across, float *up) {
    const float *m = camera->viewProjection;
    *across = 1.0f / sqrtf(m[0] * m[0] + m[4] * m[4] + m[8] * m[8]);
    *up = 1.0f / sqrtf(m[1] * m[1] + m[5] * m[5] + m[9] * m[9]);
}

/* A tall surface shows each view as wide as a 4:3 one does and only adds rows above and below, with
 * the lens of the game and with one the player chose. */
static void test_tall_lens(void) {
    static const uint32_t tall[][2] = {{895, 1732}, {419, 1999}, {1080, 2340}};
    static const int counts[] = {1, 2, 4};
    static const int choices[] = {0, 60, 110};
    for (size_t c = 0; c < sizeof counts / sizeof *counts; c++)
        for (size_t f = 0; f < sizeof choices / sizeof *choices; f++) {
            float across = 0.0f, up = 0.0f;
            view_target_width = 640;
            view_target_height = 480;
            view_world(counts[c], (ViewSurface){320, 240}, 1.0f);
            Camera_SetFov(choices[f]);
            frame();
            drawn_reach(&view_cams[0], &across, &up);
            const float sprite = view_cams[0].spriteFovY;
            for (size_t s = 0; s < sizeof tall / sizeof *tall; s++) {
                const float taller = (4.0f / 3.0f) * (float)tall[s][1] / (float)tall[s][0];
                view_target_width = tall[s][0];
                view_target_height = tall[s][1];
                view_world(counts[c], (ViewSurface){320, 240}, 1.0f);
                Camera_SetFov(choices[f]);
                frame();
                for (int i = 0; i < counts[c]; i++) {
                    float x = 0.0f, y = 0.0f;
                    drawn_reach(&view_cams[i], &x, &y);
                    EXPECT(close_to(view_cams[i].spriteFovY, sprite, 1e-3f),
                           "%ux%u, %d views, lens %d: particles of view %d sized by %g, want %g",
                           tall[s][0], tall[s][1], counts[c], choices[f], i,
                           view_cams[i].spriteFovY, sprite);
                    EXPECT(close_to(x / across, 1.0f, 5e-3f) &&
                               close_to(y / up / taller, 1.0f, 5e-3f),
                           "%ux%u, %d views, lens %d: view %d reaches %g by %g, want %g by %g",
                           tall[s][0], tall[s][1], counts[c], choices[f], i, x, y, across,
                           up * taller);
                }
            }
        }
    Camera_SetFov(0);
    view_target_width = 640;
    view_target_height = 480;
}

/* A fitted weapon keeps its distance from the right edge of a wide picture and the bottom edge of a
 * tall one. */
static void test_weapon_anchor(void) {
    static const float surfaces[] = {16.0f / 9.0f, 1.0f, 4.0f / 3.0f, 895.0f / 1732.0f,
                                     419.0f / 1999.0f};
    for (size_t s = 0; s < sizeof surfaces / sizeof *surfaces; s++) {
        float authored[16], fitted[16], a[4], b[4];
        float fovy = 75.0f, aspect = 4.0f / 3.0f;
        Camera_Perspective(authored, nullptr, fovy, aspect, 16.0f, 7168.0f, 1.0f);
        Camera_FitLens(surfaces[s], &fovy, &aspect);
        Camera_Perspective(fitted, nullptr, fovy, aspect, 16.0f, 7168.0f, 1.0f);
        Camera_AnchorWeapon(fitted, surfaces[s]);
        clip_of(authored, 20.0f, -15.0f, -40.0f, a);
        clip_of(fitted, 20.0f, -15.0f, -40.0f, b);
        const float wider = surfaces[s] / (4.0f / 3.0f);
        const float x = a[0] / a[3], y = a[1] / a[3];
        const float want_x = wider > 1.0f ? 1.0f - (1.0f - x) / wider : x;
        const float want_y = wider < 1.0f ? (1.0f + y) * wider - 1.0f : y;
        EXPECT(close_to(b[0] / b[3], want_x, 1e-4f) && close_to(b[1] / b[3], want_y, 1e-4f),
               "surface %g: weapon point at %g,%g, want %g,%g", surfaces[s], b[0] / b[3],
               b[1] / b[3], want_x, want_y);
    }
    EXPECT(Camera_SurfaceAspect(5, 640.0f, 480.0f) == 0.0f &&
               Camera_SurfaceAspect(0, 0.0f, 480.0f) == 0.0f,
           "an unknown choice or an empty surface has an aspect");
}

int main(void) {
    view_boot();
    test_layouts();
    test_aspect_compensation();
    test_surface_aspect();
    test_tall_lens();
    test_weapon_anchor();
    return view_finish("camera split views");
}
