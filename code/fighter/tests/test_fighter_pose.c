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
/* Metres a second. The fixture has no ankle, so its steps play at their own pace there. */
constexpr float PACE = 3.0f;
constexpr float CLIMB = 4.608f; /* the full speed on a ladder */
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
    input.along = PACE;
    (void)after(pose, input, BLEND);
    CHECK(FighterPose_Step(pose, &input, 0.075f) == MOTECH_OK);
    CHECK(near(turn(FighterPose_Joints(pose)[FIXTURE_LEG_LEFT].rotation, 0), 0.12f));

    input.along = -PACE; /* backward has its own clip, and it plays forward */
    (void)after(pose, input, BLEND);
    CHECK(FighterPose_Step(pose, &input, 0.075f) == MOTECH_OK);
    CHECK(near(turn(FighterPose_Joints(pose)[FIXTURE_LEG_LEFT].rotation, 0), -0.18f));

    input = STANDING;
    input.side = PACE;
    CHECK(near(turn(after(pose, input, BLEND)[FIXTURE_LEG_LEFT].rotation, 2), -0.5f));
    input.side = -PACE;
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
    input.along = PACE;
    (void)after(pose, input, BLEND);
    CHECK(FighterPose_Step(pose, &input, 0.075f) == MOTECH_OK);
    const float run = turn(FighterPose_Joints(pose)[FIXTURE_LEG_LEFT].rotation, 0);
    input.along = -PACE;
    CHECK(FighterPose_Step(pose, &input, BLEND) == MOTECH_OK);
    const float back = turn(FighterPose_Joints(pose)[FIXTURE_LEG_LEFT].rotation, 0);
    input.along = PACE;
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
    /* One that climbs pulls itself up at the pace of the clip, slower at half the speed, and backward on the way down. */
    static const struct {
        float along, side, turn;
    } climbs[] = {{CLIMB, 0.0f, 0.12f}, {CLIMB / 2.0f, 0.0f, 0.06f}, {-CLIMB, 0.0f, 0.36f}, {0.0f, -CLIMB, 0.12f}};
    for (size_t i = 0; i < sizeof(climbs) / sizeof(*climbs); i++) {
        input.along = climbs[i].along;
        input.side = climbs[i].side;
        (void)after(pose, input, BLEND);
        CHECK(FighterPose_Step(pose, &input, 0.075f) == MOTECH_OK);
        CHECK(near(turn(FighterPose_Joints(pose)[FIXTURE_LEG_RIGHT].rotation, 0), climbs[i].turn));
    }

    input = STANDING;
    input.grounded = false;
    input.swimming = true;
    const MoTechPose *joints = after(pose, input, BLEND);
    CHECK(near(turn(joints[FIXTURE_LEG_LEFT].rotation, 2), 0.25f));
    CHECK(near(turn(joints[FIXTURE_LEG_RIGHT].rotation, 2), 0.0f));
    input.along = PACE;
    joints = after(pose, input, BLEND);
    CHECK(near(turn(joints[FIXTURE_LEG_LEFT].rotation, 2), 0.0f));
    CHECK(near(turn(joints[FIXTURE_LEG_RIGHT].rotation, 2), 0.7f));
    CHECK(FighterPose_Step(pose, &input, 0.075f) == MOTECH_OK);
    CHECK(near(turn(joints[FIXTURE_ARM].rotation, 1), 0.12f));
    input.along = -PACE; /* who swims back takes the stroke back */
    joints = after(pose, input, BLEND);
    CHECK(FighterPose_Step(pose, &input, 0.075f) == MOTECH_OK);
    CHECK(near(turn(joints[FIXTURE_ARM].rotation, 1), 0.36f));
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

