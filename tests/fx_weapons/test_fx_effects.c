/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The limits of the effect world: the vertex and segment pools, the impact marks of each surface, the hold a ribbon has on
 * what it follows, the animation frame pick, the timed callbacks and the ribbon shapes of records with no life. */
#include "COMMON/EFFECTCONTRIBUTION.H"
#include "COMMON/LISTHEADER.H"
#include "COMMON/OBJRECAT18V6.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "RENDER/ANIMATION_FRAME_AND_RIBBON_VIEWS.H"
#include "RENDER/LINKED_BUILDCOLOREDRIBBONVERTICES.H"
#include "RENDER/RIBBON_SHAPES.H"
#include "SYSTEM/TIMED_EFFECT_AND_ITEM_MENU_VIEWS.H"
#include "COMMON/WORLD.H"
#include "blood_pack.h"
#include "test_check.h"

#include <math.h>
#include <string.h>
#include "SYSTEM/FX_SPAWNIMPACTMARK.H"
extern double g_tickSeconds;

extern void Hud_InitializeWorldActorPools(RibbonWorld *world);
extern void *Lists_MoveHeadToInactiveList(struct Lists18 *lists);
extern void *Fx_AllocateRibbonVertices(void *vertexPool, s32 vertexCount);
extern void Fx_ResetRibbonVertexPool(void *object);
extern void *Fx_AllocateRibbonSegment(RibbonWorld *world, void *ribbon);
extern void *Fx_AppendRibbonSegment(void *effectSystem, void *ribbon, void *local);
extern void Fx_DetachEffectObject(ItemMenuRenderNode *state);
extern void Fx_DetachParticleSwooshes(RibbonWorld *world, Shared_Particle *particle);
extern void Fx_AddActorRibbonSamples(RibbonWorld *world, void *actor, char *boneMatrices);
extern void Fx_AddParticleRibbonSamples(RibbonWorld *world, Shared_Particle *particle, PackedMatrixWords *matrix);
extern s32 Fx_UpdateRibbonLifetime(void *owner, ItemMenuRenderNode *state);
extern s32 Fx_SelectAnimationFrame(ItemMenuRenderNode *state, AnimationFrameDefinition *definition, s32 *frameCount);
extern void Fx_RecycleOwnerParticles(RibbonWorld *world, void *owner);
extern void Fx_UpdateTimedCallbacks(void *owner);
extern void Fx_DrawColoredRibbon(RibbonWorld *pool, ItemMenuRenderNode *actor, GameplayCamera *camera);

enum { SEGMENTS = 96, VERTICES = 300, MARKS = 100, SURFACES = 10 };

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

static void test_vertex_pool(void) {
    reset_world();
    Fx_ResetRibbonVertexPool(&world.vertexPool);
    Test_Check(Fx_AllocateRibbonVertices(&world.vertexPool, -1) == 0, "a negative row is refused");
    Test_Check(world.vertexPool.remaining == VERTICES, "and takes nothing");
    Test_Check(Fx_AllocateRibbonVertices(&world.vertexPool, VERTICES + 1) == 0, "a row over the buffer is refused");
    Vtx *first = Fx_AllocateRibbonVertices(&world.vertexPool, VERTICES - 6);
    Vtx *last = Fx_AllocateRibbonVertices(&world.vertexPool, 6);
    Test_Check(last == first + (VERTICES - 6), "rows follow each other");
    Test_Check(Fx_AllocateRibbonVertices(&world.vertexPool, 1) == 0, "a full buffer gives no row");
    Test_Check(Fx_AllocateRibbonVertices(0, 1) == 0, "no pool gives no row");
    Fx_ResetRibbonVertexPool(0);
}

static void test_segment_pool(void) {
    static struct CROMSwoosh_t record;
    float place[4][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {5, 6, 7, 1}};

    reset_world();
    record.total = 1.0f;
    ItemMenuRenderNode *ribbon = take_ribbon();
    ribbon->node = &record;
    for (int i = 0; i < SEGMENTS; ++i) Test_Check(Fx_AppendRibbonSegment(&world, ribbon, place) != 0, "a segment");
    Test_Check(Fx_AppendRibbonSegment(&world, ribbon, place) == 0, "the segment pool ends");
    Test_Check(ribbon->vertexCount == SEGMENTS, "and the ribbon keeps what it has");
    Test_Check(Fx_AppendRibbonSegment(0, ribbon, place) == 0, "no world");
    Test_Check(Fx_AppendRibbonSegment(&world, 0, place) == 0, "no ribbon");
    Test_Check(Fx_AppendRibbonSegment(&world, ribbon, 0) == 0, "no place");
    Test_Check(Fx_AllocateRibbonSegment(0, ribbon) == 0, "no pool");
}

