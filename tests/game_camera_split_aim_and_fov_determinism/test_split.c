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

int main(void) {
    view_boot();
    test_layouts();
    test_aspect_compensation();
    return view_finish("camera split views");
}
