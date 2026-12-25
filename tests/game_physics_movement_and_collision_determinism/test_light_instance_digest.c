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
extern void Gobjinst_InterpolatePoseTranslation(void *out, f32 t, void *a, void *b);
extern void Gobjinst_InterpolatePoseRotation(void *out, f32 t, void *a, void *b);
extern void Gobjinst_SampleBoneTranslation(void *poseTrack, s32 bone, void *out);
extern void Gobjinst_SampleBoneRotation(void *poseTrack, s32 bone, CQuatern *out);
extern void Gobjinst_SampleInterpolatedBoneRotation(struct BoneRotationTrackView *track, s32 bone,
                                                    CQuatern *out);
extern void Gobjinst_PackAffineMatrixWords(f32 *src, PackedMatrixWords *dst);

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

/* A clip with one animated joint per channel kind and joints that keep their initial pose. */
static void pose_scenario(Digest *digest, const Case *at) {
    static float translations[FRAMES * 4];
    static float rotations[FRAMES * 4];
    static Pack_AnimBonePair bones[JOINTS] = {{0, 0}, {-1, 0}, {0, -1}, {-1, -1}};
    static Pack_AnimInitialOrientation initial[JOINTS];
    static Pack_AnimChannel translation = {translations};
    static Pack_AnimChannel rotation = {rotations};
    const Pack_AnimClip clip = {.jointCount = JOINTS,
                                .frameCount = FRAMES,
                                .translationCount = 1,
                                .rotationCount = 1,
                                .bones = bones,
                                .initial = initial,
                                .translation = &translation,
                                .rotation = &rotation};
    AnimInfo info;
    struct BoneRotationTrackView track;
    float position = 0.0f;

    for (int i = 0; i < FRAMES; i++) {
        const float turn = 0.1f * (float)i;

        const size_t record = (size_t)i * 4u;

        translations[record] = at->width * (float)i / 7.0f;
        translations[record + 1] = (float)(i * i);
        translations[record + 2] = at->depth * (float)(7 - i) / 7.0f;
        rotations[record] = sinf(turn);
        rotations[record + 1] = 0.0f;
        rotations[record + 2] = 0.0f;
        rotations[record + 3] = cosf(turn);
    }
    for (int i = 0; i < JOINTS; i++) {
        initial[i] =
            (Pack_AnimInitialOrientation){{at->width, (float)i, at->depth}, {0, 16384, 0, 28377}};
    }
    memset(&info, 0, sizeof info);
    memset(&track, 0, sizeof track);
    info.boneIndexPairs = (void *)&clip;
    track.boneIndexPairs = (void *)&clip;
    for (int tick = 0; tick < 64; tick++) {
        const int first = (int)position % FRAMES;

        position += frame_step(at) * 0.25f;
        info.rotationFirst = info.translationFirst = first;
        info.rotationNext = info.translationNext = (first + 1) % FRAMES;
        info.frameBlend = position - floorf(position);
        track.rotationFirst = first;
        track.rotationNext = (first + 1) % FRAMES;
        /* This view holds the blend as an integer, so only the two ends reach it. */
        track.frameBlend = tick % 2;
        /* One joint past the clip samples as the identity. */
        for (int bone = 0; bone <= JOINTS; bone++) {
            CVector3 moved;
            CVector3 blended;
            CQuatern turned;
            CQuatern arc;
            CQuatern mixed;
            CQuatern rest = {0.0f, 0.0f, 0.0f, 1.0f};
            CVector3 origin = {0.0f, 0.0f, 0.0f};
            f32 matrix[16] = {0};
            PackedMatrixWords words;

            Gobjinst_SampleBoneTranslation(&info, bone, &moved);
            Gobjinst_SampleBoneRotation(&info, bone, &turned);
            Gobjinst_SampleInterpolatedBoneRotation(&track, bone, &arc);
            Gobjinst_InterpolatePoseTranslation(&blended, info.frameBlend, &origin, &moved);
            Gobjinst_InterpolatePoseRotation(&mixed, info.frameBlend, &rest, &turned);
            digest_floats(digest, &moved, 3);
            digest_floats(digest, &turned, 4);
            digest_floats(digest, &arc, 4);
            digest_floats(digest, &blended, 3);
            digest_floats(digest, &mixed, 4);
            memcpy(matrix, &mixed, sizeof mixed);
            memcpy(&matrix[12], &blended, sizeof blended);
            Gobjinst_PackAffineMatrixWords(matrix, &words);
            digest_bytes(digest, &words, sizeof words);
        }
    }
}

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
    check_scenario("pose", pose_scenario, 16);
    check_scenario("event", event_scenario, 8);
    return 0;
}
