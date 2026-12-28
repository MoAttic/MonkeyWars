/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Unit test of the light a worker reads ahead of a level load (SCENE/LEVEL_LIGHT.H). A pool that runs a job only when
 * the test says so stands for a slow machine. The page that asks for a light never waits, the load that follows reads nothing,
 * a flick through many levels holds one light at a time, and a light that is kept is not read again. The pack and the renderer
 * are faked seams.
 */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "PORT/GAME_FAIL.H"
#include "SCENE/LEVEL_LIGHT.H"
#include "SCENE/LEVEL_SECTIONS.H"
#include "assets/pack_light.h"
#include "assets/pack_light_profile.h"
#include "fake_jobs.h"
#include "motech/status.h"
#include "renderer/r_level_light.h"
#include "test_check.h"

/** The level without a light, and the most levels of the test. */
enum { DARK = 9, LEVELS = 40 };

static int s_reads;          /* bakes read from the pack */
static int s_alive;          /* lights made and not freed */
static R_LevelLight *s_on;   /* on screen */
enum { KEPT = 2 };
static R_LevelLight *s_kept[KEPT]; /* the lights the fake renderer keeps, the last one first */

/**
 * The fatal seam: no test here expects a stop.
 * @param format The message, as printf takes it.
 */
_Noreturn void G_Fatal(const char *format, ...) {
    va_list args;
    va_start(args, format);
    (void)vfprintf(stderr, format, args);
    va_end(args);
    abort();
}

/**
 * Stands for the mounted packs.
 * @return Nothing, since the readers are faked.
 */
MoTechVfs *Scene_LevelsVfs(void) {
    return nullptr;
}

/**
 * Reads a profile, which the dark level has not.
 * @param vfs Not read.
 * @param level The level.
 * @param out Receives the profile.
 * @param why Not written.
 * @param capacity Not read.
 * @return MOTECH_OK or MOTECH_ERR_NOT_FOUND.
 */
int Pack_LightProfileLoad(MoTechVfs *vfs, uint32_t level, Pack_LightProfile *out, char *why, size_t capacity) {
    (void)vfs, (void)why, (void)capacity;
    if (level == DARK)
        return MOTECH_ERR_NOT_FOUND;
    *out = (Pack_LightProfile){0};
    const int length = snprintf(out->digest, sizeof out->digest, "profile %u", (unsigned)level);
    Test_Check(length > 0 && (size_t)length < sizeof out->digest, "the digest fits");
    return MOTECH_OK;
}

/**
 * Reads a bake and counts it.
 * @param vfs Not read.
 * @param level Not read.
 * @param style The style of the profile.
 * @param out Receives an empty bake.
 * @param why Not written.
 * @param capacity Not read.
 * @return MOTECH_OK.
 */
int Pack_BakedLightLoad(MoTechVfs *vfs, uint32_t level, const MoTechLightStyle *style, Pack_BakedLight *out, char *why,
                        size_t capacity) {
    (void)vfs, (void)level, (void)why, (void)capacity;
    Test_Check(style != nullptr, "the bake is weighed by the style of its profile");
    *out = (Pack_BakedLight){0};
    ++s_reads;
    return MOTECH_OK;
}

/**
 * Frees nothing, since no bake here holds memory.
 * @param light Not read.
 */
void Pack_BakedLightFree(Pack_BakedLight *light) {
    (void)light;
}

/**
 * Makes a light and counts it.
 * @param level Its level.
 * @param profile Not read.
 * @param bake Not read.
 * @param out Receives it.
 * @return MOTECH_OK.
 */
int R_LevelLightMake(uint32_t level, const Pack_LightProfile *profile, Pack_BakedLight *bake, R_LevelLight **out) {
    (void)profile, (void)bake;
    *out = calloc(1, sizeof **out);
    Test_Check(*out != nullptr, "memory for a light");
    (*out)->level = level;
    ++s_alive;
    return MOTECH_OK;
}

/**
 * Frees a light.
 * @param light The light, or null.
 */
void R_LevelLightFree(R_LevelLight *light) {
    s_alive -= light != nullptr;
    free(light);
}

/** Takes the light off the screen and keeps it in place of the one that left longest ago. */
void R_LevelLightClear(void) {
    if (s_on == nullptr)
        return;
    R_LevelLightFree(s_kept[1]);
    s_kept[1] = s_kept[0];
    s_kept[0] = s_on;
    s_on = nullptr;
}

