/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The bounds of the light and particle code: a light volume with no size, a box table with a negative count, a particle
 * with no lifetime, and the indices of effect events and level lights that stop the game. */
#include "LIGHTING/LIGHTING.H"
#include "COMMON/WORLD.H"
#include "test_check.h"

#include <math.h>
#include <stdint.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

extern s32 Lighting_EvaluateLocalVolume(SceneLightVolume *, CVector3, CVector3 *, f32 *);
extern s32 Lighting_QueryLightVolumes(void *bounds, void *table, void **out, s32 *countOut, u8 *wanted);
extern void *Gdynlight_AllocateWorldLight(void *list, s32 index);
extern f32 Particle_LifeRatio(f32 time, s32 life);
extern s32 Particle_EventSlot(s32 kind);

/* A volume of no size turns every point into one that is not a number. Each shape reports that it does not reach it. */
static void check_flat_volume(void)
{
    static const float places[][3] = {{NAN, 0, 0}, {0, NAN, 0}, {0, 0, NAN}, {NAN, NAN, NAN},
                                      {INFINITY, 0, 0}, {0, -INFINITY, 0}, {1, 0, 0}, {0, 0, -1}};
    for (u8 shape = 0; shape < 3; ++shape) {
        SceneLightVolume volume = {.falloff = 0.5f, .shape = shape};
        for (size_t i = 0; i < sizeof places / sizeof places[0]; ++i) {
            const CVector3 place = {places[i][0], places[i][1], places[i][2]};
            CVector3 direction = {0};
            f32 intensity = 1.0f;
            Test_Check(Lighting_EvaluateLocalVolume(&volume, place, &direction, &intensity) == 0 && intensity == 0.0f,
                       "a point that is outside or not a number takes no light");
        }
        const CVector3 inside = {0.25f, 0.0f, 0.0f};
        CVector3 direction = {0};
        f32 intensity = 0.0f;
        Test_Check(Lighting_EvaluateLocalVolume(&volume, inside, &direction, &intensity) == 1 && intensity > 0.0f,
                   "a point inside takes light");
    }
}

/* A pack of three sections whose box table says it holds less than no box. */
static void check_negative_box_count(void)
{
    static uint32_t pack[16] = {3, 24, 24, 24, 32};
    static const float bounds[6] = {-1, -1, -1, 1, 1, 1};
    void *found[64];
    s32 count = -7;
    u8 wanted = 1;
    pack[6] = 0;
    pack[7] = (uint32_t)-5;
    Test_Check(Lighting_QueryLightVolumes((void *)bounds, pack, found, &count, &wanted) == 0 && count == 0,
               "a negative box count reads no box");
}

static void check_life_ratio(void)
{
    Test_Check(Particle_LifeRatio(0.0f, 0) == 1.0f && Particle_LifeRatio(3.0f, -1) == 1.0f,
               "a particle with no lifetime has lived it");
    Test_Check(Particle_LifeRatio(5.0f, 10) == 0.5f && Particle_LifeRatio(20.0f, 10) == 1.0f,
               "the share of a life is kept to the whole of it");
    static const float rates[] = {37.0f, 984.0f};
    for (int rate = 0; rate < 2; ++rate) {
        const f32 ratio = Particle_LifeRatio(1.0f / rates[rate], 1);
        Test_Check(ratio > 0.0f && ratio < 1.0f, "one frame of any rate is part of a life of one");
    }
}

/* Runs a call that has to stop the game, in a process of its own. */
static void check_stops(void (*call)(void), const char *what)
{
    const pid_t child = fork();
    Test_Check(child >= 0, "a child process starts");
    if (child == 0) {
        (void)freopen("/dev/null", "w", stderr);
        call();
        _exit(0);
    }
    int status = 0;
    Test_Check(waitpid(child, &status, 0) == child && !(WIFEXITED(status) && WEXITSTATUS(status) == 0), what);
}

static void slot_below(void) { (void)Particle_EventSlot(-1); }
static void slot_above(void) { (void)Particle_EventSlot(14); }

static struct { s32 stride, count; u16 radius; } lights = {sizeof(u16), 1, 100};
static void light_below(void) { g_world.records = &lights; (void)Gdynlight_AllocateWorldLight(NULL, -2); }
static void light_above(void) { g_world.records = &lights; (void)Gdynlight_AllocateWorldLight(NULL, 1); }

int main(void)
{
    check_flat_volume();
    check_negative_box_count();
    check_life_ratio();
    for (s32 kind = 0; kind < 14; ++kind)
        Test_Check(Particle_EventSlot(kind) == kind, "every slot of an event record is kept");
    check_stops(slot_below, "an event slot below the record stops the game");
    check_stops(slot_above, "an event slot past the record stops the game");
    check_stops(light_below, "a light record below the level's stops the game");
    check_stops(light_above, "a light record past the level's stops the game");
    return 0;
}
