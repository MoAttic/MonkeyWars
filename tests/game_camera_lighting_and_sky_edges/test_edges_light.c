/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Hostile inputs of the lights: the dynamic light pool at zero and full, lights of zero and full
 * radius against positions that are no number, and the edges of the sphere, box and cone light
 * volumes. */
#include <float.h>
#include <math.h>
#include <stddef.h>
#include <string.h>

#include "COMMON/LIGHT_VOLUME_AND_TRIGGER_VIEWS.H"
#include "COMMON/OBJB.H"
#include "COMMON/SCENE_RESOURCE_STATE.H"
#include "TYPES.H"
#include "test_check.h"

extern void List_InitializeIntrusive(IntrusiveList *list, s32 prevOffset, s32 nextOffset);
extern void List_PrependIntrusive(void *list, void *node);
extern void *Gdynlight_AllocateLightNode(void *intrusiveList, void *radiusDescriptor);
extern void Gdynlight_ReleaseLight(IntrusiveList *a, CDLight *b);
extern void *Gdynlight_GetFirstLight(void *intrusiveList);
extern void *Gdynlight_GetNextLight(void *unused0, void *rangeNode);
extern void Gdynlight_AccumulateLightDirections(CDLight **lightList, CVector3 position,
                                                CVector3 *left, f32 *remainingIntensity);
extern s32 Lighting_EvaluateLocalVolume(SceneLightVolume *lightVolume, CVector3 localPosition,
                                        CVector3 *vectorComponents, f32 *intensity);
extern s32 Lighting_EvaluateLightVolume(SceneLightVolume *lightVolume, CVector3 worldPoint,
                                        CVector3 surfaceNormal, f32 *lightTransform,
                                        CVector3 *lightContribution, f32 *contributionWeight);

#define COUNT(a) (sizeof(a) / sizeof *(a))

enum { LIGHTS = 8, SPHERE = 0, BOX = 1, CONE = 2 };

static IntrusiveList lists[2];
static CDLight pool[LIGHTS];

static bool close_to(float a, float b) {
    return fabsf(a - b) <= 1e-4f;
}

static void reset_pool(void) {
    memset(pool, 0, sizeof pool);
    for (int i = 0; i < 2; i++)
        List_InitializeIntrusive(&lists[i], offsetof(CDLight, m_pPrev), offsetof(CDLight, m_pNext));
    for (int i = 0; i < LIGHTS; i++)
        List_PrependIntrusive(&lists[1], &pool[i]);
}

static void test_light_pool(void) {
    static u16 radius = 100;
    CDLight *taken[LIGHTS];
    reset_pool();
    Test_Check(Gdynlight_GetFirstLight(&lists[0]) == NULL, "a new pool has no active light");
    for (int i = 0; i < LIGHTS; i++) {
        taken[i] = Gdynlight_AllocateLightNode(lists, &radius);
        Test_Check(taken[i] != NULL && taken[i]->m_bEnabled == 0 &&
                       taken[i]->m_pROMLight == &radius,
                   "a light comes out disabled with its radius");
    }
    Test_Check(lists[0].count == LIGHTS && lists[1].count == 0, "every light is active");
    Test_Check(Gdynlight_AllocateLightNode(lists, &radius) == NULL, "a full pool gives no light");
    Test_Check(lists[0].count == LIGHTS, "a refused light changes nothing");
    int walked = 0;
    for (CDLight *l = Gdynlight_GetFirstLight(&lists[0]); l && walked <= LIGHTS;
         l = Gdynlight_GetNextLight(NULL, l))
        walked++;
    Test_Check(walked == LIGHTS, "the walk visits each light once");
    taken[3]->m_bEnabled = 1;
    Gdynlight_ReleaseLight(lists, taken[3]);
    Test_Check(lists[0].count == LIGHTS - 1 && lists[1].count == 1 && taken[3]->m_bEnabled == 0,
               "a released light goes back disabled");
    Test_Check(Gdynlight_AllocateLightNode(lists, &radius) == taken[3],
               "the released light is given again");
    for (int i = 0; i < LIGHTS; i++)
        Gdynlight_ReleaseLight(lists, taken[i]);
    Test_Check(lists[0].count == 0 && lists[1].count == LIGHTS && lists[0].head == NULL,
               "the pool drains");
}