/* Each class of attack plays its own move over the upper body once, and the legs keep theirs. */
static void strikes(FighterPose *pose) {
    static const struct {
        Pack_Attack attack;
        int axis;
        float turn;
    } moves[] = {{PACK_ATTACK_SWING, 1, 0.8f}, {PACK_ATTACK_STAB, 2, 0.6f}, {PACK_ATTACK_THROW, 0, -1.2f}};
    FighterInput input = STANDING;
    const MoTechPose *joints = FighterPose_Joints(pose);
    for (size_t i = 0; i < sizeof(moves) / sizeof(*moves); i++) {
        input = STANDING;
        input.shots = 1;
        input.attack = moves[i].attack;
        (void)after(pose, input, 0.01f);
        CHECK(near(turn(joints[FIXTURE_ARM].rotation, moves[i].axis), 0.0f)); /* it eases in */
        CHECK(FighterPose_Step(pose, &input, 0.1f) == MOTECH_OK);
        CHECK(near(turn(joints[FIXTURE_ARM].rotation, moves[i].axis), moves[i].turn));
        CHECK(near(turn(joints[FIXTURE_LEG_RIGHT].rotation, 0), 0.0f));
        /* a blade that swings leans up in the fist. What is thrust or thrown lies in the hand as a gun does */
        CHECK(near(FighterPose_Fist(pose), moves[i].attack == PACK_ATTACK_SWING ? 1.0f : 0.0f));
        CHECK(FighterPose_Step(pose, &input, 0.2f) == MOTECH_OK); /* the clip lasts 3 of 8 of a second */
        CHECK(near(turn(joints[FIXTURE_ARM].rotation, moves[i].axis), moves[i].turn));
        CHECK(FighterPose_Step(pose, &input, 0.2f) == MOTECH_OK);
        CHECK(near(turn(joints[FIXTURE_ARM].rotation, moves[i].axis), 0.0f));
        CHECK(near(FighterPose_Fist(pose), 0.0f));
    }

    /* what is held does not say the move: the class of each counted attack does, so one weapon of two modes changes between them */
    input = STANDING;
    input.shots = 1;
    input.attack = PACK_ATTACK_SWING;
    (void)after(pose, input, 0.01f);
    CHECK(FighterPose_Step(pose, &input, 0.1f) == MOTECH_OK);
    input.shots = 2;
    input.attack = PACK_ATTACK_STAB;
    CHECK(FighterPose_Step(pose, &input, 0.01f) == MOTECH_OK);
    CHECK(FighterPose_Step(pose, &input, 0.1f) == MOTECH_OK);
    CHECK(near(turn(joints[FIXTURE_ARM].rotation, 2), 0.6f));
    CHECK(near(turn(joints[FIXTURE_ARM].rotation, 1), 0.0f));
    CHECK(near(FighterPose_Fist(pose), 0.0f));
    input.shots = 3;
    input.attack = PACK_ATTACK_THROW;
    CHECK(FighterPose_Step(pose, &input, 0.01f) == MOTECH_OK);
    CHECK(FighterPose_Step(pose, &input, 0.1f) == MOTECH_OK);
    CHECK(near(turn(joints[FIXTURE_ARM].rotation, 0), -1.2f));

    /* a move that is longer than the time to the next attack is over by then */
    input = STANDING;
    input.shots = 1;
    input.attack = PACK_ATTACK_SWING;
    input.attack_seconds = 0.1f;
    (void)after(pose, input, 0.01f);
    CHECK(FighterPose_Step(pose, &input, 0.05f) == MOTECH_OK);
    CHECK(near(turn(joints[FIXTURE_ARM].rotation, 1), 0.8f));
    CHECK(FighterPose_Step(pose, &input, 0.06f) == MOTECH_OK);
    CHECK(near(turn(joints[FIXTURE_ARM].rotation, 1), 0.0f));
    input.shots = 2; /* and the next one starts at once */
    CHECK(FighterPose_Step(pose, &input, 0.01f) == MOTECH_OK);
    CHECK(FighterPose_Step(pose, &input, 0.05f) == MOTECH_OK);
    CHECK(near(turn(joints[FIXTURE_ARM].rotation, 1), 0.8f));

    /* pain lies over a swing */
    input.attack_seconds = 0.0f;
    input.hurts = 1;
    (void)after(pose, input, 0.01f);
    CHECK(FighterPose_Step(pose, &input, 0.15f) == MOTECH_OK);
    CHECK(near(turn(joints[FIXTURE_ARM].rotation, 1), 0.0f));
    CHECK(near(turn(joints[FIXTURE_CHEST].rotation, 0), 0.4f));

    input.attack = PACK_ATTACK_COUNT;
    CHECK(FighterPose_Step(pose, &input, 0.01f) == MOTECH_ERR_INVALID);
    input.attack = PACK_ATTACK_SWING;
    input.attack_seconds = -1.0f;
    CHECK(FighterPose_Step(pose, &input, 0.01f) == MOTECH_ERR_INVALID);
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

/* A walker of two feet over the fixture. A foot stands for ten of sixteen frames and goes back
 * evenly, then it comes forward through the air. The other foot is half a cycle behind. */
enum { WALK_FRAMES = 16, WALK_STANDS = 10 };
constexpr float WALK_RATE = 30.0f;

typedef struct Walker {
    FighterFixture fixture;
    float keys[4][WALK_FRAMES * FIXTURE_JOINTS][7];
} Walker;

/* A clip whose standing feet go against the way at the pace, in metres a second. */
static void walk(Walker *w, int slot, Pack_ClipId id, MoTechVec3 way, float pace) {
    const MoTechVec3 hips = w->fixture.bind[FIXTURE_HIPS].position;
    const float half = pace / WALK_RATE * (float)WALK_STANDS / 2.0f;
    for (int k = 0; k < WALK_FRAMES; k++) {
        float(*frame)[7] = &w->keys[slot][(size_t)k * FIXTURE_JOINTS];
        memcpy(frame, w->fixture.keys[PACK_CLIP_IDLE_BREATH], FIXTURE_JOINTS * sizeof(*frame));
        for (int side = 0; side < 2; side++) {
            const int at = (k + side * WALK_FRAMES / 2) % WALK_FRAMES;
            const float air = (float)(at - WALK_STANDS) / (float)(WALK_FRAMES - WALK_STANDS);
            const float gone = at <= WALK_STANDS ? half - (float)at * pace / WALK_RATE
                                                 : half * (2.0f * air - 1.0f);
            const float lift = at <= WALK_STANDS ? 0.0f : 0.2f;
            float *row = frame[side == 0 ? FIXTURE_LEG_LEFT : FIXTURE_LEG_RIGHT];
            row[0] = way.x * gone;
            row[1] = lift - hips.y;
            row[2] = way.z * gone;
        }
    }
    w->fixture.fighter.clips[id] = (Pack_Clip){WALK_FRAMES, WALK_RATE, true, w->keys[slot]};
}

/* The most that a standing foot slides, as a share of the speed of the body, over two seconds. */
static float slide(FighterPose *pose, float along, float side) {
    constexpr float STEP = 1.0f / 120.0f;
    const FighterInput input = {.along = along, .side = side, .grounded = true};
    float most = 0.0f;
    int stood = 0;
    FighterPose_Reset(pose);
    for (int i = 0; i < 240; i++) {
        CHECK(FighterPose_Step(pose, &input, STEP) == MOTECH_OK);
        if ((float)i * STEP < 2.0f * BLEND) {
            continue;
        }
        for (int leg = FIXTURE_LEG_LEFT; leg <= FIXTURE_LEG_RIGHT; leg++) {
            const MoTechVec3 was = FighterPose_Before(pose)[leg].position;
            const MoTechVec3 is = FighterPose_Joints(pose)[leg].position;
            if (was.y < 0.0001f && is.y < 0.0001f) {
                const float x = (is.x - was.x) / STEP + side, z = (is.z - was.z) / STEP + along;
                most = fmaxf(most, hypotf(x, z) / hypotf(along, side));
                stood++;
            }
        }
    }
    CHECK(stood > 100);
    return most;
}

/* The strides a second that a fighter takes at a speed: how often its left foot leaves the floor in four seconds. */
static float cadence(FighterPose *pose, float along, float side) {
    constexpr float STEP = 1.0f / 120.0f;
    enum { SETTLES = 60, STEPS = 480 };
    const FighterInput input = {.along = along, .side = side, .grounded = true};
    int lifted = 0;
    FighterPose_Reset(pose);
    for (int i = 0; i < SETTLES + STEPS; i++) {
        CHECK(FighterPose_Step(pose, &input, STEP) == MOTECH_OK);
        const float was = FighterPose_Before(pose)[FIXTURE_LEG_LEFT].position.y;
        const float is = FighterPose_Joints(pose)[FIXTURE_LEG_LEFT].position.y;
        lifted += i >= SETTLES && was < 0.0001f && is >= 0.0001f;
    }
    return (float)lifted / ((float)STEPS * STEP);
}

/* The game moves a fighter faster than the steps of its clips reach, most of all to the side. The legs play at the rate their clips
 * were made and no faster, whatever the speed. */
static void legs_never_race(FighterPose *pose) {
    static const float ways[][2] = {{-4.6f, 0.0f}, {0.0f, 5.4f}, {0.0f, -5.4f}, {3.3f, 3.3f}, {3.3f, -3.3f}, {-3.3f, 3.3f}, {12.0f, 0.0f}};
    constexpr float MADE = WALK_RATE / (float)WALK_FRAMES;
    for (size_t i = 0; i < sizeof(ways) / sizeof(*ways); i++) {
        const float strides = cadence(pose, ways[i][0], ways[i][1]);
        (void)printf("at %.1f ahead and %.1f to the side: %.2f strides a second, made at %.2f\n", (double)ways[i][0], (double)ways[i][1],
                     (double)strides, (double)MADE);
        CHECK(fabsf(strides - MADE) <= 0.26f); /* one stride of the four seconds */
    }
}

/* The stride goes as fast as the ground while its clips reach that far, so a foot that stands stays where it is. */
static void feet_hold_the_ground(const MoTechAnimationApi *api) {
    static Walker w;
    FighterFixture_Make(&w.fixture);
    w.fixture.bones[3].anatomy = MOTECH_ANATOMY_ANKLE;
    w.fixture.bones[4].anatomy = MOTECH_ANATOMY_ANKLE;
    float(*idle)[7] = w.fixture.keys[PACK_CLIP_IDLE_BREATH];
    for (int k = 0; k < FIXTURE_FRAMES; k++) {
        for (int leg = FIXTURE_LEG_LEFT; leg <= FIXTURE_LEG_RIGHT; leg++) {
            idle[k * FIXTURE_JOINTS + leg][1] = -w.fixture.bind[FIXTURE_HIPS].position.y;
        }
    }
    walk(&w, 0, PACK_CLIP_RUN, motech_vec3(0.0f, 0.0f, 1.0f), 6.6f);
    walk(&w, 1, PACK_CLIP_RUN_BACK, motech_vec3(0.0f, 0.0f, -1.0f), 3.3f);
    walk(&w, 2, PACK_CLIP_STRAFE_LEFT, motech_vec3(-1.0f, 0.0f, 0.0f), 3.4f);
    walk(&w, 3, PACK_CLIP_STRAFE_RIGHT, motech_vec3(1.0f, 0.0f, 0.0f), 3.4f);
    char why[128] = "";
    FighterRig *rig = nullptr;
    CHECK(whole_rig(api, &w.fixture.fighter, &rig, why, sizeof(why)) == MOTECH_OK);
    FighterPose *pose = nullptr;
    CHECK(FighterPose_Create(rig, &pose) == MOTECH_OK);
    static const float ways[][2] = {{4.6f, 0.0f},  {2.3f, 0.0f}, {0.5f, 0.0f},  {-3.2f, 0.0f},
                                    {0.0f, 3.3f},  {0.0f, -3.3f}, {2.0f, 2.0f}, {-1.6f, 1.6f},
                                    {2.0f, -2.0f}, {6.5f, 0.0f}};
    for (size_t i = 0; i < sizeof(ways) / sizeof(*ways); i++) {
        CHECK(slide(pose, ways[i][0], ways[i][1]) < 0.02f);
    }
    legs_never_race(pose);
    FighterPose_Destroy(pose);
    FighterRig_Destroy(rig);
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
    strikes(pose);
    aim_and_portrait(rig, pose);
    dies(pose);
    death_and_refusals(api, &fixture, rig, pose);
    feet_hold_the_ground(api);
    FighterPose_Destroy(pose);
    FighterRig_Destroy(rig);
    motech_ozz_destroy(ozz);
    return 0;
}
