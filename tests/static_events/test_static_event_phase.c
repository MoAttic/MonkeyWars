/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The static objects of the scene fire their events on one phase of their own. It advances by the frame's elapsed time and
 * wraps below zero, the world clock that turns the pickups stays as it was, and a scene load starts both from zero. The
 * real update and the real loader run. The event dispatch is recorded here and the load stops at its first pack read. */
#include "COMMON/WORLD.H"
#include "SCENE/LEVEL_SECTIONS.H"
#include "SCENE/SCENE_FINDTRACKEDACTORS.H"
#include "test_check.h"
#include "test_matrix.h"

#include <setjmp.h>

extern float g_frameElapsedTime;
extern void Scene_LoadSceneResources(Shared_World *world, s32 resource);

enum { OBJECTS = 2 };

static int objects[OBJECTS];
static void *seen[OBJECTS];
static int dispatched, all[OBJECTS];
static jmp_buf loaded;

void Statinst_DispatchAttachmentEvents(void *object, s32 every)
{
    Test_Check(dispatched < OBJECTS, "each queued object is dispatched once a frame");
    seen[dispatched] = object;
    all[dispatched++] = every;
}

const CacheSectionSet *Cache_RootSections(void)
{
    static const CacheSectionSet root;
    return &root;
}

/** The first call after the loader has reset the world. */
void Cache_DrainAndCompactResources(s32 unused)
{
    (void)unused;
    longjmp(loaded, 1);
}

static void frame(float step, float phase, int every)
{
    const float clock = g_world.elapsed;
    dispatched = 0;
    g_frameElapsedTime = step;
    Scene_UpdateStaticEventInstances(&g_world);
    Test_Check(g_world.eventPhase == phase, "the event phase advances by the frame's elapsed time and wraps below zero");
    Test_Check(g_world.elapsed == clock, "the static events leave the world clock alone");
    Test_Check(dispatched == g_world.queuedCount, "every queued object is dispatched");
    for (int i = 0; i < dispatched; i++) {
        Test_Check(seen[i] == &objects[i] && all[i] == every, "the queued objects share the phase of the scene");
    }
}

/* One second of frames at any display rate: an event fires on each frame that takes the phase past zero, and the phase
 * never leaves the unit below zero. */
static int check_rate(const TestMatrixRate *rate, void *user)
{
    (void)user;
    const float step = 30.0f / (float)rate->hz;
    g_world.eventPhase = 0.0f;
    for (unsigned i = 0; i < rate->hz; ++i) {
        const int fires = g_world.eventPhase + step > 0.0f;
        dispatched = 0;
        g_frameElapsedTime = step;
        Scene_UpdateStaticEventInstances(&g_world);
        Test_Check(g_world.eventPhase >= -1.0f && g_world.eventPhase <= 0.0f, rate->label);
        Test_Check(dispatched == OBJECTS && all[0] == fires && all[1] == fires, rate->label);
    }
    return 0;
}

int main(void)
{
    g_world.elapsed = 12.25f;
    for (int i = 0; i < OBJECTS; i++) {
        g_world.queued[g_world.queuedCount++] = &objects[i];
    }
    /* Half steps fire every event on every other frame. */
    frame(0.5f, -0.5f, 1);
    frame(0.5f, 0.0f, 0);
    frame(0.5f, -0.5f, 1);
    /* A long frame fires once and keeps the fraction. */
    frame(2.75f, -0.75f, 1);
    /* The world clock may move between frames and the phase does not follow it. */
    g_world.elapsed += 40.0f;
    frame(0.25f, -0.5f, 0);
    /* A negative frame time fires nothing. */
    frame(-0.25f, -0.75f, 0);
    frame(0.25f, -0.5f, 0);
    Test_Check(TestMatrix_EachRate(check_rate, nullptr) == 0, "every display rate keeps the phase");
    g_world.eventPhase = -0.5f;
    /* A scene with no queued object still keeps time. */
    g_world.queuedCount = 0;
    frame(0.25f, -0.25f, 0);

    if (setjmp(loaded) == 0) {
        Scene_LoadSceneResources(&g_world, 0);
        Test_Check(false, "the load reaches the pack");
    }
    Test_Check(g_world.eventPhase == 0.0f, "a scene load starts the event phase from zero");
    Test_Check(g_world.elapsed == 0.0f, "a scene load starts the world clock from zero");
    puts("static_event_phase: ok");
    return 0;
}
