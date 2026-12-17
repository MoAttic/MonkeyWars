/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Quake 3 style field of view invariants of the gameplay camera, across the windows the port runs in (4:3, 16:9, 20:9,
 * 21:9, and a narrow one for Vert+), every field of view setting, the zoom blend, the camera effects (bob and kick stretch)
 * and the player layouts (1P, 2P either way, 3P, 4P).
 *
 * The model mirrors the camera's lens path in code/game/src/CAMERA/CAMERA/CAMERA.c step for step: the cartridge's nominal
 * degrees give a vertical tangent, the port retargets the lens (n64c_gu_gameplay_fovy, n64c_gu_apply_camera_fov), the
 * projection is built by guPerspectiveF, and the fast3d layer compresses clip x by 1/k (Hor+) or opens clip y by ky (Vert+)
 * for the window. What this locks:
 *   - the setting is the vertical angle and stays put as the window widens (Hor+): the horizontal angle across the window is
 *     2 atan(tan(vertical / 2) * window aspect), the Quake 3 relation, and a narrow window keeps the horizontal angle (Vert+)
 *   - the bob and kick the cartridge applies change the lens by the same factor as in the original lens
 *   - the zoom blend narrows monotonically and every setting arrives at the scope's own angle
 *   - the culling frustum holds everything the window shows, for every setting, zoom and window
 *   - ORIGINAL leaves the cartridge's lens and culling untouched
 *   - the projection aspect is the cartridge's whatever the setting, so a split screen panel is distorted exactly as much
 *     as the cartridge's and no more. */
#include "../core/n64c_gu.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "fov:%d: %s\n", __LINE__, #x); exit(1); } } while (0)

#if RAGE_NATIVE_SETTINGS
#define RADIANS_PER_DEGREE 0.017453292519943295
static const double game_aspect = 1.333333;
static const f32 far_plane = 7168.0f;

typedef struct {
    f32 fovy, aspect;         /* what guPerspectiveF is given */
    f32 vertical, horizontal; /* the slopes the culling frustum starts from */
    double vtan, htan;        /* tangent of the half angle the projection draws, vertical and horizontal */
    int custom;
} Lens;

/* The camera's lens for a field of view setting (0 is ORIGINAL), zoom blend and camera effect stretch. */
static Lens camera_lens(int setting, f32 zoom_blend, f32 zoom_fov, f32 stretch_x, f32 stretch_y)
{
    n64c_gu_set_fov(setting);
    const f32 nominal = zoom_blend != 0.0f ? zoom_blend * (zoom_fov - 75.0f) + 75.0f : 75.0f;
    const f32 radians = nominal * 0.017453294f;
    const f32 base_horizontal = n64c_sinf(radians) / n64c_cosf(radians) * 1.2792794f;
    f32 vertical = base_horizontal / 1.333333f;
    const f32 neutral = vertical;
    vertical /= stretch_y;
    f32 horizontal = base_horizontal / stretch_x;
    Lens lens;
    lens.fovy = atanf(vertical) * 57.295776f;
    lens.aspect = horizontal / vertical;
    f32 requested;
    lens.custom = n64c_gu_gameplay_fovy(zoom_blend, zoom_fov, &requested);
    if (lens.custom) lens.fovy = n64c_gu_apply_camera_fov(requested, neutral, &vertical, &horizontal);
    lens.vertical = vertical;
    lens.horizontal = horizontal;
    f32 matrix[4][4];
    guPerspectiveF(matrix, NULL, lens.fovy, lens.aspect, 16.0f, far_plane, 1.0f);
    lens.vtan = 1.0 / matrix[1][1];
    lens.htan = 1.0 / matrix[0][0];
    n64c_gu_set_fov(0);
    return lens;
}

static double near_rel(double a, double b, double tolerance) { return fabs(a - b) <= tolerance * fmax(fabs(a), fabs(b)); }
static double degrees(double vtan) { return 2.0 * atan(vtan) / RADIANS_PER_DEGREE; }

typedef struct { const char *name; double aspect; } Window;
static const Window windows[] = {
    {"4:3", 4.0 / 3.0}, {"16:9", 16.0 / 9.0}, {"20:9", 20.0 / 9.0}, {"21:9", 21.0 / 9.0}, {"3440x1440", 3440.0 / 1440.0},
    {"narrow 9:16", 9.0 / 16.0}, {"square", 1.0},
};
#define WINDOWS (sizeof windows / sizeof windows[0])
static const int settings[] = {0, 60, 65, 70, 75, 80, 85, 90, 95, 100, 105, 110};
#define SETTINGS (sizeof settings / sizeof settings[0])
static const f32 blends[] = {0.0f, 0.25f, 0.5f, 0.75f, 1.0f};
#define BLENDS (sizeof blends / sizeof blends[0])

