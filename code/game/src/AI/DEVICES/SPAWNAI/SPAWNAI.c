#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "PORT/MATCH_ROLES.H"
#include "PORT/MODE_OBJECTS.H"
#include <stddef.h>
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "COMMON/ANIMATIONTRIGGERDEFINITION.H"
#include "COMMON/LONE/g_currentStagePreset.H"
#include "COMMON/AUDIO_CALLBACKS.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/BALLISTICPARAMS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/WORLD.H"
#include "COMMON/OBJRECAT30.H"
#include "COMMON/REC.H"
#include "COMMON/OBJRECAT5F14.H"
#include "COMMON/LISTHEADER.H"
#include "COMMON/RESULTS.H"
#include "TYPES.H"
#include "COMMON/INTEGERSTATE1250.H"
#include "WEAPONS/ACTOR_REQUESTACTORSTATE.H"
#include "LISTS/LISTS.H"
#include "include_asm.h"
#include "COMMON/GAME_SESSION.H"

/* Dispatch configured object, particle, or weighted-choice spawns and update the owner count. */

#include "COMMON/GAME_SYSTEM_CALLS.H"
#include "COMMON/GEOMETRY_CALLS.H"
#include "COMMON/PLAYER_CALLS.H"
#include "COMMON/SCENE_CALLS.H"
#include "particle/PARTICLE_SPAWNEFFECTGROUP.H"








#include "COMMON/TRIPLE_VECTOR.H"
#include "GAMEFLOW/SPAWN_MODEL_EFFECT.H"
#include "PORT/PICKUP_LOOK.H"
#include "TRIALS/TRIALS_DROPS.H"
#include "TRIALS/TRIALS_ITEMS.H"
#include "AI/DEVICES/SPAWNAI/SPAWNAI.H"


static inline SpawnChoice *spawnTable0(void) {
    extern SpawnChoice g_spawnChoiceTableZero[];
    return g_spawnChoiceTableZero;
}

static inline SpawnChoice *spawnTable1(void) {
    extern SpawnChoice g_spawnChoiceTableZero[];
    return g_spawnChoiceTableZero + 1;
}

static inline SpawnChoice *spawnTable2(void) {
    extern SpawnChoice g_spawnChoiceTableTwo[];
    return g_spawnChoiceTableTwo;
}

static inline SpawnChoice *spawnTable3(void) {
    extern SpawnChoice g_spawnChoiceTableThree[];
    return g_spawnChoiceTableThree;
}

static inline SpawnChoice *spawnTable4(void) {
    extern SpawnChoice g_spawnChoiceTableFour[];
    return g_spawnChoiceTableFour;
}

static inline SpawnChoice *spawnTable5(void) {
    extern SpawnChoice g_spawnChoiceTableFive[];
    return g_spawnChoiceTableFive;
}

static inline SpawnChoice *spawnTable6(void) {
    extern SpawnChoice g_spawnChoiceTableSix[];
    return g_spawnChoiceTableSix;
}

static inline s32 available(s32 id) {
    SceneActor *actor;
    if (id == 2127) {
        actor = g_world.effectPool[0].UsedList.head;
        while (actor) {
            if (*((s32 *)(actor->actor.definition)) == 4) {
                return 0;
            }
            actor = actor->next;
        }
        return Playerai_CountLocalActivePlayers(&g_gameSession.menu[0]) == 0;
    }
    return 1;
}

static inline void spawn(LevelActor *object, s32 id,
        CVector3 position, Dest *owner, void *world) {
    SceneEffect *effect;
    if (!G_RolesOfferItem(id)) {
        return;
    }
    if (id == 5000 && g_gameSettings.controllerMode == 1) {
        id = *((u8 *)(g_currentStagePreset)) + 5000;
        if (id == 5000) {
            return;
        }
    }
    const TrialsItem carried = TrialsDrops_Draw(id);
    if (carried != TRIALS_NO_ITEM) {
        id = TrialsItem_Look(carried)->model;
    }
    effect = SpawnModelEffect(&g_world.system11778, &owner->actionTimer, id,
        object->position1, position, world, 0);
    if (effect) {
        effect->carried = (s8)(carried + 1);
        effect->scaleTime = 0.0f;
        owner->actionDuration--;
        const s32 shown = Pickup_Return(id, effect->position);
        if (shown != 0) {
            Barrel_SpawnActorEffect(effect, shown, Vector_ToTriple(effect->position), 0);
        }
    }
}

