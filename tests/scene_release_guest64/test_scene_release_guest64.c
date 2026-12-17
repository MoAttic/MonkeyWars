/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Regression test for 64-bit guest pointer translation in Scene_ReleaseCachedGeometry and
   Scene_UnlockActiveSectionResources -> Cache_UnlockResource. Places the simulated N64 RDRAM
   backing buffer strictly above 4 GiB so any raw 32-bit KSEG0 word (0x80981238) dereferenced
   without GUEST_PTR translation faults immediately instead of silently succeeding. */
#define _GNU_SOURCE
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>

#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/MANAGER.H"
#include "COMMON/SCENERECAT10C0.H"
#include "COMMON/SHAREDPLAYER.H"
#include "ENGINE/SCENE_SETLEVELACTORSTATEBIT.H"
#include "SCENE/SCENE_FINDTRACKEDACTORS.H"
#include "TYPES.H"
#include "n64c_guest_os.h"

#if __SIZEOF_POINTER__ <= 4
#error "this test covers the 64 bit guest pointer path"
#endif

extern void Scene_ReleaseCachedGeometry(void *world);
extern void Scene_UnlockActiveSectionResources(OwnerSceneUnlockActiveSectionResources *owner);

/* Realistic KSEG0 base matching the Galaxy S21 Ultra crash word 0x80981238. */
#define GUEST_BASE 0x80981000u
#define GUEST_NODE0_WORD 0x80981238u
#define GUEST_NODE1_WORD 0x80981248u
#define GUEST_NODE2_WORD 0x80981258u
#define GUEST_LOADED_WORD 0x80981200u
#define GUEST_MODEL_WORD 0x80981100u
#define GUEST_SECTION0_WORD 0x80981268u
#define GUEST_SECTION1_WORD 0x80981278u
#define ARENA_BYTES 0x4000u

static unsigned char *g_arena;

static void *arena_at_word(u32 word) {
    assert(word >= GUEST_BASE);
    assert(word - GUEST_BASE < ARENA_BYTES);
    return g_arena + (word - GUEST_BASE);
}

void *n64c_guest_pointer(unsigned int word) {
    if (word < GUEST_BASE || word - GUEST_BASE >= ARENA_BYTES) {
        return NULL;
    }
    return g_arena + (word - GUEST_BASE);
}

unsigned int n64c_guest_word(const void *host) {
    if (host == NULL || g_arena == NULL) {
        return 0;
    }
    if ((const unsigned char *)host >= g_arena && (const unsigned char *)host < g_arena + ARENA_BYTES) {
        return GUEST_BASE + (unsigned int)((const unsigned char *)host - g_arena);
    }
    return 0;
}

/* Stubs for Cache_UnlockResource / Cache_ReleaseResource lock and teardown seams. */
s32 g_resourceHeapLockUsers = 0;
OSMesgQueue g_resourceHeapLockQueue;

u32 __osDisableInt(void) {
    return 0;
}

void __osRestoreInt(u32 mask) {
    (void)mask;
}

s32 n64c_guest_osRecvMesg(OSMesgQueue *mq, OSMesg *msg, s32 flags) {
    (void)mq;
    (void)msg;
    (void)flags;
    return 0;
}

s32 osSendMesg(OSMesgQueue *mq, OSMesg msg, s32 flags) {
    (void)mq;
    (void)msg;
    (void)flags;
    return 0;
}

static void *g_expected_model_host;
static s32 *g_pack_section_list;
static int g_pack_section_calls;
static void *g_released_host;
static int g_release_calls;

void *SetN64_GetPackSection(void *pack, s32 sectionIndex) {
    assert(pack == g_expected_model_host);
    assert(sectionIndex == 0);
    g_pack_section_calls++;
    return g_pack_section_list;
}

void Cache_ReleaseResourceCompletely(void *cacheContext, void *resource) {
    (void)cacheContext;
    assert((uintptr_t)resource >= ((uintptr_t)1ULL << 32));
    g_released_host = resource;
    g_release_calls++;
}

