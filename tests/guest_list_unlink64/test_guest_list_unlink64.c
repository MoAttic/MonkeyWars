/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Regression test for 64 bit guest doubly linked list unlinks:
 * - SetN64_UpdateEffectPool (SceneEffect: prev at 0x1D8, next at 0x1DC)
 * - SetN64_RecycleGlobalEffectNode (EffectPoolNode: previous at 0x1D8, next at 0x1DC)
 * - Lists_Remove (ListLink: next at 0x00, prev at 0x04)
 * - Vhandler_RemovePageChainNode (ResourcePageMapping: next at 0x00, prev at 0x04)
 * - alUnlink (ALLink: next at 0x00, prev at 0x04) */
#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "TYPES.H"
#include "COMMON/RESULTS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/OWNERRECAT8V2.H"
#include "COMMON/ACTOR_DEFINITION.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/LISTHEADER.H"

#if __SIZEOF_POINTER__ <= 4
#error "this test covers the 64 bit guest pointer path"
#endif

typedef struct PageChain {
    N64cGuestPtr head;
    N64cGuestPtr tail;
} PageChain;

typedef struct ALLink_s {
    N64cGuestPtr next;
    N64cGuestPtr prev;
} ALLink;

extern void SetN64_UpdateEffectPool(EffectSlotPool *world);
extern void SetN64_RecycleGlobalEffectNode(EffectPoolNode *node);
extern int Lists_Remove(ListLinkHeader *listHeader, ListLink *listLink);
extern void Vhandler_RemovePageChainNode(PageChain *list, ResourcePageMapping *node);
extern void alUnlink(ALLink *node);

#define GUEST_BASE 0x80100000u

static struct {
    SceneEffect effects[3];
    EffectPoolNode globalEffects[3];
    ListLink listLinks[3];
    ResourcePageMapping pageMaps[3];
    ALLink alLinks[3];
    ActorDefinitionHeader def;
    s32 refCount;
} arena;

void *n64c_guest_pointer(unsigned int word) {
    if (word == 0) return 0;
    assert(word >= GUEST_BASE && word - GUEST_BASE < sizeof arena);
    return (char *)&arena + (word - GUEST_BASE);
}

unsigned int n64c_guest_word(const void *host) {
    if (host == 0) return 0;
    assert((const char *)host >= (const char *)&arena &&
           (const char *)host < (const char *)&arena + sizeof arena);
    return (unsigned int)((const char *)host - (const char *)&arena) + GUEST_BASE;
}

/* Stubs required by SETN64.c functions pulled into the test binary. */
f32 g_frameElapsedTime = 1.0f;
Box g_cameraVolumeBounds = { { -1000.0f, -1000.0f, -1000.0f }, { 1000.0f, 1000.0f, 1000.0f } };
N64cGuestPtr g_effectPoolActiveHead;
N64cGuestPtr g_effectPoolActiveTail;
N64cGuestPtr g_effectPoolFreeHead;
char g_primaryCollisionContext;
char g_secondaryCollisionContext;
ActorDefinitionHeader g_defaultEffectDefinition;
float g_effectDefaultRadius = 10.0f;

static int moveCalls;

void Simpinst_UpdateModelAndScale(SceneEffect *effect) { (void)effect; }
void Unicol_MoveActorWithCollision(SceneEffect *effect, f32 x, f32 y, f32 z, void *ctx) {
    (void)effect; (void)x; (void)y; (void)z; (void)ctx;
    moveCalls++;
    assert(moveCalls <= 8); /* catches any cycle in the active list immediately */
}

