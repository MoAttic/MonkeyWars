/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Hostile inputs of the effect world: tick rates, values that are not finite or are subnormal, full
 * pools, repeated release and missing arguments. */
#include "COMMON/EFFECTCONTRIBUTION.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LISTHEADER.H"
#include "COMMON/OBJRECAT18V6.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
#include "RENDER/ANIMATION_FRAME_AND_RIBBON_VIEWS.H"
#include "RENDER/FX_APPLYEFFECTCONTRIBUTION.H"
#include "RENDER/LINKED_BUILDCOLOREDRIBBONVERTICES.H"
#include "RENDER/MATERIAL_COLOR_AND_FOG_VIEWS.H"
#include "RENDER/RIBBON_SHAPES.H"
#include "SYSTEM/TIMED_EFFECT_AND_ITEM_MENU_VIEWS.H"
#include "test_check.h"

#include <float.h>
#include <limits.h>
#include <math.h>
#include <string.h>
#include "SYSTEM/FX_SPAWNIMPACTMARK.H"

extern void Hud_InitializeWorldActorPools(RibbonWorld *world);
extern void *Lists_MoveHeadToInactiveList(struct Lists18 *lists);
extern void *Fx_AllocateRibbonVertices(void *vertexPool, s32 vertexCount);
extern void Fx_ResetRibbonVertexPool(void *object);
extern void *Fx_AllocateRibbonSegment(RibbonWorld *world, void *ribbon);
extern void *Fx_AppendRibbonSegment(void *effectSystem, void *ribbon, void *local);
extern void Fx_FreeRibbonSegment(RibbonWorld *world, ItemMenuRenderNode *ribbon,
                                 RibbonSegment *segment);
extern void Fx_DetachEffectObject(ItemMenuRenderNode *state);
extern s32 Fx_UpdateRibbonLifetime(void *owner, ItemMenuRenderNode *state);
extern void Fx_RecycleOwnerParticles(RibbonWorld *world, void *owner);
extern void Fx_UpdateTimedCallbacks(void *owner);
extern void Fx_AddActorRibbonSamples(RibbonWorld *world, void *actor, char *boneMatrices);
extern void Fx_AddParticleRibbonSamples(RibbonWorld *world, Shared_Particle *particle,
                                        PackedMatrixWords *matrix);
extern void Fx_AppendAttachedTransform(void *owner, void *state, void *particle, void *matrix);
extern void Fx_BuildRibbonSegmentMatrix(RibbonSegment *first, RibbonSegment *second,
                                        GameplayCamera *camera, void *matrix);
extern void Fx_DrawBoundedParticleQuads(RibbonWorld *world);
extern void Fx_DrawEffectGeometry(void *pool, void *ribbon, void *camera);
extern void Fx_DrawEffectPasses(void *pool, void *camera);
extern void Fx_DrawTexturedRibbon(RibbonWorld *pool, ItemMenuRenderNode *ribbon,
                                  GameplayCamera *camera);
extern void *Fx_FindAttachedEffect(RibbonWorld *world, void *particle, s32 context);
extern void Fx_ResolveEntryResource(void *unused, void *entry, void *actor);
extern void Fx_UpdateAnimatorScript(Animator *animator);
extern void Fx_UpdateAttachedEffects(RibbonWorld *world);
extern void Fx_UpdateChildTransform(ItemMenuRenderNode *ribbon, RibbonSegment *child);
extern void Fx_UpdateFillMode(void);
extern void Fx_UpdateLinkedNodeTransforms(void *ribbon);
extern void Fx_UpdateNodeFractions(void *ribbon);
extern void Fx_UpdateRibbonMatrices(void *ribbon, void *camera);

enum { SEGMENTS = 96, MARKS = 100, SURFACES = 10, VERTICES = 300, TIMERS = 3 };

static const int RATES[] = {1, 37, 984};
enum { RATE_COUNT = sizeof RATES / sizeof RATES[0] };

