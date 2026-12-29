/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Hostile inputs of the particle pool: a full pool, repeated release, particles with no life or no
 * place, tick rates and missing owners. The real pool, release and system step run over one effect
 * pack that names no event. */
#include "COMMON/GAME_SESSION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/PARTICLE_ATTACHMENT_AND_OWNER_VIEWS.H"
#include "COMMON/PARTICLE_LIGHTING.H"
#include "COMMON/PROBE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/S1.H"
#include "COMMON/SCENE_RESOURCE_STATE.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/WORLD.H"
#include "SYSTEM/CONTACT_EFFECT.H"
#include "SYSTEM/LIST.H"
#include "qcommon/com_rng.h"
#include "test_check.h"

#include <float.h>
#include <limits.h>
#include <math.h>
#include <stddef.h>
#include <string.h>

extern void Batch_InitSlotPool(SlotPool *pool, void *resource);
extern void Particle_Release(EffectSystem *system, Shared_Particle *particle);
extern void Particle_UpdateSystem(EffectSystem *system);
extern void Particle_InsertEntryGroup(EffectSystem *system, Shared_Particle *particle);
extern void Particle_ReleaseOwnerListOneEffects(struct EffectSystem *system, void *owner);
extern s32 Particle_CountOwnerListOneEffects(struct EffectSystem *system, void *owner);
extern void Particle_ReleaseOwnerListTwoEffects(struct EffectSystem *system, void *owner);
extern void Particle_RetireOwnedActors(EffectSystem *system, void *owner);
extern void Particle_AverageOwnerEffectPositions(EffectSystem *system, void *owner,
                                                 CVector3 *average);
extern void Particle_FindNearestForeignEffectDistance(EffectSystem *system, LevelActor *actor,
                                                      f32 *distance);
extern void Particle_SpawnInterpolatedTrail(Shared_Particle *particle);
extern s32 Particle_RandomInclusiveCount(s32 maximum);
extern s32 Particle_IsKind2Or86Or273Or294(Shared_Particle *particle);
extern s32 Particle_IsKind5To7Or9Or17Or19Or26Or257Or272(Shared_Particle *particle);
extern s32 Particle_IsKind8Or13Or18(Shared_Particle *particle);
extern float Particle_GetConditionalFirstValue(Shared_Particle *particle);
extern f32 Particle_GetConditionalSecondValue(Shared_Particle *particle);
extern int Particle_HasSurfaceFlag(void *particle);
extern s32 Particle_MapEventTenToZero(s32 event);
extern void Particle_FlagKind86ModeTwo(void *particle, s32 mode);
extern void Particle_MarkNearbyObjects(s32 unused, Shared_Particle *center,
                                       Shared_Particle **objects, s32 count);
extern void Particle_UpdateNearbyObjectFlags(int context, Shared_Particle **objects, int count);
extern void Particle_ApplyDirectionalAcceleration(Shared_Particle *particle);
extern void Particle_Update(Shared_Particle *particle, f32 frameStep);

enum { POOL = 128, NO_EVENT = 0xFF };

/* One effect pack of one section: the event record, the trail header and the acceleration record.
 */
static struct {
    u32 count, offset, total;
    struct Shared_ParticleEvents events;
    struct TrailState trail;
    u32 align;
    struct ParamsParticleApplyDirectionalAcceleration motion;
} pack;

#define PACK_REF(member)                                                                           \
    ((u32)(offsetof(__typeof__(pack), member) - offsetof(__typeof__(pack), events)))

static EffectEntry entry;
static s32 owned;
static int owner;

static SlotPool *pool(void) {
    return &g_world.batchSlotPool;
}

static void reset_pool(void) {
    memset(&g_world, 0, sizeof g_world);
    memset(&entry, 0, sizeof entry);
    memset(&pack, 0, sizeof pack);
    pack.count = 1;
    pack.offset = offsetof(__typeof__(pack), events);
    pack.total = sizeof pack;
    memset(pack.events.particles, NO_EVENT, sizeof pack.events.particles);
    memset(pack.events.effects, NO_EVENT, sizeof pack.events.effects);
    memset(pack.events.sounds, NO_EVENT, sizeof pack.events.sounds);
    entry.generalRef = PACK_REF(trail);
    entry.physicsRef = PACK_REF(motion);
    memset(pool(), 0, sizeof *pool());
    Batch_InitSlotPool(pool(), &pack);
    pool()->resource = &pack;
    owned = 0;
}

/* Takes a free particle onto the second active list, as a spawn does, or NULL when the pool is used
 * up. */
