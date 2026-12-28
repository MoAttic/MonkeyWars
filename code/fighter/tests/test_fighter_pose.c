/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_fighter_pose.c
 * @brief The pose over the real ozz table: rest, the motion layers, shoot and pain on the upper
 * body, the aim, the portrait, the death clip, skinning and the refusals. The character is made in
 * code.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fighter/fighter_pose.h"
#include "fighter_fixture.h"
#include "motech/status.h"
#include "motech_ozz.h"

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            (void)fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition);                        \
            exit(1);                                                                               \
        }                                                                                          \
    } while (0)

constexpr float BLEND = 0.15f;
static const FighterInput STANDING = {.grounded = true};

static bool near(float a, float b) {
    return fabsf(a - b) < 0.02f;
}

/* The turn of a rotation around x, y or z, for a rotation around that axis alone. */
static float turn(MoTechQuat q, int axis) {
    const float part = axis == 0 ? q.x : axis == 1 ? q.y : q.z;
    return 2.0f * atan2f(q.w < 0.0f ? -part : part, fabsf(q.w));
}

/* How far up the facing of a tag points. */
static float rise(const FighterRig *rig, const FighterPose *pose, Pack_TagId tag) {
    MoTechPose at;
    FighterRig_Tag(rig, FighterPose_Joints(pose), tag, &at);
    return motech_quat_rotate(at.rotation, motech_vec3(0.0f, 0.0f, 1.0f)).y;
}

/* One step from a fresh reset at rest, then one step of the given input and length. */
static const MoTechPose *after(FighterPose *pose, FighterInput input, float seconds) {
    FighterPose_Reset(pose);
    CHECK(FighterPose_Step(pose, &STANDING, 0.0f) == MOTECH_OK);
    CHECK(FighterPose_Step(pose, &input, seconds) == MOTECH_OK);
    return FighterPose_Joints(pose);
}

static void rest(const FighterFixture *f, const FighterRig *rig, FighterPose *pose) {
    const MoTechPose *joints = after(pose, STANDING, 0.1f);
    for (int j = 0; j < FIXTURE_JOINTS; j++) {
        CHECK(motech_vec3_length(motech_vec3_sub(joints[j].position, f->bind[j].position)) < 0.01f);
        CHECK(fabsf(motech_quat_dot(joints[j].rotation, f->bind[j].rotation)) > 0.999f);
    }
    float skin[FIXTURE_JOINTS][16];
    FighterRig_Skin(rig, joints, skin);
    for (int j = 0; j < FIXTURE_JOINTS; j++) {
        for (int i = 0; i < 16; i++) {
            CHECK(near(skin[j][i], i % 5 == 0 ? 1.0f : 0.0f));
        }
    }
    MoTechPose muzzle;
    FighterRig_Tag(rig, joints, PACK_TAG_MUZZLE, &muzzle);
    CHECK(near(muzzle.position.x, -0.2f) && near(muzzle.position.y, 1.4f) &&
          near(muzzle.position.z, 0.6f));
}

static void motion(FighterPose *pose) {
    FighterInput input = STANDING;
    input.along = 1.0f;
    (void)after(pose, input, BLEND);
    CHECK(FighterPose_Step(pose, &input, 0.075f) == MOTECH_OK);
    CHECK(near(turn(FighterPose_Joints(pose)[FIXTURE_LEG_LEFT].rotation, 0), 0.12f));

    input.along = -1.0f; /* backward has its own clip, and it plays forward */
    (void)after(pose, input, BLEND);
    CHECK(FighterPose_Step(pose, &input, 0.075f) == MOTECH_OK);
    CHECK(near(turn(FighterPose_Joints(pose)[FIXTURE_LEG_LEFT].rotation, 0), -0.18f));

    input = STANDING;
    input.side = 1.0f;
    CHECK(near(turn(after(pose, input, BLEND)[FIXTURE_LEG_LEFT].rotation, 2), -0.5f));
    input.side = -1.0f;
    CHECK(near(turn(after(pose, input, BLEND)[FIXTURE_LEG_LEFT].rotation, 2), 0.5f));

    input = STANDING;
    input.grounded = false;
    CHECK(near(turn(after(pose, input, BLEND)[FIXTURE_LEG_LEFT].rotation, 0), -1.0f));

    input = STANDING;
    input.climbing = true;
    CHECK(near(after(pose, input, BLEND / 2.0f)[FIXTURE_HIPS].position.y, 0.8f));
    CHECK(near(FighterPose_Before(pose)[FIXTURE_HIPS].position.y, 1.0f));
}