static RibbonWorld world;

static void reset_world(void) {
    memset(&world, 0, sizeof world);
    Hud_InitializeWorldActorPools(&world);
}

static ItemMenuRenderNode *take_ribbon(void) {
    ItemMenuRenderNode *ribbon = Lists_MoveHeadToInactiveList((struct Lists18 *)&world.lists);
    Test_Check(ribbon != 0, "the ribbon pool has a ribbon");
    return ribbon;
}

static void test_fade_at_tick_rates(void) {
    for (int r = 0; r < RATE_COUNT; ++r) {
        f32 script[] = {4.0f, 10.0f, 1.0f, 0.0f};
        Animator animator;
        f32 last = 0.0f;
        int updates = 0;

        memset(&animator, 0, sizeof animator);
        Fx_SetAnimatorScript(&animator, script);
        g_frameElapsedTime = 1.0f / (f32)RATES[r];
        Fx_UpdateAnimatorScript(&animator);
        while (animator.script != 0 && updates <= RATES[r] + 1) {
            Fx_UpdateAnimatorScript(&animator);
            Test_Check(animator.value >= last && animator.value <= 10.0f,
                       "the fade only climbs to its target");
            last = animator.value;
            ++updates;
        }
        Test_Check(updates >= RATES[r] && updates <= RATES[r] + 1,
                   "one second of fade takes one second of updates");
        Test_Check(animator.value == 10.0f && animator.script == 0, "and ends on the target");
        Fx_UpdateAnimatorScript(&animator);
        Test_Check(animator.value == 10.0f, "a stopped script changes nothing");
    }
}

static void test_fade_without_duration(void) {
    static const f32 durations[] = {0.0f, -1.0f, -INFINITY};

    for (size_t i = 0; i < sizeof durations / sizeof durations[0]; ++i) {
        f32 script[] = {4.0f, 10.0f, 0.0f, 0.0f};
        Animator animator;

        script[2] = durations[i];
        memset(&animator, 0, sizeof animator);
        Fx_SetAnimatorScript(&animator, script);
        g_frameElapsedTime = 0.5f;
        Fx_UpdateAnimatorScript(&animator);
        Fx_UpdateAnimatorScript(&animator);
        Test_Check(animator.value == 10.0f && animator.script == 0,
                   "a fade with no duration ends at once");
    }
    Fx_SetAnimatorScript(0, 0);
    Fx_UpdateAnimatorScript(0);
    Fx_ApplyEffectContribution(0);
}

static void test_fill_mode(void) {
    const f32 hostile[5] = {NAN, INFINITY, -INFINITY, FLT_TRUE_MIN, -0.0f};

    memcpy(g_menuModelFillColor, hostile, sizeof hostile);
    Fx_UpdateFillMode();
    Test_Check(g_menuModelFillColor[0] == 0.0f && g_menuModelFillColor[1] == 255.0f &&
                   g_menuModelFillColor[2] == 0.0f,
               "fill channels stay in the range of a colour byte");
    for (int i = 0; i < 5; ++i)
        Test_Check(g_menuModelFillColor[i] >= 0.0f && g_menuModelFillColor[i] <= 255.0f,
                   "every channel is bounded");
    memset(g_menuModelFillColor, 0, sizeof(f32) * 5);
    g_menuModelFillColor[4] = 255.0f;
    Fx_UpdateFillMode();
    Test_Check(g_menuModelFillEnabled == 0, "no alpha and a full target need no fill");
    g_menuModelFillColor[4] = 40.0f;
    Fx_UpdateFillMode();
    Test_Check(g_menuModelFillEnabled == 1 && g_menuModelFillColor[3] == 40.0f,
               "the target becomes the alpha");

    EffectContribution contribution;
    memset(&contribution, 0, sizeof contribution);
    Fx_ResetEffectContribution(&contribution, INT_MIN);
    Test_Check(contribution.id == INT_MIN && contribution.weight == 0.0f, "a reset keeps any id");
    contribution.x = 9.0f;
    Fx_ApplyEffectContribution(&contribution);
    Test_Check(g_menuModelFillColor[0] == 0.0f, "no weight writes no colour");
    contribution.weight = -1.0f;
    Fx_ApplyEffectContribution(&contribution);
    Test_Check(g_menuModelFillColor[0] == 9.0f && g_menuModelFillColor[3] == -1.0f,
               "any other weight copies it");
    f32 value = INFINITY;
    Fx_ClampScalarRange(&value);
    Test_Check(value == 255.0f, "infinity clamps to the ceiling");
    value = -INFINITY;
    Fx_ClampScalarRange(&value);
    Test_Check(value == 0.0f, "negative infinity clamps to the floor");
}