static void test_scene_effect_unlink(void) {
    EffectSlotPool pool;
    memset(&pool, 0, sizeof pool);
    memset(arena.effects, 0, sizeof arena.effects);
    arena.refCount = 1;
    moveCalls = 0;

    for (int i = 0; i < 3; i++) {
        SceneEffect *e = &arena.effects[i];
        e->active = (s8)(0x11 + i);
        e->model = (s16)(0x220 + i);
        e->state = 1;
        e->lifetime = (i == 1) ? 0.5f : 10.0f;
        e->minX = -10.0f; e->minY = -10.0f; e->minZ = -10.0f;
        e->maxX = 10.0f;  e->maxY = 10.0f;  e->maxZ = 10.0f;
        GUEST_SET(e->definition, &arena.def);
        GUEST_SET(e->counter, &arena.refCount);
    }
    GUEST_SET(arena.effects[0].next, &arena.effects[1]);
    GUEST_SET(arena.effects[1].prev, &arena.effects[0]);
    GUEST_SET(arena.effects[1].next, &arena.effects[2]);
    GUEST_SET(arena.effects[2].prev, &arena.effects[1]);
    GUEST_SET(pool.head, &arena.effects[0]);
    GUEST_SET(pool.tail, &arena.effects[2]);

    SetN64_UpdateEffectPool(&pool);

    /* Middle effect expired: A->next must point to C, C->prev must point to A, and leading fields untouched. */
    assert(GUEST_GET(arena.effects[0].next, SceneEffect *) == &arena.effects[2]);
    assert(GUEST_GET(arena.effects[2].prev, SceneEffect *) == &arena.effects[0]);
    assert(arena.effects[0].active == 0x11 && arena.effects[0].model == 0x220);
    assert(arena.effects[2].active == 0x13 && arena.effects[2].model == 0x222);
    assert(GUEST_GET(pool.head, SceneEffect *) == &arena.effects[0]);
    assert(GUEST_GET(pool.tail, SceneEffect *) == &arena.effects[2]);
    assert(GUEST_GET(pool.free, SceneEffect *) == &arena.effects[1]);
    assert(arena.refCount == 0);
    assert(moveCalls == 2);

    /* Second pass traverses only A and C with no cycle. */
    moveCalls = 0;
    SetN64_UpdateEffectPool(&pool);
    assert(moveCalls == 2);
}

static void test_global_effect_recycle(void) {
    memset(arena.globalEffects, 0, sizeof arena.globalEffects);
    arena.refCount = 1;
    for (int i = 0; i < 3; i++) {
        EffectPoolNode *n = &arena.globalEffects[i];
        memset(n->instanceStorage, 0x30 + i, 16);
        n->flags = 1;
        GUEST_SET(n->reference_count, &arena.refCount);
    }
    GUEST_SET(arena.globalEffects[0].next, &arena.globalEffects[1]);
    GUEST_SET(arena.globalEffects[1].previous, &arena.globalEffects[0]);
    GUEST_SET(arena.globalEffects[1].next, &arena.globalEffects[2]);
    GUEST_SET(arena.globalEffects[2].previous, &arena.globalEffects[1]);
    GUEST_SET(g_effectPoolActiveHead, &arena.globalEffects[0]);
    GUEST_SET(g_effectPoolActiveTail, &arena.globalEffects[2]);
    GUEST_SET_WORD(g_effectPoolFreeHead, 0);

    SetN64_RecycleGlobalEffectNode(&arena.globalEffects[1]);

    assert(GUEST_GET(arena.globalEffects[0].next, EffectPoolNode *) == &arena.globalEffects[2]);
    assert(GUEST_GET(arena.globalEffects[2].previous, EffectPoolNode *) == &arena.globalEffects[0]);
    assert((unsigned char)arena.globalEffects[0].instanceStorage[0] == 0x30);
    assert((unsigned char)arena.globalEffects[0].instanceStorage[4] == 0x30);
    assert((unsigned char)arena.globalEffects[2].instanceStorage[0] == 0x32);
    assert((unsigned char)arena.globalEffects[2].instanceStorage[4] == 0x32);
    assert(GUEST_GET(g_effectPoolFreeHead, EffectPoolNode *) == &arena.globalEffects[1]);
    assert(arena.refCount == 0);
}

