/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Ribbons, impact marks, timers and the animator script at their edges: step lengths of odd refresh
 * rates, durations, scales and positions that are zero, negative or not numbers, and pools that are
 * full or empty. */
#include "COMMON/EFFECTCONTRIBUTION.H"
#include "COMMON/LISTHEADER.H"
#include "COMMON/OBJRECAT18V6.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "RENDER/ANIMATION_FRAME_AND_RIBBON_VIEWS.H"
#include "RENDER/LINKED_BUILDCOLOREDRIBBONVERTICES.H"
#include "RENDER/RIBBON_SHAPES.H"
#include "SYSTEM/TIMED_EFFECT_AND_ITEM_MENU_VIEWS.H"
#include "qcommon/com_rng.h"
#include "test_check.h"

#include <limits.h>
#include <math.h>
#include <string.h>
#include "SYSTEM/FX_SPAWNIMPACTMARK.H"

extern void Hud_InitializeWorldActorPools(RibbonWorld *world);
extern void *Lists_MoveHeadToInactiveList(struct Lists18 *lists);
extern void *Fx_AllocateRibbonVertices(void *vertexPool, s32 vertexCount);
extern void Fx_ResetRibbonVertexPool(void *object);
extern void *Fx_AppendRibbonSegment(void *effectSystem, void *ribbon, void *local);
extern s32 Fx_UpdateRibbonLifetime(void *owner, ItemMenuRenderNode *state);
extern void Fx_UpdateAttachedEffects(RibbonWorld *world);
extern void Fx_UpdateNodeFractions(void *ribbon);
extern void Fx_DrawBoundedParticleQuads(RibbonWorld *world);
extern void Fx_UpdateTimedCallbacks(void *owner);
extern void Fx_SetAnimatorScript(void *animator, f32 *script);
extern void Fx_UpdateAnimatorScript(Animator *animator);
extern void Fx_ApplyEffectContribution(EffectContribution *contribution);
extern void Fx_UpdateFillMode(void);
extern Box g_cameraVolumeBounds;

enum { SEGMENTS = 96, RIBBONS = 32, MARKS = 100, SURFACES = 10, VERTICES = 300 };

static const int rates[3] = {1, 37, 984};
static RibbonWorld world;

static void reset_world(void) {
    memset(&world, 0, sizeof world);
    Hud_InitializeWorldActorPools(&world);
}

static ItemMenuRenderNode *take_ribbon(struct CROMSwoosh_t *record) {
    ItemMenuRenderNode *ribbon = Lists_MoveHeadToInactiveList((struct Lists18 *)&world.lists);
    if (ribbon != 0)
        ribbon->node = record;
    return ribbon;
}

static void test_vertex_requests(void) {
    reset_world();
    Fx_ResetRibbonVertexPool(&world.vertexPool);
    Test_Check(Fx_AllocateRibbonVertices(&world.vertexPool, INT_MIN) == 0, "the most negative row");
    Test_Check(Fx_AllocateRibbonVertices(&world.vertexPool, INT_MAX) == 0, "the longest row");
    Test_Check(Fx_AllocateRibbonVertices(&world.vertexPool, 0) != 0, "an empty row fits");
    Test_Check(world.vertexPool.remaining == VERTICES, "none of them takes anything");
}

static void test_ribbon_pool(void) {
    static struct CROMSwoosh_t record;

    reset_world();
    for (int round = 0; round < 3; ++round) {
        for (int i = 0; i < RIBBONS; ++i) {
            ItemMenuRenderNode *ribbon = take_ribbon(&record);
            Test_Check(ribbon != 0, "a free ribbon");
            ribbon->value = 0.0f;
            ribbon->flags = 0;
            ribbon->object = 0;
        }
        Test_Check(take_ribbon(&record) == 0, "the ribbon pool ends");
        Fx_UpdateAttachedEffects(&world);
        Test_Check(world.lists.inactive.count == 0 && world.lists.active.count == RIBBONS,
                   "dead ribbons come back");
        Fx_UpdateAttachedEffects(&world);
        Test_Check(world.lists.active.count == RIBBONS, "and only once");
    }
    Fx_UpdateAttachedEffects(0);
}