static void test_detach(void) {
    static struct CROMSwoosh_t record;
    static Shared_Particle followed;
    static union {
        Shared_Particle particle;
        unsigned char bytes[sizeof(Shared_Particle)];
    } shooter;

    reset_world();
    record.span = 2.0f;
    ItemMenuRenderNode *linked = take_ribbon();
    linked->node = &record;
    linked->flags = 10;
    memset(&shooter, 7, sizeof shooter);
    linked->object = &shooter;
    Fx_DetachEffectObject(linked);
    for (size_t i = 0; i < sizeof shooter.bytes; ++i)
        Test_Check(shooter.bytes[i] == 7, "a linked ribbon writes nothing into the actor that fired");
    Test_Check(linked->object == 0 && linked->value == 2.0f, "it lets go and keeps the minimum life");

    ItemMenuRenderNode *own = take_ribbon();
    own->node = &record;
    own->flags = 2;
    own->value = 5.0f;
    own->object = &followed;
    followed.activeSwooshes = 1;
    Fx_DetachParticleSwooshes(&world, 0);
    Test_Check(own->object == &followed, "no particle detaches nothing");
    own->value = 0.0f;
    Fx_DetachParticleSwooshes(&world, &followed);
    Test_Check(followed.activeSwooshes == 0 && own->object == 0 && own->value == 2.0f, "a particle's ribbon lets go of it");
    Fx_AddActorRibbonSamples(&world, 0, (char *)&shooter);
    Fx_AddParticleRibbonSamples(&world, 0, (PackedMatrixWords *)&shooter);
    Test_Check(own->vertexCount == 0, "a missing actor or particle feeds no ribbon that let go");
}

static void test_linked_lifetime(void) {
    static struct CROMSwoosh_t record;
    static int actor;

    reset_world();
    ItemMenuRenderNode *ribbon = take_ribbon();
    ribbon->node = &record;
    ribbon->flags = 8;
    ribbon->value = 100.0f;
    ribbon->object = &actor;
    ribbon->retries = 0;
    g_frameElapsedTime = 1.0f;
    g_tickSeconds = 1.0 / 30.0;
    Fx_UpdateRibbonLifetime(&world, ribbon);
    Fx_UpdateRibbonLifetime(&world, ribbon);
    Test_Check(ribbon->object == &actor, "a linked ribbon holds its owner for two quiet updates");
    Fx_UpdateRibbonLifetime(&world, ribbon);
    Test_Check(ribbon->object == 0 && ribbon->retries == 3, "and lets go on the third");
    ribbon->retries = 0x7FFFFFFF;
    Fx_UpdateRibbonLifetime(&world, ribbon);
    Test_Check(ribbon->retries == 0x7FFFFFFF, "the count of quiet updates does not overflow");
    Test_Check(Fx_UpdateRibbonLifetime(&world, 0) == 0, "no ribbon is finished");
}

static s32 pick(u8 mode, f32 position, s32 count) {
    AnimationFrameDefinition definition = {.mode = mode};
    ItemMenuRenderNode state = {.total = position, .cachedFrame = -1};
    return Fx_SelectAnimationFrame(&state, &definition, &count);
}