static void test_lists_remove(void) {
    ListLinkHeader hdr;
    memset(&hdr, 0, sizeof hdr);
    memset(arena.listLinks, 0, sizeof arena.listLinks);
    GUEST_SET(arena.listLinks[0].next, &arena.listLinks[1]);
    GUEST_SET(arena.listLinks[1].prev, &arena.listLinks[0]);
    GUEST_SET(arena.listLinks[1].next, &arena.listLinks[2]);
    GUEST_SET(arena.listLinks[2].prev, &arena.listLinks[1]);
    GUEST_SET(hdr.head, &arena.listLinks[0]);
    GUEST_SET(hdr.tail, &arena.listLinks[2]);
    hdr.count = 3;

    Lists_Remove(&hdr, &arena.listLinks[1]);

    assert(GUEST_GET(arena.listLinks[0].next, ListLink *) == &arena.listLinks[2]);
    assert(GUEST_GET(arena.listLinks[0].prev, ListLink *) == 0);
    assert(GUEST_GET(arena.listLinks[2].prev, ListLink *) == &arena.listLinks[0]);
    assert(GUEST_GET(arena.listLinks[2].next, ListLink *) == 0);
    assert(hdr.count == 2);
}

static void test_vhandler_remove_page_chain(void) {
    PageChain chain;
    memset(&chain, 0, sizeof chain);
    memset(arena.pageMaps, 0, sizeof arena.pageMaps);
    GUEST_SET(arena.pageMaps[0].next, &arena.pageMaps[1]);
    GUEST_SET(arena.pageMaps[1].prev, &arena.pageMaps[0]);
    GUEST_SET(arena.pageMaps[1].next, &arena.pageMaps[2]);
    GUEST_SET(arena.pageMaps[2].prev, &arena.pageMaps[1]);
    GUEST_SET(chain.head, &arena.pageMaps[0]);
    GUEST_SET(chain.tail, &arena.pageMaps[2]);

    Vhandler_RemovePageChainNode(&chain, &arena.pageMaps[1]);

    assert(GUEST_GET(arena.pageMaps[0].next, ResourcePageMapping *) == &arena.pageMaps[2]);
    assert(GUEST_GET(arena.pageMaps[0].prev, ResourcePageMapping *) == 0);
    assert(GUEST_GET(arena.pageMaps[2].prev, ResourcePageMapping *) == &arena.pageMaps[0]);
    assert(GUEST_GET(arena.pageMaps[2].next, ResourcePageMapping *) == 0);
}

static void test_al_unlink(void) {
    memset(arena.alLinks, 0, sizeof arena.alLinks);
    GUEST_SET(arena.alLinks[0].next, &arena.alLinks[1]);
    GUEST_SET(arena.alLinks[1].prev, &arena.alLinks[0]);
    GUEST_SET(arena.alLinks[1].next, &arena.alLinks[2]);
    GUEST_SET(arena.alLinks[2].prev, &arena.alLinks[1]);

    alUnlink(&arena.alLinks[1]);

    assert(GUEST_GET(arena.alLinks[0].next, ALLink *) == &arena.alLinks[2]);
    assert(GUEST_GET(arena.alLinks[0].prev, ALLink *) == 0);
    assert(GUEST_GET(arena.alLinks[2].prev, ALLink *) == &arena.alLinks[0]);
    assert(GUEST_GET(arena.alLinks[2].next, ALLink *) == 0);
}

int main(void) {
    assert(offsetof(SceneEffect, prev) == 0x1D8);
    assert(offsetof(SceneEffect, next) == 0x1DC);
    assert(offsetof(EffectPoolNode, previous) == 0x1D8);
    assert(offsetof(EffectPoolNode, next) == 0x1DC);
    assert(offsetof(ListLink, next) == 0x00 && offsetof(ListLink, prev) == 0x04);
    assert(offsetof(ResourcePageMapping, next) == 0x00 && offsetof(ResourcePageMapping, prev) == 0x04);
    assert(offsetof(ALLink, next) == 0x00 && offsetof(ALLink, prev) == 0x04);

    test_scene_effect_unlink();
    test_global_effect_recycle();
    test_lists_remove();
    test_vhandler_remove_page_chain();
    test_al_unlink();

    puts("guest_list_unlink64: ok");
    return 0;
}
