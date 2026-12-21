#include "PORT/STORAGE_VIEW.H"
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

/* Dispatch configured object, particle, or weighted-choice spawns and update the owner count. */

extern f32 Region_GetPolygonHeight(Node75 *node, f32 x, f32 z);

extern void *Scene_GetActorDefinition(void *world, s32 index);

extern int Scene_GetModelIdAtIndex(void *world, int modelIndex);

struct Context;
extern s32 Playerai_CountLocalActivePlayers(struct Context *context);

extern void *Playerai_GetFirstPlayer(void *world);

extern void Lists_ClearWeightedTable(WeightedTable *object);

extern SceneEffect *Animpool_SpawnSceneEffect(void *scene, s32 id, s32 variant, s32 count, s32 owner, CVector3 position, f32 scale, CVector3 direction, CVector3 color, s32 *ref);

extern s32 Particle_SpawnEffectGroup(EffectSystem *sys, EffectActor *source, EffectActor *owner, s32 *refCount, s32 followTarget, s32 kind, CVector3 inheritedVelocity, CQuatern rotation, CVector3 pos, CVector3 *aim, s32 requestedMode, s32 spawnFlags);

extern void *SetN64_SpawnModelEffect(char *container, s32 *referenceCounter, s32 effectId, CVector3 rotation, CVector3 position, s32 effectOwner, f32 initialLifetime);

extern unsigned char g_actorParticleEffectSystem[];
#define g_actorParticleEffectSystem STORAGE_VIEW(g_actorParticleEffectSystem, char[])

static __inline__ SpawnChoice *spawnTable0(void) {
    extern SpawnChoice g_spawnChoiceTableZero[];
    return g_spawnChoiceTableZero;
}

static __inline__ SpawnChoice *spawnTable1(void) {
    extern SpawnChoice g_spawnChoiceTableZero[];
    return g_spawnChoiceTableZero + 1;
}

static __inline__ SpawnChoice *spawnTable2(void) {
    extern SpawnChoice g_spawnChoiceTableTwo[];
    return g_spawnChoiceTableTwo;
}

static __inline__ SpawnChoice *spawnTable3(void) {
    extern SpawnChoice g_spawnChoiceTableThree[];
    return g_spawnChoiceTableThree;
}

static __inline__ SpawnChoice *spawnTable4(void) {
    extern SpawnChoice g_spawnChoiceTableFour[];
    return g_spawnChoiceTableFour;
}

static __inline__ SpawnChoice *spawnTable5(void) {
    extern SpawnChoice g_spawnChoiceTableFive[];
    return g_spawnChoiceTableFive;
}

static __inline__ SpawnChoice *spawnTable6(void) {
    extern SpawnChoice g_spawnChoiceTableSix[];
    return g_spawnChoiceTableSix;
}

static __inline__ s32 spawnBlocked(void) {
    return g_gameSettings.counters.m_CTFPlayerWithFlag;
}