/* One enabled light at the origin of the given radius, accumulated at a position. */
static void accumulate(u16 radius, CVector3 position, CVector3 *direction, f32 *remaining) {
    static u16 stored;
    CDLight *head = NULL;
    stored = radius;
    reset_pool();
    CDLight *light = Gdynlight_AllocateLightNode(lists, &stored);
    light->m_bEnabled = 1;
    head = light;
    *direction = (CVector3){0};
    *remaining = 1.0f;
    Gdynlight_AccumulateLightDirections(&head, position, direction, remaining);
}

static bool untouched(CVector3 d, f32 remaining) {
    return d.x == 0.0f && d.y == 0.0f && d.z == 0.0f && remaining == 1.0f;
}

static void test_light_directions(void) {
    CVector3 d;
    f32 remaining;
    CDLight *empty = NULL;
    d = (CVector3){0};
    remaining = 1.0f;
    Gdynlight_AccumulateLightDirections(&empty, (CVector3){0}, &d, &remaining);
    Test_Check(untouched(d, remaining), "no light lights nothing");

    const CVector3 hostile[] = {{NAN, 0, 0},      {0, NAN, 0},       {0, 0, NAN},
                                {INFINITY, 0, 0}, {0, -INFINITY, 0}, {FLT_MAX, FLT_MAX, FLT_MAX}};
    for (size_t i = 0; i < COUNT(hostile); i++) {
        accumulate(65535, hostile[i], &d, &remaining);
        Test_Check(untouched(d, remaining), "a position out of every radius takes no light");
    }
    accumulate(0, (CVector3){0}, &d, &remaining);
    Test_Check(untouched(d, remaining),
               "a light of zero radius lights nothing, not even its own place");
    accumulate(10, (CVector3){0}, &d, &remaining);
    Test_Check(d.x == 0.0f && d.y == 0.0f && d.z == 0.0f && close_to(remaining, 0.6f),
               "a position on the light has no direction and takes the whole share");
    accumulate(10, (CVector3){FLT_TRUE_MIN, 0, 0}, &d, &remaining);
    Test_Check(isfinite(d.x) && d.y == 0.0f && close_to(remaining, 0.6f),
               "a subnormal offset stays finite");
    accumulate(10, (CVector3){-5.0f, 0, 0}, &d, &remaining);
    Test_Check(close_to(d.x, 0.2f) && close_to(remaining, 0.8f),
               "half way out takes half the share");
    accumulate(10, (CVector3){4.0f, 3.0f, -3.0f}, &d, &remaining);
    Test_Check(untouched(d, remaining),
               "the radius is measured as the sum of the axes and ends before it");

    static u16 radius = 100;
    reset_pool();
    CDLight *dark = Gdynlight_AllocateLightNode(lists, &radius);
    d = (CVector3){0};
    remaining = 1.0f;
    Gdynlight_AccumulateLightDirections(&dark, (CVector3){1.0f, 0, 0}, &d, &remaining);
    Test_Check(untouched(d, remaining), "a disabled light lights nothing");
}

static SceneLightVolume volume(u8 shape, f32 falloff) {
    SceneLightVolume v;
    memset(&v, 0, sizeof v);
    v.shape = shape;
    v.falloff = falloff;
    v.axis = (CVector3){0.0f, -3.0f, 0.0f};
    return v;
}

static void expect_outside(SceneLightVolume *v, CVector3 p) {
    CVector3 n = {9, 9, 9};
    f32 amount = 9.0f;
    Test_Check(Lighting_EvaluateLocalVolume(v, p, &n, &amount) == 0, "the point is outside");
    Test_Check(n.x == 1.0f && n.y == 0.0f && n.z == 0.0f && amount == 0.0f,
               "outside gives the default direction");
}

static f32 expect_inside(SceneLightVolume *v, CVector3 p) {
    CVector3 n;
    f32 amount = -1.0f;
    Test_Check(Lighting_EvaluateLocalVolume(v, p, &n, &amount) == 1, "the point is inside");
    Test_Check(isfinite(n.x) && isfinite(n.y) && isfinite(n.z) && amount >= 0.0f && amount <= 1.0f,
               "inside gives a finite direction and a share up to one");
    return amount;
}