static int calls;

static void count_call(void *timer) {
    (void)timer;
    ++calls;
}

static int run_timer(int updates) {
    calls = 0;
    for (int i = 0; i < updates; ++i)
        Fx_UpdateTimedCallbacks(&world);
    return calls;
}

static void test_timers(void) {
    static const f32 intervals[] = {0.0f, -0.0f, -5.0f, -INFINITY, FLT_TRUE_MIN};

    for (size_t i = 0; i < sizeof intervals / sizeof intervals[0]; ++i) {
        reset_world();
        Fx_AddTimedCallback(&world, count_call, 0, TIMERS, intervals[i]);
        g_frameElapsedTime = 1.0f;
        Test_Check(run_timer(10) == TIMERS,
                   "a timer with no interval runs once an update and then ends");
        Test_Check(world.timerLists.inactive.head == 0, "and returns to the pool");
    }

    reset_world();
    Fx_AddTimedCallback(&world, count_call, 0, TIMERS, INFINITY);
    Test_Check(run_timer(100) == 1, "an endless interval runs once");

    for (int r = 0; r < RATE_COUNT; ++r) {
        reset_world();
        Fx_AddTimedCallback(&world, count_call, 0, INT_MAX, 1.0f);
        g_frameElapsedTime = 1.0f / (f32)RATES[r];
        const int ran = run_timer(RATES[r] * 10);
        Test_Check(ran >= 10 && ran <= 11, "a one second timer keeps its pace at any tick rate");
    }

    reset_world();
    for (int i = 0; i < TIMERS + 1; ++i)
        Fx_AddTimedCallback(&world, count_call, 0, 1, 1.0f);
    g_frameElapsedTime = 1.0f;
    Test_Check(run_timer(3) == TIMERS, "a full timer pool refuses the next timer");
    Fx_AddTimedCallback(&world, count_call, 0, 0, 1.0f);
    Test_Check(run_timer(3) == 1, "a freed timer is used again and a count of zero runs once");
}

static void test_vertex_counts(void) {
    reset_world();
    Fx_ResetRibbonVertexPool(&world.vertexPool);
    Test_Check(Fx_AllocateRibbonVertices(&world.vertexPool, 0) != 0 &&
                   world.vertexPool.remaining == VERTICES,
               "an empty row takes nothing");
    Test_Check(Fx_AllocateRibbonVertices(&world.vertexPool, INT_MAX) == 0,
               "the longest row is refused");
    Test_Check(Fx_AllocateRibbonVertices(&world.vertexPool, INT_MIN) == 0,
               "the most negative row is refused");
    Test_Check(world.vertexPool.remaining == VERTICES, "refusals take nothing");
}

static int fill_ribbon(ItemMenuRenderNode *ribbon, float place[4][4]) {
    int made = 0;
    while (made <= SEGMENTS && Fx_AppendRibbonSegment(&world, ribbon, place) != 0)
        ++made;
    return made;
}

