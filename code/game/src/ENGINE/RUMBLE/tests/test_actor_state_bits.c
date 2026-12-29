/* SPDX-License-Identifier: GPL-3.0-or-later */
/** @module The state bit of each placed actor of a level. The actors past the first few are as reachable as the first, whatever the size of an
 * actor is on the host. A pack arena places its lifts last, and a lift with no state bit never moves. */
#include <string.h>

#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/WORLD.H"
#include "PORT/GAME_FAIL.H"
#include "RENDER/GETPACKSECTION.H"
#include "test_check.h"

extern void Rumble_SetActorStateBit(Shared_World *world, void *actor, s32 enabled);
extern s32 Rumble_TestActorStateBit(void *world, void *actor);
extern void Scene_SetTypeThreeActorStateBits(void *world);
extern void Scene_ClearTypeThreeActorStateBits(void *world);

/* The start, twelve items and three lifts, as Teleportastic places them. */
enum { ACTORS = 16, FIRST_LIFT = 13, TYPE_LIFT = 2, TYPE_SPAWNER = 3, OWN_MEMORY = 0x80000 };

static LevelActor s_actors[ACTORS + 1]; /* one more than the level holds */
static struct ActorDefinitionFlagsView s_lift = {.kind = TYPE_LIFT}, s_spawner = {.kind = TYPE_SPAWNER};
static u8 s_bits[(ACTORS + 7) / 8];
static s32 s_table;
static Shared_World s_world;

/* The tables of the level lie in each other as their first sections. The second section of the last one holds the bits. */
void *GetPackSection(void *table, s32 index) {
    Test_Check(table == &s_table && (index == 0 || index == 1), "a section of the state tables");
    return index == 1 ? (void *)s_bits : table;
}

s32 GetPackSectionSize(s32 *table, s32 index) {
    Test_Check(table == &s_table && index == 1, "the size of the state bits");
    return (s32)sizeof s_bits;
}

void G_Fatal(const char *format, ...) {
    Test_Check(false, format);
    exit(EXIT_FAILURE);
}

static void level_begin(void) {
    memset(s_bits, 0, sizeof s_bits);
    memset(s_actors, 0, sizeof s_actors);
    for (int i = 0; i <= ACTORS; i++) {
        s_actors[i].definition = i >= FIRST_LIFT ? &s_lift : &s_spawner;
    }
    s_world = (Shared_World){.actors = s_actors, .actorCount = ACTORS, .bitSections = &s_table};
}

static void each_actor_has_the_bit_of_its_own_number(void) {
    level_begin();
    for (unsigned i = 0; i < ACTORS; i++) {
        memset(s_bits, 0, sizeof s_bits);
        Test_Check(Rumble_TestActorStateBit(&s_world, &s_actors[i]) == 0, "a clear bit reads as clear");
        Rumble_SetActorStateBit(&s_world, &s_actors[i], 1);
        Test_Check(s_bits[i / 8] == (1U << (i % 8)) && s_bits[1 - i / 8] == 0, "an actor sets the bit of its number alone");
        for (unsigned k = 0; k < ACTORS; k++) {
            Test_Check(Rumble_TestActorStateBit(&s_world, &s_actors[k]) == (k == i), "the bit reads back for its actor alone");
        }
        Rumble_SetActorStateBit(&s_world, &s_actors[i], 0);
        Test_Check(s_bits[i / 8] == 0, "an actor clears its bit");
    }
}

static void an_actor_outside_the_level_has_no_bit(void) {
    level_begin();
    memset(s_bits, 0xFF, sizeof s_bits);
    s_actors[1].flags = OWN_MEMORY;
    s_world.actors = &s_actors[1];
    s_world.actorCount = ACTORS - 1;
    Test_Check(Rumble_TestActorStateBit(&s_world, &s_actors[0]) == 0, "an actor before the first one has no bit");
    Test_Check(Rumble_TestActorStateBit(&s_world, &s_actors[1]) == 0, "an actor with memory of its own has no bit");
    Test_Check(Rumble_TestActorStateBit(&s_world, &s_actors[ACTORS]) == 0, "an actor past the last one has no bit");
    Rumble_SetActorStateBit(&s_world, &s_actors[0], 0);
    Rumble_SetActorStateBit(&s_world, &s_actors[ACTORS], 0);
    Test_Check(s_bits[0] == 0xFF && s_bits[1] == 0xFF, "and changes none");
}

static void the_spawners_are_switched_together(void) {
    level_begin();
    Scene_SetTypeThreeActorStateBits(&s_world);
    Test_Check(s_bits[0] == 0xFF && s_bits[1] == 0x1F, "each spawner is on and no lift");
    memset(s_bits, 0xFF, sizeof s_bits);
    Scene_ClearTypeThreeActorStateBits(&s_world);
    Test_Check(s_bits[0] == 0 && s_bits[1] == 0xE0, "each spawner is off and each lift stays on");
}

int main(void) {
    each_actor_has_the_bit_of_its_own_number();
    an_actor_outside_the_level_has_no_bit();
    the_spawners_are_switched_together();
    return 0;
}
