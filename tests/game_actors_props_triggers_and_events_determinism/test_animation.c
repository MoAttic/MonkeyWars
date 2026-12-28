/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Actor states and their animation. The real state request, state animation update and root motion
 * run over a clip whose root moves (t, 2t, 0) at frame t. The pack, the sampler and the model
 * switch are stood in here. */
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "SYSTEM/POLYTRAK2_DECODESCALARSAMPLES_DATA.H"
#include "WEAPONS/ACTOR_REQUESTACTORSTATE.H"
#include "harness.h"

#include <math.h>

extern f32 Actor_UpdateActorStateAnimation(LevelActor *actor, struct Dest *behavior, f32 frameStep);
extern void Gastate_AdvanceRootMotion(struct Anim *animation, CVector3 *translation, f32 *angle,
                                      LevelActor *actor, f32 frameStep);

enum {
    FRAMES = 10,
    LAST = FRAMES - 1,
    LOOP_START = 3,
    VARIANT = 100,
    FORCE_END = 0x08000000,
    STATES = 3
};

static struct {
    char header[8];
    s16 keys[FRAMES];
} s_keys;
static RootClip s_clip;
static void *s_clipSection[1];
static void *s_resource[4];
static int s_intervals;
static Digest s_events;

void *Polytrak2_GetResidentResource(void *object) {
    (void)object;
    return (void *)s_resource;
}

void Polytrak2_SampleVectorTrack(void *animation, s32 track, f32 time, CVector3 *out) {
    (void)animation, (void)track;
    Test_Check(time >= 0.0f && time <= (float)LAST, "the sampler is asked inside the clip");
    *out = (CVector3){time, 2.0f * time, 0.0f};
}

void Gobjinst_DispatchAnimationIntervalEvents(char *actor, void *animation, f32 from, f32 to) {
    (void)actor, (void)animation;
    s_intervals++;
    Digest_Float(&s_events, from);
    Digest_Float(&s_events, to);
}

s32 Gastate_GetAnimationEventCount(void *animation) {
    (void)animation;
    return 0;
}

s32 Gobjinst_ChooseAnimationVariant(void *actor, s32 kind, s32 previous) {
    (void)actor, (void)previous;
    return kind + VARIANT;
}

s32 Gobjinst_RequestAnimationIndex(void *levelActor, s32 animationIndex, s32 allowDuringBlend) {
    struct Anim *track = &((LevelActor *)levelActor)->currentTrack;
    (void)allowDuringBlend;
    if (animationIndex != -1 && track->next != animationIndex) {
        track->current = track->next = (s16)animationIndex;
        track->time = 0.0f;
        track->frames = FRAMES;
        track->blending = 0;
        track->active = 1;
    }
    return 1;
}

/* Idle, a fast state that stops the actor and ignores its time scale, and a state that keeps the
 * pace of the last. */
static union {
    struct ActorStateTable table;
    StateEntry rows[STATES + 2];
} s_states;

static void build_clip(void) {
    memset(&s_states, 0, sizeof s_states);
    s_states.rows[1] =
        (StateEntry){.id = 0, .callback = (void *)(uintptr_t)5, .scale = 1.0f, .threshold = 2};
    s_states.rows[2] = (StateEntry){
        .id = 1, .callback = (void *)(uintptr_t)6, .scale = 2.0f, .threshold = 2, .flags = 0x14};
    s_states.rows[3] =
        (StateEntry){.id = 2, .callback = (void *)(uintptr_t)7, .scale = -1.0f, .threshold = 2};
    s_states.rows[4] = (StateEntry){.id = -1};
    memset(&s_keys, 0, sizeof s_keys);
    for (int i = 0; i < FRAMES; i++) {
        s_keys.keys[i] = (s16)(100 * i);
    }
    s_clip = (RootClip){.count = FRAMES, .loopStart = LOOP_START, .rate = 15.0f};
    s_clipSection[0] = &s_clip;
    s_resource[0] = &s_keys;
    s_resource[3] = (void *)s_clipSection;
    s_intervals = 0;
    Digest_Start(&s_events);
}