static Shared_Particle *take(u16 type) {
    Shared_Particle *particle = pool()->free.head;
    if (particle == 0)
        return 0;
    List_RemoveIntrusive(&pool()->free, particle);
    particle->inst.type = type;
    particle->desc = &entry;
    particle->flags = 0x100;
    particle->owner = &owner;
    particle->ownerId = &owned;
    particle->list = &pool()->lists[1];
    List_AppendIntrusive(&pool()->lists[1], particle);
    ++owned;
    return particle;
}

static void take_all(u16 type) {
    int taken = 0;
    while (taken <= POOL && take(type) != 0)
        ++taken;
    Test_Check(taken == POOL && pool()->free.count == 0 && pool()->free.head == 0,
               "the pool ends at its size");
}

static void check_all_free(const char *why) {
    Test_Check(pool()->free.count == POOL && pool()->lists[1].count == 0 &&
                   pool()->lists[1].head == 0 && pool()->groups.count == 0 && owned == 0,
               why);
}

static void test_release_twice(void) {
    reset_pool();
    take_all(3);
    for (int i = 0; i < POOL; i += 2)
        Particle_InsertEntryGroup(pool(), &pool()->effects[i]);
    Test_Check(pool()->groups.count == POOL / 2, "half the particles are drawn in groups");
    for (int i = 0; i < POOL; ++i)
        Particle_Release(pool(), &pool()->effects[i]);
    check_all_free("every particle comes back with its owner count");
    for (int i = 0; i < POOL; ++i)
        Particle_Release(pool(), &pool()->effects[i]);
    check_all_free("a second release changes nothing");
    take_all(3);
}

static void test_owner_release(void) {
    static const u16 types[] = {1007, 1054};
    CVector3 average;

    reset_pool();
    Particle_AverageOwnerEffectPositions(pool(), &owner, &average);
    Test_Check(average.x == 0.0f && average.y == 0.0f && average.z == 0.0f,
               "no effect averages to the origin");
    Test_Check(Particle_CountOwnerListOneEffects(pool(), &owner) == 0, "and counts none");
    for (int i = 0; i < 4; ++i) {
        Shared_Particle *particle = take(types[i % 2]);
        particle->inst.pos = (CVector3){(f32)i, 20000.0f, -10984.0f};
    }
    Particle_AverageOwnerEffectPositions(pool(), &owner, &average);
    Test_Check(average.x == 1.5f && average.y == 20000.0f && average.z == -10984.0f,
               "the average of four");
    ((Shared_Particle *)pool()->lists[1].head)->inst.pos.x = NAN;
    Particle_AverageOwnerEffectPositions(pool(), &owner, &average);
    Test_Check(isnan(average.x) && average.y == 20000.0f,
               "a place with no number spoils only its axis");
    Particle_ReleaseOwnerListTwoEffects(pool(), &owner);
    Particle_ReleaseOwnerListOneEffects(pool(), 0);
    Test_Check(Particle_CountOwnerListOneEffects(pool(), &owner) == 4,
               "another list or owner releases none");
    Particle_ReleaseOwnerListOneEffects(pool(), &owner);
    Particle_ReleaseOwnerListOneEffects(pool(), &owner);
    check_all_free("an owner's effects are released once");

    reset_pool();
    for (int i = 0; i < 4; ++i)
        take(types[i % 2]);
    Particle_RetireOwnedActors(pool(), &owner);
    Particle_RetireOwnedActors(pool(), &owner);
    check_all_free("retired effects are released once");
}

static void test_nearest_foreign(void) {
    static LevelActor actor;
    f32 distance = 0.0f;
    f32 empty;

    reset_pool();
    Particle_FindNearestForeignEffectDistance(pool(), &actor, &empty);
    Shared_Particle *lost = take(3);
    lost->inst.pos = (CVector3){NAN, NAN, NAN};
    Particle_InsertEntryGroup(pool(), lost);
    Particle_FindNearestForeignEffectDistance(pool(), &actor, &distance);
    Test_Check(distance == empty, "an effect with no place is never the nearest");
    Shared_Particle *near = take(3);
    near->inst.pos = (CVector3){3.0f, 4.0f, 0.0f};
    Particle_InsertEntryGroup(pool(), near);
    Particle_FindNearestForeignEffectDistance(pool(), &actor, &distance);
    Test_Check(distance == 25.0f, "the squared distance of the nearest");
}

