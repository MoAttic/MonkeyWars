/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The particle, mark, ribbon and timer pools fill, reuse and reset the same way, and the censored
 * ids select the same effects. */
#include "COMMON/OBJRECAT18V6.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SCENE_RESOURCE_STATE.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/WORLD.H"
#include "PORT/CENSORED_EFFECTS.H"
#include "RENDER/ANIMATION_FRAME_AND_RIBBON_VIEWS.H"
#include "fxdet_digest.h"

#include <string.h>
#include "SYSTEM/FX_SPAWNIMPACTMARK.H"

struct Lists18;

extern void Lists_ClearHeader(void *header);

extern void Fx_AddTimedCallback(void *owner, void (*callback)(void *), void *data,
                                s32 remainingCalls, f32 interval);
extern void Hud_InitializeWorldActorPools(RibbonWorld *world);
extern void *Lists_MoveHeadToInactiveList(struct Lists18 *lists);
extern void *Fx_AllocateRibbonVertices(void *vertexPool, s32 vertexCount);
extern void Fx_ResetRibbonVertexPool(void *object);
extern void *Fx_AppendRibbonSegment(void *effectSystem, void *ribbon, void *local);
extern void Fx_RecycleOwnerParticles(RibbonWorld *world, void *owner);
extern void Fx_UpdateTimedCallbacks(void *owner);
extern void Batch_InitSlotPool(SlotPool *pool, void *resource);
extern void Particle_Release(EffectSystem *world, Shared_Particle *particle);
extern void List_RemoveIntrusive(void *list, void *node);
extern void List_PrependIntrusive(void *list, void *node);

enum { PARTICLES = 128, MARKS = 100, SEGMENTS = 96, VERTICES = 300 };

static RibbonWorld world;
static SlotPool pool;
static int timer_calls;

static void count_call(void *timer) {
    (void)timer;
    ++timer_calls;
}

/* A floor through the middle of the box asked for, that looks up. */
static bool floor_ground(const float low[3], const float high[3], MoTechLevelMesh *out) {
    static MoTechVec3 corners[4];
    static uint32_t indices[6] = {0, 1, 2, 0, 2, 3};
    static uint16_t surfaces[2];
    const float y = 0.5f * (low[1] + high[1]);
    corners[0] = motech_vec3(low[0], y, low[2]);
    corners[1] = motech_vec3(low[0], y, high[2]);
    corners[2] = motech_vec3(high[0], y, high[2]);
    corners[3] = motech_vec3(high[0], y, low[2]);
    *out = (MoTechLevelMesh){corners, indices, surfaces, 4, 2};
    return true;
}

static const float ink[4] = {0.0f, 0.0f, 0.0f, 0.8f};

/* Plays one round on whatever the world holds, after the game's own pool setup, and digests what a
 * player would see. */
static uint64_t play_round(int marks) {
    static int owner;
    static struct CROMSwoosh_t record;
    uint64_t digest = FXDET_SEED;
    float place[4][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {5, 6, 7, 1}};

    Hud_InitializeWorldActorPools(&world);
    Fx_ResetRibbonVertexPool(&world.vertexPool);
    Test_Check(world.recordList.count == MARKS, "a new round has every mark record free");

    R_Decals_Reset(floor_ground);
    for (int i = 0; i < marks; ++i) {
        g_particleQuadDisplayListState = 0;
        const CVector3 at = {(f32)i, 2.0f, 3.0f};
        Test_Check(Fx_SpawnImpactMark(&world, at, (CVector3){0, 1, 0}, R_DECAL_BULLET, ink),
                   "a mark is laid even past the ring's places");
    }
    for (uint32_t place = 0; place < R_DECAL_PLACES; ++place) {
        R_DecalMark mark;
        const bool shown = R_Decals_Get(place, &mark);
        Fxdet_FoldInt(&digest, shown ? (int)mark.vertex_count : -1);
        Fxdet_FoldInt(&digest, shown ? (int)(mark.variant >> 1U) : -1);
    }
    Fx_RecycleOwnerParticles(&world, &owner);
    Fxdet_FoldInt(&digest, world.recordList.count);

    ItemMenuRenderNode *ribbon = Lists_MoveHeadToInactiveList((struct Lists18 *)&world.lists);
    Test_Check(ribbon != 0, "a ribbon");
    /* As the game's ribbon attach does: a ribbon taken from the pool starts with no segments. */
    Lists_ClearHeader((void *)&ribbon->vertices);
    record.total = 1.0f;
    ribbon->node = &record;
    int segments = 0;
    while (Fx_AppendRibbonSegment(&world, ribbon, place) != 0)
        ++segments;
    Test_Check(segments == SEGMENTS, "the segment pool saturates at its size");
    Fxdet_FoldInt(&digest, ribbon->vertexCount);

    const Vtx *rows = Fx_AllocateRibbonVertices(&world.vertexPool, VERTICES);
    Test_Check(rows != 0 && Fx_AllocateRibbonVertices(&world.vertexPool, 1) == 0,
               "the vertex pool saturates");
    Fx_ResetRibbonVertexPool(&world.vertexPool);
    Test_Check(Fx_AllocateRibbonVertices(&world.vertexPool, VERTICES) == rows,
               "and a reset hands the same rows out");

    timer_calls = 0;
    g_frameElapsedTime = 1.0f;
    for (int i = 0; i < 8; ++i)
        Fx_AddTimedCallback(&world, count_call, 0, 2, 1.0f);
    for (int i = 0; i < 6; ++i)
        Fx_UpdateTimedCallbacks(&world);
    Test_Check(timer_calls == 3 * 2, "only three timers fit and each runs as asked");
    Fxdet_FoldInt(&digest, timer_calls);
    Fxdet_FoldInt(&digest, marks);
    return digest;
}