static __inline__ s32 available(s32 id) {
    SpawnDispatchActor *actor;
    if (id == 2127) {
#if __SIZEOF_POINTER__ > 4
        actor = GUEST_GET(g_spawnedActorList.head, SpawnDispatchActor *);
#else
#line 90
        actor = g_spawnedActorList.head;
#endif
#line 91
        while (actor) {
#if __SIZEOF_POINTER__ > 4
            if (*GUEST_GET(actor->definition, s32 *) == 4) {
#else
#line 92
            if (*actor->definition == 4) {
#endif
#line 93
                return 0;
            }
#if __SIZEOF_POINTER__ > 4
            actor = GUEST_GET(actor->next, SpawnDispatchActor *);
#else
#line 95
            actor = actor->next;
#endif
#line 96
        }
        return Playerai_CountLocalActivePlayers(&g_playerViewRenderContext) == 0;
    }
    return 1;
}

static __inline__ s32 availableChoice(s32 id) {
    SpawnDispatchActor *actor;
    if (id != 2127) {
        id = 1;
        goto done;
    }
#if __SIZEOF_POINTER__ > 4
    actor = GUEST_GET(g_spawnedActorList.head, SpawnDispatchActor *);
#else
#line 108
    actor = g_spawnedActorList.head;
#endif
#line 109
    while (actor) {
#if __SIZEOF_POINTER__ > 4
        if (*GUEST_GET(actor->definition, s32 *) == 4) {
#else
#line 110
        if (*actor->definition == 4) {
#endif
#line 111
            return id = 0;
        }
#if __SIZEOF_POINTER__ > 4
        actor = GUEST_GET(actor->next, SpawnDispatchActor *);
#else
#line 113
        actor = actor->next;
#endif
#line 114
    }
    return id = Playerai_CountLocalActivePlayers(&g_playerViewRenderContext) == 0;
done:
    return id;
}

static __inline__ s32 copySpawnId(s32 id) {
    if (id < 0) {
        return id;
    }
    return id;
}

static __inline__ void spawn(SpawnDispatchObject *object, s32 id,
        CVector3 position, SpawnDispatchOwner *owner, void *world) {
    SpawnDispatchActor *actor;
    id = copySpawnId(id);
    if (id == 3031 && g_gameSettings.counters.m_bCTFOn && spawnBlocked()) {
        return;
    }
    if (id == 5000 && g_gameSettings.controllerMode == 1) {
#if __SIZEOF_POINTER__ > 4
        id = *GUEST_GET(g_currentStagePreset, u8 *) + 5000;
#else
#line 135
        id = *g_currentStagePreset + 5000;
#endif
        if (id == 5000) {
            return;
        }
    }
    actor = SetN64_SpawnModelEffect(&g_modelEffectPool, &owner->spawn, id,
#if __SIZEOF_POINTER__ > 4
        object->rotation, position, GUEST_WORD(s32, world), 0);
#else
#line 141
        object->rotation, position, (s32)world, 0);
#endif
#line 142
    if (actor) {
        actor->state = 0;
        owner->remaining--;
        Barrel_SpawnActorEffect(actor, 285, actor->position, 0);
    }
}

static __inline__ void spawnSelected(SpawnDispatchObject *object, SpawnDispatchOwner *owner, s32 id,
        void *world, CVector3 position) {
    SpawnDispatchActor *actor;
    if (id == 3031 && g_gameSettings.counters.m_bCTFOn && spawnBlocked()) {
        return;
    }
    if (id == 5000 && g_gameSettings.controllerMode == 1) {
#if __SIZEOF_POINTER__ > 4
        id = *GUEST_GET(g_currentStagePreset, u8 *) + 5000;
#else
#line 156
        id = *g_currentStagePreset + 5000;
#endif
        if (id == 5000) {
            return;
        }
    }
    actor = SetN64_SpawnModelEffect(&g_modelEffectPool, &owner->spawn, id,
#if __SIZEOF_POINTER__ > 4
        object->rotation, position, GUEST_WORD(s32, world), 0);
#else
#line 162
        object->rotation, position, (s32)world, 0);
#endif
#line 163
    if (actor) {
        actor->state = 0;
        owner->remaining--;
        Barrel_SpawnActorEffect(actor, 285, actor->position, 0);
    }
}