static LevelActor *spawn(unsigned char poison) {
    LevelActor *actor = Harness_Poisoned(sizeof *actor, poison);
    actor->flags = 0;
    actor->renderFlags = 0;
    actor->position1 = (CVector3){1.0f, 1.0f, 1.0f};
    actor->currentTrack = (struct Anim){.current = -1, .next = -1};
    actor->previousTrack = (struct Anim){0};
    actor->behavior.table = &s_states;
    actor->behavior.entry = NULL;
    actor->behavior.enter = NULL;
    actor->behavior.state = -1;
    actor->behavior.old_state = -1;
    actor->behavior.state_result = -1;
    actor->behavior.result = 0;
    actor->behavior.flags = 0;
    actor->behavior.busy = 0;
    actor->behavior.sound = 0;
    actor->behavior.entry_flags = 0;
    actor->behavior.entry_scale = 1.0f;
    actor->behavior.scale = 0.5f;
    Test_Check(Actor_RequestActorState(actor, &actor->behavior, 0) == 1, "an actor starts idle");
    return actor;
}

static void hash_actor(Digest *digest, const LevelActor *actor) {
    Digest_Int(digest, (uint8_t)actor->behavior.state);
    Digest_Int(digest, (uint8_t)actor->behavior.old_state);
    Digest_Int(digest, (uint8_t)actor->behavior.requestedState);
    Digest_Int(digest, actor->behavior.state_result);
    Digest_Int(digest, actor->behavior.result);
    Digest_Int(digest, actor->behavior.busy);
    Digest_Int(digest, actor->behavior.flags);
    Digest_Float(digest, actor->behavior.entry_scale);
    Digest_Int(digest, actor->currentTrack.current);
    Digest_Int(digest, actor->currentTrack.active);
    Digest_Float(digest, actor->currentTrack.time);
    Digest_Float(digest, actor->position1.x);
}

/* Each frame updates the state animation and moves the root, and a finished state asks for the
 * next. */
static uint64_t run_states(int rate, unsigned char poison) {
    Harness_FreshWorld(poison);
    build_clip();
    LevelActor *actor = spawn(poison);
    Digest digest;
    Digest_Start(&digest);
    int entered[STATES] = {0};
    const float step = Harness_FrameStep(g_tickRates[rate]);
    for (int frame = 0; frame < 4 * g_tickRates[rate]; frame++) {
        g_frameElapsedTime = step;
        const f32 paced = Actor_UpdateActorStateAnimation(actor, &actor->behavior, g_frameElapsedTime);
        const int state = (uint8_t)actor->behavior.state;
        /* The last state keeps the fast state's scale and takes the actor's own again. */
        static const float paces[STATES] = {0.5f, 2.0f, 1.0f};
        const float pace = paces[state];
        Test_Check(paced == step * pace, "a state scales the step of its actor");
        Test_Check(g_frameElapsedTime == step, "and leaves the step of the world alone");
        CVector3 translation;
        f32 angle;
        Gastate_AdvanceRootMotion(&actor->currentTrack, &translation, &angle, actor, paced);
        Test_Check(actor->currentTrack.time >= 0.0f && actor->currentTrack.time <= (float)LAST,
                   "the frame stays in the clip");
        Test_Check(isfinite(translation.x) && isfinite(angle), "the root motion is finite");
        hash_actor(&digest, actor);
        Digest_Float(&digest, translation.x);
        Digest_Float(&digest, translation.y);
        Digest_Float(&digest, angle);
        if (actor->behavior.busy != 0) {
            const int next = (state + 1) % STATES;
            actor->position1.x = 1.0f;
            Test_Check(Actor_RequestActorState(actor, &actor->behavior, next) == 1,
                       "a finished state hands on");
            Test_Check(actor->behavior.busy == 0 && actor->behavior.requestedState == state,
                       "a new state starts unfinished and keeps the one before");
            Test_Check((actor->position1.x == 0.0f) == (next == 1),
                       "only the fast state stops the actor");
            entered[next]++;
        }
    }
    Test_Check(entered[0] > 0 && entered[1] > 0 && entered[2] > 0, "every state comes round");
    Test_Check(Actor_RequestActorState(actor, &actor->behavior, 9) == 0,
               "an unknown state is refused");
    Digest_Int(&digest, (int64_t)s_events.value);
    free(actor);
    return digest.value;
}