/* The window's expansion over the cartridge's 4:3 picture, as fast3d computes it (WideScaleX and WideScaleY). */
static double window_k(double aspect) { return fmax(1.0, aspect / (4.0 / 3.0)); }
static double window_ky(double aspect) { return fmax(1.0, (4.0 / 3.0) / aspect); }

static void vertical_angle_is_the_setting(void)
{
    for (unsigned s = 1; s < SETTINGS; ++s) {
        const Lens lens = camera_lens(settings[s], 0.0f, 3.0f, 1.0f, 1.0f);
        CHECK(lens.custom);
        CHECK(fabs(degrees(lens.vtan) - settings[s]) < 0.01);
        /* The projection aspect is the cartridge's at every setting. */
        CHECK(near_rel(lens.htan / lens.vtan, game_aspect, 1e-4));
    }
}

static void hor_plus_is_the_quake_relation(void)
{
    for (unsigned s = 0; s < SETTINGS; ++s) {
        const Lens lens = camera_lens(settings[s], 0.0f, 3.0f, 1.0f, 1.0f);
        const double vertical_degrees = degrees(lens.vtan);
        double previous_horizontal = 0.0;
        for (unsigned w = 0; w < WINDOWS; ++w) {
            const double k = window_k(windows[w].aspect), ky = window_ky(windows[w].aspect);
            const double tan_x = lens.htan * k, tan_y = lens.vtan * ky;
            if (windows[w].aspect >= 4.0 / 3.0) {
                CHECK(tan_y == lens.vtan);
                CHECK(near_rel(tan_x, lens.vtan * windows[w].aspect, 2e-4));
                CHECK(near_rel(degrees(tan_x),
                               2.0 * atan(tan(vertical_degrees * RADIANS_PER_DEGREE / 2.0) * windows[w].aspect) /
                                   RADIANS_PER_DEGREE, 2e-4));
                CHECK(degrees(tan_x) >= previous_horizontal);
                previous_horizontal = degrees(tan_x);
            } else {
                CHECK(tan_x == lens.htan);
                CHECK(near_rel(tan_y / tan_x, 1.0 / windows[w].aspect, 2e-4));
            }
            CHECK(near_rel(tan_x / tan_y, windows[w].aspect, 2e-4));
        }
    }
}

static void camera_effects_scale_the_lens_as_the_original_does(void)
{
    const f32 stretches[][2] = {{1.0f, 1.0f}, {0.9f, 0.8f}, {1.0f, 0.5f}, {0.85f, 1.0f}};
    for (unsigned s = 1; s < SETTINGS; ++s)
        for (unsigned b = 0; b < BLENDS; ++b) {
            const Lens plain = camera_lens(settings[s], blends[b], 3.0f, 1.0f, 1.0f);
            const Lens original_plain = camera_lens(0, blends[b], 3.0f, 1.0f, 1.0f);
            for (unsigned e = 1; e < sizeof stretches / sizeof stretches[0]; ++e) {
                const Lens moved = camera_lens(settings[s], blends[b], 3.0f, stretches[e][0], stretches[e][1]);
                const Lens original_moved = camera_lens(0, blends[b], 3.0f, stretches[e][0], stretches[e][1]);
                CHECK(near_rel(moved.vtan / plain.vtan, original_moved.vtan / original_plain.vtan, 2e-3));
                CHECK(near_rel(moved.htan / plain.htan, original_moved.htan / original_plain.htan, 2e-3));
                CHECK(near_rel(moved.htan / moved.vtan, original_moved.htan / original_moved.vtan, 2e-3));
            }
        }
}

static void zoom_narrows_and_ends_on_the_scope(void)
{
    const f32 scopes[] = {10.0f, 30.0f, 3.0f};
    for (unsigned c = 0; c < sizeof scopes / sizeof scopes[0]; ++c)
        for (unsigned s = 1; s < SETTINGS; ++s) {
            double previous = 1e9;
            for (unsigned b = 0; b < BLENDS; ++b) {
                const Lens lens = camera_lens(settings[s], blends[b], scopes[c], 1.0f, 1.0f);
                const double vertical = degrees(lens.vtan);
                CHECK(vertical <= previous + 1e-6);
                previous = vertical;
                if (b == BLENDS - 1) CHECK(fabs(vertical - scopes[c]) < 0.01);
            }
        }
}

static void gameplay_fovy_is_bounded(void)
{
    const f32 extremes[] = {-500.0f, 0.0f, 0.5f, 179.0f, 180.0f, 1000.0f};
    for (unsigned s = 1; s < SETTINGS; ++s) {
        n64c_gu_set_fov(settings[s]);
        for (unsigned z = 0; z < sizeof extremes / sizeof extremes[0]; ++z)
            for (unsigned b = 0; b < BLENDS; ++b) {
                f32 fovy = 0.0f;
                CHECK(n64c_gu_gameplay_fovy(blends[b], extremes[z], &fovy));
                CHECK(fovy >= 1.0f && fovy <= 179.0f);
            }
    }
    n64c_gu_set_fov(0);
}

