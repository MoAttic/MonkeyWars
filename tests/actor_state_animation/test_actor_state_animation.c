/* SPDX-License-Identifier: GPL-3.0-or-later */
/* An actor enters a state whose animation is a kind, a weighted list or a function. The program is linked as the Android
 * library is, with constant data in the executable segment. There the address of a list looks like the address of a
 * function, and only the source that the state names tells them apart. */
#include <string.h>

#include "COMMON/ACTOR_STATE_TABLE.H"
#include "COMMON/GOBJINST_ANIMATION_KIND.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/WORLD.H"
#include "test_check.h"

#ifdef MERGED_SEGMENTS
#include <link.h>
#endif

extern f32 Actor_UpdateActorStateAnimation(LevelActor *actor, struct Dest *state, f32 frameStep);
extern s32 Actor_RequestActorState(void *actor, void *state, s32 action);

enum { NONE, NAMED, LISTED, PICKED, KEPT, INHERITED, NAMED_KIND = 20100, LISTED_KIND = 20220, PICKED_KIND = 12110,
    INHERITED_KIND = 20000, VARIANT = 7 };

Shared_World g_world;
f64 g_actorAnimationUnsignedConversionBias = 4294967296.0;

static const s16 choices[][2] = {{20210, 10}, {LISTED_KIND, 10}, {-1, 0}};
static const s16 (*asked)[2];
static int picks, requested;

static int pick(LevelActor *actor, struct Dest *state)
{
    Test_Check(state == &actor->behavior, "a function gets the actor and its state");
    ++picks;
    return PICKED_KIND;
}

static int keep(LevelActor *actor, struct Dest *state)
{
    (void)actor, (void)state;
    return -1;
}

s16 Gobjinst_ChooseAvailableAnimationKind(void *actor, const s16 (*list)[2], s32 excluded)
{
    (void)actor, (void)excluded;
    asked = list;
    return list[1][0];
}

s32 Gobjinst_ChooseAnimationVariant(void *actor, s32 kind, s32 excluded)
{
    (void)actor, (void)excluded;
    requested = kind;
    return VARIANT;
}

s32 Gobjinst_RequestAnimationIndex(void *actor, s32 index, s32 during_blend)
{
    (void)actor, (void)index, (void)during_blend;
    return 1;
}

void Barrel_StopActorLoopingSound(void *actor, void *state)
{
    (void)actor, (void)state;
}

static const StateEntry shared_rows[] = {
    {.id = INHERITED, .animation = STATE_ANIMATION_KIND_OF(INHERITED_KIND), .scale = 1.0f},
    STATE_ENTRY_END,
};
static const ActorStateTable shared = {.entries = shared_rows};
static const StateEntry rows[] = {
    {.id = NONE, .scale = 1.0f},
    {.id = NAMED, .animation = STATE_ANIMATION_KIND_OF(NAMED_KIND), .scale = 1.0f},
    {.id = LISTED, .animation = STATE_ANIMATION_CHOICES_OF(choices), .scale = 1.0f},
    {.id = PICKED, .animation = STATE_ANIMATION_PICK_OF(pick), .scale = 1.0f},
    {.id = KEPT, .animation = STATE_ANIMATION_PICK_OF(keep), .scale = 1.0f},
    STATE_ENTRY_END,
};
static const ActorStateTable table = {.next = &shared, .entries = rows};

static LevelActor actor;

/** Brings a new actor into a state and returns the animation kind it starts, 0 for none. */
static int enter(s32 state)
{
    memset(&actor, 0, sizeof actor);
    actor.behavior.table = &table;
    actor.behavior.state = actor.behavior.old_state = -1;
    actor.behavior.scale = 1.0f;
    asked = NULL;
    picks = requested = 0;
    Test_Check(Actor_RequestActorState(&actor, &actor.behavior, state) == 1, "the table has the state");
    Test_Check(Actor_UpdateActorStateAnimation(&actor, &actor.behavior, 1.0f) == 1.0f, "the state keeps its pace");
    Test_Check(actor.behavior.old_state == state, "the state is entered once");
    return requested;
}

static void test_sources(void)
{
    Test_Check(enter(NONE) == 0 && actor.behavior.result == 0, "a state without an animation starts none");
    Test_Check(enter(NAMED) == NAMED_KIND && actor.behavior.state_result == VARIANT, "a state starts the kind it names");
    Test_Check(enter(LISTED) == LISTED_KIND && asked == choices, "a list is read and never called");
    Test_Check(enter(PICKED) == PICKED_KIND && picks == 1 && asked == NULL, "a function is called once");
    Test_Check(enter(KEPT) == 0 && actor.behavior.result == 0, "a function can leave the animation alone");
    Test_Check(enter(INHERITED) == INHERITED_KIND, "a state is found in the next table");
}

static void test_missing_state(void)
{
    static const StateEntry none[] = {STATE_ENTRY_END};
    static const ActorStateTable empty = {.entries = none};
    memset(&actor, 0, sizeof actor);
    actor.behavior.table = &empty;
    actor.behavior.state = -1;
    Test_Check(Actor_RequestActorState(&actor, &actor.behavior, NAMED) == 0 && actor.behavior.entry == NULL,
               "an empty table has no state");
}

#ifdef MERGED_SEGMENTS
/** Returns 1 when an address lies in a loaded segment that can run. */
static int runs(struct dl_phdr_info *image, size_t size, void *address)
{
    (void)size;
    for (int i = 0; i < image->dlpi_phnum; ++i) {
        const ElfW(Phdr) *segment = &image->dlpi_phdr[i];
        const uintptr_t start = image->dlpi_addr + segment->p_vaddr;
        if (segment->p_type == PT_LOAD && (segment->p_flags & PF_X) != 0U && (uintptr_t)address >= start
            && (uintptr_t)address - start < segment->p_memsz)
            return 1;
    }
    return 0;
}
#endif

int main(void)
{
#ifdef MERGED_SEGMENTS
    Test_Check(dl_iterate_phdr(runs, (void *)choices) == 1, "the list lies in an executable segment as on Android");
#endif
    test_sources();
    test_missing_state();
    return 0;
}
