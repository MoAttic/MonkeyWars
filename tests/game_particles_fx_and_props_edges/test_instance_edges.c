/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Hostile inputs of the simple instances and the placed props: tick rates, places and speeds that
 * are not finite, records at the ends of their fields and the wrap of the light serial. The real
 * game library runs. */
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/PARTICLE_LIGHTING.H"
#include "COMMON/PROPGEOMETRY.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/WORLD.H"
#include "SCENE/RESOURCE_BINDING_AND_FADE_VIEWS.H"
#include "SCENE/SIMPLE_INSTANCE_RECORD.H"
#include "WORLD/STATIC_MODEL_INSTANCE_VIEWS.H"
#include "test_check.h"

#include <float.h>
#include <limits.h>
#include <math.h>
#include <stddef.h>
#include <string.h>

extern void Simple_InitSimpleInstance(StaticObject *instance, CROMSimpleInstance *record, s32 owner,
                                      char *segments);
extern void Simpinst_ClearCachedResource(void *instance);
extern void Simpinst_UpdateModelAndScale(void *instance);
extern void Simpinst_UpdateScaleTransition(StaticObject *instance);
extern void Simpinst_UpdateAnimationFrameDelta(StaticObject *instance);
extern void Simpinst_BuildObjectTransform(void *instance);
extern s32 Simpinst_SelectModelVariant(StaticObject *instance);
extern s32 Statinst_UpdateDistanceFade(void *prop, void *camera);
extern int Statinst_AdvanceResourceKey(void);
extern int Statinst_SelectDistanceVariant(void *object);
extern s8 Statinst_SelectGameModeVariant(LevelActor *actor);
extern int Statinst_GetPropModelIndex(char *object);
extern void Statinst_InitializePlacedProp(PlacedProp *prop, PackedPlacedPropDefinition *record,
                                          s32 owner, char *segments, f32 spacing);

static const int RATES[] = {1, 37, 984};
enum { RATE_COUNT = sizeof RATES / sizeof RATES[0] };

static PropGeometry geometry;

static void test_scale_transition(void) {
    for (int r = 0; r < RATE_COUNT; ++r) {
        static StaticObject object;
        f32 last = 0.0f;
        int updates = 0;

        memset(&object, 0, sizeof object);
        object.flags = 0x12;
        g_frameElapsedTime = 1.0f / (f32)RATES[r];
        while (((u32)object.flags & 0x10u) && updates < 100000) {
            Simpinst_UpdateScaleTransition(&object);
            Test_Check(object.scaleTime > last, "the transition moves on each update");
            last = object.scaleTime;
            ++updates;
        }
        Test_Check(object.flags == 2 && updates < 100000, "it ends and clears only its own flag");
        const f32 scale = object.scale;
        Simpinst_UpdateScaleTransition(&object);
        Test_Check(object.scale == scale && object.scaleTime == last,
                   "a finished transition stays");
    }
    static StaticObject object;
    object.flags = 0x10;
    g_frameElapsedTime = 0.0f;
    for (int i = 0; i < 100; ++i)
        Simpinst_UpdateScaleTransition(&object);
    Test_Check(object.flags == 0x10 && object.scale == 0.0f, "no time passes, no growth");
    g_frameElapsedTime = INFINITY;
    Simpinst_UpdateScaleTransition(&object);
    Test_Check(object.flags == 0 && isfinite(object.scale),
               "an endless frame ends on the final scale");
}

static void test_model_and_frame(void) {
    static StaticObject object;
    static const f32 speeds[] = {0.0f, -1.0f, FLT_TRUE_MIN, INFINITY, -INFINITY};

    memset(&object, 0, sizeof object);
    memset(&geometry, 0, sizeof geometry);
    geometry.kind = 12;
    geometry.variant = -1;
    geometry.material = UCHAR_MAX;
    object.type = &geometry;
    Test_Check(Simpinst_SelectModelVariant(&object) == 0, "an animated instance has one model");
    g_frameElapsedTime = 1.0f;
    for (size_t i = 0; i < sizeof speeds / sizeof speeds[0]; ++i) {
        geometry.speed = speeds[i];
        Simpinst_UpdateAnimationFrameDelta(&object);
        Test_Check(object.frameDelta == speeds[i], "the frame step follows the speed");
    }
    geometry.speed = NAN;
    Simpinst_UpdateAnimationFrameDelta(&object);
    Test_Check(isnan(object.frameDelta), "a speed with no number gives no number");

    geometry.speed = 2.0f;
    g_gameSession.clockPaused = 1;
    object.frameDelta = 7.0f;
    object.scene = 0;
    g_defaultCameraSurfaceType = 41;
    Simpinst_UpdateModelAndScale(&object);
    Test_Check(object.frameDelta == 7.0f && object.scene == 0, "a paused clock moves nothing");
    g_gameSession.clockPaused = 0;
    Simpinst_UpdateModelAndScale(&object);
    Test_Check(object.frameDelta == 2.0f && object.scene == 41 && object.model == 0,
               "an instance in no room takes the default scene");

    object.cached = &object;
    Simpinst_ClearCachedResource(&object);
    Simpinst_ClearCachedResource(&object);
    Test_Check(object.cached == 0, "a second clear is harmless");
}

