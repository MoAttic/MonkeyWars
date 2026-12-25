/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A scene effect goes back to its pool once, however often it is released: an effect culled out of
 * view is already free while its holder still points at it. The horizontal bounds of a region
 * recover from a coordinate that is not a number, and the unpack callback hands its request to the
 * unpacker. */
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/OBJRECAT5F14.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/WORLD.H"
#include "RENDER/CRESOURCE_UNPACKREQUEST.H"

#include <math.h>
#include <stdio.h>
#include <string.h>

extern void Ovlgame_InitializeSceneEffectPool(struct CAnimPool *pool);
extern s32 Animpool_ReleaseSceneEffect(SceneActor *node);
extern void AnimPool_ReleasePooledEffect(struct CAnimPool *animationPool, SceneActor *effectNode);
extern void Animpool_UpdateSceneEffects(struct CAnimPool *scene, void *world);
extern void Gregion_ExpandHorizontalBounds(f32 *bounds, s32 pointCount, CVector3 *points);

enum { SLOTS = 32 };

static int failures;
#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            (void)fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition);             \
            failures++;                                                                            \
        }                                                                                          \
    } while (0)

static struct CAnimPool *const pool = &g_world.effectPool[0];
static s32 spawned;

static void **s_unpackHandle;
static s32 s_unpackRetain;
static int s_unpackCalls;

/* The unpacker seam: the callback's arguments are kept. */
s32 Ppdecom_UnpackResource(void **handle, s32 retainUncompressed) {
    s_unpackHandle = handle;
    s_unpackRetain = retainUncompressed;
    s_unpackCalls++;
    return 1;
}

static void reset(void) {
    memset(&g_world, 0, sizeof g_world);
    g_world.visibilityEnabled = 1;
    spawned = 0;
    Ovlgame_InitializeSceneEffectPool(pool);
}

static SceneActor *spawn(void) {
    SceneActor *slot = Animpool_AcquireSceneEffect(pool, &spawned);

    memset(&slot->actor, 0, sizeof slot->actor);
    return slot;
}

/* Walks a list both ways, bounded so that a corrupt one ends. */
static int sound(const IntrusiveList *list, int expected) {
    const SceneActor *previous = NULL;
    const SceneActor *slot = list->head;
    int count = 0;

    for (; slot != NULL && count <= SLOTS; slot = slot->next) {
        if (slot->prev != previous)
            return 0;
        previous = slot;
        ++count;
    }
    return count == expected && list->count == expected && list->tail == previous;
}

static void check_pool(int used) {
    CHECK(sound(&pool->UsedList, used));
    CHECK(sound(&pool->FreeList, SLOTS - used));
    CHECK(spawned == used);
}

static void test_release_twice(void) {
    SceneActor *first, *second;

    reset();
    first = spawn();
    second = spawn();
    Animpool_ReleaseSceneEffect(first);
    check_pool(1);
    CHECK(Animpool_ReleaseSceneEffect(first) == SLOTS - 1);
    check_pool(1);
    Animpool_ReleaseSceneEffect(second);
    Animpool_ReleaseSceneEffect(first);
    Animpool_ReleaseSceneEffect(second);
    check_pool(0);
}

/* The order of a player reset after the holder's effect left the view. */
static void test_release_after_cull(void) {
    SceneActor *held;

    reset();
    held = spawn();
    memset(&g_cameraVolumeBounds, 0, sizeof g_cameraVolumeBounds);
    Animpool_UpdateSceneEffects(pool, &g_world);
    check_pool(0);
    Animpool_ReleaseSceneEffect(held);
    check_pool(0);
    for (int i = 0; i < SLOTS; ++i)
        CHECK(spawn() != NULL);
    check_pool(SLOTS);
    CHECK(Animpool_AcquireSceneEffect(pool, &spawned) == NULL);
    check_pool(SLOTS);
}

static void test_pooled_release(void) {
    SceneActor *first, *second;

    reset();
    first = spawn();
    second = spawn();
    AnimPool_ReleasePooledEffect(pool, first);
    check_pool(1);
    AnimPool_ReleasePooledEffect(pool, first);
    check_pool(1);
    AnimPool_ReleasePooledEffect(pool, second);
    AnimPool_ReleasePooledEffect(pool, second);
    check_pool(0);
}

static void test_null_release(void) {
    reset();
    spawn();
    CHECK(Animpool_ReleaseSceneEffect(NULL) == SLOTS - 1);
    AnimPool_ReleasePooledEffect(pool, NULL);
    AnimPool_ReleasePooledEffect(NULL, NULL);
    check_pool(1);
}

static int bounds_are(const f32 *bounds, f32 minX, f32 minZ, f32 maxX, f32 maxZ) {
    return bounds[0] == minX && bounds[1] == minZ && bounds[2] == maxX && bounds[3] == maxZ;
}

static void test_bounds(void) {
    CVector3 points[] = {{3.0f, 0.0f, -2.0f}, {-5.0f, 0.0f, 7.0f}};
    CVector3 broken = {NAN, NAN, NAN};
    CVector3 far = {INFINITY, 0.0f, -INFINITY};
    f32 bounds[4] = {1.0f, 1.0f, 1.0f, 1.0f};

    Gregion_ExpandHorizontalBounds(bounds, 0, NULL);
    Gregion_ExpandHorizontalBounds(bounds, -1, NULL);
    CHECK(bounds_are(bounds, 1.0f, 1.0f, 1.0f, 1.0f));
    Gregion_ExpandHorizontalBounds(bounds, 2, points);
    CHECK(bounds_are(bounds, -5.0f, -2.0f, 3.0f, 7.0f));
    Gregion_ExpandHorizontalBounds(bounds, 1, &broken);
    CHECK(bounds_are(bounds, -5.0f, -2.0f, 3.0f, 7.0f));
    Gregion_ExpandHorizontalBounds(bounds, 1, &far);
    CHECK(bounds_are(bounds, -5.0f, -INFINITY, INFINITY, 7.0f));

    /* The seed of the bounds is the first vertex, so it can be the broken one. */
    for (int i = 0; i < 4; ++i)
        bounds[i] = NAN;
    Gregion_ExpandHorizontalBounds(bounds, 1, &broken);
    CHECK(isnan(bounds[0]) && isnan(bounds[1]) && isnan(bounds[2]) && isnan(bounds[3]));
    Gregion_ExpandHorizontalBounds(bounds, 2, points);
    CHECK(bounds_are(bounds, -5.0f, -2.0f, 3.0f, 7.0f));
}

static void test_unpack_request(void) {
    void *block = NULL;

    CResource_UnpackRequest(7, (struct ResourceLoadRequest *)&block);
    CHECK(s_unpackCalls == 1 && s_unpackHandle == &block && s_unpackRetain == 0);
}

int main(void) {
    test_bounds();
    test_unpack_request();
    test_release_twice();
    test_release_after_cull();
    test_pooled_release();
    test_null_release();
    if (failures != 0)
        return 1;
    (void)puts("animpool_gregion_and_ppdecom_fixes: ok");
    return 0;
}