static uint64_t ribbon_world(int poison, int marks) {
    memset(&world, poison, sizeof world);
    return play_round(marks);
}

/* Fills the particle pool, releases some slots and hands them out again in the order they came
 * back. */
static uint64_t particle_pool(int poison, int released) {
    static struct {
        u32 sections, offset, end;
        struct Shared_ParticleEvents events;
    } pack;
    static EffectEntry effect;
    static s32 live;
    Shared_Particle *held[PARTICLES];
    uint64_t digest = FXDET_SEED;

    memset(&pool, poison, sizeof pool);
    memset(&pack, 0, sizeof pack);
    pack.sections = 1;
    pack.offset = offsetof(__typeof__(pack), events);
    pack.end = sizeof pack;
    for (int i = 0; i < 14; ++i)
        pack.events.sounds[i] = 0xFFFF;
    memset(&effect, 0, sizeof effect);
    g_world.batchSlotPool.resource = &pack;
    Batch_InitSlotPool(&pool, &pack);
    Test_Check(pool.free.count == PARTICLES, "every slot starts free");
    live = 0;
    for (int i = 0; i < PARTICLES; ++i) {
        Shared_Particle *p = pool.free.head;
        Test_Check(p != 0, "a slot until the pool is full");
        List_RemoveIntrusive(&pool.free, p);
        List_PrependIntrusive(&pool.lists[i % 3], p);
        p->list = &pool.lists[i % 3];
        p->flags = 0x100;
        p->inst.type = 200;
        p->desc = &effect;
        p->handle = NULL;
        p->ownerId = &live;
        p->activeSwooshes = 0;
        p->sound = 0;
        p->mode0 = p->mode1 = p->mode2 = 0;
        ++live;
        held[i] = p;
        Fxdet_FoldInt(&digest, p - pool.effects);
    }
    Test_Check(pool.free.head == 0 && pool.free.count == 0, "a full pool has no slot");
    for (int i = 0; i < released; ++i)
        Particle_Release(&pool, held[i * 7 % PARTICLES]);
    Test_Check(pool.free.count == released && live == PARTICLES - released,
               "released slots and owner counts return");
    Particle_Release(&pool, held[0]);
    Test_Check(pool.free.count == released && live == PARTICLES - released,
               "a second release does nothing");
    for (int i = released - 1; i >= 0; --i) {
        Shared_Particle *p = pool.free.head;
        Test_Check(p == held[i * 7 % PARTICLES], "the slot released last is reused first");
        List_RemoveIntrusive(&pool.free, p);
        Fxdet_FoldInt(&digest, p - pool.effects);
    }
    return digest;
}

/* The censored switch decides which of the ids around the censored ones are spawned. */
static uint64_t censored(int poison, int censor) {
    uint64_t digest = FXDET_SEED;
    int dropped = 0;

    (void)poison;
    for (int id = 0; id < 1500; ++id) {
        const int variant = censor && Censored_IsAnimationVariant(id);
        const int attached = censor && Censored_IsAttachedEffect(id);
        dropped += variant + attached;
        Fxdet_FoldInt(&digest, variant * 2 + attached);
    }
    Test_Check(dropped == (censor ? 5 : 0),
               "censoring drops four animation variants and one attached kind");
    return digest;
}

int main(void) {
    static const int mark_counts[] = {40, MARKS, MARKS + 1, MARKS * 2 + 3};
    static const int releases[] = {1, 17, 128};
    static const int switches[] = {0, 1};

    Fxdet_Matrix(ribbon_world, mark_counts, 4, "effect world digests");
    Fxdet_Matrix(particle_pool, releases, 3, "particle pool digests");
    Fxdet_Matrix(censored, switches, 2, "censored selection digests");

    /* A round reset over the leftovers of a full round plays like a first round. */
    for (int i = 0; i < 4; ++i) {
        const uint64_t fresh = ribbon_world(FXDET_POISON_A, mark_counts[i]);
        play_round(MARKS * 3);
        Test_Check(play_round(mark_counts[i]) == fresh, "a reset leaves nothing of the last round");
    }
    puts("fxdet_pools: ok");
    return 0;
}