/* One root motion step from a frame of the clip by a step of game time. */
static uint64_t run_wrap(int which, unsigned char poison) {
    static const struct {
        float from, step, to, moved;
    } cases[] = {
        {4.0f, 0.0f, 4.0f, 0.0f}, {4.0f, 2.0f, 6.0f, 2.0f},   {8.5f, 0.5f, 9.0f, 0.5f},
        {8.5f, 1.0f, 3.5f, 1.0f}, {8.5f, 1.0e6f, 3.0f, 0.5f},
    };
    Harness_FreshWorld(poison);
    build_clip();
    LevelActor *actor = spawn(poison);
    actor->currentTrack = (struct Anim){.time = cases[which].from, .frames = FRAMES, .active = 1};
    CVector3 *translation = Harness_Poisoned(sizeof *translation, poison);
    f32 angle = NAN;
    g_frameElapsedTime = cases[which].step;
    Gastate_AdvanceRootMotion(&actor->currentTrack, translation, &angle, actor, g_frameElapsedTime);
    Test_Check(actor->currentTrack.time == cases[which].to,
               "the frame advances and wraps to the loop start");
    Test_Check(translation->x == cases[which].moved && translation->z == 0.0f,
               "the root moves across the wrap");
    Test_Check(actor->currentTrack.blending ==
                   (cases[which].from + cases[which].step > (float)LAST),
               "a wrap is marked");
    Digest digest = s_events;
    Digest_Float(&digest, actor->currentTrack.time);
    Digest_Float(&digest, translation->x);
    Digest_Float(&digest, translation->y);
    Digest_Float(&digest, angle);
    Digest_Int(&digest, s_intervals);

    /* A forced end clears its request. */
    actor->flags = FORCE_END;
    Gastate_AdvanceRootMotion(&actor->currentTrack, translation, &angle, actor, g_frameElapsedTime);
    Test_Check(((uint32_t)actor->flags & (uint32_t)FORCE_END) == 0U, "a forced end is taken once");

    /* A clip with no loop to play stops. */
    s_clip.loopStart = LAST;
    actor->currentTrack = (struct Anim){.time = 8.5f, .frames = FRAMES, .active = 1};
    g_frameElapsedTime = 1.0f;
    Gastate_AdvanceRootMotion(&actor->currentTrack, translation, &angle, actor, g_frameElapsedTime);
    Test_Check(actor->currentTrack.active == 0, "a clip that loops on its last frame stops");
    free(translation);
    free(actor);
    return digest.value;
}

void Suite_Animation(void) {
    uint64_t rates[RATE_COUNT];
    for (int rate = 0; rate < RATE_COUNT; rate++) {
        rates[rate] =
            Harness_Deterministic(run_states, rate, "state stepping does not depend on the fill");
        for (int earlier = 0; earlier < rate; earlier++) {
            Test_Check(rates[rate] != rates[earlier], "each tick rate gives its own digest");
        }
    }
    uint64_t wraps[5];
    for (int which = 0; which < 5; which++) {
        wraps[which] = Harness_Deterministic(run_wrap, which, "a wrap does not depend on the fill");
        for (int earlier = 0; earlier < which; earlier++) {
            Test_Check(wraps[which] != wraps[earlier], "each step gives its own digest");
        }
    }
}
