/* SPDX-License-Identifier: GPL-3.0-or-later */
/* An actor runs because it has a behaviour table, not because it has health, a force marker bends a shot without
 * touching the record beside it, and a bot keeps its speed when its input is cleared for the next step. */
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/PLAYER_POOL_AND_INODE_CACHE_VIEWS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/VECTOR4F.H"
#include "test_check.h"

#include <math.h>
#include <string.h>

extern f32 g_frameElapsedTime;
extern f32 Barrel_UpdateActorController(LevelActor *actor, struct Dest *state, f32 frameStep);
extern void Playerai_ApplyPlayerForces(void *players, void *particle, f32 frameStep);
extern void ContPad_ClearControllerInput(void *input);

static LevelActor actor;
static int steps;

static void count_step(LevelActor *stepped, struct Dest *state)
{
    Test_Check(stepped == &actor && state == &actor.behavior, "the actor's own step runs");
    ++steps;
}

static int step(const ActorStateTable *table, s32 health)
{
    static s32 definition = 1;
    static StateEntry entry;
    memset(&actor, 0, sizeof actor);
    actor.definition = &definition;
    actor.behavior.table = table;
    actor.behavior.health = health;
    actor.behavior.enter = count_step;
    actor.behavior.entry = &entry;
    actor.behavior.state_result = -1;
    steps = 0;
    Barrel_UpdateActorController(&actor, &actor.behavior, g_frameElapsedTime);
    return steps;
}

/** An actor that waits holds its animation still. The next actor and the world go on. */
static void test_waiting_actor(void)
{
    static const ActorStateTable table;
    g_frameElapsedTime = 0.5f;
    (void)step(&table, 100);
    actor.behavior.pending = 1;
    steps = 0;
    Test_Check(Barrel_UpdateActorController(&actor, &actor.behavior, g_frameElapsedTime) == 0.0f && steps == 0,
               "a waiting actor takes no step");
    Test_Check(g_frameElapsedTime == 0.5f, "and the world keeps its own");
    actor.behavior.scale = actor.behavior.entry_scale = 0.5f;
    Test_Check(Barrel_UpdateActorController(&actor, &actor.behavior, g_frameElapsedTime) == 0.125f && steps == 1,
               "an actor animates at the pace of its state");
    Test_Check(g_frameElapsedTime == 0.5f, "and the world still keeps its own");
}

static void test_force_marker(void)
{
    static SharedPlayer player;
    static CPlayerPool pool;
    static Shared_Particle shots[2];
    unsigned char before[sizeof shots[1]], after[sizeof shots[1]];

    memset(&shots[1], 0x5A, sizeof shots[1]);
    memcpy(before, &shots[1], sizeof before);
    shots[0].inst.velocity = (CVector3){0.0f, 0.0f, 1.0f};
    player.controlKind = 1;
    player.zoom = 1.0f;
    player.zoomMode = 1;
    player.aimPosition = (CVector3){300.0f, 0.0f, 0.0f};
    pool.m_ActiveList.head = &player;
    g_frameElapsedTime = 1.0f;
    Playerai_ApplyPlayerForces(&pool, &shots[0], g_frameElapsedTime);
    const CVector3 velocity = shots[0].inst.velocity, direction = shots[0].direction;
    const f32 speed = sqrtf(velocity.x * velocity.x + velocity.y * velocity.y + velocity.z * velocity.z);
    Test_Check(velocity.x > 0.0f, "an attracting marker pulls the shot");
    Test_Check(fabsf(direction.x - velocity.x / speed) < 0.001f && fabsf(direction.z - velocity.z / speed) < 0.001f,
               "the shot points where it flies");
    memcpy(after, &shots[1], sizeof after);
    Test_Check(memcmp(before, after, sizeof before) == 0, "the next shot in the pool is untouched");

    pool.m_ActiveList.head = nullptr;
    Playerai_ApplyPlayerForces(&pool, &shots[0], g_frameElapsedTime);
    const CVector3 kept = shots[0].inst.velocity;
    Test_Check(kept.x == velocity.x && kept.y == velocity.y && kept.z == velocity.z, "a match with no player bends no shot");
}

static void test_input_reset(void)
{
    static SharedPlayer player;
    player.inputFlags = player.actionFlags = player.previousInput = player.heldInput = player.buttonState = 1;
    player.stick = player.liftInput = 1.0f;
    player.movementSpeed = 7.0f;
    player.sideSpeed = -3.0f;
    ContPad_ClearControllerInput(player.tuning);
    Test_Check(player.inputFlags == 0 && player.actionFlags == 0 && player.previousInput == 0 && player.heldInput == 0 &&
                   player.buttonState == 0,
               "no button stays down");
    Test_Check(player.stick == 0.0f && player.liftInput == 0.0f, "the sticks are centred");
    Test_Check(player.movementSpeed == 7.0f && player.sideSpeed == -3.0f, "the player keeps its speed");
}

int main(void)
{
    static const ActorStateTable table;
    Test_Check(step(&table, 0) == 1, "an actor with a table and no health runs");
    Test_Check(step(&table, 100) == 1, "an actor with a table and health runs");
    Test_Check(step(0, 100) == 0, "an actor with no table has nothing to run");
    test_waiting_actor();
    test_force_marker();
    test_input_reset();
    puts("bot_actor_step: ok");
    return 0;
}