static inline void spawnParticles(LevelActor *object, Dest *owner,
        CVector3 position, CVector3 velocity, s32 type, void *entry, void *world) {
    if (Animpool_SpawnSceneEffect(&g_world.effectPool[0], type, 0, entry, world, position,
            object->yaw, object->position1, velocity, &owner->actionTimer)) {
        owner->actionDuration--;
    }
}

static inline void spawnGroup(LevelActor *object, Dest *owner,
        CVector3 position, s32 count) {
    owner->actionDuration -= Particle_SpawnEffectGroup((EffectSystem *)&g_world.batchSlotPool, object, object, &owner->actionTimer,
            0, count, object->position1, object->rotation, position, 0, -1, 0);
}


/* Retained ROM words preceding this unit's generated jump table. */

/* Whether a choice of a table may be drawn now. */
typedef bool SpawnFilter(void *context, s32 id);

static bool SpawnAI_IsOnOffer(void *context, s32 id) {
    (void)context;
    return available(id) != 0;
}

static bool SpawnAI_NeedsAmmo(void *context, s32 id) {
    return Player_IsAmmoPickupBelowCapacity(context, id) != 0;
}

static bool SpawnAI_NeedsHealth(void *context, s32 id) {
    return Playerai_IsHealthBelowThreshold(context, id) != 0;
}

static s32 SpawnAI_DrawFiltered(const SpawnChoice *choice, SpawnFilter *keeps, void *context) {
    WeightedTable table;

    Lists_ClearWeightedTable(&table);
    for (; choice->id != -1; choice++) {
        if (keeps(context, choice->id)) {
            Lists_AppendWeightedEntry(&table, choice->id, choice->weight);
        }
    }
    return (s16)Lists_ChooseWeightedTableEntry(&table);
}

/* A local match draws one pickup of each asked class from its own tables. */
static void SpawnAI_PickForMatch(const SpawnDefinition *definition, s32 picks[3]) {
    if (((u32)definition->flags & 0x20U) != 0U) {
        picks[0] = (s16)Lists_ChooseWeightedEntry((s16 *)spawnTable1());
    }
    if (((u32)definition->flags & 0x40U) != 0U) {
        picks[1] = (s16)Lists_ChooseWeightedEntry((s16 *)spawnTable4());
    }
    if (((u32)definition->flags & 0x80U) != 0U) {
        picks[2] = SpawnAI_DrawFiltered(spawnTable6(), SpawnAI_IsOnOffer, 0);
    }
}

/* A single player game draws what the first player is short of. Returns false with no player to serve. */
static bool SpawnAI_PickForNeeds(const SpawnDefinition *definition, s32 picks[3]) {
    void *player = Playerai_GetFirstPlayer(&g_gameSession.menu[0]);

    if (!player) {
        return false;
    }
    if (((u32)definition->flags & 0x20U) != 0U) {
        picks[0] = SpawnAI_DrawFiltered(spawnTable0(), SpawnAI_NeedsAmmo, player);
    }
    if (((u32)definition->flags & 0x40U) != 0U) {
        const SpawnChoice *health = g_world.visibilityEnabled ? spawnTable3() : spawnTable2();
        picks[1] = SpawnAI_DrawFiltered(health, SpawnAI_NeedsHealth, player);
    }
    if (((u32)definition->flags & 0x80U) != 0U) {
        picks[2] = (s16)Lists_ChooseWeightedEntry((s16 *)spawnTable5());
    }
    return true;
}

static void SpawnAI_SpawnPickup(LevelActor *object, Dest *owner, const SpawnDefinition *definition, CVector3 position,
                                void *world) {
    WeightedTable picker;
    s32 picks[3] = {-1, -1, -1};

    if (g_gameSettings.local) {
        SpawnAI_PickForMatch(definition, picks);
    } else if (!SpawnAI_PickForNeeds(definition, picks)) {
        return;
    }
    Lists_ClearWeightedTable(&picker);
    for (s32 i = 0; i < 3; i++) {
        if (picks[i] != -1) {
            Lists_AppendWeightedEntry(&picker, (s16)picks[i], 100);
        }
    }
    if (!picker.count) {
        return;
    }
    spawn(object, (s16)Lists_ChooseWeightedTableEntry(&picker), position, owner, world);
}