static void test_expiry_at_tick_rates(void) {
    static const int rates[] = {1, 37, 984};

    g_cameraVolumeBounds.min.x = g_cameraVolumeBounds.min.y = g_cameraVolumeBounds.min.z =
        -20000.0f;
    g_cameraVolumeBounds.max.x = g_cameraVolumeBounds.max.y = g_cameraVolumeBounds.max.z = 20000.0f;
    for (size_t r = 0; r < sizeof rates / sizeof rates[0]; ++r) {
        reset_pool();
        const f32 step = 1.0f / (f32)rates[r];
        g_frameElapsedTime = step;
        g_gameSession.simFrozen = 0;
        take(3)->life = 0;
        take(3)->life = INT_MIN;
        take(3)->life = 1;
        Shared_Particle *ageless = take(3);
        ageless->life = 100;
        ageless->time = NAN;
        Shared_Particle *lost = take(3);
        lost->life = 100;
        lost->inst.pos = (CVector3){NAN, INFINITY, -INFINITY};
        Shared_Particle *old = take(3);
        old->life = 100;
        old->time = INFINITY;

        g_gameSession.simFrozen = 1;
        Particle_UpdateSystem(pool());
        Test_Check(pool()->lists[1].count == 6, "a paused step frees nothing");
        g_gameSession.simFrozen = 0;
        g_world.frozen = 1;
        Particle_UpdateSystem(pool());
        Test_Check(pool()->lists[1].count == 6, "a frozen world frees nothing");
        g_world.frozen = 0;
        Particle_UpdateSystem(pool());
        check_all_free("a particle with no life or no place is freed in one step");
        Particle_UpdateSystem(pool());
        check_all_free("and stays freed");
        Test_Check(g_frameElapsedTime == step, "the frame time is put back");
    }
}

static void test_empty_trail(void) {
    static const s8 counts[] = {0, -1, -128};

    for (size_t i = 0; i < sizeof counts / sizeof counts[0]; ++i) {
        reset_pool();
        pack.trail.count = counts[i];
        Shared_Particle *particle = take(3);
        particle->inst.velocity = (CVector3){NAN, 0.0f, 0.0f};
        Particle_SpawnInterpolatedTrail(particle);
        Test_Check(pool()->free.count == POOL - 1, "a trail with no segment spawns nothing");
    }
}

static f32 speed_after(s32 accel, s32 limit, f32 start) {
    reset_pool();
    pack.motion.accel = (u16)accel;
    pack.motion.limit = (u16)limit;
    Shared_Particle *particle = take(3);
    particle->direction = (CVector3){1.0f, 0.0f, 0.0f};
    particle->inst.velocity = (CVector3){start, 0.0f, 0.0f};
    Particle_ApplyDirectionalAcceleration(particle);
    return particle->inst.velocity.x;
}

static void test_acceleration(void) {
    /* The record holds the upper half of each float. */
    enum { ONE = 0x3F80, MINUS_ONE = 0xBF80, FIVE = 0x40A0 };

    Test_Check(speed_after(0, FIVE, 100.0f) == 100.0f,
               "no acceleration leaves the speed, over the limit or not");
    Test_Check(speed_after(ONE, FIVE, 1.0f) == 2.0f, "one step of acceleration");
    Test_Check(speed_after(ONE, FIVE, 100.0f) == 5.0f, "the speed limit");
    Test_Check(speed_after(MINUS_ONE, FIVE, 3.0f) == 5.0f, "braking stops at its floor");
    Test_Check(isnan(speed_after(ONE, FIVE, NAN)), "a speed with no number stays one");
}

static void test_kinds(void) {
    static Shared_Particle particle;

    for (s32 kind = 0; kind <= UINT16_MAX; ++kind) {
        particle.inst.type = (u16)kind;
        const int first = kind == 2 || kind == 86 || kind == 273 || kind == 294;
        const int second = (kind >= 5 && kind <= 7) || kind == 9 || kind == 17 || kind == 19 ||
                           kind == 26 || kind == 257 || kind == 272;
        const int third = kind == 8 || kind == 13 || kind == 18;
        Test_Check(Particle_IsKind2Or86Or273Or294(&particle) == first, "the first set of kinds");
        Test_Check(Particle_IsKind5To7Or9Or17Or19Or26Or257Or272(&particle) == second,
                   "the second set of kinds");
        Test_Check(Particle_IsKind8Or13Or18(&particle) == third, "the third set of kinds");
        particle.flags = 0;
        Particle_FlagKind86ModeTwo(&particle, 2);
        Test_Check((particle.flags != 0) == (kind == 86), "only kind 86 is flagged");
        particle.flags = 0;
        Particle_FlagKind86ModeTwo(&particle, -2);
        Test_Check(particle.flags == 0, "and only in mode two");
    }
}

