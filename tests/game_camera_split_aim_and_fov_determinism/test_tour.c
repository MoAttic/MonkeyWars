/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The tour of an arena in the windows of the menus: the real camera fits its lens to a window of any shape in a target of any
 * shape. The cinematic is played here, and its track, its reach and the floor are left out. */
#include "camera_view.h"

static bool in_window;

void Hud_TargetSize(uint32_t *width, uint32_t *height);
void Hud_TargetSize(uint32_t *width, uint32_t *height) {
    *width = view_target_width;
    *height = view_target_height;
}

s32 Cinema_IsSequenceInWindow(void);
s32 Cinema_IsSequenceInWindow(void) {
    return in_window;
}
f32 Cinema_GetSequenceResponse(void);
f32 Cinema_GetSequenceResponse(void) {
    return 45.0f;
}
float Cinema_GetScaledSequenceValue(void) {
    return 0.0f;
}
void Cinema_UpdateSequenceTrack(void *camera) {
    (void)camera;
}
void *Scene_FindFloorPolygon(struct Shared_World *world, struct CVector3_t *at) {
    (void)world;
    (void)at;
    return nullptr;
}

/* The tangents of the half angles the lens draws across and up. */
typedef struct Reach {
    float across, up;
} Reach;

/* Flies the tour in a window of w by h pixels of a target. The camera has its box on the reference screen, as the menus give it. */
static Reach fly(const uint32_t target[2], float w, float h) {
    view_target_width = target[0];
    view_target_height = target[1];
    view_world(1, (ViewSurface){320, 240}, 1.0f);
    view_cams[0].viewWidth = w * 320.0f / (float)target[0];
    view_cams[0].viewHeight = h * 240.0f / (float)target[1];
    in_window = true;
    Camera_UpdateViewProjectionAndEffects(&view_cams[0]);
    in_window = false;
    const float *m = view_cams[0].viewProjection;
    return (Reach){1.0f / sqrtf(m[0] * m[0] + m[4] * m[4] + m[8] * m[8]), 1.0f / sqrtf(m[1] * m[1] + m[5] * m[5] + m[9] * m[9])};
}

static const uint32_t k_targets[][2] = {{640, 480}, {1440, 1080}, {1920, 1080}, {3344, 2074}, {2560, 1080}, {1080, 1920}, {1337, 777}};
static const uint32_t k_cartridge[2] = {640, 480};

/* What the lens of the cartridge draws in its bay of 66 by 79: 45 degrees given for a picture of CAMERA_FOVY_SHAPE. */
static Reach cartridge_bay(void) {
    const float fovy = atanf(CAMERA_FOVY_SHAPE / CAMERA_TOUR_ASPECT);
    const float up = tanf(0.5f * fovy);
    return (Reach){up * CAMERA_TOUR_ASPECT, up};
}

/* Every window has square pixels and holds the whole picture of the bay, in every target. */
static void test_every_window(void) {
    static const float boxes[][2] = {{86, 43}, {4, 3}, {66, 79}, {100, 79}, {1, 1}, {16, 9}, {21, 9}, {34, 79}, {3, 4}, {1, 3}, {3, 1}};
    const Reach bay = cartridge_bay();
    for (size_t b = 0; b < sizeof boxes / sizeof *boxes; b++) {
        const float shape = boxes[b][0] / boxes[b][1];
        const Reach first = fly(k_cartridge, boxes[b][0] * 2.0f, boxes[b][1] * 2.0f);
        for (size_t t = 0; t < sizeof k_targets / sizeof *k_targets; t++) {
            const Reach drawn = fly(k_targets[t], boxes[b][0] * 2.0f, boxes[b][1] * 2.0f);
            EXPECT(close_to(drawn.across / drawn.up / shape, 1.0f, 3e-3f), "a %g by %g window in %ux%u draws a shape of %g",
                   boxes[b][0], boxes[b][1], k_targets[t][0], k_targets[t][1], drawn.across / drawn.up);
            EXPECT(close_to(drawn.up / first.up, 1.0f, 3e-3f) && close_to(drawn.across / first.across, 1.0f, 3e-3f),
                   "a %g by %g window in %ux%u reaches %g by %g, in 4:3 %g by %g", boxes[b][0], boxes[b][1], k_targets[t][0],
                   k_targets[t][1], drawn.across, drawn.up, first.across, first.up);
            EXPECT(drawn.up > bay.up * 0.997f, "a %g by %g window is cut above and below: %g of %g", boxes[b][0], boxes[b][1],
                   drawn.up, bay.up);
            const float extent = view_cams[0].farHalfWidth / view_cams[0].farHalfHeight;
            EXPECT(close_to(extent / shape, 1.0f, 3e-3f), "the cull of a %g by %g window has the shape %g", boxes[b][0], boxes[b][1],
                   extent);
        }
        if (shape >= CAMERA_TOUR_ASPECT)
            EXPECT(close_to(first.up / bay.up, 1.0f, 3e-3f) && first.across > bay.across * 0.997f,
                   "a wider window keeps the height of the bay and adds to its sides: %g by %g", first.across, first.up);
    }
}

/* The bay keeps the picture of the cartridge, and the window of two fighters shows as much up and down as the bay. */
static void test_the_bay_and_the_box(void) {
    const Reach want = cartridge_bay(), bay = fly(k_cartridge, 66.0f, 79.0f), box = fly(k_cartridge, 86.0f, 43.0f);
    EXPECT(close_to(bay.up, want.up, 2e-3f) && close_to(bay.across, want.across, 2e-3f), "the bay draws %g by %g, want %g by %g",
           bay.across, bay.up, want.across, want.up);
    EXPECT(close_to(box.up, bay.up, 2e-3f), "the box draws %g up, the bay %g", box.up, bay.up);
}

/* A cinematic over the whole picture is a film, which fills the target with the lens of a 4:3 one. */
static void test_the_film(void) {
    const float up = tanf(0.5f * atanf(CAMERA_FOVY_SHAPE / CAMERA_BASE_ASPECT));
    static const uint32_t wide[2] = {1920, 1080};
    const Reach film = fly(k_cartridge, 640.0f, 480.0f), stretched = fly(wide, 1920.0f, 1080.0f);
    EXPECT(close_to(film.up, up, 2e-3f) && close_to(film.across, up * CAMERA_BASE_ASPECT, 2e-3f), "a film draws %g by %g", film.across,
           film.up);
    EXPECT(close_to(stretched.up, up, 2e-3f) && close_to(stretched.across, up * 16.0f / 9.0f, 2e-3f), "a wide film draws %g by %g",
           stretched.across, stretched.up);
}

int main(void) {
    view_boot();
    test_every_window();
    test_the_bay_and_the_box();
    test_the_film();
    return view_finish("camera tour");
}
