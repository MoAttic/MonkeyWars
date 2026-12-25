/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A paused frame is replayed at any refresh rate while the game runs no tick (GitHub 10). The replay must read the
 * same poses and the same texels on every subframe, however many pictures it shows:
 * - texture handles registered before the pause keep their address and their texels while thousands more register
 * - a registered image is found again by its bytes and gets the same handle
 * - a pose recorded on the last tick evaluates the same at one alpha on every subframe
 * - a held tick, where the game records the same pose again, leaves the pose unchanged and never smears it
 * - the endpoints are exact and the alphas in between stay between the two poses */
#include "renderer/r_interp.h"
#include "renderer/r_draw.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int checks;
static int failures;

#define CHECK(cond)                                                         \
    do {                                                                    \
        ++checks;                                                           \
        if (!(cond)) {                                                      \
            ++failures;                                                     \
            (void)fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        }                                                                   \
    } while (0)

enum { SEED_TEXTURES = 96, GROW_TEXTURES = 6000, SUBFRAMES = 2048, SIDE = 4 };

static void fill_image(uint8_t *rgba, uint32_t seed) {
    for (uint32_t i = 0; i < (uint32_t)(SIDE * SIDE * 4); ++i)
        rgba[i] = (uint8_t)(seed * 31u + i * 7u + (seed >> 8u) * 13u);
}

static void test_texture_handles_hold_through_growth(void) {
    R_RegistryClear();
    R_TextureHandle handles[SEED_TEXTURES];
    const R_Texture *where[SEED_TEXTURES];
    uint8_t image[SIDE * SIDE * 4], want[SIDE * SIDE * 4];
    for (uint32_t i = 0; i < SEED_TEXTURES; ++i) {
        fill_image(image, i);
        handles[i] = R_RegisterTexture(SIDE, SIDE, image);
        CHECK(handles[i] != R_TEXTURE_NONE);
        where[i] = R_TextureFromHandle(handles[i]);
        CHECK(where[i] != NULL);
    }
    /* The pause opens and the menu registers thousands of images while the frozen frame replays. */
    for (uint32_t i = 0; i < GROW_TEXTURES; ++i) {
        fill_image(image, SEED_TEXTURES + i);
        CHECK(R_RegisterTexture(SIDE, SIDE, image) != R_TEXTURE_NONE);
    }
    for (uint32_t i = 0; i < SEED_TEXTURES; ++i) {
        const R_Texture *now = R_TextureFromHandle(handles[i]);
        fill_image(want, i);
        CHECK(now == where[i]);
        CHECK(now && now->width == SIDE && now->height == SIDE && now->rgba8 &&
              memcmp(now->rgba8, want, sizeof(want)) == 0);
        fill_image(image, i);
        CHECK(R_RegisterTexture(SIDE, SIDE, image) == handles[i]);
    }
    CHECK(R_TextureFromHandle((R_TextureHandle)(SEED_TEXTURES + GROW_TEXTURES + 5)) == NULL);
    R_RegistryClear();
}

static void make_pose(float x, float yaw_deg, float out[16]) {
    const float rad = yaw_deg * 0.01745329252f;
    memset(out, 0, 16u * sizeof(float));
    out[0] = cosf(rad);
    out[2] = -sinf(rad);
    out[5] = 1.0f;
    out[8] = sinf(rad);
    out[10] = cosf(rad);
    out[12] = x;
    out[15] = 1.0f;
}

/* A replay must read the same bytes, so matrices are compared as bytes. */
static bool same_bytes(const void *a, const void *b, size_t size) { return memcmp(a, b, size) == 0; }
static bool same(const float a[16], const float b[16]) { return same_bytes(a, b, 16u * sizeof(float)); }

static void test_frozen_pose_replays_identically(void) {
    R_InterpState *state = R_InterpCreate();
    CHECK(state != NULL);
    if (!state)
        return;
    float a[16], b[16];
    make_pose(0.0f, 0.0f, a);
    make_pose(10.0f, 30.0f, b);
    const uint64_t owner = 77;
    const uintptr_t slot = 0x1000;
    R_InterpBeginTick(state);
    R_InterpRecord(state, owner, R_INTERP_ACTOR_BONE, 0, 1, slot, a, R_INTERP_FLAG_NONE);
    R_InterpBeginTick(state);
    R_InterpRecord(state, owner, R_INTERP_ACTOR_BONE, 0, 1, slot, b, R_INTERP_FLAG_NONE);

    R_InterpSample frozen;
    CHECK(R_InterpLookupAddr(state, slot, &frozen));
    CHECK(same(frozen.prev, a) && same(frozen.curr, b));

    /* The pause holds the tick: the game records the same pose again, once or many times. */
    for (int again = 0; again < 5; ++again) {
        R_InterpRecord(state, owner, R_INTERP_ACTOR_BONE, 0, 1, slot, b, R_INTERP_FLAG_NONE);
        R_InterpSample held;
        CHECK(R_InterpLookupAddr(state, slot, &held));
        CHECK(same(held.prev, frozen.prev) && same(held.curr, frozen.curr));
    }

    /* Every subframe of the freeze at one alpha reads the same bytes, at any count of pictures. */
    for (int k = 0; k < 7; ++k) {
        const float alpha = (float)k / 6.0f;
        float first[16], again[16];
        R_InterpEvalMatrix(frozen.prev, frozen.curr, alpha, R_INTERP_ACTOR_BONE, first);
        for (int s = 0; s < SUBFRAMES; ++s) {
            R_InterpEvalMatrix(frozen.prev, frozen.curr, alpha, R_INTERP_ACTOR_BONE, again);
            if (!same(first, again)) {
                CHECK(false);
                break;
            }
        }
    }

    /* Exact endpoints and a translation that stays between the two poses at every alpha. */
    float out[16];
    R_InterpEvalMatrix(frozen.prev, frozen.curr, 0.0f, R_INTERP_ACTOR_BONE, out);
    CHECK(same(out, a));
    R_InterpEvalMatrix(frozen.prev, frozen.curr, 1.0f, R_INTERP_ACTOR_BONE, out);
    CHECK(same(out, b));
    float last_x = 0.0f;
    for (int s = 0; s <= SUBFRAMES; ++s) {
        R_InterpEvalMatrix(frozen.prev, frozen.curr, (float)s / (float)SUBFRAMES, R_INTERP_ACTOR_BONE, out);
        CHECK(out[12] >= -1e-4f && out[12] <= 10.0001f);
        CHECK(out[12] + 1e-4f >= last_x);
        last_x = out[12];
    }
    R_InterpDestroy(state);
}

int main(void) {
    test_texture_handles_hold_through_growth();
    test_frozen_pose_replays_identically();
    if (failures) {
        (void)fprintf(stderr, "pause_freeze: %d of %d checks failed\n", failures, checks);
        return 1;
    }
    printf("pause_freeze: %d checks passed\n", checks);
    return 0;
}
