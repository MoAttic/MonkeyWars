/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Gobjinst_MoveActorWithContactCallback moves an actor with the collision response its state row names, and sends the link
 * triggers of the floors it leaves and enters only for an actor of definition kind 1. */
#include "COMMON/CCOLLISIONINFO2_T.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "test_check.h"

#include <stdint.h>
#include <string.h>

enum { HAS_COLLISION = 0x10000, IS_PLAYER = 0x300000, FIRST_WEIGHTLESS = 11020, LAST_WEIGHTLESS = 11027 };
enum { LEFT_FLOOR = 128, ENTERED_FLOOR = 64, TOUCHED_ACTOR = 32 };

extern void Gobjinst_MoveActorWithContactCallback(char *actor, CVector3 *destination, f32 frameStep);

CCollisionInfo2_t g_defaultActorCollisionInfo = {.dwFlags = 1, .GravityAcceleration = -1.0f};
CollisionResult g_currentActorInstance;

/* What the recorded solver, the links and the actor's own handler were given. */
static struct {
    const CCollisionInfo2_t *response, *handled;
    CVector3 destination;
    f32 gravity;
    int moves, floor_links, actor_links;
    const void *left, *entered, *touched;
} seen;

/* The solver puts the actor on this floor and reports this result. */
static void *next_floor;
static s32 collides;

s32 Unicol_MoveActorWithCollision(void *actor, CVector3 position, CCollisionInfo2_t *response, f32 frameStep)
{
    (void)frameStep;
    seen.moves++;
    seen.response = response;
    seen.gravity = response->GravityAcceleration;
    seen.destination = position;
    ((LevelActor *)actor)->model = next_floor;
    return collides;
}

void Link_DispatchObjectLinks(void *floor, s32 event, void *actor)
{
    (void)actor;
    seen.floor_links++;
    if (event == LEFT_FLOOR)
        seen.left = floor;
    if (event == ENTERED_FLOOR)
        seen.entered = floor;
}

void Link_DispatchActorLinks(void *touched, s32 event, void *actor)
{
    (void)actor;
    seen.actor_links++;
    if (event == TOUCHED_ACTOR)
        seen.touched = touched;
}

static bool same_place(CVector3 a, CVector3 b) { return a.x == b.x && a.y == b.y && a.z == b.z; }

static void state_enter(void) {}

static void handle_contact(LevelActor *mover, struct Dest *behavior, void *response)
{
    Test_Check(behavior == &mover->behavior, "the handler gets the behavior of the actor");
    seen.handled = response;
}

/* The words of a floor polygon start with its region. Read as one 32 bit word the first floor says 1. */
static u16 first_floor[2] = {1, 0}, second_floor[2] = {2, 0};
static CVector3 destination = {4.0f, 5.0f, 6.0f};
static LevelActor actor;

static void move(void *state, s32 *kind, s16 animation, void *from, void *to)
{
    memset(&seen, 0, sizeof seen);
    memset(&actor, 0, sizeof actor);
    actor.kind = 1;
    actor.flags = HAS_COLLISION;
    actor.model = from;
    actor.definition = kind;
    actor.behavior.entry = state;
    actor.behavior.result = animation;
    next_floor = to;
    Gobjinst_MoveActorWithContactCallback((char *)&actor, &destination, 1.0f);
}

int main(void)
{
    s32 linked_kind = 1, other_kind = 10;
    CCollisionInfo2_t response = {.dwFlags = 2, .GravityAcceleration = -9.0f};
    /* Rows as the game tables spell them: id, enter, update, response, animation, scale, threshold, flags. The enter
     * handler stands right before the response, so a read of half a pointer takes a piece of it. */
    uintptr_t row[8] = {1, (uintptr_t)state_enter, 0, (uintptr_t)&response};
    uintptr_t bare_row[8] = {1, (uintptr_t)state_enter};

    move(row, &other_kind, 0, first_floor, first_floor);
    Test_Check(seen.moves == 1 && seen.response == &response, "an actor moves with the response of its state");
    Test_Check(seen.gravity == -9.0f && same_place(seen.destination, destination),
               "the solver gets the gravity and the destination");
    Test_Check(actor.behavior.previousModel == NULL, "an actor that stays on its floor left none");

    move(bare_row, &other_kind, 0, first_floor, first_floor);
    Test_Check(seen.response == &g_defaultActorCollisionInfo, "a state that names no response moves with the default one");

    move(row, &other_kind, FIRST_WEIGHTLESS, first_floor, first_floor);
    Test_Check(seen.gravity == 0.0f && response.GravityAcceleration == -9.0f, "the first weightless animation has no gravity");
    move(row, &other_kind, LAST_WEIGHTLESS, first_floor, first_floor);
    Test_Check(seen.gravity == 0.0f && response.GravityAcceleration == -9.0f, "the last weightless animation has no gravity");
    move(row, &other_kind, LAST_WEIGHTLESS + 1, first_floor, first_floor);
    Test_Check(seen.gravity == -9.0f, "the animation after them falls");

    move(row, &linked_kind, 0, first_floor, second_floor);
    Test_Check(seen.floor_links == 2 && seen.left == first_floor && seen.entered == second_floor,
               "a linked actor that changes floors triggers both");
    Test_Check(actor.behavior.previousModel == first_floor, "the actor keeps the floor it left");
    move(row, &other_kind, 0, second_floor, first_floor);
    Test_Check(seen.floor_links == 0, "the region of the floor does not make an actor a linked one");

    LevelActor other = {.kind = 1};
    g_currentActorInstance.actor = &other;
    collides = 1;
    move(row, &linked_kind, 0, second_floor, second_floor);
    Test_Check(seen.actor_links == 1 && seen.touched == &other, "a linked actor triggers the actor it touches");
    move(row, &other_kind, 0, first_floor, first_floor);
    Test_Check(seen.actor_links == 0, "an actor of another kind triggers no actor");
    collides = 0;

    memset(&seen, 0, sizeof seen);
    actor.behavior.updateStatus = handle_contact;
    Gobjinst_MoveActorWithContactCallback((char *)&actor, &destination, 1.0f);
    Test_Check(seen.handled == &response, "the contact handler gets the response of the state");

    move(NULL, &other_kind, 0, first_floor, first_floor);
    Test_Check(seen.moves == 0 && same_place(actor.position0, destination),
               "an actor with no state goes straight to the destination");
    puts("state_response: ok");
    return 0;
}
