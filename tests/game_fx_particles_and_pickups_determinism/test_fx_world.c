/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The effect world run twice over: impact marks and their recycling, timed callbacks, the ribbon
 * trails of particles from spawn to expiry, the animation frame pick and the ribbon vertex rows. */
#include "COMMON/EFFECTCONTRIBUTION.H"
#include "COMMON/OBJRECAT18V6.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/WORLD.H"
#include "RENDER/ANIMATION_FRAME_AND_RIBBON_VIEWS.H"
#include "RENDER/LINKED_BUILDCOLOREDRIBBONVERTICES.H"
#include "RENDER/RIBBON_SHAPES.H"
#include "SYSTEM/FX_SPAWNIMPACTMARK.H"
#include "SYSTEM/TIMED_EFFECT_AND_ITEM_MENU_VIEWS.H"
#include "blood_pack.h"
#include "determinism.h"

extern void Hud_InitializeWorldActorPools(RibbonWorld *world);
extern void Fx_UpdateEffectLists(void *owner);
extern void Fx_AttachActorRibbon(RibbonWorld *world, Shared_Particle *actor, s32 resourceId);
extern void Fx_AddParticleRibbonSamples(RibbonWorld *world, Shared_Particle *particle,
                                        PackedMatrixWords *matrix);
extern void Fx_DetachParticleSwooshes(RibbonWorld *world, Shared_Particle *particle);
extern s32 Fx_SelectAnimationFrame(ItemMenuRenderNode *state, AnimationFrameDefinition *definition,
                                   s32 *frameCount);
extern void Fx_RecycleOwnerParticles(RibbonWorld *world, void *owner);
extern void Graphu64_IdentityMatrix(void *matrix);
extern void Graphu64_ConvertMatrixToFixed(void *source, void *destination);
extern s32 g_lightingBufferIndex;

enum { TICKS = 48, SURFACES = 10, SHOTS = 4 };

static RibbonWorld world;
static int owners[3];
static int timerCalls;

static struct {
    u32 count, offset, total;
    struct CROMSwoosh_t record;
} ribbonPack;

static void count_call(void *timer) {
    (void)timer;
    ++timerCalls;
}

