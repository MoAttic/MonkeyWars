#include "PORT/GAME_AUDIO.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "include_asm.h"
#include "COMMON/LIGHT_VOLUME_AND_TRIGGER_VIEWS.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/WORLD.H"
#include "COMMON/LISTHEADER.H"
#include "TYPES.H"
#include "LINK/LINK_DISPATCHMATCHINGTRIGGERS.H"
#include "COMMON/TRIGGER_AND_FLOAT_VALUE_OPERATIONS.H"
#include "COMMON/NAVIGATION_NODE_AND_ROUTE_VIEWS.H"

/* 80277444_8.CPP */

#include "COMMON/LONE/G_LANGUAGEINDEX.H"
#include "COMMON/GAMEPLAY_SOUND_TABLE.H"
#include "PORT/GAME_FAIL.H"
#include "TYPES.H"
#include "COMMON/NAVIGATION_NODE_AND_ROUTE_VIEWS.H"
#include "ENGINE/LINK/LINK_DISPATCHMATCHINGTRIGGERS.H"

extern s32 g_gameLoopFrameCount;

#include "COMMON/MENU_MATCH_GLOBALS.H"

extern void Gsky_PostTargetedScreenMessage(void *, void *, void *, intptr_t, f32);
extern s32 Track_RequestTrackByKey(s32);
extern void Scene_SetTriggerStateBit(Shared_World *world, Trigger *trigger, s32 arg);
/** The number of trigger tables in g_actorTriggerDispatchTables. */
enum { LINK_TRIGGER_TABLES = 15 };

/* The level actor a trigger of this level names. */
static LevelActor *trigger_actor(const Trigger *trigger) {
    if ((s32)trigger->actor >= g_world.actorCount) {
        G_Fatal("trigger names actor %d of %d", (int)trigger->actor, (int)g_world.actorCount);
    }
    return &((LevelActor *)(g_world.actors))[trigger->actor];
}

void Link_DispatchTrigger(Trigger *trigger) {
    struct ActorTriggerOperations *table;
    void *fallback;
    u8 index;
    s32 callback;
    if (trigger->table >= LINK_TRIGGER_TABLES) {
        G_Fatal("Link_DispatchTrigger: trigger table %d of %d", (int)trigger->table, (int)LINK_TRIGGER_TABLES);
    }
    table = g_actorTriggerDispatchTables[trigger->table];
    if (table != 0) {
        if (g_gameSettings.local == 0) {
            fallback = ((void *)(g_gameSession.players->active.head));
            if (fallback == 0) fallback = &g_gameSession.players->rendering;
        } else {
            fallback = &g_gameSession.players->rendering;
        }
        if (g_world.mode == 4) {
            index = trigger->sound;
            if (index != 0) {
                Gsky_PostTargetedScreenMessage(g_gameSession.players, fallback,
#if defined(VERSION_EU) || defined(VERSION_EU_X)
                                             g_gameplayEventMessageTable[trigger->sound].sound[g_languageIndex],
#else
                                             ((void *)(gameplaySoundValue(index))),
#endif
                                             g_gameLoopFrameCount, triggerSoundWeight());
                callback = gameplaySoundHook(trigger->sound);
                if (callback != 0) G_SoundFlat((uint32_t)callback);
            }
            if (trigger->action >= 2) Track_RequestTrackByKey(trigger->action);
        }
        table += trigger->entry;
        if (trigger->owner == g_world.level) {
            LevelActor *actor = trigger_actor(trigger);
            if (table->actor != 0) table->actor(actor, &actor->behavior, trigger);
        } else if (table->level != 0) {
            table->level(trigger);
        }
    }
}


extern void Scene_FindActorTriggerRange(char *world, void *levelActor, uintptr_t *firstIndex, s32 *lastIndex);

extern s32 Scene_FindAlternateTriggerRange(char *world, u16 *triggerIds, uintptr_t *firstIndex, s32 *lastIndex);

extern void Scene_ResetTransitionViewport(void);

struct SharedTrackObject;
extern void Track_RequestTrackByIds(LevelActor *owner, TrackRequestIds *obj);

extern void Barrel_StopActorLoopingSound(void *actor, void *soundState);

extern void Animpool_ReleaseSceneEffect(struct LevelActor *node);

