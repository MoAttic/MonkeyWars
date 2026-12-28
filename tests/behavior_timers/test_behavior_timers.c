/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Two timers of an actor's behavior record. A device drops its two flags once it has been in its state for longer than the
 * threshold, and a turret starts on its track where its definition says. The real units run, their calls are recorded. */
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/OBJ.H"
#include "COMMON/OBJRECAT30.H"
#include "COMMON/REC.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/WORLD.H"
#include "WEAPONS/ACTOR_REQUESTACTORSTATE.H"
#include "test_check.h"

extern void Actionai_ClearMotionFlags(LevelActor *object, struct Dest *behavior);
extern void Turret_Setup(LevelActor *actor, struct Dest *turret);
extern void Turret_Move(LevelActor *owner, struct Dest *rider, s32 mode, SharedPlayer *target);

/* The flags 0x2000 and 0x100 drop, 0x40 stays. */
enum { FLAGS_BEFORE = 0x2140, FLAGS_DROPPED = 0x40, STATE_ON = 1 };

Shared_World g_world;
float g_frameElapsedTime = 0.5f;
float k_actionMotionThreshold = 30.0f;
f32 k_turretInitialSpeeds[2] = {1.0f, 2.0f};

static LevelActor actor;
static s32 requested;
static f32 track_position;

s32 Rumble_TestActorStateBit(void *world, void *subject)
{
    Test_Check(world == &g_world && subject == &actor, "the state bit is that of the actor in the world");
    return 0;
}

s32 Actor_RequestActorState(void *subject, void *behavior, s32 state)
{
    Test_Check(subject == &actor && behavior == &actor.behavior, "the state is requested for the actor");
    requested = state;
    return 1;
}

void Graphu64_InterpolateVector(CVector3 *out, f32 weight, CVector3 *from, CVector3 *to)
{
    (void)to;
    Test_Check(out == &actor.behavior.previousPosition && from == &actor.behavior.positionA0,
               "a turret moves on its own track");
    track_position = weight;
}

/* What a turret that steers or rocks calls, which no case here does. */
static void unexpected(void) { Test_Check(false, "a turret that holds its place does not steer"); }
/* NOLINTNEXTLINE(bugprone-easily-swappable-parameters): the fake takes the game's own signature. */
f32 Graphu64_ApproachValue(f32 value, f32 target, f32 rate, f32 frameStep)
{
    (void)frameStep;
    (void)value; (void)target; (void)rate;
    unexpected();
    return 0.0f;
}
void Graphu64_SubtractVectors(CVector3 *out, CVector3 *left, CVector3 *right)
{
    (void)out; (void)left; (void)right;
    unexpected();
}
void BuildYawMatrix(void *matrix, f32 angle) { (void)matrix; (void)angle; unexpected(); }
void Graphu64_TransformPoint(void *matrix, void *point, void *out)
{
    (void)matrix; (void)point; (void)out;
    unexpected();
}

static s32 flags_after(f32 in_state, f32 other_timers)
{
    actor = (LevelActor){.flags = FLAGS_BEFORE};
    actor.behavior.stateTimer = in_state;
    actor.behavior.cueTimer = other_timers;
    actor.behavior.initialPosition.x = other_timers;
    Actionai_ClearMotionFlags(&actor, &actor.behavior);
    return actor.flags;
}

static void check_turret_start(void)
{
    /* The setup and the move read the one definition through a record each. */
    static union {
        ActorMotionResource setup;
        struct NavigationTrack track;
    } definition;

    definition.setup.motion.eventThreshold = 0.25f;
    actor = (LevelActor){.definition = &definition};
    actor.behavior.stateTimer = 3.0f;
    Turret_Setup(&actor, &actor.behavior);
    Test_Check(requested == STATE_ON, "a turret without start flags is switched on");
    Test_Check(actor.behavior.cueTimer == 0.25f, "a turret takes its start on the track from its definition");
    Test_Check(actor.behavior.stateTimer == 3.0f, "the setup leaves the state timer alone");
    Turret_Move(&actor, &actor.behavior, 0, nullptr);
    Test_Check(track_position == 0.25f, "the first move places the turret at its start");
}

int main(void)
{
    Test_Check(flags_after(30.0f, 100.0f) == FLAGS_BEFORE,
               "the flags stay up to the threshold, whatever other timers hold");
    Test_Check(flags_after(30.5f, 0.0f) == FLAGS_DROPPED, "the two flags drop once the state has lasted longer");
    Test_Check(flags_after(__builtin_nanf(""), 100.0f) == FLAGS_BEFORE && flags_after(-__builtin_inff(), 0.0f) == FLAGS_BEFORE &&
                   flags_after(-1.0f, 0.0f) == FLAGS_BEFORE,
               "a hostile timer drops no flag");
    Test_Check(flags_after(__builtin_inff(), 0.0f) == FLAGS_DROPPED, "an endless state has lasted longer");
    check_turret_start();
    puts("behavior_timers: ok");
    return 0;
}