/* A turn of the way falls into the stride that runs, and a fighter that sets off again starts a new
 * one. */
static void stride(FighterPose *pose) {
    FighterInput input = STANDING;
    input.along = 1.0f;
    (void)after(pose, input, BLEND);
    CHECK(FighterPose_Step(pose, &input, 0.075f) == MOTECH_OK);
    const float run = turn(FighterPose_Joints(pose)[FIXTURE_LEG_LEFT].rotation, 0);
    input.along = -1.0f;
    CHECK(FighterPose_Step(pose, &input, BLEND) == MOTECH_OK);
    const float back = turn(FighterPose_Joints(pose)[FIXTURE_LEG_LEFT].rotation, 0);
    input.along = 1.0f;
    CHECK(FighterPose_Step(pose, &input, 0.0f) == MOTECH_OK);
    CHECK(near(turn(FighterPose_Joints(pose)[FIXTURE_LEG_LEFT].rotation, 0), back));
    CHECK(run > 0.0f && back < -0.2f); /* past the 0.0 of the first frame of the clip */
}

static void ladder_and_water(FighterPose *pose) {
    FighterInput input = STANDING;
    input.grounded = false;
    input.climbing = true; /* a fighter that holds still on a ladder holds the first frame */
    (void)after(pose, input, BLEND);
    CHECK(FighterPose_Step(pose, &input, 0.075f) == MOTECH_OK);
    CHECK(near(turn(FighterPose_Joints(pose)[FIXTURE_LEG_RIGHT].rotation, 0), 0.0f));
    input.along = 1.0f;
    (void)after(pose, input, BLEND);
    CHECK(FighterPose_Step(pose, &input, 0.075f) == MOTECH_OK);
    CHECK(near(turn(FighterPose_Joints(pose)[FIXTURE_LEG_RIGHT].rotation, 0), 0.12f));

    input = STANDING;
    input.grounded = false;
    input.swimming = true;
    const MoTechPose *joints = after(pose, input, BLEND);
    CHECK(near(turn(joints[FIXTURE_LEG_LEFT].rotation, 2), 0.25f));
    CHECK(near(turn(joints[FIXTURE_LEG_RIGHT].rotation, 2), 0.0f));
    input.along = 1.0f;
    joints = after(pose, input, BLEND);
    CHECK(near(turn(joints[FIXTURE_LEG_LEFT].rotation, 2), 0.0f));
    CHECK(near(turn(joints[FIXTURE_LEG_RIGHT].rotation, 2), 0.7f));
}

