/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The native frame interpolation (render/native_interp.h) on a fake backend: a kept frame draws at alpha 0, one half and 1
 * with the engine's matrices set that far between two ticks, a camera cut shows no smear, a paused game shows the same
 * picture again, and a frame with no moving matrix is not kept. */
#include "gfx/n64c_dl.h"
#include "render/native_interp.h"
#include "render/native_present.h"
#include "render/native_render.h"
#include "renderer/r_interp.h"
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

static int near_to(float a, float b) {
    return fabsf(a - b) < 1e-3f;
}

enum { OP_ENDDL = 0xDF };

typedef struct {
    int renders, presents, reads;
    float tx, ty; /* the folded translation of the first pass of the last render */
    size_t passes;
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
    if (commands->pass_count) {
        fake->tx = commands->passes[0].projection.matrix[12];
        fake->ty = commands->passes[0].projection.matrix[13];
    }
    return R_Validate(commands);
}

static bool fake_present(void *user) {
    ++((Fake *)user)->presents;
    return true;
}

static bool fake_read(void *user, uint32_t *rgba, uint32_t w, uint32_t h) {
    ++((Fake *)user)->reads;
    memset(rgba, 0x7f, (size_t)w * h * sizeof *rgba);
    return true;
}

static void put(uintptr_t *list, size_t at, uintptr_t w0, uintptr_t w1) {
    list[at * 2] = w0;
    list[at * 2 + 1] = w1;
}

static void put_draw(uintptr_t *list, size_t at, uint64_t id) {
    put(list, at, N64C_DL_MARKER, (uintptr_t)n64c_dl_draw_marker(n64c_dl_draw_w0(id), n64c_dl_draw_w1(id)));
}

static void translation(float m[16], float x, float y) {
    memset(m, 0, 16 * sizeof(float));
    m[0] = m[5] = m[10] = m[15] = 1.0f;
    m[12] = x;
    m[13] = y;
}

static R_NativeInterpFactor moving(float x0, float x1, uint32_t kind) {
    R_NativeInterpFactor f;
    memset(&f, 0, sizeof f);
    translation(f.prev, x0, 0.0f);
    translation(f.curr, x1, 0.0f);
    f.kind = kind;
    f.moved = x0 != x1;
    return f;
}

static R_NativeInterpFactor fixed(float y) {
    R_NativeInterpFactor f;
    memset(&f, 0, sizeof f);
    translation(f.prev, 0.0f, y);
    translation(f.curr, 0.0f, y);
    return f;
}

/* Stores a triangle draw whose model is the product of the factors at the current tick. */
static uint64_t store_draw(R_MaterialHandle material, const R_NativeInterpFactor *factors, size_t count, float cur_x,
                           float cur_y) {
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
    translation(draw.model, cur_x, cur_y);
    draw.model_factors = count ? factors : NULL;
    draw.model_factor_count = count;
    return n64c_native_render_submit_draw(&draw);
}

/* One group of one task whose list is the one draw. Returns the group's result. */
static int run_group(N64cNativeInterp *interp, uint64_t id, uint32_t surface) {
    uintptr_t list[4];
    memset(list, 0, sizeof list);
    put_draw(list, 0, id);
    put(list, 1, (uintptr_t)OP_ENDDL << 24, 0);
    n64c_native_interp_group_begin(interp);
    n64c_native_interp_task(interp, list, surface);
    return n64c_native_interp_group_end(interp);
}