static void test_segments_come_back(void) {
    static struct CROMSwoosh_t record;
    float place[4][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {1337, 777, 1999, 1}};

    reset_world();
    record.total = 1.0f;
    ItemMenuRenderNode *ribbon = take_ribbon();
    ribbon->node = &record;
    for (int round = 0; round < 3; ++round) {
        Test_Check(fill_ribbon(ribbon, place) == SEGMENTS, "the whole segment pool is used");
        Test_Check(Fx_AllocateRibbonSegment(&world, ribbon) == 0, "an empty pool gives nothing");
        while (ribbon->vertices != 0)
            Fx_FreeRibbonSegment(&world, ribbon, ribbon->vertices);
        Test_Check(ribbon->vertexCount == 0 && world.actorList.count == SEGMENTS,
                   "every segment comes back");
    }
    Fx_FreeRibbonSegment(&world, ribbon, 0);
    Fx_FreeRibbonSegment(&world, 0, 0);
    Fx_FreeRibbonSegment(0, ribbon, 0);
    Test_Check(world.actorList.count == SEGMENTS, "a missing segment is not freed");
}

static void test_segments_with_hostile_places(void) {
    static struct CROMSwoosh_t record;
    static const f32 places[] = {NAN, INFINITY, -INFINITY, FLT_TRUE_MIN, FLT_MAX};

    record.total = 1.0f;
    for (size_t i = 0; i < sizeof places / sizeof places[0]; ++i) {
        float place[4][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}};
        reset_world();
        ItemMenuRenderNode *ribbon = take_ribbon();
        ribbon->node = &record;
        Test_Check(Fx_AppendRibbonSegment(&world, ribbon, place) != 0, "a first segment");
        place[3][0] = places[i];
        Test_Check(Fx_AppendRibbonSegment(&world, ribbon, place) != 0,
                   "a segment at a hostile place");
        Test_Check(ribbon->vertexCount == 2, "both are counted");
        Fx_UpdateNodeFractions(ribbon);
    }
    ItemMenuRenderNode *ribbon = take_ribbon();
    const f32 lengths[] = {0.0f, -1.0f, NAN};
    float place[4][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}};
    ribbon->node = &record;
    RibbonSegment *segment = Fx_AppendRibbonSegment(&world, ribbon, place);
    Test_Check(segment != 0, "a segment");
    for (size_t i = 0; i < sizeof lengths / sizeof lengths[0]; ++i) {
        ribbon->length = lengths[i];
        segment->phase = 0.25f;
        Fx_UpdateNodeFractions(ribbon);
        Test_Check(segment->phase == 0.25f, "a ribbon with no length keeps its phases");
    }
    Fx_UpdateNodeFractions(0);
}

static void test_ageing_at_tick_rates(void) {
    static struct CROMSwoosh_t record;
    float place[4][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}};

    record.total = 1.0f;
    for (int r = 0; r < RATE_COUNT; ++r) {
        reset_world();
        ItemMenuRenderNode *ribbon = take_ribbon();
        ribbon->node = &record;
        ribbon->value = 1.0f;
        Test_Check(Fx_AppendRibbonSegment(&world, ribbon, place) != 0, "a segment");
        g_frameElapsedTime = 1.0f / (f32)RATES[r];
        int updates = 0;
        while (Fx_UpdateRibbonLifetime(&world, ribbon) != 0 && updates < 10000)
            ++updates;
        Test_Check(updates >= RATES[r] - 1 && updates < 10000,
                   "a ribbon lasts its life and then ends");
        Test_Check(ribbon->value == 0.0f && ribbon->vertexCount == 0,
                   "with no time and no segment left");
        Test_Check(world.actorList.count == SEGMENTS, "the segment is back in the pool");
        Test_Check(g_frameElapsedTime == 1.0f / (f32)RATES[r], "the frame time is put back");
    }
}