static void test_frames(void) {
    Test_Check(pick(0, 9.0f, 4) == 3 && pick(1, 9.0f, 4) == 3, "clamped playback stays on the last frame");
    Test_Check(pick(2, 9.0f, 4) == 1, "looping playback wraps");
    const s32 round[8] = {0, 1, 2, 3, 2, 1, 0, 1};
    for (int i = 0; i < 8; ++i) Test_Check(pick(3, (f32)i, 4) == round[i], "ping pong runs forward and back");
    Test_Check(pick(3, 5.0f, 1) == 0, "one frame has nowhere to run");
    Test_Check(pick(2, NAN, 4) == 0 && pick(1, -8.0f, 4) == 0, "a position with no frame starts at the first");
    Test_Check(pick(1, INFINITY, 4) == 3 && pick(1, 1e20f, 4) == 3, "a position past every counter ends on the last");
    Test_Check(pick(3, 1e20f, 0x7FFFFFFF) >= 0, "the longest strip does not overflow");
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
    const CVector3 at = {1.0f, 2.0f, 3.0f};
    const CVector3 up = {0.0f, 1.0f, 0.0f};
    R_DecalMark mark;

    reset_world();
    R_Decals_Reset(floor_ground);
    g_impactMarkLaidThisFrame = 0;
    Test_Check(!Fx_SpawnImpactMark(0, at, up, R_DECAL_BULLET, ink), "no world");
    Test_Check(g_impactMarkLaidThisFrame == 0 && world.recordList.count == MARKS, "a refusal uses nothing");
    Test_Check(Fx_SpawnImpactMark(&world, at, up, R_DECAL_BULLET, ink), "a mark is laid");
    Test_Check(R_Decals_Get(0, &mark) && mark.vertex_count != 0, "on the floor");
    Test_Check(world.recordList.count == MARKS - 1, "the scene is marked as holding effects");
    Test_Check(!Fx_SpawnImpactMark(&world, at, up, R_DECAL_BULLET, ink), "one mark a frame");
    Hud_InitializeWorldActorPools(&world);
    Test_Check(!R_Decals_Get(0, &mark), "a scene set up anew holds no mark");

    /* The parts of a split fighter strike in one frame, and each leaves its mark. */
    BloodPack blood = BloodPack_Make();
    reset_world();
    g_world.batchSlotPool.resource = &blood;
    R_Decals_Reset(floor_ground);
    g_impactMarkLaidThisFrame = 0;
    Test_Check(!Fx_LayMark(0, at, up, R_DECAL_BLOOD, 1.0f, ink) && !Fx_LayMark(&world, at, up, R_DECAL_BLOOD, 0.0f, ink),
               "no world and no size");
    Test_Check(world.recordList.count == MARKS, "a refusal holds nothing");
    for (uint32_t i = 0; i < 6; ++i)
        Test_Check(Fx_LayMark(&world, at, up, R_DECAL_BLOOD, 1.4f, ink) && R_Decals_Get(i, &mark), "six in one frame");
    Test_Check(world.recordList.count == MARKS - 1, "the scene holds them past the frame");
    Test_Check(Fx_SpawnImpactMark(&world, at, up, R_DECAL_BULLET, ink), "and a shot still leaves its own");
    g_world.batchSlotPool.resource = 0;
}

static int calls;

static void count_call(void *timer) {
    (void)timer;
    ++calls;
}

static void test_timers(void) {
    reset_world();
    Fx_AddTimedCallback(&world, 0, 0, 1, 1.0f);
    Fx_AddTimedCallback(&world, count_call, 0, 1, NAN);
    Fx_AddTimedCallback(0, count_call, 0, 1, 1.0f);
    Test_Check(world.timerLists.inactive.head == 0, "a timer that could not run is not added");
    Fx_AddTimedCallback(&world, count_call, 0, (s32)0x80000000, 1.0f);
    g_frameElapsedTime = 1.0f;
    for (int i = 0; i < 3; ++i) Fx_UpdateTimedCallbacks(&world);
    Test_Check(calls == 1, "a timer with no call left ends after one, without overflow");
    calls = 0;
    Fx_AddTimedCallback(&world, count_call, 0, 3, 1.0f);
    for (int i = 0; i < 10; ++i) Fx_UpdateTimedCallbacks(&world);
    Test_Check(calls == 3, "a timer runs as often as asked");
    Fx_UpdateTimedCallbacks(0);
}

