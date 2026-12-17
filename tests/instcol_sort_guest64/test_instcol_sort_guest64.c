/* SPDX-License-Identifier: GPL-3.0-or-later */
/* InstCol_ProcessEntityContacts sorts its stack array of SortedCandidate entries through PpDecom_QuickSortRecords with
   width 8 using CInstanceCollision_CompareSortedContacts (CRenderSortRecord_CompareDepth, float at +4) and
   CInstanceCollision_SwapSortedContacts (CRenderSortRecord_Swap, 8 bytes). On 64 bit, SortedCandidate must store
   object as N64cGuestPtr so each entry is 8 bytes with distance at +4; otherwise count > 8 partitions across 16 byte
   records, compares uninitialized stack padding as floats (trapping SIGFPE FPE_FLTINV under FE_INVALID), and splits
   64 bit actor pointers on swap. */
#define _GNU_SOURCE
#include <assert.h>
#include <fenv.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "TYPES.H"

#if __SIZEOF_POINTER__ <= 4
#error "this test covers the 64 bit guest pointer path"
#endif

extern void InstCol_ProcessEntityContacts(void *self);

#define GUEST_BASE 0x80100000u
#define MOVER_COUNT 12

typedef struct TestHitState {
    u32 flags;
    s8 mode;
} TestHitState;

typedef struct TestHitOwner {
    u8 kind;
    u8 pad1[0x117];
    N64cGuestPtr rules;
    u8 pad11C[0x10];
    N64cGuestPtr target;
} TestHitOwner;

typedef struct TestHitSelf {
    N64cGuestPtr owner;
    u8 pad4[0x3C];
    N64cGuestPtr state;
    u8 pad44[0x40];
    Box box;
    u8 pad9C[0xE0];
    f32 range;
} TestHitSelf;

static struct {
    TestHitOwner owner;
    TestHitState state;
    LevelActor movers[MOVER_COUNT];
} arena;

void *n64c_guest_pointer(unsigned int word) {
    if (word < GUEST_BASE || word - GUEST_BASE >= sizeof arena) return 0;
    return (char *)&arena + (word - GUEST_BASE);
}

unsigned int n64c_guest_word(const void *host) {
    if (host == 0) return 0;
    if ((const char *)host >= (const char *)&arena && (const char *)host < (const char *)&arena + sizeof arena)
        return (unsigned int)((const char *)host - (const char *)&arena) + GUEST_BASE;
    return 0;
}

Shared_World g_world;
Shared_Game g_gameSettings;
N64cGuestPtr g_collisionCurrentActor;

static const f32 mover_distances[MOVER_COUNT] = {
    12.0f, 3.0f, 9.0f, 1.0f, 11.0f, 5.0f, 2.0f, 8.0f, 4.0f, 10.0f, 6.0f, 7.0f,
};

static int seen_mover[MOVER_COUNT];
static int dispatch_count;

s32 CCollision_IntersectSegmentBox(void *ray, Box *box, f32 *out) {
    int i;
    (void)ray;
    for (i = 0; i < MOVER_COUNT; ++i) {
        if (box == &arena.movers[i].bounds) {
            *out = mover_distances[i];
            return 1;
        }
    }
    return 0;
}

void CInstanceCollision_BuildSweepQuery(void *self, void *scratch) {
    (void)self;
    memset(scratch, 0, 48);
}

void Instcol_TestEntityContact(void *self, void *scratch, LevelActor *candidate) {
    int idx;
    (void)self;
    (void)scratch;
    assert(candidate >= &arena.movers[0] && candidate < &arena.movers[MOVER_COUNT]);
    idx = (int)(candidate - &arena.movers[0]);
    assert(seen_mover[idx] == 0);
    seen_mover[idx] = 1;
    dispatch_count++;
}