static void test_lifetime_without_time(void) {
    static const f32 lives[] = {0.0f, -1.0f, -INFINITY, NAN};
    static struct CROMSwoosh_t record;

    for (size_t i = 0; i < sizeof lives / sizeof lives[0]; ++i) {
        reset_world();
        ItemMenuRenderNode *ribbon = take_ribbon();
        ribbon->node = &record;
        ribbon->value = lives[i];
        g_frameElapsedTime = 1.0f / 37.0f;
        Test_Check(Fx_UpdateRibbonLifetime(&world, ribbon) == 0,
                   "a ribbon with no life and no segment ends");
    }
    Test_Check(Fx_UpdateRibbonLifetime(0, 0) == 0, "no world and no ribbon");
}

static void test_double_detach(void) {
    static struct CROMSwoosh_t record;
    static Shared_Particle particle;

    reset_world();
    ItemMenuRenderNode *ribbon = take_ribbon();
    ribbon->node = &record;
    ribbon->flags = 3;
    ribbon->object = &particle;
    particle.releaseRequested = 1;
    particle.activeSwooshes = 1;
    Fx_DetachEffectObject(ribbon);
    Fx_DetachEffectObject(ribbon);
    Test_Check(particle.releaseRequested == 0 && particle.activeSwooshes == 0,
               "a second detach releases nothing");
    ribbon->object = &particle;
    Fx_DetachEffectObject(ribbon);
    Test_Check(particle.releaseRequested == 0 && particle.activeSwooshes == 0,
               "a count of zero stays at zero");
    Fx_DetachEffectObject(0);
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

static void test_marks(void) {
    static int owner;
    const CVector3 positions[] = {{NAN, NAN, NAN},
                                  {INFINITY, -INFINITY, 0.0f},
                                  {FLT_TRUE_MIN, -FLT_TRUE_MIN, FLT_TRUE_MIN},
                                  {FLT_MAX, -FLT_MAX, FLT_MAX},
                                  {20000.0f, 10984.0f, -20000.0f}};
    /* Every normal here is finite: the direction of one that is not reads outside the arc cosine
     * table. */
    const CVector3 normals[] = {{0.0f, 0.0f, 0.0f},
                                {1e18f, 1e18f, 1e18f},
                                {-0.0f, 0.0f, -1.0f},
                                {FLT_TRUE_MIN, 0.0f, 0.0f},
                                {0.0f, -1.0f, 0.0f}};
    const int count = sizeof positions / sizeof positions[0];

    reset_world();
    R_Decals_Reset(floor_ground);
    for (int p = 0; p < count; ++p) {
        for (int n = 0; n < count; ++n) {
            g_particleQuadDisplayListState = 0;
            const CVector3 at = positions[p], up = normals[n];
            const bool finite = isfinite(at.x) && isfinite(at.y) && isfinite(at.z) && isfinite(up.x) && isfinite(up.y) && isfinite(up.z);
            const bool laid = Fx_SpawnImpactMark(&world, at, up, R_DECAL_SCORCH, ink);
            Test_Check(finite || !laid, "no mark is laid at a place that is not finite");
            Test_Check(g_particleQuadDisplayListState == (laid ? 1 : 0), "a refusal uses nothing");
        }
    }
    g_particleQuadDisplayListState = 0;
    Test_Check(!Fx_SpawnImpactMark(&world, positions[0], normals[0], (R_DecalKind)INT_MIN, ink) &&
                   !Fx_SpawnImpactMark(&world, positions[0], normals[0], (R_DecalKind)INT_MAX, ink),
               "kinds far outside the table are refused");
    Fx_RecycleOwnerParticles(&world, &owner);
    Fx_RecycleOwnerParticles(0, &owner);
}

static void test_ribbon_corners(void) {
    static struct {
        struct CROMSwoosh_t record;
        struct Blend more[3];
    } swoosh;
    static const RibbonCorner finite[4] = {{{1, 2, 3}}, {{4, 5, 6}}, {{7, 8, 9}}, {{10, 11, 12}}};
    static const RibbonCorner hostile[4] = {{{NAN, INFINITY, -INFINITY}},
                                            {{FLT_MAX, -FLT_MAX, 3e9f}},
                                            {{FLT_TRUE_MIN, -0.0f, 0.5f}},
                                            {{32768.0f, -32769.0f, 65536.0f}}};
    struct Blend blends[4] = {{.first = 0, .second = 0},
                              {.first = 1, .second = 1},
                              {.first = 2, .second = 2},
                              {.first = 3, .second = 3}};
    ItemMenuRenderNode ribbon;
    RibbonSegment segment;
    Morph morph;
    Vtx row[4];

    memset(&ribbon, 0, sizeof ribbon);
    memset(&segment, 0, sizeof segment);
    memset(&morph, 0, sizeof morph);
    ribbon.node = &swoosh.record;
    morph.blends = blends;
    morph.first = finite;
    morph.second = hostile;
    morph.firstFrame = morph.secondFrame = 1.0f;

    static const s32 empty[] = {0, -1, INT_MIN};
    for (size_t i = 0; i < sizeof empty / sizeof empty[0]; ++i) {
        memset(row, 0x5A, sizeof row);
        morph.count = empty[i];
        Fx_BuildColoredRibbonVertices(&ribbon, &segment, row, &morph);
        Test_Check(row[0].x == 0x5A5A, "a shape with no corner writes nothing");
    }
    morph.count = 4;
    Fx_BuildColoredRibbonVertices(&ribbon, &segment, row, &morph);
    Test_Check(row[0].x == 0 && row[0].y == 0 && row[0].z == 0,
               "a corner with no number is written as zero");
    Test_Check(row[1].x == 0 && row[1].y == 0 && row[1].z == 0,
               "a corner past every word is written as zero");
    Test_Check(row[3].x == (s16)(u16)32768u && row[3].y == (s16)32767 && row[3].z == 0,
               "a corner past a halfword wraps");
}

static void test_missing_arguments(void) {
    static struct EffectBoneNode record = {.matrixIndex = -1};
    static char matrices[64 * 2];

    reset_world();
    ItemMenuRenderNode *ribbon = take_ribbon();
    ribbon->node = &record;
    ribbon->value = 1.0f;
    ribbon->object = matrices;
    Fx_AddActorRibbonSamples(&world, matrices, matrices);
    Test_Check(ribbon->vertexCount == 0, "a record that names no bone takes no sample");
    Fx_AddActorRibbonSamples(0, matrices, matrices);
    Fx_AddActorRibbonSamples(&world, matrices, 0);
    Fx_AddParticleRibbonSamples(0, 0, 0);
    Fx_UpdateAttachedEffects(0);
    Fx_DrawBoundedParticleQuads(0);
    Fx_DrawRedParticleQuad(0);
    Fx_DrawEffectPasses(0, 0);
    Fx_DrawEffectGeometry(0, 0, 0);
    Fx_DrawTexturedRibbon(0, 0, 0);
    Fx_UpdateLinkedNodeTransforms(0);
    Fx_UpdateRibbonMatrices(0, 0);
    Fx_BuildRibbonSegmentMatrix(0, 0, 0, 0);
    Fx_UpdateChildTransform(0, 0);
    Fx_AppendAttachedTransform(0, 0, 0, 0);
    Fx_ResolveEntryResource(0, 0, 0);
    Fx_AccumulateEffectComponents(0);
    Test_Check(Fx_FindAttachedEffect(0, 0, 0) == 0, "no world holds no ribbon");
    Test_Check(Fx_FindAttachedEffect(&world, matrices, INT_MIN) == 0, "no ribbon has that context");
}

int main(void) {
    test_fade_at_tick_rates();
    test_fade_without_duration();
    test_fill_mode();
    test_timers();
    test_vertex_counts();
    test_segments_come_back();
    test_segments_with_hostile_places();
    test_ageing_at_tick_rates();
    test_lifetime_without_time();
    test_double_detach();
    test_marks();
    test_ribbon_corners();
    test_missing_arguments();
    puts("fx_edges: ok");
    return 0;
}