static void test_small_reads(void) {
    static Shared_Particle particle;

    reset_pool();
    particle.desc = &entry;
    particle.rot.x = NAN;
    particle.rot.y = -INFINITY;
    Test_Check(isnan(Particle_GetConditionalFirstValue(&particle)), "the first offset as stored");
    Test_Check(Particle_GetConditionalSecondValue(&particle) == -INFINITY,
               "the second offset as stored");
    entry.rangeModeFlag = -1;
    Test_Check(Particle_GetConditionalFirstValue(&particle) == 0.0f, "a model has no first offset");
    Test_Check(Particle_GetConditionalSecondValue(&particle) == 0.0f,
               "a model has no second offset");
    particle.flags = -1;
    Test_Check(Particle_HasSurfaceFlag(&particle) == 1, "the surface flag is one bit");
    particle.flags = -5; /* every bit but the surface bit */
    Test_Check(Particle_HasSurfaceFlag(&particle) == 0, "and no other bit");
    Test_Check(Particle_MapEventTenToZero(10) == 0 &&
                   Particle_MapEventTenToZero(INT_MIN) == INT_MIN &&
                   Particle_MapEventTenToZero(-10) == -10,
               "only event ten is mapped");
    Test_Check(Particle_RandomInclusiveCount(0) == 0, "a count of zero draws zero");
    for (int i = 0; i < 1000; ++i) {
        const s32 small = Particle_RandomInclusiveCount(1);
        const s32 large = Particle_RandomInclusiveCount(INT_MAX - 1);
        Test_Check(small >= 0 && small <= 1 && large >= 0 && large <= INT_MAX - 1,
                   "a count stays in its range");
    }
}

static void test_nearby(void) {
    static Shared_Particle center;
    static Shared_Particle other;
    static Shared_Particle *objects[1] = {&other};

    other.inst.type = 3;
    other.life = 100;
    Particle_MarkNearbyObjects(0, &center, objects, 0);
    Particle_MarkNearbyObjects(0, &center, objects, INT_MIN);
    Particle_UpdateNearbyObjectFlags(0, objects, -1);
    Test_Check(other.life == 100, "no object is marked from an empty list");
    center.inst.pos.x = NAN;
    Particle_MarkNearbyObjects(0, &center, objects, 1);
    Test_Check(other.life == 100, "nothing is near a place with no number");
    center.inst.pos.x = 256.0f;
    Particle_MarkNearbyObjects(0, &center, objects, 1);
    Test_Check(other.life == 1, "an object at the range is marked");
}

/* The armed PFM Mine, its reach in the units of the record, and the effect row its blast has. */
enum { MINE = 1035, MINE_REACH = 30, MINE_BLAST = 17, BLAST_SLOT = 10 };

static int blasts;

static void count_blast(void *target, void *source, s32 effect, CVector3 position, ContactEffectStyle style) {
    (void)target, (void)source, (void)effect, (void)position, (void)style;
    ++blasts;
}

/* Steps an armed mine at the origin once beside two fighters, the second one at the first one's side. */
static Shared_Particle *step_mine(float away) {
    static SharedPlayer fighters[2];
    static Resource_u1 body;

    reset_pool();
    memset(fighters, 0, sizeof fighters);
    body.kind = 1;
    for (int i = 0; i < 2; ++i) {
        fighters[i].actor.definition = &body;
        fighters[i].actor.position0.x = away;
    }
    fighters[0].next = &fighters[1];
    g_transientPlayerList = (void *)&fighters[0];
    g_collisionCurrentActor = &g_currentActorInstance;
    g_world.mode = 4; /* a match in play, which alone delivers effects */
    entry.playerContactRadius = MINE_REACH;
    pack.events.effects[BLAST_SLOT] = MINE_BLAST;
    blasts = 0;
    Shared_Particle *mine = take(MINE);
    mine->owner = 0;
    mine->life = 300;
    Particle_Update(mine, 0.5f);
    g_transientPlayerList = 0;
    return mine;
}

static void test_mine_goes_off_once(void) {
    const EffectCallbackRow row = g_effectCallbackFlags[MINE_BLAST];
    /* The blast of the game runs once for each body. This row runs once for each blast. */
    const ContactEffectHandler counter = count_blast;
    g_effectCallbackFlags[MINE_BLAST].handler = (void *)counter;
    g_effectCallbackFlags[MINE_BLAST].flags = 0;
    const Shared_Particle *mine = step_mine(400.0f);
    Test_Check(blasts == 0 && ((u32)mine->flags & 0x100U) != 0U && owned == 1, "a mine waits for a fighter in reach");
    mine = step_mine(100.0f);
    Test_Check(blasts == 1, "two fighters in reach set a mine off once");
    Test_Check(((u32)mine->flags & 0x100U) == 0U, "and it is gone");
    check_all_free("its slot is free again");
    g_effectCallbackFlags[MINE_BLAST] = row;
}

int main(void) {
    Com_RngReseed(7);
    test_release_twice();
    test_owner_release();
    test_nearest_foreign();
    test_expiry_at_tick_rates();
    test_empty_trail();
    test_acceleration();
    test_kinds();
    test_small_reads();
    test_nearby();
    test_mine_goes_off_once();
    puts("particle_edges: ok");
    return 0;
}
