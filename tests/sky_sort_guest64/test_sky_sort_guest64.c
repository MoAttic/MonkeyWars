/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Sky_DrawDepthSortedSceneEffects partitions active SkyLayerRuntimeView nodes into near[4] (depth > view.depth,
   sorted descending) and far[4] (depth <= view.depth, sorted ascending) and sorts each with stride 4 through
   PpDecom_QuickSortRecords. On 64 bit, near and far must be N64cGuestPtr arrays matching stride 4. */
#define _GNU_SOURCE
#include <assert.h>
#include <stdlib.h>
#include <fenv.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "COMMON/DESCRIPTORRECAT29.H"
#include "SCHED/SKY_POSTSCREENMESSAGE.H"
#include "TYPES.H"
#include "COMMON/MTX.H"
#include "renderer/r_sky_data.h"

uint64_t R_SkyFanNativeSubmit(const R_SkyFanSubmit *fan) {
    (void)fan;
    abort();
}

#if __SIZEOF_POINTER__ <= 4
#error "this test covers the 64 bit guest pointer path"
#endif

extern void Sky_DrawDepthSortedSceneEffects(Scene *scene, ClipView *view);

#define GUEST_BASE 0x80300000u
#define LAYER_COUNT 6

static struct {
    Scene scene;
    ClipView view;
    SkyLayerRuntimeView layers[LAYER_COUNT];
} arena;

/* The native submission queue (renderer/r_queue.h) has no reader here: the sort never draws a native fan. */
void R_QueueDraw(const void *at, uint64_t id) { (void)at; (void)id; }

void *guest_pointer(unsigned int word) {
    if (word < GUEST_BASE || word - GUEST_BASE >= sizeof arena) return 0;
    return (char *)&arena + (word - GUEST_BASE);
}

unsigned int n64c_guest_word(const void *host) {
    if (host == 0) return 0;
    if ((const char *)host >= (const char *)&arena && (const char *)host < (const char *)&arena + sizeof arena)
        return (unsigned int)((const char *)host - (const char *)&arena) + GUEST_BASE;
    return 0;
}

N64cGuestPtr g_displayListCursor;
Mtx g_skyEffectProjectionMatrix;

static int matrix_calls;
static int draw_count;
static f32 drawn_depths[LAYER_COUNT];

void R_CaptureViewModelview(const void *matrix) {
    assert(matrix == &g_skyEffectProjectionMatrix);
    matrix_calls++;
}

void *Textload_RequestTextureVariation(s32 *texture, s32 variant) {
    int i;
    (void)variant;
    for (i = 0; i < LAYER_COUNT; ++i) {
        if (texture == arena.layers[i].texture) {
            assert(draw_count < LAYER_COUNT);
            drawn_depths[draw_count++] = arena.layers[i].depth;
            return 0;
        }
    }
    assert(!"corrupted SkyLayerRuntimeView pointer passed to Sky_DrawClippedEffectFan");
    return 0;
}

/* Unused transitive references pulled by Sky_DrawClippedEffectFan when resource != 0. */
s32 g_lightingBufferIndex;
void Geometry_SetCombineMode(u32 mode) {
    (void)mode;
}
f32 Visdata_GetPlaneSegmentFraction(f32 *plane, f32 *segmentStart, f32 *segmentEnd) {
    (void)plane; (void)segmentStart; (void)segmentEnd;
    return 0.0f;
}
void Graphu64_SubtractVectors(CVector3 *a, CVector3 *b, CVector3 *c) {
    (void)a; (void)b; (void)c;
}
void *SetN64_GetPackSection(void *table, s32 index) {
    (void)table; (void)index;
    return 0;
}
void Textload_ReadTextureAnimationInfo(s32 **resource, void *info) {
    (void)resource;
    (void)info;
}
void Textload_LoadTextureFrame(s32 *tex, void *res, s32 a, s32 b, s32 c, s32 d, s32 e, s32 f, s32 g) {
    (void)tex; (void)res; (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; (void)g;
}
void Graphu64_CrossVectors(CVector3 *a, CVector3 *b, CVector3 *c) {
    (void)a; (void)b; (void)c;
}
void Cache_UnlockResource(void *cache, CacheResourceNode *res) {
    (void)cache; (void)res;
}

__attribute__((noinline)) static void poison_stack_with_snan(void) {
    volatile uint32_t pad[512];
    int i;
    for (i = 0; i < 512; ++i) {
        pad[i] = 0x7f800001u;
    }
}

int main(void) {
    /* Interleaved near (> 50.0f: 70, 120, 90) and far (<= 50.0f: 40, 10, 25). */
    static const f32 input_depths[LAYER_COUNT] = { 70.0f, 40.0f, 120.0f, 10.0f, 90.0f, 25.0f };
    static const f32 expected_depths[LAYER_COUNT] = { 120.0f, 90.0f, 70.0f, 10.0f, 25.0f, 40.0f };
    int i;

    memset(&arena, 0, sizeof arena);

    arena.view.hidden = 0;
    arena.view.depth = 50.0f;
    arena.scene.count = LAYER_COUNT;
    GUEST_SET(arena.scene.objects, &arena.layers[0]);

    for (i = 0; i < LAYER_COUNT; ++i) {
        arena.layers[i].depth = input_depths[i];
        if (i + 1 < LAYER_COUNT) {
            GUEST_SET(arena.layers[i].next, &arena.layers[i + 1]);
        } else {
            GUEST_SET(arena.layers[i].next, (void *)0);
        }
    }

    assert(feenableexcept(FE_INVALID) >= 0);
    poison_stack_with_snan();
    Sky_DrawDepthSortedSceneEffects(&arena.scene, &arena.view);

    assert(matrix_calls == 1);
    assert(draw_count == LAYER_COUNT);
    for (i = 0; i < LAYER_COUNT; ++i) {
        assert(drawn_depths[i] == expected_depths[i]);
    }

    puts("sky_sort_guest64: ok");
    return 0;
}