static void upper_body(FighterPose *pose) {
    FighterInput input = STANDING;
    input.hurts = 1;
    const MoTechPose *joints = after(pose, input, 0.01f);
    CHECK(near(turn(joints[FIXTURE_CHEST].rotation, 0), 0.0f)); /* pain eases in */
    CHECK(FighterPose_Step(pose, &input, 0.05f) == MOTECH_OK);
    const float half = turn(joints[FIXTURE_CHEST].rotation, 0);
    CHECK(half > 0.04f);
    CHECK(near(turn(joints[FIXTURE_LEG_RIGHT].rotation, 0), 0.0f));
    input.hurts = 2; /* the next hit does not start it again */
    CHECK(FighterPose_Step(pose, &input, 0.05f) == MOTECH_OK);
    CHECK(turn(joints[FIXTURE_CHEST].rotation, 0) > half);
    CHECK(FighterPose_Step(pose, &input, 1.0f) == MOTECH_OK);
    CHECK(near(turn(joints[FIXTURE_CHEST].rotation, 0), 0.0f));

    input = STANDING;
    input.shots = 1;
    joints = after(pose, input, 0.01f);
    CHECK(near(turn(joints[FIXTURE_ARM].rotation, 0), -0.3f));
    CHECK(near(turn(joints[FIXTURE_LEG_RIGHT].rotation, 0), 0.0f));

    /* the first step after a reset takes the counters as they are */
    FighterPose_Reset(pose);
    CHECK(FighterPose_Step(pose, &input, 0.01f) == MOTECH_OK);
    CHECK(near(turn(FighterPose_Joints(pose)[FIXTURE_ARM].rotation, 0), 0.0f));
}

static void aim_and_portrait(const FighterRig *rig, FighterPose *pose) {
    FighterInput input = STANDING;
    input.pitch = 0.5f;
    (void)after(pose, input, 0.01f);
    /* the weapon points where the fighter looks */
    CHECK(near(rise(rig, pose, PACK_TAG_MUZZLE), sinf(0.5f)));
    CHECK(near(rise(rig, pose, PACK_TAG_HEAD), sinf(0.5f)));

    MoTechPose most[FIXTURE_JOINTS];
    input.pitch = 1.04719755f;
    memcpy(most, after(pose, input, 0.01f), sizeof(most));
    input.pitch = 1.5f;
    const MoTechPose *past = after(pose, input, 0.01f);
    for (int j = 0; j < FIXTURE_JOINTS; j++) {
        CHECK(motech_vec3_length(motech_vec3_sub(most[j].position, past[j].position)) == 0.0f);
        CHECK(motech_quat_dot(most[j].rotation, past[j].rotation) > 0.999999f);
    }

    input.portrait = true;
    input.grounded = false;
    const MoTechPose *joints = after(pose, input, 0.01f);
    CHECK(near(turn(joints[FIXTURE_HEAD].rotation, 1), 0.5f));
    CHECK(near(turn(joints[FIXTURE_CHEST].rotation, 0), 0.0f));
    CHECK(near(turn(joints[FIXTURE_LEG_LEFT].rotation, 0), 0.0f));
}

/* A dead fighter without a ragdoll plays its death once, holds the end and stands up again alive. */
static void dies(FighterPose *pose) {
    FighterInput input = STANDING;
    input.dead = true;
    CHECK(near(turn(after(pose, input, 0.0f)[FIXTURE_HIPS].rotation, 2), 0.0f));
    /* death comes in on a cubic: in a fifth of its blend a tenth of it shows, and not a fifth */
    CHECK(FighterPose_Step(pose, &input, 0.03f) == MOTECH_OK);
    const float shown = turn(FighterPose_Joints(pose)[FIXTURE_HIPS].rotation, 2);
    CHECK(shown > 0.0f && near(shown / (0.03f * 2.4f), 0.104f));
    CHECK(FighterPose_Step(pose, &input, 0.17f) == MOTECH_OK);
    CHECK(near(turn(FighterPose_Joints(pose)[FIXTURE_HIPS].rotation, 2), 0.48f));
    CHECK(FighterPose_Step(pose, &input, 5.0f) == MOTECH_OK);
    CHECK(near(turn(FighterPose_Joints(pose)[FIXTURE_HIPS].rotation, 2), 0.9f));
    CHECK(FighterPose_Step(pose, &STANDING, 0.1f) == MOTECH_OK);
    CHECK(near(turn(FighterPose_Joints(pose)[FIXTURE_HIPS].rotation, 2), 0.0f));
}