/* The culling frustum, as camera_update_frustum_bounds builds it for a retargeted lens: the far face the cartridge culls
 * with is half the slope scaled far plane, grown by n64c_gu_cull_extents to the window's picture. */
static void culling_holds_what_the_window_shows(void)
{
    for (unsigned s = 0; s < SETTINGS; ++s)
        for (unsigned b = 0; b < BLENDS; ++b)
            for (unsigned w = 0; w < WINDOWS; ++w) {
                const Lens lens = camera_lens(settings[s], blends[b], 30.0f, 0.9f, 0.85f);
                const double k = window_k(windows[w].aspect), ky = window_ky(windows[w].aspect);
                n64c_gu_set_cull_widening((f32)k);
                n64c_gu_set_cull_heightening((f32)ky);
                const double shown_x = far_plane * lens.htan * k, shown_y = far_plane * lens.vtan * ky;
                /* The cartridge's own margin, and the worst case: nothing to start from. */
                const f32 starts[][2] = {{far_plane * lens.horizontal * 0.5f, far_plane * lens.vertical * 0.5f}, {0.0f, 0.0f}};
                for (unsigned t = 0; t < 2; ++t) {
                    f32 x = starts[t][0], y = starts[t][1];
                    n64c_gu_cull_extents(far_plane, lens.fovy, lens.aspect, &x, &y);
                    CHECK(x >= shown_x * (1.0 - 1e-4));
                    CHECK(y >= shown_y * (1.0 - 1e-4));
                    CHECK(x >= starts[t][0] && y >= starts[t][1]);
                }
            }
    n64c_gu_set_cull_widening(1.0f);
    n64c_gu_set_cull_heightening(1.0f);
}

static void original_is_untouched(void)
{
    /* Cull extents never shrink and are left alone when the cartridge's margin already holds the lens at 4:3. */
    const Lens lens = camera_lens(0, 0.0f, 3.0f, 1.0f, 1.0f);
    CHECK(!lens.custom);
    f32 x = far_plane * lens.horizontal * 0.5f, y = far_plane * lens.vertical * 0.5f;
    const f32 before_x = x, before_y = y;
    CHECK(!n64c_gu_cull_extents(far_plane, lens.fovy, lens.aspect, &x, &y));
    CHECK(x == before_x && y == before_y);
    /* The cartridge's own margin is wider than what it draws, at 4:3. */
    CHECK(x >= far_plane * lens.htan && y >= far_plane * lens.vtan);

    f32 fovy = 12.5f;
    n64c_gu_set_fov(0);
    CHECK(!n64c_gu_gameplay_fovy(0.0f, 3.0f, &fovy) && fovy == 12.5f);
    CHECK(!n64c_gu_gameplay_fovy(1.0f, 3.0f, &fovy) && fovy == 12.5f);
}

/* Player layouts: the lens takes no panel, so every layout sees the same angles. The cartridge draws a panel with its own
 * 4:3 projection aspect, and the port never changes it: the panel's stretch is the cartridge's, whatever the setting. */
static void layouts_share_one_lens(void)
{
    const struct { const char *name; double width, height; } panels[] = {
        {"1P", 1.0, 1.0}, {"2P horizontal", 1.0, 0.5}, {"2P vertical", 0.5, 1.0}, {"3P", 0.5, 0.5}, {"4P", 0.5, 0.5},
    };
    for (unsigned s = 0; s < SETTINGS; ++s) {
        const Lens lens = camera_lens(settings[s], 0.0f, 3.0f, 1.0f, 1.0f);
        for (unsigned p = 0; p < sizeof panels / sizeof panels[0]; ++p) {
            const double panel_aspect = game_aspect * panels[p].width / panels[p].height;
            /* The picture's stretch in the panel: the projection aspect against the panel's own aspect. */
            const double stretch = (lens.htan / lens.vtan) / panel_aspect;
            const double cartridge_stretch = game_aspect / panel_aspect;
            CHECK(near_rel(stretch, cartridge_stretch, 1e-4));
        }
    }
}

int main(void)
{
    vertical_angle_is_the_setting();
    hor_plus_is_the_quake_relation();
    camera_effects_scale_the_lens_as_the_original_does();
    zoom_narrows_and_ends_on_the_scope();
    gameplay_fovy_is_bounded();
    culling_holds_what_the_window_shows();
    original_is_untouched();
    layouts_share_one_lens();
    puts("fov projection: Hor+ and Vert+ relations, camera effects, zoom, culling, ORIGINAL and layouts hold");
    return 0;
}
#else
int main(void)
{
    puts("fov projection: skipped, the field of view belongs to RAGE_NATIVE_SETTINGS");
    return 0;
}
#endif