int main(void) {
    Fake fake;
    memset(&fake, 0, sizeof fake);
    const N64cPresentBackend backend = {fake_update, fake_render, NULL, &fake};
    N64cNativePresent *present = n64c_native_present_open(&backend);
    check(present != NULL, "the present opens");
    if (!present)
        return EXIT_FAILURE;
    check(n64c_native_interp_open(NULL, NULL) == NULL, "no present is refused");
    const N64cInterpDisplay display = {fake_present, fake_read, &fake};
    N64cNativeInterp *interp = n64c_native_interp_open(present, &display);
    check(interp != NULL, "the interpolation opens");
    if (!interp)
        return EXIT_FAILURE;
    n64c_native_interp_set_target(interp, 640, 480);

    R_MaterialDef def = R_MaterialDefault(R_TEXTURE_NONE);
    def.state.depth_test = def.state.depth_write = false;
    const R_MaterialHandle material = R_RegisterMaterial(&def);

    /* The stored draw keeps its factors. */
    const R_NativeInterpFactor one = moving(0.0f, 10.0f, R_INTERP_SIMPLE);
    const uint64_t id = store_draw(material, &one, 1, 10.0f, 0.0f);
    check(id != 0, "store a draw with a moving matrix");
    const R_NativeDraw *held = n64c_native_render_draw_acquire(id);
    check(held && held->model_factor_count == 1 && held->model_factors && near_to(held->model_factors[0].curr[12], 10.0f),
          "the store keeps the factors of a draw");
    if (held)
        n64c_native_render_draw_put(id);

    /* Nothing runs: no group, no frame, nothing to draw. */
    check(n64c_native_interp_group_end(interp) == 0, "a group with no task is empty");
    check(n64c_native_interp_select(interp, 0x1000, 0) == 0 && n64c_native_interp_draw(interp, 0.5f) == 0,
          "with no frame there is nothing to select or draw");

    /* A frame with a moving matrix is kept. */
    check(run_group(interp, id, 0x1000) == 3, "a single task with a moving matrix is kept for interpolation");
    const uint64_t serial = n64c_native_interp_select(interp, 0x1000, 0);
    check(serial != 0, "the frame of the image is selected");
    check(n64c_native_interp_select(interp, 0x2000, 0) == 0, "another image has no frame");

    /* A failed select leaves nothing selected, so the shown image is selected again. */
    check(n64c_native_interp_draw(interp, 0.0f) == 0, "with nothing selected there is nothing to draw");
    check(n64c_native_interp_select(interp, 0x1000, 0) == serial, "selecting the image again finds its frame");
    check(n64c_native_interp_draw(interp, 0.0f) == 1 && near_to(fake.tx, 0.0f), "alpha 0 draws the tick before");
    check(n64c_native_interp_active_transforms(interp) == 1, "one draw moved");
    check(n64c_native_interp_draw(interp, 0.5f) == 1 && near_to(fake.tx, 5.0f), "alpha one half is half way");
    check(n64c_native_interp_draw(interp, 1.0f) == 1 && near_to(fake.tx, 10.0f), "alpha 1 draws the current tick");
    check(n64c_native_interp_active_transforms(interp) == 0, "alpha 1 draws the stored matrices untouched");
    /* The host resets its arena for the next task and releases the draws of the list the kept frame came from. The frame
     * holds them, so it still draws, picture after picture, until the next group replaces it. */
    n64c_native_render_release(id);
    check(n64c_native_interp_draw(interp, 0.5f) == 1 && near_to(fake.tx, 5.0f) && fake.passes == 1,
          "a kept frame still draws its released draws");
    check(n64c_native_interp_draw(interp, -3.0f) == 1 && near_to(fake.tx, 0.0f), "alpha below 0 is cut to 0");
    check(n64c_native_interp_draw(interp, 7.0f) == 1 && near_to(fake.tx, 10.0f), "alpha above 1 is cut to 1");
    check(n64c_native_interp_draw(interp, NAN) == 1 && near_to(fake.tx, 10.0f), "a NaN alpha shows the current tick");

    /* Alpha steps of a very fast display land on the same line: 10000 steps are monotonic and end on the tick. */
    float last = -1.0f;
    int monotonic = 1;
    for (int i = 0; i <= 10000; ++i) {
        n64c_native_interp_draw(interp, (float)i / 10000.0f);
        if (fake.tx < last - 1e-4f)
            monotonic = 0;
        last = fake.tx;
    }
    check(monotonic && near_to(last, 10.0f), "ten thousand sub frames move forward and end on the tick");

    /* The picture goes to the display and back. */
    check(n64c_native_interp_present(interp) == 1 && fake.presents == 1, "present shows the picture");
    uint32_t pixels[4] = {0};
    check(n64c_native_interp_read(interp, pixels, 2, 2) == 1 && fake.reads == 1 && pixels[0] == 0x7f7f7f7fu,
          "read takes the picture back");
    check(n64c_native_interp_read(interp, NULL, 2, 2) == 0 && n64c_native_interp_read(interp, pixels, 0, 2) == 0,
          "a read with no buffer or no size is refused");

    /* A paused game commits no group, so the same frame draws the same picture at the same alpha. */
    check(n64c_native_interp_group_end(interp) == 0, "a paused tick runs no task");
    n64c_native_interp_draw(interp, 0.25f);
    const float first = fake.tx;
    n64c_native_interp_select(interp, 0x1000, 0);
    n64c_native_interp_draw(interp, 0.25f);
    check(near_to(first, 2.5f) && near_to(first, fake.tx) && n64c_native_interp_select(interp, 0x1000, 0) == serial,
          "a pause keeps the frame and shows the same picture");

    /* A newer group of the image replaces the frame. */
    const R_NativeInterpFactor next = moving(10.0f, 30.0f, R_INTERP_SIMPLE);
    const uint64_t id2 = store_draw(material, &next, 1, 30.0f, 0.0f);
    check(run_group(interp, id2, 0x1000) == 3, "the next group is kept");
    const uint64_t serial2 = n64c_native_interp_select(interp, 0x1000, 0);
    check(serial2 > serial, "the next group replaces the frame of the image");
    n64c_native_interp_draw(interp, 0.5f);
    check(near_to(fake.tx, 20.0f), "the replacing frame glides from its own tick before");

    /* A model made of several matrices is the product of the factors at alpha, never the blend of the products. */
    {
        const R_NativeInterpFactor chain[2] = {moving(0.0f, 10.0f, R_INTERP_SIMPLE), fixed(4.0f)};
        const uint64_t chain_id = store_draw(material, chain, 2, 10.0f, 4.0f);
        check(run_group(interp, chain_id, 0x3000) == 3, "a chain of factors is kept");
        n64c_native_interp_select(interp, 0x3000, 0);
        n64c_native_interp_draw(interp, 0.5f);
        check(near_to(fake.tx, 5.0f) && near_to(fake.ty, 4.0f), "the factors are multiplied after each is evaluated");
    }

    /* The camera filter: a frame with no moving 3D camera is not shown as a sequence. */
    {
        check(n64c_native_interp_select(interp, 0x1000, 1) == 0, "an object only frame is not a camera sequence");
        const R_NativeInterpFactor cam = moving(0.0f, 8.0f, R_INTERP_CAMERA_PROJ);
        const uint64_t cam_id = store_draw(material, &cam, 1, 8.0f, 0.0f);
        check(run_group(interp, cam_id, 0x4000) == 3, "a camera frame is kept");
        check(n64c_native_interp_select(interp, 0x4000, 1) != 0, "a moving camera frame is a camera sequence");
    }

    /* A camera cut or a teleport publishes a snapped sample, which never moves: the frame is not kept, and the image
     * shows the picture the game drew, with no smear. */
    {
        R_InterpGlobalReset();
        float m0[16], m1[16];
        translation(m0, 0.0f, 0.0f);
        translation(m1, 500.0f, 0.0f);
        const uintptr_t owner = 0x77;
        R_InterpGlobalBeginTick();
        R_InterpGlobalRecord(owner, R_INTERP_SIMPLE, 0, 0, 0x1234, m0, 0);
        R_InterpGlobalBeginTick();
        R_InterpGlobalCutOwner(owner);
        R_InterpGlobalRecord(owner, R_INTERP_SIMPLE, 0, 0, 0x1234, m1, 0);
        const int operand = 0;
        const uintptr_t cmd[2] = {0, (uintptr_t)&operand};
        n64c_native_interp_group_begin(interp);
        n64c_native_interp_matrix_bound(interp, cmd, 0x1234);
        R_NativeInterpFactor sample;
        check(n64c_native_interp_matrix_sample(interp, &operand, &sample) && !sample.moved && sample.snapped,
              "a cut owner's sample is snapped and does not move");
        check(near_to(sample.prev[12], sample.curr[12]), "a snapped sample has no previous pose to smear from");
        const R_NativeInterpFactor still = fixed(0.0f);
        const uint64_t still_id = store_draw(material, &still, 1, 0.0f, 0.0f);
        check(run_group(interp, still_id, 0x1000) == 1, "a frame with no moving matrix is not kept");
        check(n64c_native_interp_select(interp, 0x1000, 0) == 0, "its image keeps no older frame to glide from");
        n64c_native_render_release(still_id);

        /* The next tick the owner moves again: the sample moves and carries both poses. */
        float m2[16];
        translation(m2, 520.0f, 0.0f);
        R_InterpGlobalBeginTick();
        R_InterpGlobalRecord(owner, R_INTERP_SIMPLE, 0, 0, 0x1234, m2, 0);
        n64c_native_interp_group_begin(interp);
        n64c_native_interp_matrix_bound(interp, cmd, 0x1234);
        check(n64c_native_interp_matrix_sample(interp, &operand, &sample) && sample.moved && near_to(sample.prev[12], 500.0f) &&
                  near_to(sample.curr[12], 520.0f),
              "the next tick after a cut moves between the two poses");
        const int other = 0;
        check(!n64c_native_interp_matrix_sample(interp, &other, &sample), "an operand the engine does not know has no sample");
    }

    n64c_native_interp_close(interp);
    n64c_native_interp_close(NULL);
    n64c_native_present_close(present);
    if (failures) {
        fprintf(stderr, "native_interp: %d failures\n", failures);
        return EXIT_FAILURE;
    }
    printf("native_interp: ok\n");
    return EXIT_SUCCESS;
}