void Link_DispatchActorLinks(struct LevelActor *actor, s32 event, void *context) {
    uintptr_t triggers;
    s32 triggerCount;

    if (((u32)actor->flags & 0x80000U) == 0U) {
        Scene_FindActorTriggerRange((char *)&g_world, actor, &triggers, &triggerCount);
        if (triggerCount != 0) {
            Link_DispatchMatchingTriggers(((Trigger *)(triggers)), triggerCount, 0, (s32)((u32)event & 0x3FC1FFU),
                                          (s32)((u32)event & 0x400000U), 0x400000, context);
#line 100
        }
    }
}

void Link_DispatchObjectLinks(void *actorAddress, s32 event, void *actor) {
    uintptr_t triggers;
    s32 triggerCount;

    if (actorAddress != 0) {
        u16 *triggerIds = actorAddress;
        Scene_FindAlternateTriggerRange((char *)&g_world, triggerIds, &triggers, &triggerCount);
        if (triggerCount != 0) {
            Link_DispatchMatchingTriggers(((Trigger *)(triggers)), triggerCount, 0, (s32)((u32)event & 0x7FFU),
                                          (s32)((u32)event & 0x3800U), 14336, actor);
#line 112
        }
    }
}

void Link_ActivateTrigger(void *trigger) {
    Trigger *object = trigger;

    object->flags.bytes.state |= 0x10U;
    Scene_SetTriggerStateBit(&g_world, trigger, 1);
    if ((g_world.mode == 4) && ((u32)object->flags.bytes.state & 2U) != 0U) {
        Scene_QueueTriggerTimer(&g_world, trigger);
        return;
    }
    Link_DispatchTrigger(trigger);
}

void Link_DispatchTriggerExit(Record14 *trigger) {
    Record14 copy;
    u8 *bytes = (u8 *)trigger;

    bytes[14] |= 0x20U;
    if (bytes[17] == 1) {
        copy = *trigger;
        copy.mode = 2;
        copy.state = 0;
        Link_DispatchTrigger((struct Trigger *)&copy);
    }
}

/* Clears bits 0x2000 and 0x100 of the flag word at offset 0x100 of an object. */

void Link_ClearActorFlagMask(struct LevelActor *object,
                             struct Dest *unusedBehavior,
                             struct Trigger *unusedTriggerRecord) {
    (void)unusedBehavior;
    (void)unusedTriggerRecord;
    object->flags = (s32)((u32)object->flags & ~0x2000U);
    object->flags = (s32)((u32)object->flags & ~0x100U);
}

void Link_SetActorFlagMask(LevelActor *actor, struct Dest *unusedBehavior, struct Trigger *unusedTriggerRecord) {
    (void)unusedBehavior;
    (void)unusedTriggerRecord;
    Gobjinst_AdvanceActorRootMotion(actor, g_frameElapsedTime);
    actor->flags = (s32)((u32)actor->flags | 0x2100U);
}

void Link_RequestOwnerTrack(struct LevelActor *owner, struct Dest *unused1, struct Trigger *trackId) {
    (void)unused1;
    if (g_world.mode == 4) {
        Scene_ResetTransitionViewport();
        Track_RequestTrackByIds((LevelActor *)owner, (TrackRequestIds *)trackId);
    }
}

void Link_RequestGlobalTrack(struct Trigger *trackId) {
    if (g_world.mode == 4) {
        Scene_ResetTransitionViewport();
        Track_RequestTrackByIds(0, (TrackRequestIds *)trackId);
    }
}
#line 166

void Link_CaptureActorTransform(struct LevelActor *actor, struct Dest *transform, struct Trigger *unusedTriggerRecord) {
    (void)unusedTriggerRecord;
    LevelActor *source = actor;
    Dest *behavior = transform;

    source->flags = (s32)((u32)source->flags | 0x40000000U);
    behavior->initialPosition.x = source->position0.x;
    behavior->initialPosition.y = source->position0.y;
    behavior->initialPosition.z = source->position0.z;
    behavior->initialHeight = source->yaw;
}

void Link_DispatchTriggerAudio(struct LevelActor *actorAddress, struct Dest *event, Trigger *trigger) {
    (void)actorAddress;
    (void)event;
    if (trigger->trackArgument >= 256) {
        G_SoundFlat(trigger->trackArgument);
        return;
    }
    G_MusicPlay(trigger->trackArgument);
}