/* Builds a rig as the game does, clip after clip. One that is refused leaves none. */
static int whole_rig(const MoTechAnimationApi *api, const Pack_Fighter *source, FighterRig **out, char *why, size_t capacity) {
    int status = FighterRig_Begin(api, source, out, why, capacity);
    for (int id = 0; status == MOTECH_OK && id < PACK_CLIP_COUNT; id++) {
        status = FighterRig_AddClip(*out, (Pack_ClipId)id, why, capacity);
    }
    if (status == MOTECH_OK) {
        CHECK(FighterRig_AddClip(*out, PACK_CLIP_RUN, why, capacity) == MOTECH_ERR_INVALID);
        CHECK(FighterRig_AddClip(*out, PACK_CLIP_COUNT, why, capacity) == MOTECH_ERR_INVALID);
        return MOTECH_OK;
    }
    FighterRig_Destroy(*out);
    *out = nullptr;
    return status;
}

static void death_and_refusals(const MoTechAnimationApi *api, FighterFixture *f,
                               const FighterRig *rig, FighterPose *pose) {
    MoTechPose places[FIXTURE_JOINTS];
    CHECK(FighterRig_Death(rig, 0.0f, places, FIXTURE_JOINTS) == MOTECH_OK);
    CHECK(near(turn(places[FIXTURE_HIPS].rotation, 2), 0.0f) && near(places[FIXTURE_CHEST].position.y, 1.3f));
    CHECK(FighterRig_Death(rig, 10.0f, places, FIXTURE_JOINTS) == MOTECH_OK);
    CHECK(near(turn(places[FIXTURE_HIPS].rotation, 2), 0.9f));
    /* what hangs on the hips goes with them: the chest was 0.3 over them */
    CHECK(near(turn(places[FIXTURE_CHEST].rotation, 2), 0.9f));
    CHECK(near(places[FIXTURE_CHEST].position.x, places[FIXTURE_HIPS].position.x - 0.3f * sinf(0.9f)));
    CHECK(FighterRig_Death(rig, 0.0f, places, FIXTURE_JOINTS - 1) == MOTECH_ERR_INVALID);
    CHECK(FighterPose_Step(pose, &STANDING, -1.0f) == MOTECH_ERR_INVALID);

    char why[128] = "";
    FighterRig *refused = nullptr;
    MoTechAnimationApi blind = *api;
    blind.capabilities = MOTECH_ANIMATION_CAP_EQUAL_BITS;
    CHECK(FighterRig_Begin(&blind, &f->fighter, &refused, why, sizeof(why)) ==
          MOTECH_ERR_CONTRACT);
    CHECK(refused == nullptr && strstr(why, "no aim") != nullptr);
    f->fighter.clips[PACK_CLIP_PAIN].frames = 0;
    CHECK(whole_rig(api, &f->fighter, &refused, why, sizeof(why)) == MOTECH_ERR_INVALID);
    CHECK(refused == nullptr && strstr(why, "pain") != nullptr);
}

int main(void) {
    MoTechOzz *ozz = nullptr;
    CHECK(motech_ozz_create(&ozz) == MOTECH_OK);
    const MoTechAnimationApi *api = motech_ozz_api(ozz);
    static FighterFixture fixture;
    FighterFixture_Make(&fixture);
    char why[128] = "";
    FighterRig *rig = nullptr;
    CHECK(whole_rig(api, &fixture.fighter, &rig, why, sizeof(why)) == MOTECH_OK);
    FighterPose *pose = nullptr;
    CHECK(FighterPose_Create(rig, &pose) == MOTECH_OK);
    /* the renderer takes the model once the rig is made, and the rig keeps what it skins with */
    const Pack_Model model = fixture.fighter.model;
    fixture.fighter.model = (Pack_Model){0};
    rest(&fixture, rig, pose);
    fixture.fighter.model = model;
    motion(pose);
    stride(pose);
    ladder_and_water(pose);
    upper_body(pose);
    aim_and_portrait(rig, pose);
    dies(pose);
    death_and_refusals(api, &fixture, rig, pose);
    FighterPose_Destroy(pose);
    FighterRig_Destroy(rig);
    motech_ozz_destroy(ozz);
    return 0;
}