/* Spawns what one of the level's actor definitions names: a pickup or a particle effect. */
static void SpawnAI_SpawnDefined(LevelActor *object, Dest *owner, const SpawnDefinition *definition, CVector3 position,
                                 void *world) {
    CVector3 velocity;
    s32 *entry = Scene_GetActorDefinition(&g_world, definition->selector);

    if (!entry) {
        return;
    }
    switch (*entry) {
    case 8: {
        const s32 id = Scene_GetModelIdAtIndex(&g_world, definition->id);
        if (available(id)) {
            spawn(object, id, position, owner, world);
        }
        return;
    }
    case 1: case 2: case 3: case 4: case 5:
    case 6: case 7: case 9: case 10:
        velocity.x = definition->velocity.x;
        velocity.y = definition->velocity.y;
        velocity.z = definition->velocity.z;
        spawnParticles(object, owner, position, velocity, definition->id, entry, world);
        return;
    default:
        return;
    }
}

void SpawnAI_DispatchSpawnChoice(LevelActor *object, Dest *owner) {
    const SpawnDefinition *definition = &((SpawnDispatchDefinition *)(object->definition))->spawn;
    CVector3 position = object->position0;
    void *world = object->model;

    if (world) {
        const f32 height = Region_GetPolygonHeight(world, object->position0.x, object->position0.z);
        if (position.y < height) {
            position.y = height;
        }
    }
    switch (definition->kind) {
    case 0:
        SpawnAI_SpawnDefined(object, owner, definition, position, world);
        return;
    case 1:
        spawnGroup(object, owner, position, definition->count);
        return;
    case 2:
        SpawnAI_SpawnPickup(object, owner, definition, position, world);
        return;
    default:
        return;
    }
}

void SpawnAI_InitializeActorDispatch(struct LevelActor *levelActor, struct Dest *actorMotionState) {
    LevelActor *actor = levelActor;
    Dest *state = actorMotionState;
    BreakableDefinition *inner = ((BreakableDefinition *)(actor->definition));

    ((state->table) = (&g_spawnActorDispatchTable));
    ((state->enter) = (&SpawnAI_InvokeActiveActorCallback));
    if ((actor->type == 1604) ||
        ((u32)inner->flags & 8U) != 0U) {
        actor->flags = (s32)((u32)actor->flags & ~0x2000U);
    }
}

/* Whether a spawner names an item of another match type than the one that plays, such as the flag in Blood Lust. */
static bool SpawnAI_IsIdle(const LevelActor *actor) {
    const SpawnDefinition *definition = &((const SpawnDispatchDefinition *)(actor->definition))->spawn;
    if (definition->kind != 0) {
        return false;
    }
    const s32 *entry = Scene_GetActorDefinition(&g_world, definition->selector);
    return entry != 0 && *entry == 8 &&
           !G_ModeHasObject(MODE_OBJECT_ITEM, Scene_GetModelIdAtIndex(&g_world, definition->id));
}

/* Starts an eligible actor action with a random delay and descriptor duration, applies its flags and callback, then clears the pending flag when required. */
void SpawnAI_InitializeActionDelay(LevelActor *actor, struct Dest *action) {
    if (SpawnAI_IsIdle(actor)) {
        actor->flags = (s32)((u32)actor->flags & ~(0x100U | 0x2000U));
        return;
    }
    ActionInfo *info = &((struct ActorActionDescriptor *)(actor->definition))->info;
    const bool outsideMode = g_gameSettings.local == 0 || g_gameSettings.mode1E != 1;
    if (((u32)info->flags & 0x10U) != 0U && outsideMode) {
        actor->flags = (s32)((u32)actor->flags & ~0x100U);
        return;
    }
    action->cueTimer = Graphu64_RandomBetween(k_spawnActionMinimumDelay, k_spawnActionMaximumDelay);
    action->actionTimer = 0;
    action->actionDuration = info->duration;
    if (actor->type == 1604 || ((u32)info->flags & 8U) != 0U) actor->flags = (s32)((u32)actor->flags & ~0x2000U);
    Actor_RequestActorState(actor, action, 0);
    if (((u32)info->flags & 0x10U) == 0U || g_gameSettings.mode1E == 1) return;
    actor->flags = (s32)((u32)actor->flags & ~0x100U);
}

void SpawnAI_InvokeActiveActorCallback(struct LevelActor *actor, Dest *callbackRecord) {
    StateEntry *holder;
    s32 different;

    different = Rumble_TestActorStateBit(&g_world, actor) != 1;
    if (different == 0) {
        holder = ((StateEntry *)(callbackRecord->entry));
        if ((holder != 0) && (holder->update != 0)) {
            holder->update(actor, callbackRecord);
        }
    }
}

/* ROM-grounded data: src/k_spawnaiFloatConstantWordsUsRev1.c */
const float k_spawnaiFloatConstantWords[2] = {
    45.0f, 6e+01f,
};