static void test_record_ends(void) {
    static StaticObject object;
    static union {
        max_align_t align;
        char bytes[4096];
    } segments;
    CROMSimpleInstance record;

    memset(&object, 0, sizeof object);
    memset(&record, 0, sizeof record);
    record.visBits = INT_MIN;
    record.position = (CVector3){NAN, INFINITY, -INFINITY};
    record.maxRadius = -1.0f;
    record.type = UINT16_MAX;
    record.region = UINT16_MAX;
    record.variation = UINT16_MAX;
    record.flags = 0;
    record.id = UINT16_MAX;
    record.rotY = SCHAR_MIN;
    Simple_InitSimpleInstance(&object, &record, -1, segments.bytes);
    Test_Check(object.room == 0 && object.resource == 0 && object.animation == -1,
               "no region is no room");
    Test_Check(object.id == UINT16_MAX && object.levelIndex == UINT16_MAX &&
                   object.scene == INT_MIN,
               "the ids as stored");
    Test_Check(isnan(object.position.x) && isinf(object.bounds.max.y),
               "a place with no number stays one");
    Test_Check(object.flags == 2 && object.scale == 0.35f && object.angle < -3.14f,
               "the start of an instance");

    record.position = (CVector3){1.0f, 2.0f, 3.0f};
    record.region = 2;
    record.rotY = SCHAR_MAX;
    Simple_InitSimpleInstance(&object, &record, 0, segments.bytes);
    Test_Check(object.room == segments.bytes + 2 * sizeof(Node75), "a region names its room");
    Test_Check(object.bounds.min.x == 2.0f && object.bounds.max.x == 0.0f,
               "a negative radius turns the box over");
}

static void test_transform(void) {
    static StaticObject object;
    static const CVector3 places[] = {{20000.0f, 10984.0f, 1337.0f},
                                      {FLT_TRUE_MIN, 0.0f, -FLT_TRUE_MIN},
                                      {1e18f, -1e18f, 1e18f},
                                      {INFINITY, 0.0f, 0.0f},
                                      {NAN, NAN, NAN}};

    memset(&geometry, 0, sizeof geometry);
    for (size_t i = 0; i < sizeof places / sizeof places[0]; ++i) {
        memset(&object, 0, sizeof object);
        object.type = &geometry;
        object.position = places[i];
        object.scale = i % 2 ? 0.0f : -1.0f;
        object.angle = INFINITY;
        Simpinst_BuildObjectTransform(&object);
        if (isfinite(places[i].x)) {
            const f32 x = object.position.x, y = object.position.y, z = object.position.z;
            Test_Check(sqrtf(x * x + y * y + z * z) <= 20001.0f,
                       "a far place is pulled back into the world");
        }
    }
}

static void test_light_serial(void) {
    g_staticObjectResourceSerial = 0x3FFFFD;
    Test_Check(Statinst_AdvanceResourceKey() == 0x3FFFFE, "the serial counts up");
    Test_Check(Statinst_AdvanceResourceKey() == 0x380000, "and wraps before its last value");
    Test_Check(Statinst_AdvanceResourceKey() == 0x380001, "then counts on");
}

static void test_variant_choice(void) {
    static struct ResourceFadeDefinition fade;
    static LevelActor actor;

    memset(&actor, 0, sizeof actor);
    actor.definition = (void *)&fade;
    fade.nearValue = SCHAR_MIN;
    fade.farValue = SCHAR_MAX;
    g_gameSettings.local = 0;
    fade.threshold = 0;
    Test_Check(Statinst_SelectDistanceVariant(&actor) == SCHAR_MAX, "no range is always far");
    Test_Check(Statinst_SelectGameModeVariant(&actor) == SCHAR_MAX, "in a shared view too");
    fade.threshold = 10;
    actor.resourceState = 19;
    Test_Check(Statinst_SelectDistanceVariant(&actor) == SCHAR_MIN,
               "inside twice the threshold is near");
    actor.resourceState = 20;
    Test_Check(Statinst_SelectDistanceVariant(&actor) == SCHAR_MAX,
               "at twice the threshold is far");
    actor.resourceState = -1;
    Test_Check(Statinst_SelectGameModeVariant(&actor) == SCHAR_MAX,
               "a negative distance reads as the farthest");
    g_gameSettings.local = 1;
    Test_Check(Statinst_SelectGameModeVariant(&actor) == SCHAR_MIN,
               "a local game always takes the near model");
}