void Link_DeactivateActorState(struct LevelActor *actor, struct Dest *behavior, struct Trigger *unusedTriggerRecord) {
    (void)unusedTriggerRecord;
    s32 *stateFlags = (s32 *)&behavior->flags;
    s32 flags;

    Barrel_StopActorLoopingSound(actor, stateFlags);
    *stateFlags = (s32)((u32)*stateFlags | 0x20U);
    flags = (s32)((u32)actor->flags & 0xFFFEFFFFU);
    flags = (s32)((u32)flags & ~0x2000U);
    flags = (s32)((u32)flags & ~0x100U);
    actor->flags = flags;
    if (((u32)flags & 0x80000U) != 0U) {
        Animpool_ReleaseSceneEffect(actor);
    }
}

void Link_PlayTriggerSoundCallback(struct LevelActor *unused0, struct Dest *unused1, struct Trigger *trigger) {
    (void)unused0;
    (void)unused1;
    Trigger *triggerRecord = trigger;
    G_SoundFlat(triggerRecord->trackArgument);
}

void Link_SelectTriggerMusic(struct Trigger *trigger) {
    G_MusicPlay(((Trigger *)trigger)->trackArgument);
}

void Link_PlayTriggerSound(struct Trigger *trigger) {
    G_SoundFlat(((Trigger *)trigger)->trackArgument);
}

/* 80279208.CPP */
/* Updates a table of triggers against masks: for each trigger the world accepts (always in world mode 4, otherwise when Scene_TestTriggerStateBit refuses it), a trigger not yet entered whose mask meets the enter mask is marked entered and runs its enter action (the id's action through Scene_TestTriggerKindFlags and Scene_DispatchSecondaryTriggersOfKind, or Link_DispatchTriggerExit without an id); it then counts as active when its mask meets the require mask, meets the enter mask, passes the paired exclude masks, is not flagged 0x1000 without 0x100 and passes Link_CheckTriggerMessage, and an active trigger runs its fire action once (through Scene_SetTriggerStateBit, Scene_DecrementTriggerCounter, Scene_TestTriggerCounterZero and Scene_ActivateTriggersOfKind for an id, or Link_ActivateTrigger without one). */

extern s32 Scene_TestTriggerStateBit(Shared_World *world, Trigger *trigger);

extern s32 Scene_TestTriggerKindFlags(Shared_World *world, s32 id);

extern void Scene_DispatchSecondaryTriggersOfKind(Shared_World *world, s32 id);

extern void Scene_DecrementTriggerCounter(Shared_World *world, s32 id);

extern s32 Scene_TestTriggerCounterZero(Shared_World *world, s32 id);

extern void Scene_ActivateTriggersOfKind(Shared_World *world, s32 id);

void Link_SetTriggerTrackCallback(struct LevelActor *unused0, struct Dest *unused1, struct Trigger *trigger) {
    (void)unused0;
    (void)unused1;
    Trigger *triggerRecord = trigger;
    G_MusicPlay(triggerRecord->trackArgument);
}

void Link_SetTriggerTrack(struct Trigger *trigger) {
    G_MusicPlay(((Trigger *)trigger)->trackArgument);
}

void Link_ClearActorStateBit(struct LevelActor *actor,
                             struct Dest *unusedBehavior,
                             struct Trigger *unusedTriggerRecord) {
    (void)unusedBehavior;
    (void)unusedTriggerRecord;
    actor->flags = (s32)((u32)actor->flags & ~0x10000U);
}

/** Set flag 0x10000 in the word at offset 0x100. */
void Link_SetActorStateBit(struct LevelActor *object,
                           struct Dest *unusedBehavior,
                           struct Trigger *unusedTriggerRecord) {
    (void)unusedBehavior;
    (void)unusedTriggerRecord;
    LevelActor *actor = object;
    actor->flags = (s32)((u32)actor->flags | 0x10000U);
}

