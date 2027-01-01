/* SPDX-License-Identifier: GPL-3.0-or-later */
/** @module The one light a worker reads ahead of a level load. SCENE/LEVEL_LIGHT.H tells why. */
#include "SCENE/LEVEL_LIGHT.H"

#include <stdio.h>
#include <string.h>

#include "PORT/GAME_FAIL.H"
#include "SCENE/LEVEL_SECTIONS.H"
#include "assets/pack_light.h"
#include "qcommon/com_note.h"
#include "assets/pack_light_profile.h"
#include "motech/status.h"
#include "qcommon/com_threads.h"
#include "renderer/r_level_light.h"
#include "sys/sys_jobs.h"

/** The light a worker reads. The game thread touches the rest only while the fence is done. */
static struct Reading {
    bool taken; /* a level was asked for and its light not taken yet */
    uint32_t level;
    R_LevelLight *light; /* null for a level without one */
    char digest[PACK_LIGHT_DIGEST_BYTES];
    int status;
    char why[256];
    Sys_JobFence fence;
} s_reading;

/**
 * Worker body: reads the profile and the bake of the level and registers the images.
 * @param context The Reading.
 */
static void read_light(void *context) {
    struct Reading *reading = context;
    Pack_LightProfile profile;
    Pack_BakedLight bake = {0};
    int status = Pack_LightProfileLoad(Scene_LevelsVfs(), reading->level, &profile, reading->why, sizeof reading->why);
    if (status == MOTECH_ERR_NOT_FOUND) {
        return; /* a level without a profile keeps its rig */
    }
    if (status == MOTECH_OK) {
        status = Pack_BakedLightLoad(Scene_LevelsVfs(), reading->level, &profile.level.style, &bake, reading->why,
                                     sizeof reading->why);
    }
    if (status == MOTECH_OK) {
        static_assert(sizeof reading->digest == sizeof profile.digest, "the digest of a profile");
        memcpy(reading->digest, profile.digest, sizeof reading->digest);
        status = R_LevelLightMake(reading->level, &profile, &bake, &reading->light);
        if (status != MOTECH_OK) {
            static constexpr char NOT_ITS_BAKE[] = "the bake does not belong to its light profile";
            static_assert(sizeof NOT_ITS_BAKE <= sizeof reading->why, "the reason fits");
            memcpy(reading->why, NOT_ITS_BAKE, sizeof NOT_ITS_BAKE);
            Pack_BakedLightFree(&bake);
        }
    }
    reading->status = status;
}

/** Waits for the worker. */
static void finish(void) {
    if (!Sys_JobFenceDone(&s_reading.fence)) {
        Sys_JobsWait(Com_ThreadsJobs(), &s_reading.fence);
    }
}

/** Waits for the light being read and lets it go. */
void Scene_DropLight(void) {
    finish();
    R_LevelLightFree(s_reading.light);
    s_reading.light = nullptr;
    s_reading.taken = false;
}

/**
 * Starts to read the light of a level in place of the one read last, which nobody took.
 * @param level The level.
 */
static void begin(uint32_t level) {
    Sys_Jobs *const jobs = Com_ThreadsJobs();
    if (jobs == nullptr) {
        G_Fatal("the light of level %u cannot be read: the job pool is not running", (unsigned)level);
    }
    Scene_DropLight();
    s_reading.taken = true;
    s_reading.level = level;
    s_reading.status = MOTECH_OK;
    s_reading.digest[0] = '\0';
    Sys_JobsSubmitOrRun(jobs, read_light, &s_reading, &s_reading.fence);
}

/**
 * Asks for the light of a level and never waits. While another light is read the level has to be asked for again.
 * @param level The level.
 * @return True once Scene_ShowLight has nothing to read, also for a level without a light.
 */
bool Scene_LightReady(uint32_t level) {
    if (R_LevelLightHeld(level)) {
        return true;
    }
    if (!Sys_JobFenceDone(&s_reading.fence)) {
        return false;
    }
    if (!s_reading.taken || s_reading.level != level) {
        begin(level);
    }
    return Sys_JobFenceDone(&s_reading.fence);
}

/**
 * Puts the light of a level on screen, or none for a level without one. It waits for a light that is not ready.
 * @param level The level.
 */
void Scene_ShowLight(uint32_t level) {
    R_LevelLightClear();
    if (R_LevelLightShowKept(level)) {
        return;
    }
    if (!s_reading.taken || s_reading.level != level) {
        begin(level);
    }
    finish();
    if (s_reading.status != MOTECH_OK) {
        G_Fatal("the light of level %u is not valid, status %d: %s", (unsigned)level, s_reading.status, s_reading.why);
    }
    s_reading.taken = false;
    if (s_reading.digest[0] == '\0') {
        return;
    }
    /* A host that draws nothing makes no light of the files it checked. */
    if (s_reading.light != nullptr) {
        R_LevelLightShow(s_reading.light);
        s_reading.light = nullptr;
    }
    /* A recording names the light it shows. */
    Com_Note("light: level %u has the profile %s", (unsigned)level, s_reading.digest);
}