static __inline__ void spawnParticles(SpawnDispatchObject *object, SpawnDispatchOwner *owner,
        CVector3 position, CVector3 velocity, s32 type, s32 *entry, void *world) {
#if __SIZEOF_POINTER__ > 4
    if (Animpool_SpawnSceneEffect(&g_sceneEffectPool, type, 0, GUEST_WORD(s32, entry), GUEST_WORD(s32, world), position,
#else
#line 172
    if (Animpool_SpawnSceneEffect(&g_sceneEffectPool, type, 0, (s32)entry, (s32)world, position,
#endif
#line 173
            object->scale, object->rotation, velocity, &owner->spawn)) {
        owner->remaining--;
    }
}

static __inline__ void spawnGroup(SpawnDispatchObject *object, SpawnDispatchOwner *owner,
        CVector3 position, s32 count) {
    owner->remaining -= Particle_SpawnEffectGroup((EffectSystem *)g_actorParticleEffectSystem, (EffectActor *)object, (EffectActor *)object, &owner->spawn,
            0, count, object->rotation, object->motion, position, 0, -1, 0);
}

extern s32 Rumble_TestActorStateBit(void *, void *);

/* Retained ROM words preceding this unit's generated jump table. */
#if defined(VERSION_EU)
const u32 k_spawnaiConstantWords[2] = {
    0x00031880, 0x96230004,
};
#endif

void SpawnAI_DispatchSpawnChoice(SpawnDispatchObject *object, SpawnDispatchOwner *owner) {
    CVector3 position;
    CVector3 velocity;
    WeightedTable picker;
    WeightedTable otherPicker;
    void *world;
    SpawnDefinition *definition;
    s32 *entry;
    SpawnChoice *choice;
    SpawnDispatchActor *actor;
    s32 first, second;
    s32 third;
    s32 id;
    void *context;
    f32 height;

#if __SIZEOF_POINTER__ > 4
    definition = &GUEST_GET(object->definition, SpawnDispatchDefinition *)->spawn;
#else
#line 209
    definition = &object->definition->spawn;
#endif
#line 210
    position = object->position;
#if __SIZEOF_POINTER__ > 4
    world = GUEST_GET(object->world, void *);
#else
#line 211
    world = object->world;
#endif
#line 212
    if (world) {
        height = Region_GetPolygonHeight(world, object->position.x, object->position.z);
        if (position.y < height) {
            position.y = height;
        }
    }
    switch (definition->kind) {
    case 0:
        entry = Scene_GetActorDefinition(&g_world, definition->selector);
        switch (*entry) {
        case 8:
            id = Scene_GetModelIdAtIndex(&g_world, definition->id);
            if (!available(id)) {
                return;
            }
            spawn(object, id, position, owner, world);
            return;
        case 1: case 2: case 3: case 4: case 5:
        case 6: case 7: case 9: case 10:
            velocity.x = definition->velocity.x;
            velocity.y = definition->velocity.y;
            velocity.z = definition->velocity.z;
            spawnParticles(object, owner, position, velocity, definition->id, entry, world);
            break;
        }
        return;
    case 1:
        spawnGroup(object, owner, position, definition->count);
        return;
    case 2:
        first = -1;
        second = -1;
        third = -1;
        if (((SpawnDispatchConfig *)&g_gameSettings)->enabled) {
            if (definition->flags & 0x20) {
                first = (s16)Lists_ChooseWeightedEntry((s16 *)spawnTable1());
            }
            if (definition->flags & 0x40) {
                second = (s16)Lists_ChooseWeightedEntry((s16 *)spawnTable4());
            }
            if (definition->flags & 0x80) {
                Lists_ClearWeightedTable(&otherPicker);
                choice = spawnTable6();
                while (choice->id != -1) {
                    if (availableChoice(choice->id)) {
                        Lists_AppendWeightedEntry(&otherPicker, choice->id, choice->weight);
                    }
                    choice++;
                }
                third = (s16)Lists_ChooseWeightedTableEntry(&otherPicker);
            }
        } else {
            /* Configuration lies 0x1288 bytes into the shared runtime block. */
            context = Playerai_GetFirstPlayer((u8 *)&g_gameSettings - ((ptrdiff_t)offsetof(Shared_MenuData, game)));
            if (!context) {
                return;
            }
            if (definition->flags & 0x20) {
                Lists_ClearWeightedTable(&picker);
                choice = spawnTable0();
                while (choice->id != -1) {
                    if (Player_IsAmmoPickupBelowCapacity(context, choice->id)) {
                        Lists_AppendWeightedEntry(&picker, choice->id, choice->weight);
                    }
                    choice++;
                }
                first = (s16)Lists_ChooseWeightedTableEntry(&picker);
            }
            if (definition->flags & 0x40) {
                Lists_ClearWeightedTable(&picker);
                choice = spawnTable2();
                if (g_world.visibilityEnabled) {
                    choice = spawnTable3();
                }
                while (choice->id != -1) {
                    if (Playerai_IsHealthBelowThreshold(context, choice->id)) {
                        Lists_AppendWeightedEntry(&picker, choice->id, choice->weight);
                    }
                    choice++;
                }
                second = (s16)Lists_ChooseWeightedTableEntry(&picker);
            }
            if (definition->flags & 0x80) {
                third = (s16)Lists_ChooseWeightedEntry((s16 *)spawnTable5());
            }
        }
        Lists_ClearWeightedTable(&picker);
        if (first != -1) {
            Lists_AppendWeightedEntry(&picker, first, 100);
        }
        if (second != -1) {
            Lists_AppendWeightedEntry(&picker, second, 100);
        }
        if (third != -1) {
            Lists_AppendWeightedEntry(&picker, third, 100);
        }
        if (!picker.count) {
            return;
        }
        id = (s16)Lists_ChooseWeightedTableEntry(&picker);
        spawnSelected(object, owner, id, world, position);
        return;
    }
}

void SpawnAI_InitializeActorDispatch(void *levelActor, void *actorMotionState) {
    LevelActor *actor = levelActor;
    ActorMotionState *state = actorMotionState;
#if __SIZEOF_POINTER__ > 4
    BreakableDefinition *inner = GUEST_GET(actor->definition, BreakableDefinition *);
#else
#line 320
    BreakableDefinition *inner = (BreakableDefinition *)actor->definition;
#endif
#line 321

#if __SIZEOF_POINTER__ > 4
    GUEST_SET(state->table, &g_spawnActorDispatchTable);
#else
#line 322
    state->table = &g_spawnActorDispatchTable;
#endif
#line 323
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_CB(state->update, &g_spawnCallbackRomEntry);
#else
#line 323
    state->update = &g_spawnCallbackRomEntry;
#endif
#line 324
    if ((actor->type == 1604) ||
        (inner->flags & 8)) {
        actor->flags &= ~0x2000;
    }
}

/* Starts an eligible actor action with a random delay and descriptor duration, applies its flags and callback, then clears the pending flag when required. */
void SpawnAI_InitializeActionDelay(ActorTriggerDescriptorView *actor, Action *action) {
#if __SIZEOF_POINTER__ > 4
    ActionInfo *info = &GUEST_GET(actor->desc, struct ActorActionDescriptor *)->info;
#else
#line 332
    ActionInfo *info = &actor->desc->info;
#endif
#line 333
    if ((info->flags & 0x10) && (g_gameSettings.local == 0 || g_gameSettings.mode1E != 1)) {
        actor->flags &= ~0x100;
        return;
    }
    action->delay = Graphu64_RandomBetween(k_spawnActionMinimumDelay, k_spawnActionMaximumDelay);
    action->timer = 0;
    action->duration = info->duration;
    if (actor->model == 1604 || (info->flags & 8)) actor->flags &= ~0x2000;
    Actor_RequestActorState(actor, action, 0);
    if (!(info->flags & 0x10) || g_gameSettings.mode1E == 1) return;
    actor->flags &= ~0x100;
}

void SpawnAI_InvokeActiveActorCallback(void *actor, ActorLinkCallbackEvent *callbackRecord) {
    CallbackHolder *holder;
    s32 different;

    different = Rumble_TestActorStateBit(&g_world, actor) != 1;
    if (different == 0) {
#if __SIZEOF_POINTER__ > 4
        holder = GUEST_GET(callbackRecord->holder, CallbackHolder *);
#else
#line 352
        holder = callbackRecord->holder;
#endif
#line 353
#if __SIZEOF_POINTER__ > 4
        if ((holder != 0) && (GUEST_GET_WORD(holder->callback)!= 0)) {
#else
#line 353
        if ((holder != 0) && (holder->callback != 0)) {
#endif
#line 354
#if __SIZEOF_POINTER__ > 4
            GUEST_GET_CB(holder->callback, void (*)(void *actor, ActorLinkCallbackEvent *linkEvent))(actor, callbackRecord);
#else
#line 354
            holder->callback(actor, callbackRecord);
#endif
#line 355
        }
    }
}

/* ROM-grounded data: src/k_spawnaiFloatConstantWordsUsRev1.c */
const float k_spawnaiFloatConstantWords[2] = {
    45.0f, 6e+01f,
};