/* Marks a trigger entered and runs its enter action. */
static void enter_trigger(Shared_World *world, Trigger *trigger) {
    trigger->flags.bytes.state |= 0x40U;
    if (trigger->flags.bytes.id == 0) {
        Link_DispatchTriggerExit((Record14 *)trigger);
        return;
    }
    if (Scene_TestTriggerKindFlags(world, trigger->flags.bytes.id) != 0) {
        Scene_DispatchSecondaryTriggersOfKind(world, trigger->flags.bytes.id);
    }
}

/* Whether a mask was asked for and the trigger mask meets none of its bits. */
static s32 mask_lacks(u32 mask, s32 wanted) {
    return wanted != 0 && (mask & (u32)wanted) == 0U;
}

/* A trigger is active when its mask meets every mask that was asked for. The message check runs for every usable
 * trigger, since it shows the message of the trigger. */
static s32 trigger_active(Trigger *trigger, u32 mask, s32 require, s32 enter, s32 exclude, s32 group,
                          struct SharedPlayer *arg) {
    const s32 lacking = mask_lacks(mask, require) || mask_lacks(mask, enter);
    const s32 excluded = (mask & (u32)group) != 0U && (mask & (u32)group & (u32)exclude) == 0U;
    const s32 spent = ((u32)trigger->flags.bytes.state & 0x11U) == 0x10U;
    const s32 told = Link_CheckTriggerMessage(trigger, arg);
    const s32 blocked = lacking || excluded || spent;
    return !blocked && told != 0;
}

/* Runs the fire action of an active trigger once. */
static void fire_trigger(Shared_World *world, Trigger *trigger) {
    if (trigger->flags.bytes.id == 0) {
        Link_ActivateTrigger(trigger);
        return;
    }
    if (((u32)trigger->flags.bytes.state & 0x80U) != 0U) {
        return;
    }
    Scene_SetTriggerStateBit(world, trigger, 1);
    trigger->flags.bytes.state |= 0x80U;
    Scene_DecrementTriggerCounter(world, trigger->flags.bytes.id);
    if (Scene_TestTriggerCounterZero(world, trigger->flags.bytes.id) != 0) {
        Scene_ActivateTriggersOfKind(world, trigger->flags.bytes.id);
    }
}

void Link_DispatchMatchingTriggers(Trigger *triggers, s32 count, s32 require, s32 enter, s32 exclude, s32 group, struct SharedPlayer *arg) {
    s32 i;
    Trigger *trigger;

    for (trigger = triggers, i = 0; i < count; trigger++, i++) {
        Shared_World *world = &g_world;
        if (world->mode != 4 && Scene_TestTriggerStateBit(world, trigger) != 0) {
            continue;
        }
        const u32 mask = (u32)trigger->mask;
        const s32 unentered = ((u32)trigger->flags.bytes.state & 0x20U) == 0U;
        if (unentered && enter != 0 && (mask & (u32)enter) != 0U) {
            enter_trigger(world, trigger);
        }
        if (trigger_active(trigger, mask, require, enter, exclude, group, arg)) {
            fire_trigger(world, trigger);
        }
    }
}

/* 80279208_2.CPP */

s32 Link_CheckTriggerMessage(void *trigger, struct SharedPlayer *player) {
    Trigger *object = trigger;
    LevelActor *platform;

    if (object->owner == g_world.level) {
        if (player != 0 && (object->table == 10) && (object->entry == 1)) {
            platform = trigger_actor(object);
            return Action_ShowTriggerMessage(platform, &platform->behavior, player);
        }
        return 1;
    }
    return 1;
}

/* 800C9C20.CPP */
/* ROM-grounded data: src/g_LinkDispatchmatchingtriggersWords1_us_rev1.c */
const float g_LinkDispatchmatchingtriggersWords1[1] = {
    4.0f,
};

#if defined(VERSION_DE)
float k_LinkDispatchmatchingtriggersEncodedWords[3] = {
    1.0f, 1.0f, 7.0f,
};
#endif

/* 800C9C0C.CPP */

#if defined(VERSION_EU_X)
unsigned int k_LinkDispatchmatchingtriggersEncodedWordsBlock2[3] = {
    0x00000000, 0x43300000, 0x00000000,
};
#endif

#if defined(VERSION_EU)
unsigned int k_LinkDispatchmatchingtriggersEncodedWordsBlock1[3] = {
    0xC4400000, 0x24A20001, 0x00402821,
};
#endif
#if defined(__has_include)
#endif
/* end of guest layout checks */