static void reset(const DetRun *run) {
    memset(&world, run->poison, sizeof world);
    g_gameSession.simFrozen = 0;
    g_frameElapsedTime = Det_Step(run);
    g_particleSimulationTimeScale = 1.0f;
    g_roundTimerStep = 1.0f;
    g_lightingBufferIndex = 0;
    timerCalls = 0;
    Hud_InitializeWorldActorPools(&world);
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

static void add_marks(const DetRun *run, Digest *digest) {
    BloodPack blood = BloodPack_Make();
    g_world.batchSlotPool.resource = &blood;
    R_Decals_Reset(floor_ground);
    for (int i = 0; i < 130; ++i) {
        const CVector3 at = {(f32)run->width * 0.5f - (f32)i, (f32)run->height * 0.25f, (f32)i};
        const CVector3 normal = {(f32)(i % 3), (f32)run->height, (f32)(i % 2)};
        g_particleQuadDisplayListState = 0;
        Det_Int(digest, Fx_SpawnImpactMark(&world, at, normal, (R_DecalKind)(i % R_DECAL_KINDS), ink));
        /* A second mark in the same frame is refused. */
        Det_Int(digest, Fx_SpawnImpactMark(&world, at, normal, R_DECAL_BULLET, ink));
    }
    g_world.batchSlotPool.resource = 0;
    Fx_RecycleOwnerParticles(&world, &owners[1]);
    for (uint32_t place = 0; place < R_DECAL_PLACES; ++place) {
        R_DecalMark mark;
        if (!R_Decals_Get(place, &mark)) {
            continue;
        }
        Det_Int(digest, place);
        Det_Int(digest, mark.kind);
        Det_Int(digest, mark.variant);
        Det_Int(digest, (long long)mark.vertex_count);
        for (size_t v = 0; v < mark.vertex_count; ++v) {
            DET_ADD(digest, mark.vertices[v].position);
            DET_ADD(digest, mark.vertices[v].u);
            DET_ADD(digest, mark.vertices[v].v);
        }
    }
    Det_Int(digest, world.recordList.count);
}

static void add_ribbons(Digest *digest) {
    for (const ItemMenuRenderNode *ribbon = world.lists.inactive.head; ribbon != 0;
         ribbon = ribbon->next) {
        Det_Int(digest, ribbon - world.shapes);
        DET_ADD(digest, ribbon->flags);
        DET_ADD(digest, ribbon->value);
        DET_ADD(digest, ribbon->total);
        DET_ADD(digest, ribbon->length);
        DET_ADD(digest, ribbon->phase);
        DET_ADD(digest, ribbon->retries);
        DET_ADD(digest, ribbon->vertexCount);
        Det_Int(digest, ribbon->object != 0);
        for (const RibbonSegment *segment = ribbon->vertices; segment != 0;
             segment = segment->next) {
            Det_Int(digest, segment - world.actors);
            DET_ADD(digest, segment->value);
            DET_ADD(digest, segment->position);
            DET_ADD(digest, segment->matrices);
            DET_ADD(digest, segment->phase);
            DET_ADD(digest, segment->segmentLength);
            Det_Int(digest, segment->attachedEntity != 0);
        }
    }
    Det_Int(digest, world.actorList.count);
    Det_Int(digest, world.lists.active.count);
    Det_Int(digest, world.lists.inactive.count);
}

/* Trails: two particles with their own ribbons and two that share their owner's linked ribbon. */
static void run_trails(const DetRun *run, Digest *digest) {
    static Shared_Particle shots[SHOTS];
    static EffectEntry plain, linked;
    static int shooter;

    memset(shots, 0, sizeof shots);
    memset(&plain, 0, sizeof plain);
    linked = plain;
    linked.flags = 0x10000u;
    for (int i = 0; i < SHOTS; ++i) {
        shots[i].desc = i < 2 ? &plain : &linked;
        shots[i].owner = &shooter;
        shots[i].inst.type = 2;
        Fx_AttachActorRibbon(&world, &shots[i], 0);
    }
    for (int tick = 0; tick < TICKS; ++tick) {
        if (tick < TICKS / 2) {
            f32 place[16];
            PackedMatrixWords packed;
            Graphu64_IdentityMatrix(place);
            place[12] = (f32)run->width * (f32)tick / (f32)TICKS;
            place[13] = (f32)run->height / (f32)(tick + 1);
            place[14] = (f32)tick;
            Graphu64_ConvertMatrixToFixed(place, &packed);
            for (int i = 0; i < 2; ++i) {
                Fx_AddParticleRibbonSamples(&world, &shots[i], &packed);
            }
        }
        if (tick == TICKS / 2) {
            Fx_DetachParticleSwooshes(&world, &shots[0]);
        }
        g_lightingBufferIndex = tick % 2;
        Fx_UpdateEffectLists(&world);
        for (ItemMenuRenderNode *ribbon = world.lists.inactive.head; ribbon != 0;
             ribbon = ribbon->next) {
            Fx_UpdateNodeFractions(ribbon);
        }
        add_ribbons(digest);
    }
    for (int i = 0; i < SHOTS; ++i) {
        Det_Int(digest, shots[i].activeSwooshes);
    }
}

static void add_timers(const DetRun *run, Digest *digest) {
    Fx_AddTimedCallback(&world, count_call, 0, 3, 1.0f);
    Fx_AddTimedCallback(&world, count_call, 0, (s32)run->hz, (f32)run->width / 37.0f);
    Fx_AddTimedCallback(&world, count_call, 0, 2, (f32)run->height);
    for (int tick = 0; tick < TICKS; ++tick) {
        Fx_UpdateEffectLists(&world);
        Det_Int(digest, timerCalls);
        /* The timer lists share the ribbon list header, whose head is typed as a ribbon. */
        for (const TimedEffect *timer = (const void *)world.timerLists.inactive.head; timer != 0;
             timer = timer->next) {
            Det_Int(digest, timer - world.timers);
            DET_ADD(digest, timer->remainingTime);
            DET_ADD(digest, timer->remainingCalls);
        }
    }
}

static void fx_world(const DetRun *run, Digest *digest) {
    reset(run);
    add_marks(run, digest);
    add_timers(run, digest);
    run_trails(run, digest);
}

static void frames(const DetRun *run, Digest *digest) {
    for (int mode = 0; mode < 4; ++mode) {
        for (int i = 0; i < TICKS; ++i) {
            AnimationFrameDefinition definition = {.mode = (u8)mode};
            ItemMenuRenderNode state = {.total = (f32)i * Det_Step(run), .cachedFrame = -1};
            s32 count = (s32)(run->width % 63u) + 1;
            Det_Int(digest, Fx_SelectAnimationFrame(&state, &definition, &count));
        }
    }
}

static void ribbon_rows(const DetRun *run, Digest *digest) {
    static struct {
        struct CROMSwoosh_t record;
        struct Blend more;
    } swoosh;
    const f32 width = (f32)run->width;
    const f32 height = (f32)run->height;
    const RibbonCorner from[2] = {{{width, 0, 1}}, {{0, height, -1}}};
    const RibbonCorner to[2] = {{{-height, 2, width}}, {{width, height, 0}}};
    struct Blend blends[2] = {{.first = 0, .second = 1}, {.first = 1, .second = 0}};
    ItemMenuRenderNode ribbon;
    RibbonSegment segment;
    Morph morph;
    Vtx row[2];

    memset(&swoosh, 0, sizeof swoosh);
    swoosh.record.total = 30.0f;
    swoosh.record.span = 10.0f;
    memset(&ribbon, run->poison, sizeof ribbon);
    memset(&segment, run->poison, sizeof segment);
    memset(&morph, 0, sizeof morph);
    memset(row, 0, sizeof row);
    ribbon.node = &swoosh.record;
    morph.count = 2;
    morph.blends = blends;
    morph.first = from;
    morph.second = to;
    morph.firstFrame = 1.0f;
    morph.secondFrame = 1.0f / (f32)run->hz;
    for (int i = 0; i < TICKS; ++i) {
        ribbon.value = (f32)i * Det_Step(run);
        segment.value = 30.0f - (f32)i;
        Fx_BuildColoredRibbonVertices(&ribbon, &segment, row, &morph);
        DET_ADD(digest, row);
    }
}

int main(void) {
    memset(&ribbonPack, 0, sizeof ribbonPack);
    ribbonPack.count = 1;
    ribbonPack.offset = offsetof(typeof(ribbonPack), record);
    ribbonPack.total = sizeof ribbonPack;
    ribbonPack.record.total = 20.0f;
    ribbonPack.record.span = 4.0f;
    const f32 life = 25.0f;
    const s16 untextured = -1;
    unsigned char *bytes = (unsigned char *)&ribbonPack.record;
    memcpy(bytes, &life, sizeof life);
    memcpy(bytes + 0x10, &untextured, sizeof untextured);
    bytes[0x1F] = 0;
    bytes[0x20] = 1;
    g_world.objectSections = &ribbonPack;

    Det_Check("fx world", fx_world);
    Det_Check("animation frames", frames);
    Det_Check("ribbon rows", ribbon_rows);
    puts("determinism fx_world: ok");
    return 0;
}