static void test_lifetimes_at_odd_rates(void) {
    static struct CROMSwoosh_t record;
    float place[4][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {5, 6, 7, 1}};

    record.total = 15.0f;
    for (int r = 0; r < 3; ++r) {
        reset_world();
        ItemMenuRenderNode *ribbon = take_ribbon(&record);
        ribbon->flags = 0;
        ribbon->object = 0;
        ribbon->value = 15.0f;
        for (int i = 0; i < SEGMENTS; ++i)
            Test_Check(Fx_AppendRibbonSegment(&world, ribbon, place) != 0, "a segment");
        g_frameElapsedTime = 15.0f / (f32)rates[r];
        int steps = 0;
        while (Fx_UpdateRibbonLifetime(&world, ribbon) != 0 && steps < 100000)
            ++steps;
        Test_Check(steps >= rates[r] - 1 && steps < rates[r] + 1000,
                   "a second of life ends after about a second");
        Test_Check(ribbon->value == 0.0f, "life stops at zero");
        Test_Check(ribbon->vertexCount == 0 && world.actorList.count == SEGMENTS,
                   "every segment goes back to the pool");
    }
    g_frameElapsedTime = 1.0f;
}

static void test_broken_positions(void) {
    static struct CROMSwoosh_t record;
    const f32 bad[4] = {NAN, INFINITY, -INFINITY, 0.0f};

    record.total = 1.0f;
    for (int i = 0; i < 4; ++i) {
        float place[4][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}};
        reset_world();
        ItemMenuRenderNode *ribbon = take_ribbon(&record);
        ribbon->flags = 4;
        ribbon->length = 0.0f;
        Test_Check(Fx_AppendRibbonSegment(&world, ribbon, place) != 0, "a first point");
        place[3][0] = bad[i];
        Test_Check(Fx_AppendRibbonSegment(&world, ribbon, place) != 0, "a second point");
        Test_Check(ribbon->vertexCount == 2 && world.actorList.count == SEGMENTS - 2,
                   "both are held");
    }

    RibbonSegment points[2] = {0};
    ItemMenuRenderNode ribbon = {0};
    points[0].next = &points[1];
    points[0].segmentLength = 3.0f;
    points[0].phase = points[1].phase = -7.0f;
    ribbon.vertices = &points[0];
    const f32 none[4] = {0.0f, -1.0f, NAN, -INFINITY};
    for (int i = 0; i < 4; ++i) {
        ribbon.length = none[i];
        Fx_UpdateNodeFractions(&ribbon);
        Test_Check(points[0].phase == -7.0f && points[1].phase == -7.0f,
                   "no length spaces nothing");
    }
    ribbon.length = 6.0f;
    Fx_UpdateNodeFractions(&ribbon);
    Test_Check(points[0].phase == 0.0f && points[1].phase == 0.5f,
               "a length spaces the points by distance");
    Fx_UpdateNodeFractions(0);
}

