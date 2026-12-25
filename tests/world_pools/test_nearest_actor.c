/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Scene_FindNearestMatchingActor skips an actor with no health left when only live actors are asked for, whatever its full
 * health was, and matches the model type and the definition kind. The real unit runs over a real world record. */
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/WORLD.H"
#include "COMMON/WORLDRECAT1B6A4.H"
#include "test_check.h"

enum { ANY = -1, SELF = 0, NEAR = 1, MIDDLE = 2, FAR = 3, ACTORS = 4, FULL_HEALTH = 100 };
enum { TYPE_ONE = 1604, TYPE_TWO = 1615, KIND_ONE = 1, KIND_TWO = 5 };

static Shared_World world;
static LevelActor actors[ACTORS];
static s32 kind_one = KIND_ONE, kind_two = KIND_TWO;

static LevelActor *nearest(s32 type, s32 kind, bool live)
{
    return Scene_FindNearestMatchingActor(&world, &actors[SELF], type, kind, live);
}

static void place(int index, u16 type, s32 *kind)
{
    actors[index] = (LevelActor){.position0 = {.x = 10.0f * (f32)index}, .type = type, .definition = kind};
    actors[index].behavior.health = FULL_HEALTH;
    actors[index].behavior.maxHealth = FULL_HEALTH;
}

int main(void)
{
    world.actors = actors;
    world.actorCount = ACTORS;
    place(SELF, TYPE_ONE, &kind_one);
    place(NEAR, TYPE_ONE, &kind_one);
    place(MIDDLE, TYPE_TWO, &kind_one);
    place(FAR, TYPE_ONE, &kind_two);

    Test_Check(nearest(ANY, ANY, true) == &actors[NEAR], "the nearest live actor is found, never the one that asks");
    Test_Check(nearest(TYPE_TWO, ANY, true) == &actors[MIDDLE], "the type filter skips nearer actors");
    Test_Check(nearest(ANY, KIND_TWO, true) == &actors[FAR], "the kind filter skips nearer actors");

    actors[NEAR].behavior.health = 0;
    Test_Check(nearest(ANY, ANY, true) == &actors[MIDDLE], "a dead actor is skipped though its full health is set");
    Test_Check(nearest(ANY, ANY, false) == &actors[NEAR], "a dead actor counts when any actor will do");

    actors[MIDDLE].behavior.maxHealth = 0;
    Test_Check(nearest(ANY, ANY, true) == &actors[MIDDLE], "a live actor with no full health set is found");

    actors[MIDDLE].behavior.health = actors[FAR].behavior.health = 0;
    Test_Check(nearest(ANY, ANY, true) == nullptr, "no live actor gives none");

    actors[NEAR].position0.x = __builtin_nanf("");
    actors[MIDDLE].position0.x = __builtin_inff();
    Test_Check(nearest(ANY, ANY, false) == &actors[FAR], "an actor with no finite distance is never the nearest");
    world.actorCount = 0;
    Test_Check(nearest(ANY, ANY, false) == nullptr, "an empty world gives none");
    world.actorCount = -1;
    Test_Check(nearest(ANY, ANY, false) == nullptr, "a negative count gives none");
    puts("nearest_actor: ok");
    return 0;
}
