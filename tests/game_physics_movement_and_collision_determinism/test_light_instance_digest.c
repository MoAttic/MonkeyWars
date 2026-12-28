/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Local light volume samples, actor pose samples and the static event phase. */
#include "COMMON/ACTORRESOURCEHEADER.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LIGHT_VOLUME_AND_TRIGGER_VIEWS.H"
#include "COMMON/WORLD.H"
#include "PORT/ANIM_CLIP.H"
#include "SCENE/SCENE_FINDTRACKEDACTORS.H"
#include "digest.h"

extern float g_frameElapsedTime;

extern void Lighting_DecodeBoxTransform(u8 *self, u8 *src);
extern s32 Lighting_EvaluateLightVolume(SceneLightVolume *volume, CVector3 worldPoint,
                                        CVector3 surfaceNormal, f32 *lightTransform,
                                        CVector3 *contribution, f32 *weight);

/* The dispatch of the static events is recorded here, so the test's definition wins over the
 * game's. */
static Digest *event_digest;

void Statinst_DispatchAttachmentEvents(void *object, s32 every) {
    digest_int(event_digest, (int)(intptr_t)object);
    digest_int(event_digest, every);
}

static void put_word(u8 *record, size_t word, int value) {
    memcpy(record + word * 4, &value, sizeof value);
}

/* A packed light volume of the level: positions and sizes are fixed point, angles are in 2^-30
 * turns of a radian. */
static void build_volume(SceneLightVolume *volume, const Case *at, int shape, int turned) {
    u8 record[76] = {0};
    const float unit = 41943.04f;

    put_word(record, 0, (int)(at->width * 0.5f * unit));
    put_word(record, 2, (int)(at->depth * 0.5f * unit));
    if (turned) {
        put_word(record, 3, 21474836);
        put_word(record, 4, 75161927);
        put_word(record, 5, -10737418);
    }
    put_word(record, 6, (int)((at->width * 0.5f + 0.5f) * unit));
    put_word(record, 7, (int)((at->width * 0.25f + 0.5f) * unit));
    put_word(record, 8, (int)((at->depth * 0.5f + 0.5f) * unit));
    put_word(record, 9, 536870912);
    put_word(record, 10, 268435456);
    put_word(record, 15, 100000);
    put_word(record, 16, 200000);
    put_word(record, 17, 300000);
    record[47] = (u8)shape;
    memset(volume, 0, sizeof *volume);
    Lighting_DecodeBoxTransform((u8 *)volume, record);
}

static void light_scenario(Digest *digest, const Case *at) {
    static SceneLightVolume volume;

    for (int shape = 0; shape < 3; shape++) {
        for (int turned = 0; turned < 2; turned++) {
            build_volume(&volume, at, shape, turned);
            digest_floats(digest, &volume, offsetof(SceneLightVolume, flagB8) / sizeof(float));
            digest_int(digest, volume.flagB9);
            for (int i = 0; i < 216; i++) {
                const int layer = i / 36;
                const CVector3 point = {at->width * (float)(i % 6) / 5.0f + 0.01f,
                                        at->width * ((float)((i / 6) % 6) - 2.5f) / 12.0f,
                                        at->depth * (float)layer / 5.0f + 0.01f};
                const CVector3 normal = {0.0f, 0.8f, 0.6f};
                CVector3 contribution = {0.0f, 0.0f, 0.0f};
                f32 weight = 0.0f;

                digest_int(digest,
                           Lighting_EvaluateLightVolume(&volume, point, normal, volume.inverse,
                                                        &contribution, &weight));
                digest_floats(digest, &contribution, 3);
                digest_float(digest, weight);
            }
        }
    }
}

enum { JOINTS = 4, FRAMES = 8 };

/* One second of static events at the case's tick rate. */
static void event_scenario(Digest *digest, const Case *at) {
    static Shared_World world;
    const int objects = 1 + (int)at->width % 7;

    memset(&world, 0, sizeof world);
    event_digest = digest;
    g_frameElapsedTime = frame_step(at);
    for (int i = 0; i < objects; i++) {
        world.queued[world.queuedCount++] = (void *)(intptr_t)(i + 1);
    }
    for (int tick = 0; tick < at->hz; tick++) {
        Scene_UpdateStaticEventInstances(&world);
        digest_float(digest, world.eventPhase);
    }
}

int main(void) {
    check_scenario("light", light_scenario, 4);
    check_scenario("event", event_scenario, 8);
    return 0;
}