/* Unused transitive references pulled by other functions in INSTCOL_PROCESSENTITYCONTACTS.c. */
s32 CCollision_TestSegmentPolygon(void *ray, void *poly, s32 keep) {
    (void)ray;
    (void)poly;
    (void)keep;
    return 0;
}
void Player_ReleaseObjectHandles(void *owner) { (void)owner; }
void Graphu64_InterpolateVector(void *out, f32 t, void *a, void *b) {
    (void)out;
    (void)t;
    (void)a;
    (void)b;
}
void Events_DeliverContactEffect(void *a, void *b, s32 c, s32 d, CVector3 e, u32 f) {
    (void)a;
    (void)b;
    (void)c;
    (void)d;
    (void)e;
    (void)f;
}
s32 Particle_GetEffectResource(void *p) {
    (void)p;
    return 0;
}
void Graphu64_SubtractVectors(void *out, void *a, void *b) {
    (void)out;
    (void)a;
    (void)b;
}
s32 InstHdr_UsesDefaultDefinitionHandling(void *actor) {
    (void)actor;
    return 0;
}
void Player_AddImpulse(void *actor, f32 amount) {
    (void)actor;
    (void)amount;
}
void **Gobjinst_RequestAnimatedModelVariant(void *actor, s32 variantIndex) {
    (void)actor;
    (void)variantIndex;
    return 0;
}
void Graphu64_ConvertMatrixToFloat(f32 *dst, void *src) {
    (void)dst;
    (void)src;
}
void ScaleMatrixLocal(void *matrix, f32 sx, f32 sy, f32 sz) {
    (void)matrix;
    (void)sx;
    (void)sy;
    (void)sz;
}
void Graphu64_TransformPoints(f32 *m, f32 *in, f32 *out, u32 count) {
    (void)m;
    (void)in;
    (void)out;
    (void)count;
}
void Cache_UnlockResource(void *cache, void *resource) {
    (void)cache;
    (void)resource;
}
void *SetN64_GetPackSection(void *pack, s32 index) {
    (void)pack;
    (void)index;
    return 0;
}
void **Cache_RequestResource(void *a, s32 b, s32 c, s32 d, s32 e, s32 f, s32 g, const char *h, s32 i) {
    (void)a;
    (void)b;
    (void)c;
    (void)d;
    (void)e;
    (void)f;
    (void)g;
    (void)h;
    (void)i;
    return 0;
}

/* Fill the upcoming stack frame with signaling-NaN bit patterns so any uninitialized float read traps FE_INVALID. */
__attribute__((noinline)) static void poison_stack_with_snan(void) {
    volatile uint32_t pad[512];
    int i;
    for (i = 0; i < 512; ++i) {
        pad[i] = 0x7f800001u;
    }
}

int main(void) {
    TestHitSelf self;
    int i;

    memset(&arena, 0, sizeof arena);
    memset(&g_world, 0, sizeof g_world);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(&self, 0, sizeof self);
    memset(seen_mover, 0, sizeof seen_mover);
    dispatch_count = 0;

    arena.state.flags = 0x10000u;
    arena.state.mode = 1;
    GUEST_SET(self.owner, &arena.owner);
    GUEST_SET(self.state, &arena.state);
    self.box.min.x = -10.0f;
    self.box.min.y = -10.0f;
    self.box.min.z = -10.0f;
    self.box.max.x = 10.0f;
    self.box.max.y = 10.0f;
    self.box.max.z = 10.0f;
    self.range = 20.0f;

    g_world.moverCount = MOVER_COUNT;
    for (i = 0; i < MOVER_COUNT; ++i) {
        arena.movers[i].flags = 0x100000u;
        arena.movers[i].bounds.min.x = -1.0f;
        arena.movers[i].bounds.min.y = -1.0f;
        arena.movers[i].bounds.min.z = -1.0f;
        arena.movers[i].bounds.max.x = 1.0f;
        arena.movers[i].bounds.max.y = 1.0f;
        arena.movers[i].bounds.max.z = 1.0f;
        GUEST_SET(g_world.movers[i], &arena.movers[i]);
    }

    assert(feenableexcept(FE_INVALID) >= 0);
    poison_stack_with_snan();
    InstCol_ProcessEntityContacts(&self);

    assert(dispatch_count == MOVER_COUNT);
    for (i = 0; i < MOVER_COUNT; ++i) {
        assert(seen_mover[i] == 1);
    }

    puts("instcol_sort_guest64: ok");
    return 0;
}