static unsigned char *map_above_4gib(size_t size) {
    uintptr_t hints[] = {
        (uintptr_t)0x0000000400000000ULL,
        (uintptr_t)0x0000001000000000ULL,
        (uintptr_t)0x0000004000000000ULL,
    };
    size_t i;
    for (i = 0; i < sizeof(hints) / sizeof(hints[0]); ++i) {
        void *p = mmap((void *)hints[i], size, PROT_READ | PROT_WRITE,
                       MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        if (p != MAP_FAILED && (uintptr_t)p >= ((uintptr_t)1ULL << 32)) {
            return (unsigned char *)p;
        }
        if (p != MAP_FAILED) {
            munmap(p, size);
        }
    }
    return NULL;
}

int main(void) {
    SceneSceneDrawCachedOpaqueGeometry *scene;
    OwnerSceneUnlockActiveSectionResources *owner;
    CacheResourceNode *node0;
    CacheResourceNode *node1;
    CacheResourceNode *node2;
    CacheResourceNode *loadedNode;
    CacheResourceNode *sec0;
    CacheResourceNode *sec1;
    s32 *guestList;
    void *modelHost;

    g_arena = map_above_4gib(ARENA_BYTES);
    assert(g_arena != NULL);
    assert((uintptr_t)g_arena >= ((uintptr_t)1ULL << 32));
    memset(g_arena, 0, ARENA_BYTES);

    /* 1. Exercise Scene_ReleaseCachedGeometry -> Cache_UnlockResource + Cache_ReleaseResource. */
    modelHost = arena_at_word(GUEST_MODEL_WORD);
    loadedNode = (CacheResourceNode *)arena_at_word(GUEST_LOADED_WORD);
    node0 = (CacheResourceNode *)arena_at_word(GUEST_NODE0_WORD);
    node1 = (CacheResourceNode *)arena_at_word(GUEST_NODE1_WORD);
    node2 = (CacheResourceNode *)arena_at_word(GUEST_NODE2_WORD);

    node0->references = 1;
    node0->flags = 0x105;
    node1->references = 2;
    node1->flags = 0x107;
    node2->references = 1;
    node2->flags = 0x103;

    guestList = (s32 *)arena_at_word(GUEST_BASE + 0x300u);
    guestList[0] = (s32)GUEST_NODE0_WORD;
    guestList[1] = (s32)GUEST_NODE1_WORD;
    guestList[2] = (s32)GUEST_NODE2_WORD;
    guestList[3] = 0;

    scene = (SceneSceneDrawCachedOpaqueGeometry *)arena_at_word(GUEST_BASE + 0x400u);
    GUEST_SET(scene->model, modelHost);
    scene->loaded = (s32)GUEST_LOADED_WORD;

    g_expected_model_host = modelHost;
    g_pack_section_list = guestList;
    g_pack_section_calls = 0;
    g_released_host = NULL;
    g_release_calls = 0;

    Scene_ReleaseCachedGeometry(scene);

    assert(g_pack_section_calls == 1);
    assert(node0->references == 0);
    assert(node0->flags == 0x005);
    assert(node1->references == 1);
    assert(node1->flags == 0x107);
    assert(node2->references == 0);
    assert(node2->flags == 0x003);
    assert(g_release_calls == 1);
    assert(g_released_host == loadedNode);
    assert(scene->loaded == 0);
    assert(GUEST_GET_WORD(scene->model) == 0);
    assert(g_resourceHeapLockUsers == 0);

    /* 2. Exercise Scene_UnlockActiveSectionResources -> Cache_UnlockResource. */
    sec0 = (CacheResourceNode *)arena_at_word(GUEST_SECTION0_WORD);
    sec1 = (CacheResourceNode *)arena_at_word(GUEST_SECTION1_WORD);
    sec0->references = 1;
    sec0->flags = 0x102;
    sec1->references = 3;
    sec1->flags = 0x104;

    owner = (OwnerSceneUnlockActiveSectionResources *)arena_at_word(GUEST_BASE + 0x1000u);
    owner->reservedWord944 = 7;
    owner->reservedWordC4C = 8;
    owner->activeResourceCount = 9;
    owner->prevCount = 0;
    owner->count = 2;
    owner->entries[0].x = (s32)GUEST_SECTION0_WORD;
    owner->entries[1].x = (s32)GUEST_SECTION1_WORD;

    Scene_UnlockActiveSectionResources(owner);

    assert(sec0->references == 0);
    assert(sec0->flags == 0x002);
    assert(sec1->references == 2);
    assert(sec1->flags == 0x104);
    assert(owner->reservedWord944 == 0);
    assert(owner->reservedWordC4C == 0);
    assert(owner->activeResourceCount == 0);
    assert(owner->count == 0);
    assert(owner->prevCount == 2);
    assert(g_resourceHeapLockUsers == 0);

    munmap(g_arena, ARENA_BYTES);
    puts("scene_release_guest64: ok");
    return 0;
}