static void test_broken_rows(void) {
    static struct {
        struct CROMSwoosh_t record;
        struct Blend more;
    } swoosh;
    static const RibbonCorner corners[1] = {{{3, 4, 5}}};
    struct Blend blend = {.first = 0, .second = 0};
    RibbonSegment segment = {0};
    ItemMenuRenderNode ribbon = {0};
    Morph morph = {0};
    Vtx row[2];
    const f32 bad[5] = {0.0f, -1.0f, NAN, INFINITY, -INFINITY};

    ribbon.node = &swoosh.record;
    morph.blends = &blend;
    morph.first = morph.second = corners;
    for (int i = 0; i < 5; ++i) {
        swoosh.record.total = bad[i];
        morph.count = 1;
        morph.firstFrame = morph.secondFrame = 2.0f;
        Fx_BuildColoredRibbonVertices(&ribbon, &segment, row, &morph);
        Test_Check(row[0].x == 6 && row[0].y == 8 && row[0].z == 10,
                   "a life that is none draws the shape");
        morph.firstFrame = morph.secondFrame = bad[2 + i % 3];
        Fx_BuildColoredRibbonVertices(&ribbon, &segment, row, &morph);
        Test_Check(row[0].x == 0 && row[0].y == 0 && row[0].z == 0,
                   "a scale that is no number draws at zero");
    }
    const s32 counts[3] = {0, -1, INT_MIN};
    for (int i = 0; i < 3; ++i) {
        memset(row, 0x11, sizeof row);
        morph.count = counts[i];
        Fx_BuildColoredRibbonVertices(&ribbon, &segment, row, &morph);
        Test_Check(row[0].x == 0x1111 && row[1].x == 0x1111, "a row of no corner writes nothing");
    }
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

static void test_particle_quads(void) {
    const CVector3 up = {0.0f, 1.0f, 0.0f};
    const CVector3 at = {1.0f, 2.0f, 3.0f};
    R_DecalMark mark;

    Fx_DrawBoundedParticleQuads(0);
    reset_world();
    R_Decals_Reset(floor_ground);
    Fx_DrawBoundedParticleQuads(&world);
    Test_Check(world.recordList.count == MARKS, "no mark, nothing to do");

    /* Past the ring's places, then a camera volume that holds nothing. */
    for (int i = 0; i <= R_DECAL_PLACES; ++i) {
        g_particleQuadDisplayListState = 0;
        Test_Check(Fx_SpawnImpactMark(&world, at, up, R_DECAL_BULLET, ink), "a mark");
    }
    int live = 0;
    for (uint32_t place = 0; place < R_DECAL_PLACES; ++place)
        live += R_Decals_Get(place, &mark);
    Test_Check(live == R_DECAL_PLACES, "the oldest mark gives up its place");
    g_cameraVolumeBounds.min.x = g_cameraVolumeBounds.min.y = g_cameraVolumeBounds.min.z = NAN;
    g_cameraVolumeBounds.max = g_cameraVolumeBounds.min;
    Fx_DrawBoundedParticleQuads(&world);
    Test_Check(R_Decals_Get(0, &mark), "a mark out of view stays");

    const CVector3 broken = {NAN, INFINITY, -INFINITY};
    const CVector3 zero = {0.0f, 0.0f, 0.0f};
    g_particleQuadDisplayListState = 0;
    Test_Check(!Fx_SpawnImpactMark(&world, broken, zero, R_DECAL_BULLET, ink), "a broken place lays no mark");
    Test_Check(g_particleQuadDisplayListState == 0, "and uses nothing");
}

static int calls;

static void count_call(void *timer) {
    (void)timer;
    ++calls;
}

static int run_timer(f32 interval, s32 asked, int updates) {
    reset_world();
    calls = 0;
    Fx_AddTimedCallback(&world, count_call, 0, asked, interval);
    for (int i = 0; i < updates; ++i)
        Fx_UpdateTimedCallbacks(&world);
    return calls;
}

static void test_timer_intervals(void) {
    g_frameElapsedTime = 1.0f;
    Test_Check(run_timer(0.0f, 5, 20) == 5, "no interval runs once an update");
    Test_Check(run_timer(-100.0f, 5, 20) == 5, "a negative interval does too");
    Test_Check(run_timer(-INFINITY, 5, 20) == 5, "and an endless negative one");
    Test_Check(run_timer(INFINITY, 5, 20) == 1, "an endless interval runs only the first call");
    Test_Check(run_timer(1.0f, 0, 20) == 1 && run_timer(1.0f, -5, 20) == 1,
               "no call left ends after one");
}

static void test_scripts(void) {
    static f32 everything[] = {
        3,    1.0f, 5, 1.0f, 2.0f,  3.0f, 4.0f, 7,    99.0f, 1,    0.0f,      2,
        0.0f, 0.0f, 4, 9.0f, -4.0f, 6,    8.0f, 8.0f, 8.0f,  8.0f, -INFINITY, 0,
    };
    Animator animator = {0};

    Fx_SetAnimatorScript(0, everything);
    Fx_SetAnimatorScript(&animator, everything);
    g_frameElapsedTime = 1.0f;
    for (int i = 0; i < 16; ++i)
        Fx_UpdateAnimatorScript(&animator);
    Test_Check(animator.script == 0 && animator.loop == 0,
               "every opcode runs to the stop at the last word");
    Test_Check(animator.value == 9.0f && animator.rgb[1] == 8.0f && animator.alpha == 8.0f,
               "a fade of negative duration ends at its target");

    static f32 endless[] = {3, 1.0f, 4, 9.0f, INFINITY, 0};
    Fx_SetAnimatorScript(&animator, endless);
    for (int i = 0; i < 100; ++i)
        Fx_UpdateAnimatorScript(&animator);
    Test_Check(animator.value == 1.0f && animator.script != 0,
               "an endless fade never moves and never ends");

    /* The most opcodes one update runs: 255 values and the stop. */
    static f32 longest[255 * 2 + 1];
    for (size_t i = 0; i < 255; ++i) {
        longest[2 * i] = 3.0f;
        longest[2 * i + 1] = (f32)i;
    }
    Fx_SetAnimatorScript(&animator, longest);
    Fx_UpdateAnimatorScript(&animator);
    Test_Check(animator.value == 254.0f && animator.script == 0,
               "the longest burst runs in one update");

    /* A value that counts up and down once a second repeats at every rate. */
    static f32 blink[] = {3, 0.0f, 4, 1.0f, 7.5f, 4, 0.0f, 7.5f, 8};
    for (int r = 0; r < 3; ++r) {
        memset(&animator, 0, sizeof animator);
        Fx_SetAnimatorScript(&animator, blink);
        g_frameElapsedTime = 15.0f / (f32)rates[r];
        for (int i = 0; i < rates[r] * 5; ++i) {
            Fx_UpdateAnimatorScript(&animator);
            Test_Check(animator.value >= 0.0f && animator.value <= 1.0f && animator.script != 0,
                       "a fade stays in range");
        }
    }
    g_frameElapsedTime = 1.0f;
}

static void test_fill_colour(void) {
    const f32 bad[4] = {NAN, INFINITY, -INFINITY, -1.0f};

    Fx_ApplyEffectContribution(0);
    for (int i = 0; i < 4; ++i) {
        EffectContribution contribution = {0};
        contribution.x = contribution.y = contribution.z = contribution.weight =
            contribution.scale = bad[i];
        Fx_ApplyEffectContribution(&contribution);
        Fx_UpdateFillMode();
        for (int j = 0; j < 5; ++j)
            Test_Check(g_menuModelFillColor[j] >= 0.0f && g_menuModelFillColor[j] <= 255.0f,
                       "a colour byte");
    }
    f32 value = INFINITY;
    Fx_ClampScalarRange(&value);
    Test_Check(value == 255.0f, "an endless value takes the ceiling");
    value = -INFINITY;
    Fx_ClampScalarRange(&value);
    Test_Check(value == 0.0f, "an endless negative one the floor");

    EffectColorContribution none = {0.0f, 0.0f, 50.0f, 50.0f, 50.0f};
    memset(g_menuModelFillColor, 0, 5 * sizeof g_menuModelFillColor[0]);
    Fx_AccumulateEffectComponents(&none);
    Test_Check(g_menuModelFillColor[0] == 0.0f, "a contribution with no alpha adds no colour");
}

int main(void) {
    Com_RngReseed(1);
    test_vertex_requests();
    test_ribbon_pool();
    test_lifetimes_at_odd_rates();
    test_broken_positions();
    test_broken_rows();
    test_particle_quads();
    test_timer_intervals();
    test_scripts();
    test_fill_colour();
    puts("fx_ribbons_and_particles_edges: ok");
    return 0;
}