/**
 * Puts a light on screen.
 * @param light The light.
 */
void R_LevelLightShow(R_LevelLight *light) {
    R_LevelLightClear();
    s_on = light;
}

/**
 * Puts the kept light of a level back on screen.
 * @param level The level.
 * @return Whether there is one.
 */
bool R_LevelLightShowKept(uint32_t level) {
    for (int i = 0; i < KEPT; ++i) {
        if (s_kept[i] == nullptr || s_kept[i]->level != level)
            continue;
        s_on = s_kept[i];
        s_kept[i] = nullptr;
        return true;
    }
    return false;
}

/**
 * Tells whether the light of a level is on screen or kept.
 * @param level The level.
 * @return Whether it is.
 */
bool R_LevelLightHeld(uint32_t level) {
    bool held = s_on != nullptr && s_on->level == level;
    for (int i = 0; i < KEPT; ++i)
        held = held || (s_kept[i] != nullptr && s_kept[i]->level == level);
    return held;
}

/** The page asks in every frame, a worker reads once, and the load finds the light. */
static void test_a_load_finds_its_light(void) {
    for (int frame = 0; frame < 100; ++frame)
        Test_Check(!Scene_LightReady(3), "the frames go on while a worker reads the light");
    Test_Check(s_jobs.started == 1 && s_jobs.waited == 0, "it is asked for once, and nobody waits");
    FakeJobs_Run();
    Test_Check(Scene_LightReady(3) && s_reads == 1, "then it is ready");
    Scene_ShowLight(3);
    Test_Check(s_on != nullptr && s_on->level == 3 && s_reads == 1 && s_jobs.waited == 0, "and the load reads nothing");
}

/** The light of the level before is kept, and going back to it reads nothing. */
static void test_a_kept_light_is_not_read_again(void) {
    Scene_ShowLight(4); /* nobody asked ahead: the load reads it and waits */
    Test_Check(s_on->level == 4 && s_reads == 2 && s_jobs.waited == 1, "a load that finds nothing waits for its light");
    const int started = s_jobs.started;
    for (int back = 0; back < 20; ++back) {
        const uint32_t level = back % 2 ? 4 : 3;
        Test_Check(Scene_LightReady(level), "a light that is kept is ready at once");
        Scene_ShowLight(level);
        Test_Check(s_on->level == level, "and comes back");
    }
    Test_Check(s_reads == 2 && s_jobs.started == started, "with nothing read again");
}

/** A level without a light shows none and is not read for ever. */
static void test_a_dark_level(void) {
    Test_Check(!Scene_LightReady(DARK), "a worker looks");
    FakeJobs_Run();
    Test_Check(Scene_LightReady(DARK), "and finds that there is nothing to read");
    Scene_ShowLight(DARK);
    Test_Check(s_on == nullptr, "no light is on screen");
}

/** Lights nobody takes leave one after another: a walk through every level holds one of them beside those of the renderer. */
static void test_a_walk_holds_one_light(void) {
    const int before = s_alive, reads = s_reads;
    for (uint32_t level = 10; level < 10 + LEVELS; ++level) {
        while (!Scene_LightReady(level))
            FakeJobs_Run();
        Test_Check(s_alive <= before + 1, "one light waits at most");
    }
    Test_Check(s_reads == reads + LEVELS, "each was read once");
    Test_Check(!Scene_LightReady(70), "a worker reads another one");
    Test_Check(!Scene_LightReady(71) && s_jobs.context != nullptr, "a second one has to wait its turn");
    Scene_DropLight();
    Test_Check(s_alive == before && s_jobs.run == nullptr, "packs that are mounted again find no worker and no light");
    Test_Check(!Scene_LightReady(71), "and the light is read anew");
    Scene_DropLight();
}

/**
 * Runs the light tests.
 * @return 0 when every check passed.
 */
int main(void) {
    test_a_load_finds_its_light();
    test_a_kept_light_is_not_read_again();
    test_a_dark_level();
    test_a_walk_holds_one_light();
    R_LevelLightClear();
    for (int i = 0; i < KEPT; ++i)
        R_LevelLightFree(s_kept[i]);
    Test_Check(s_alive == 0, "every light was freed");
    return 0;
}