/** A repeating timer and a ribbon's life keep their length in time at a slow and a fast tick rate. */
static void test_tick_rates(void) {
    static const int rates[] = {37, 984};
    static struct CROMSwoosh_t record;
    for (size_t i = 0; i < sizeof rates / sizeof rates[0]; i++) {
        const int rate = rates[i];
        g_frameElapsedTime = 1.0f / (f32)rate;

        reset_world();
        calls = 0;
        Fx_AddTimedCallback(&world, count_call, 0, 4, 1.0f);
        int at[4] = {0};
        for (int tick = 1; tick <= 4 * rate; tick++) {
            const int before = calls;
            Fx_UpdateTimedCallbacks(&world);
            if (calls > before && calls <= 4) at[calls - 1] = tick;
        }
        Test_Check(calls == 4 && at[0] == 1, "the first call is at once and no call is added");
        for (int call = 1; call < 4; call++)
            Test_Check(at[call] >= call * rate - 1 && at[call] <= call * rate + 1, "one call a second without drift");

        ItemMenuRenderNode *ribbon = take_ribbon();
        ribbon->node = &record;
        ribbon->value = 1.0f;
        for (int tick = 0; tick < rate / 2; tick++) Fx_UpdateRibbonLifetime(&world, ribbon);
        Test_Check(fabsf(ribbon->value + ribbon->total - 1.0f) < 0.001f, "the life spent is the time run");
        Test_Check(ribbon->value > 0.45f, "half a second leaves about half a life");
        for (int tick = 0; tick < rate; tick++) Fx_UpdateRibbonLifetime(&world, ribbon);
        Test_Check(ribbon->value == 0.0f, "the life stops at zero");
        Test_Check(g_frameElapsedTime == 1.0f / (f32)rate, "the step of the frame is kept");
    }
    g_frameElapsedTime = 1.0f;
}

static void test_contribution(void) {
    f32 value = NAN;
    Fx_ClampScalarRange(&value);
    Test_Check(value == 0.0f, "not a number clamps to zero");
    value = 1000.0f;
    Fx_ClampScalarRange(&value);
    Test_Check(value == 255.0f, "the ceiling");
    value = -1.0f;
    Fx_ClampScalarRange(&value);
    Test_Check(value == 0.0f, "the floor");
    Fx_ClampScalarRange(0);
    Fx_AccumulateEffectComponents(0);
    Fx_ResetEffectContribution(0, 1);
}

static void test_dead_ribbon_row(void) {
    static struct {
        struct CROMSwoosh_t record;
        struct Blend more;
    } swoosh;
    static const RibbonCorner from[2] = {{{3, 0, 0}}, {{0, 3, 0}}};
    static const RibbonCorner to[2] = {{{40000, 0, 0}}, {{0, 9, 0}}};
    struct Blend blends[2] = {{.first = 0, .second = 0}, {.first = 1, .second = 1}};
    ItemMenuRenderNode ribbon;
    RibbonSegment segment;
    Morph morph;
    Vtx row[2];

    memset(&ribbon, 0, sizeof ribbon);
    memset(&segment, 0, sizeof segment);
    memset(&morph, 0, sizeof morph);
    ribbon.node = &swoosh.record;
    morph.count = 2;
    morph.blends = blends;
    morph.first = from;
    morph.second = to;
    morph.firstFrame = morph.secondFrame = 1.0f;
    Fx_BuildColoredRibbonVertices(&ribbon, &segment, row, &morph);
    Test_Check(row[0].x == (s16)40000 && row[1].y == 9,
               "a record with no life draws the second shape, its coordinates wrapped as the cartridge stores them");
    Fx_BuildColoredRibbonVertices(&ribbon, &segment, 0, &morph);
    Fx_BuildColoredRibbonVertices(0, &segment, row, &morph);
}

static void test_nothing_to_draw(void) {
    static struct CROMSwoosh_t record;
    static GameplayCamera camera;

    reset_world();
    ItemMenuRenderNode *ribbon = take_ribbon();
    ribbon->node = &record;
    Fx_ResetRibbonVertexPool(&world.vertexPool);
    Fx_DrawColoredRibbon(&world, ribbon, &camera);
    record.count = 1;
    static RibbonSegment segment;
    ribbon->tail = &segment;
    Fx_DrawColoredRibbon(&world, ribbon, &camera);
    Test_Check(world.vertexPool.remaining == VERTICES, "no segment or one corner draws nothing");
}

int main(void) {
    test_vertex_pool();
    test_segment_pool();
    test_detach();
    test_linked_lifetime();
    test_frames();
    test_marks();
    test_timers();
    test_tick_rates();
    test_contribution();
    test_dead_ribbon_row();
    test_nothing_to_draw();
    puts("fx_effects: ok");
    return 0;
}