static int fade_until_settled(PlacedProp *prop, GameplayCamera *camera, s32 *last) {
    int updates = 0;
    u8 before;
    do {
        before = prop->fade;
        *last = Statinst_UpdateDistanceFade(prop, camera);
    } while (prop->fade != before && ++updates < 1000);
    return updates;
}

static void test_distance_fade(void) {
    static StaticModelAnimationDescriptor descriptor;
    static PlacedProp prop;
    static GameplayCamera camera;
    s32 shown = 0;

    memset(&prop, 0, sizeof prop);
    descriptor.period = 100;
    descriptor.key = 1;
    descriptor.key2 = -1;
    prop.model = &descriptor;
    Test_Check(fade_until_settled(&prop, &camera, &shown) == 8 && prop.fade == 8 && shown == 1,
               "a near prop fades in");

    static const f32 far_places[] = {1e9f, FLT_MAX, INFINITY, NAN};
    for (size_t i = 0; i < sizeof far_places / sizeof far_places[0]; ++i) {
        prop.fade = 8;
        prop.flags = 0;
        camera.position.x = far_places[i];
        fade_until_settled(&prop, &camera, &shown);
        Test_Check(prop.fade == 0 && shown == 0 && ((u32)prop.flags & 4u),
                   "a far prop fades out and stops");
    }
    prop.fade = UCHAR_MAX;
    prop.flags = 0x200;
    Test_Check(Statinst_UpdateDistanceFade(&prop, &camera) == 0 && prop.fade == 0,
               "an instant prop goes at once");
    camera.position.x = 0.0f;
    Test_Check(Statinst_UpdateDistanceFade(&prop, &camera) == 1 && prop.fade == 8,
               "and comes back at once");
    prop.fade = UCHAR_MAX;
    Test_Check(Statinst_UpdateDistanceFade(&prop, &camera) == 1 && prop.fade == 8,
               "a fade past full is held at full");
}

static void test_placed_prop_ends(void) {
    static struct {
        u32 count, offset, total;
        PropGeometry definition;
    } pack = {1, 12, sizeof pack, {0}};
    static PlacedProp prop;
    static union {
        max_align_t align;
        char bytes[4096];
    } segments;
    PackedPlacedPropDefinition record;

    static_assert(offsetof(__typeof__(pack), definition) == 12,
                  "the section follows the pack table");
    memset(&g_world, 0, sizeof g_world);
    g_world.actorDefinitions = (void *)&pack;
    memset(&record, 0, sizeof record);
    record.id = UINT16_MAX;
    record.segment = UINT16_MAX;
    record.height = SHRT_MIN;
    record.cellX = record.cellZ = UCHAR_MAX;
    memset(record.extents, SCHAR_MIN, sizeof record.extents);

    static const f32 spacings[] = {0.0f, -1.0f, FLT_TRUE_MIN, 20000.0f, INFINITY, NAN};
    for (size_t i = 0; i < sizeof spacings / sizeof spacings[0]; ++i) {
        for (int turn = 0; turn < 4; ++turn) {
            record.placement = (u8)((u32)turn | 0x30u);
            record.scale = turn % 2 ? 0.0f : -1.0f;
            pack.definition.radius = (f32)turn;
            memset(&prop, 0xAB, sizeof prop);
            Statinst_InitializePlacedProp(&prop, &record, -1, segments.bytes, spacings[i]);
            Test_Check(prop.segment == 0 && prop.loadedResource == 0 && prop.litModel == 0,
                       "nothing is loaded");
            Test_Check(prop.id == UINT16_MAX && prop.fade == 16 && prop.index == -1,
                       "the start of a prop");
            Test_Check(prop.position.y < 0.0f, "the height keeps its sign");
            Test_Check(pack.definition.radiusSquared == (u32)(turn * turn), "the squared radius");
        }
    }
    Test_Check(isnan(prop.position.x) && isnan(prop.position.z),
               "a spacing with no number gives no place");

    record.flags = 0x40;
    record.segment = 1;
    Statinst_InitializePlacedProp(&prop, &record, 0, segments.bytes, 1.0f);
    Test_Check(prop.segment == segments.bytes + sizeof(Node75), "a segment names its room");
    Test_Check(prop.max.x - prop.min.x > 204.0f, "a prop with no model has a fixed box");
    Test_Check(Statinst_GetPropModelIndex((char *)&prop) == 0, "and no model index");
}

int main(void) {
    test_scale_transition();
    test_model_and_frame();
    test_record_ends();
    test_transform();
    test_light_serial();
    test_variant_choice();
    test_distance_fade();
    test_placed_prop_ends();
    puts("instance_edges: ok");
    return 0;
}