static void test_volume_edges(void) {
    const float last = nextafterf(1.0f, 0.0f);
    for (int shape = SPHERE; shape <= CONE; shape++) {
        SceneLightVolume v = volume((u8)shape, 1.0f);
        const CVector3 out[] = {{1, 0, 0},        {-1, 0, 0},        {0, 1, 0},
                                {0, -1, 0},       {0, 0, 1},         {0, 0, -1},
                                {INFINITY, 0, 0}, {0, -INFINITY, 0}, {0, 0, INFINITY},
                                {FLT_MAX, 0, 0},  {0, -FLT_MAX, 0}};
        for (size_t i = 0; i < COUNT(out); i++)
            expect_outside(&v, out[i]);
    }
    SceneLightVolume sphere = volume(SPHERE, 1.0f);
    Test_Check(expect_inside(&sphere, (CVector3){0}) == 1.0f,
               "a sphere is brightest at its centre");
    expect_inside(&sphere, (CVector3){last, 0, 0});
    expect_inside(&sphere, (CVector3){FLT_TRUE_MIN, -FLT_TRUE_MIN, 0});
    expect_outside(&sphere, (CVector3){0.8f, 0.8f, 0.0f});

    SceneLightVolume box = volume(BOX, 1.0f);
    Test_Check(close_to(expect_inside(&box, (CVector3){0.5f, -0.25f, 0}), 0.5f),
               "a box fades by its largest axis");
    Test_Check(expect_inside(&box, (CVector3){-last, last, -last}) < 1e-6f,
               "a box corner is nearly dark");

    SceneLightVolume cone = volume(CONE, 1.0f);
    expect_outside(&cone, (CVector3){0});
    expect_outside(&cone, (CVector3){-0.5f, 0, 0});
    expect_outside(&cone, (CVector3){0.25f, 0.5f, 0});
    Test_Check(expect_inside(&cone, (CVector3){FLT_TRUE_MIN, 0, 0}) == 1.0f,
               "a cone tip on its axis is full");
    expect_inside(&cone, (CVector3){last, last, 0});

    const float falloffs[] = {0.0f, -1.0f, NAN, FLT_TRUE_MIN};
    for (size_t i = 0; i < COUNT(falloffs); i++) {
        SceneLightVolume v = volume(SPHERE, falloffs[i]);
        Test_Check(expect_inside(&v, (CVector3){0.5f, 0, 0}) == 1.0f,
                   "a volume without a falloff is full inside");
    }
    SceneLightVolume wide = volume(BOX, INFINITY);
    Test_Check(expect_inside(&wide, (CVector3){0.5f, 0, 0}) == 0.0f, "an endless falloff is dark");
    SceneLightVolume unknown = volume(255, 1.0f);
    Test_Check(expect_inside(&unknown, (CVector3){0.5f, 0.5f, 0}) == 1.0f,
               "an unknown shape is full inside its box");
}

static void test_light_volume_in_world(void) {
    static f32 identity[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    for (int diagonal = 0; diagonal < 2; diagonal++) {
        SceneLightVolume v = volume(SPHERE, 1.0f);
        v.flagB9 = (u8)diagonal;
        v.direction = (CVector3){10.0f, 20.0f, 30.0f};
        CVector3 colour = {7, 7, 7};
        f32 weight = 7.0f;
        Test_Check(Lighting_EvaluateLightVolume(&v, (CVector3){5, 0, 0}, (CVector3){0, 1, 0},
                                                identity, &colour, &weight) == 0 &&
                       colour.x == 7.0f && weight == 7.0f,
                   "a point outside adds nothing");
        Test_Check(Lighting_EvaluateLightVolume(&v, (CVector3){0.5f, 0, 0}, (CVector3){0}, identity,
                                                &colour, &weight) == 1 &&
                       weight == 0.0f && colour.x == 0.0f,
                   "a surface without a normal takes only the ambient share, here none");
        v.value = 1.0f;
        v.flagB8 = 1;
        Test_Check(Lighting_EvaluateLightVolume(&v, (CVector3){0}, (CVector3){0, 1, 0}, identity,
                                                &colour, NULL) == 1 &&
                       colour.x == -10.0f && colour.z == -30.0f,
                   "a dark volume takes colour away");
    }
}

int main(void) {
    test_light_pool();
    test_light_directions();
    test_volume_edges();
    test_light_volume_in_world();
    puts("edges_light: 4 cases ok");
    return 0;
}
