/* SPDX-License-Identifier: GPL-3.0-or-later */
/* MovingAI_SpawnConfiguredModelEffect starts the grow timer of the item it spawns, leaves the item's flags alone and takes
 * one charge from the owner. A spawn the pool refuses takes none. The real unit runs, its calls are recorded. */
#include "COMMON/CALLBACK_TYPES.H"
#include "COMMON/ANIMATIONTRIGGERDEFINITION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/LONE/g_currentStagePreset.H"
#include "COMMON/RESULTS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "GAMEFLOW/SPAWN_MODEL_EFFECT.H"
#include "test_check.h"

#include <string.h>

extern void MovingAI_SpawnConfiguredModelEffect(LevelActor *actor, struct Dest *owner, Params params, s32 kind);

enum { ITEM = 2128, SPAWN_EFFECT = 285, SPAWN_FLAGS = 0x1A, CHARGES = 3 };

Shared_World g_world;
Shared_Game g_gameSettings;
struct Preset *g_currentStagePreset;

static LevelActor spawner;
static SceneEffect *next_effect;
static int spawns, started_effects;
static Node75 spawn_room;

SceneEffect *SpawnModelEffect(EffectSlotPool *pool, s32 *counter, s32 kind, CVector3 rotation, CVector3 position,
                              Node75 *room, f32 lifetime)
{
    (void)rotation; (void)lifetime;
    Test_Check(room == &spawn_room, "the item starts in the room it was asked for");
    Test_Check(pool == &g_world.system11778, "the item comes from the world's pool");
    Test_Check(counter == &spawner.behavior.actionTimer && kind == ITEM, "the item counts on its spawner");
    Test_Check(position.x == 1.0f && position.y == 2.0f && position.z == 3.0f, "the item starts where it was asked for");
    ++spawns;
    return next_effect;
}

void Barrel_SpawnActorEffect(void *actor, s32 kind, Triple position, s32 mode)
{
    CVector3 at;

    (void)mode;
    memcpy(&at, &position, sizeof at);
    Test_Check(actor == next_effect && kind == SPAWN_EFFECT, "the spawned item starts the spawn effect");
    Test_Check(at.x == 7.0f && at.y == 8.0f && at.z == 9.0f, "the spawn effect starts where the item is");
    ++started_effects;
}

static void spawn(SceneEffect *effect)
{
    const CVector3 position = {1.0f, 2.0f, 3.0f};
    Params params = {.room = &spawn_room};

    memcpy(&params.v, &position, sizeof params.v);
    next_effect = effect;
    spawns = started_effects = 0;
    spawner.behavior.actionDuration = CHARGES;
    MovingAI_SpawnConfiguredModelEffect(&spawner, &spawner.behavior, params, ITEM);
    Test_Check(spawns == 1, "the pool is asked once");
}

int main(void)
{
    /* The slot still holds the grown timer of its last item. */
    SceneEffect effect = {.position = {7.0f, 8.0f, 9.0f}, .flags = SPAWN_FLAGS, .height = 4.0f, .scaleTime = 5.0f,
                          .frameDelta = 6.0f};

    spawn(&effect);
    Test_Check(effect.scaleTime == 0.0f, "a spawned item starts to grow from the first frame");
    Test_Check(effect.flags == SPAWN_FLAGS, "a spawned item keeps its flags");
    Test_Check(effect.height == 4.0f && effect.frameDelta == 6.0f, "the fields beside the grow timer stay");
    Test_Check(started_effects == 1 && spawner.behavior.actionDuration == CHARGES - 1, "a spawn takes one charge");

    spawn(nullptr);
    Test_Check(started_effects == 0 && spawner.behavior.actionDuration == CHARGES, "a refused spawn takes no charge");
    puts("moving_spawn: ok");
    return 0;
}
