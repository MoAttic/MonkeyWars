/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Scene_DrawTransparentObjects sorts its stack array of SortEntry records through PpDecom_QuickSortRecords
   with stride 8 using Scene_CompareDistanceDescending and Scene_SwapDistanceSortEntries. On 64 bit, SortEntry
   must pack object as N64cGuestPtr (8 bytes total) so pointers are preserved and distances are sorted descending. */
#define _GNU_SOURCE
#include <assert.h>
#include <fenv.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/WORLD.H"
#include "TYPES.H"
#include "gbi.h"

#if __SIZEOF_POINTER__ <= 4
#error "this test covers the 64 bit guest pointer path"
#endif

extern void Scene_DrawTransparentObjects(Shared_World *world, void *camera);

#define GUEST_BASE 0x80200000u
#define OBJ_COUNT 12

typedef struct TestStaticBounds {
    u8 pad0[0xB8];
    Box bounds;
} TestStaticBounds;

static struct {
    Gfx dl[64];
    Shared_World world;
    LevelActor objects[OBJ_COUNT];
} arena;

/* The scene's kept object list has no native replay here (renderer/r_model_capture.h): the draw plays the kept list. */
unsigned long R_CaptureReplaySubmit(const void *key, const void *at) { (void)key; (void)at; return 0; }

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

static int camera_sentinel;
static int begin_batch_calls;
static int flush_batch_calls;
static int draw_count;
static int draw_order[OBJ_COUNT];
static int draw_kind[OBJ_COUNT];
static int seen[OBJ_COUNT];

/* Unsorted x coordinates for 12 objects (camera at origin, so squared dist = (2*x)^2). */
static const f32 obj_x[OBJ_COUNT] = {
    3.0f, 11.0f, 1.0f, 9.0f, 5.0f, 12.0f, 2.0f, 8.0f, 4.0f, 10.0f, 6.0f, 7.0f,
};
static const s32 obj_kinds[OBJ_COUNT] = {
    0, 1, 3, 0, 1, 3, 0, 1, 3, 0, 1, 3,
};

void Gsky_GetObjectPositionAt260(void *out, void *camera) {
    CVector3 *v = (CVector3 *)out;
    assert(camera == &camera_sentinel);
    v->x = 0.0f;
    v->y = 0.0f;
    v->z = 0.0f;
}

void Geometry_BeginModelBatch(void) {
    begin_batch_calls++;
}

void Geometry_FlushModelBatch(void) {
    flush_batch_calls++;
}

static void record_draw(void *obj, s32 expected_kind) {
    LevelActor *actor = (LevelActor *)obj;
    int idx;
    assert(actor >= &arena.objects[0] && actor < &arena.objects[OBJ_COUNT]);
    idx = (int)(actor - &arena.objects[0]);
    assert(actor->kind == expected_kind);
    assert(seen[idx] == 0);
    seen[idx] = 1;
    assert(draw_count < OBJ_COUNT);
    draw_order[draw_count] = idx;
    draw_kind[draw_count] = expected_kind;
    draw_count++;
}

void Statinst_DrawForGameMode(void *obj) {
    record_draw(obj, 0);
}

void Simple_DrawCachedModel(void *obj) {
    record_draw(obj, 3);
}

void Gobjinst_DrawVisibleCachedActor(void *obj, void *camera) {
    assert(camera == &camera_sentinel);
    record_draw(obj, 1);
}

__attribute__((noinline)) static void poison_stack_with_snan(void) {
    volatile uint32_t pad[512];
    int i;
    for (i = 0; i < 512; ++i) {
        pad[i] = 0x7f800001u;
    }
}

int main(void) {
    int i;

    memset(&arena, 0, sizeof arena);
    GUEST_SET(g_displayListCursor, &arena.dl[0]);
    arena.world.counter124 = 0;
    arena.world.drawableCount = OBJ_COUNT;

    for (i = 0; i < OBJ_COUNT; ++i) {
        arena.objects[i].kind = obj_kinds[i];
        if (obj_kinds[i] == 0) {
            TestStaticBounds *sb = (TestStaticBounds *)&arena.objects[i];
            sb->bounds.min.x = obj_x[i];
            sb->bounds.max.x = obj_x[i];
            sb->bounds.min.y = 0.0f;
            sb->bounds.max.y = 0.0f;
            sb->bounds.min.z = 0.0f;
            sb->bounds.max.z = 0.0f;
        } else {
            arena.objects[i].position0.x = obj_x[i];
            arena.objects[i].position0.y = 0.0f;
            arena.objects[i].position0.z = 0.0f;
        }
        GUEST_SET(arena.world.drawables[i], &arena.objects[i]);
    }

    assert(feenableexcept(FE_INVALID) >= 0);
    poison_stack_with_snan();
    Scene_DrawTransparentObjects(&arena.world, &camera_sentinel);

    assert(begin_batch_calls == 1);
    assert(flush_batch_calls == 1);
    assert(draw_count == OBJ_COUNT);
    for (i = 0; i < OBJ_COUNT; ++i) {
        assert(seen[i] == 1);
        assert(draw_kind[i] == obj_kinds[draw_order[i]]);
        if (i > 0) {
            assert(obj_x[draw_order[i - 1]] > obj_x[draw_order[i]]);
        }
    }

    puts("scene_sort_guest64: ok");
    return 0;
}
