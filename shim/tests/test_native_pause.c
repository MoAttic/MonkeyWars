/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A paused game shown above its own tick rate (GitHub 10). While the game draws one picture and then no more, the window
 * redraws the kept frame on every display refresh and the picture must not change:
 * - thousands of replays of the last tick draw the same passes, the same matrices and add no texture or material
 * - a picture the game drew that cannot glide (the pause page over a frozen world) is the picture the window shows, and
 *   an older gliding frame of another colour image is never replayed over it
 * - a gliding picture the game draws after it is shown again from its own two ticks, not from the older frame. */
#include "gfx/n64c_dl.h"
#include "render/native_interp.h"
#include "render/native_present.h"
#include "render/native_render.h"
#include "renderer/r_interp.h"
#include "renderer/r_native.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

static void check(int ok, const char *what) {
    if (!ok) {
        fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
}

enum { OP_ENDDL = 0xDF, REPLAYS = 4096 };

typedef struct {
    int renders;
    size_t passes;
    float matrix[16];
} Fake;

static bool fake_update(void *user, const R_Mesh *resources, size_t keep) {
    (void)user;
    (void)resources;
    (void)keep;
    return true;
}

static bool fake_render(void *user, const R_CommandList *commands) {
    Fake *fake = user;
    ++fake->renders;
    fake->passes = commands->pass_count;
    if (commands->pass_count)
        memcpy(fake->matrix, commands->passes[0].projection.matrix, sizeof fake->matrix);
    return R_Validate(commands);
}

static void put(uintptr_t *list, size_t at, uintptr_t w0, uintptr_t w1) {
    list[at * 2] = w0;
    list[at * 2 + 1] = w1;
}

static void translation(float m[16], float x) {
    memset(m, 0, 16 * sizeof(float));
    m[0] = m[5] = m[10] = m[15] = 1.0f;
    m[12] = x;
}

static R_NativeInterpFactor factor(float x0, float x1) {
    R_NativeInterpFactor f;
    memset(&f, 0, sizeof f);
    translation(f.prev, x0);
    translation(f.curr, x1);
    f.kind = R_INTERP_SIMPLE;
    f.moved = x0 != x1;
    return f;
}

static uint64_t store_draw(R_MaterialHandle material, const R_NativeInterpFactor *f) {
    static const R_Vertex verts[3] = {{{-0.5f, -0.5f, 0.0f}, {1, 1, 1, 1}, {0, 0}},
                                      {{0.5f, -0.5f, 0.0f}, {1, 1, 1, 1}, {1, 0}},
                                      {{0.0f, 0.5f, 0.0f}, {1, 1, 1, 1}, {0, 1}}};
    static const uint32_t indices[3] = {0, 1, 2};
    R_NativeDraw draw;
    R_NativeDrawInit(&draw);
    draw.vertices = verts;
    draw.vertex_count = 3;
    draw.indices = indices;
    draw.index_count = 3;
    draw.material = material;
    translation(draw.model, f->curr[12]);
    draw.model_factors = f;
    draw.model_factor_count = 1;
    return n64c_native_render_submit_draw(&draw);
}

/* One group of one task whose list is the one draw. Returns the group's result. */
static int run_group(N64cNativeInterp *interp, uint64_t id, uint32_t surface) {
    uintptr_t list[4];
    memset(list, 0, sizeof list);
    put(list, 0, N64C_DL_MARKER, (uintptr_t)n64c_dl_draw_marker(n64c_dl_draw_w0(id), n64c_dl_draw_w1(id)));
    put(list, 1, (uintptr_t)OP_ENDDL << 24, 0);
    n64c_native_interp_group_begin(interp);
    n64c_native_interp_task(interp, list, surface);
    return n64c_native_interp_group_end(interp);
}

/* The window's replay of the selected frame at one alpha: true when it drew. */
static int replay(N64cNativeInterp *interp, uint32_t shown, float alpha) {
    return n64c_native_interp_select(interp, shown, 0) != 0 && n64c_native_interp_draw(interp, alpha) == 1;
}

int main(void) {
    Fake fake;
    memset(&fake, 0, sizeof fake);
    const N64cPresentBackend backend = {fake_update, fake_render, NULL, &fake};
    N64cNativePresent *present = n64c_native_present_open(&backend);
    check(present != NULL, "the present opens");
    if (!present)
        return EXIT_FAILURE;
    N64cNativeInterp *interp = n64c_native_interp_open(present, NULL);
    check(interp != NULL, "the interpolation opens");
    if (!interp)
        return EXIT_FAILURE;
    n64c_native_interp_set_target(interp, 640, 480);

    R_MaterialDef def = R_MaterialDefault(R_TEXTURE_NONE);
    def.state.depth_test = def.state.depth_write = false;
    const R_MaterialHandle material = R_RegisterMaterial(&def);

    /* The last gliding tick, then the game draws nothing more: every refresh replays it. */
    const R_NativeInterpFactor glide = factor(0.0f, 8.0f);
    const uint64_t world = store_draw(material, &glide);
    check(run_group(interp, world, 0x1000) == 3, "the gameplay frame is kept");
    check(replay(interp, 0x1000, 0.5f), "the kept frame replays");
    const uint64_t generation = R_RegistryGeneration();
    const size_t textures = R_RegistryTextureCount();
    float first[16];
    memcpy(first, fake.matrix, sizeof first);
    size_t first_passes = fake.passes;
    int stable = 1;
    for (int i = 0; i < REPLAYS; ++i) {
        if (!replay(interp, 0x1000, 0.5f) || fake.passes != first_passes || memcmp(first, fake.matrix, sizeof first)) {
            stable = 0;
            break;
        }
    }
    check(stable, "a paused picture replays the same passes and matrices on every refresh");
    check(R_RegistryGeneration() == generation && R_RegistryTextureCount() == textures,
          "replays register no texture and change no table");
    stable = 1;
    for (int i = 0; i < REPLAYS; ++i) {
        if (!replay(interp, 0x1000, 1.0f) || fabsf(fake.matrix[12] - 8.0f) > 1e-3f) {
            stable = 0;
            break;
        }
    }
    check(stable, "the end of the tick is the same picture on every refresh");

    /* The pause page over a frozen world is drawn to the other colour image and does not glide. */
    const R_NativeInterpFactor still = factor(3.0f, 3.0f);
    const uint64_t page = store_draw(material, &still);
    check(run_group(interp, page, 0x2000) == 1, "the pause page does not glide, so it is not kept");
    int mismatched = 0;
    for (int i = 0; i < REPLAYS; ++i)
        mismatched += replay(interp, 0x1000, (float)(i % 8) / 8.0f);
    check(mismatched == 0, "an older gameplay frame is not replayed over the pause page");
    check(n64c_native_interp_select(interp, 0x2000, 0) == 0, "the pause page has no frame to glide");

    /* The page begins to glide (a moving preview): the new frame stands alone and replays from its own ticks. */
    const R_NativeInterpFactor breathe = factor(3.0f, 4.0f);
    const uint64_t bay = store_draw(material, &breathe);
    check(run_group(interp, bay, 0x2000) == 3, "a gliding pause page is kept");
    check(replay(interp, 0x2000, 0.5f) && fabsf(fake.matrix[12] - 3.5f) < 1e-3f,
          "the pause page replays from its own two ticks");
    check(!replay(interp, 0x1000, 0.5f), "the gameplay frame is gone for good");

    n64c_native_interp_close(interp);
    n64c_native_present_close(present);
    if (failures) {
        fprintf(stderr, "native_pause: %d failures\n", failures);
        return EXIT_FAILURE;
    }
    printf("native_pause: ok\n");
    return EXIT_SUCCESS;
}
