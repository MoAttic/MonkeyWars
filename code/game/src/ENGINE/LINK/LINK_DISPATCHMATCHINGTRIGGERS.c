#include "PORT/STORAGE_VIEW.H"
#include "include_asm.h"
#include "COMMON/LIGHT_VOLUME_AND_TRIGGER_VIEWS.H"
#include "ACTORS/VERTEX_LIGHT_AND_ACTOR_VIEWS.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/WORLD.H"
#include "COMMON/LISTHEADER.H"
#include "TYPES.H"
#include "LINK/LINK_DISPATCHMATCHINGTRIGGERS.H"
#include "COMMON/TRIGGER_AND_FLOAT_VALUE_OPERATIONS.H"
#include "SYSTEM/SOUND_CONTEXT_MUSIC_AND_VOICE_CONTROL.H"
#include "COMMON/NAVIGATION_NODE_AND_ROUTE_VIEWS.H"

/* 80277444_8.CPP */

#include "COMMON/LONE/G_LANGUAGEINDEX.H"
#include "COMMON/GAMEPLAY_SOUND_TABLE.H"
#include "TYPES.H"
#include "RENDER/SOUNDELEMENT_PLAYFLATSOUND.H"
#include "COMMON/NAVIGATION_NODE_AND_ROUTE_VIEWS.H"
#include "T2SOUNDELEMENT/T2SOUNDELEMENT.H"
typedef void (*NavPrimaryFn)(NavigationPlatform *, void *, Trigger *);
typedef void (*NavSecondaryFn)(Trigger *);
#if __SIZEOF_POINTER__ > 4
typedef struct NavCallbackPair { N64cGuestPtr primary; N64cGuestPtr secondary; } NavCallbackPair;
#else
#line 25
typedef struct NavCallbackPair { NavPrimaryFn primary; NavSecondaryFn secondary; } NavCallbackPair;
#endif

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_actorTriggerDispatchTables[];
#else
#line 27
extern NavCallbackPair *g_actorTriggerDispatchTables[];
#endif

extern s32 g_gameLoopFrameCount;

#include "COMMON/MENU_MATCH_GLOBALS.H"
#undef g_activeLinkSequenceId
extern unsigned char g_activeLinkSequenceId[];
#define g_activeLinkSequenceId STORAGE_VIEW(g_activeLinkSequenceId, s32)

extern void Gsky_PostTargetedScreenMessage(void *, void *, void *, int, f32);
extern s32 Track_RequestTrackByKey(s32);
extern void Scene_SetTriggerStateBit(Shared_World *world, Trigger *trigger, s32 arg);
void Link_DispatchTrigger(Trigger *trigger) {
    NavCallbackPair *table;
    void *fallback;
    u8 index;
    s32 callback;
#if __SIZEOF_POINTER__ > 4
    table = GUEST_GET(g_actorTriggerDispatchTables[trigger->table], NavCallbackPair *);
#else
#line 41
    table = g_actorTriggerDispatchTables[trigger->table];
#endif
    if (table != 0) {
        if (g_frontendScreenStatus.settings.local == 0) {
#if __SIZEOF_POINTER__ > 4
            fallback = GUEST_GET(g_frontendScreenStatus.cameras, void *);
#else
#line 44
            fallback = g_frontendScreenStatus.cameras;
#endif
#line 45
            if (fallback == 0) fallback = &g_frontendScreenStatus.fallbackCamera;
        } else {
            fallback = &g_frontendScreenStatus.fallbackCamera;
        }
        if (g_world.mode == 4) {
            index = trigger->sound;
            if (index != 0) {
                Gsky_PostTargetedScreenMessage(&g_frontendScreenStatus, fallback,
#if defined(VERSION_EU) || defined(VERSION_EU_X)
                                             g_gameplayEventMessageTable[trigger->sound].sound[g_languageIndex],
#else
                                             GUEST_PTR(gameplaySoundValue(index), void *),
#endif
                                             g_gameLoopFrameCount, triggerSoundWeight());
                callback = gameplaySoundHook(trigger->sound);
                if (callback != 0) SoundElement_PlayDialogGroup(callback);
            }
            if (trigger->action >= 2) Track_RequestTrackByKey(trigger->action);
        }
        table += trigger->entry;
        if (trigger->owner == g_activeLinkSequenceId) {
            NavPrimaryFn fn;
            NavigationPlatform *actor;
#if __SIZEOF_POINTER__ > 4
            fn = GUEST_GET_CB(table->primary, NavPrimaryFn);
            actor = &GUEST_GET(g_navigationPlatformActors, struct NavigationPlatform *)[trigger->actor];
#else
#line 68
            fn = table->primary;
            actor = &g_navigationPlatformActors[trigger->actor];
#endif
            if (fn != 0) fn(actor, &actor->motion, trigger);
        } else {
            NavSecondaryFn fn;
#if __SIZEOF_POINTER__ > 4
            fn = GUEST_GET_CB(table->secondary, NavSecondaryFn);
#else
#line 74
            fn = table->secondary;
#endif
            if (fn != 0) fn(trigger);
        }
    }
}


extern void Scene_FindActorTriggerRange(char *world, void *levelActor, s32 *firstIndex, s32 *lastIndex);

extern s32 Scene_FindAlternateTriggerRange(char *world, u16 *triggerIds, s32 *firstIndex, s32 *lastIndex);

extern void Scene_ResetTransitionViewport(void);

struct SharedTrackObject;
extern void Track_RequestTrackByIds(struct SharedTrackObject *owner, TrackRequestIds *obj);

extern void Barrel_StopActorLoopingSound(void *actor, void *soundState);

extern void Animpool_ReleaseSceneEffect(struct Shared_Actor *node);

void Link_DispatchActorLinks(struct Shared_Actor *actor, s32 event, void *context) {
    s32 triggers;
    s32 triggerCount;

    if (!(actor->weaponFlags & 0x80000)) {
        Scene_FindActorTriggerRange(&g_world, actor, &triggers, &triggerCount);
        if (triggerCount != 0) {
#if __SIZEOF_POINTER__ > 4
            Link_DispatchMatchingTriggers(GUEST_PTR(triggers, Trigger *), triggerCount, 0, event & 0x3FC1FF, event & 0x400000, 0x400000, context);
#else
#line 99
            Link_DispatchMatchingTriggers(GUEST_PTR(triggers, void *), triggerCount, 0, event & 0x3FC1FF, event & 0x400000, 0x400000, context);
#endif
#line 100
        }
    }
}

void Link_DispatchObjectLinks(void *actorAddress, s32 event, void *actor) {
    s32 triggers;
    s32 triggerCount;

    if (actorAddress != 0) {
#if __SIZEOF_POINTER__ > 4
        u16 *triggerIds = actorAddress;
        Scene_FindAlternateTriggerRange(&g_world, triggerIds, &triggers, &triggerCount);
        if (triggerCount != 0) {
            Link_DispatchMatchingTriggers(GUEST_PTR(triggers, Trigger *), triggerCount, 0, event & 0x7FF, event & 0x3800, 14336, actor);
#else
#line 109
        Scene_FindAlternateTriggerRange(&g_world, actorAddress, &triggers, &triggerCount);
        if (triggerCount != 0) {
            Link_DispatchMatchingTriggers(GUEST_PTR(triggers, void *), triggerCount, 0, event & 0x7FF, event & 0x3800, 14336, actor);
#endif
#line 112
        }
    }
}

void Link_ActivateTrigger(void *trigger) {
    TriggerActivationView *object = trigger;

    object->enabled |= 0x10;
    Scene_SetTriggerStateBit(&g_world, trigger, 1);
    if ((g_world.mode == 4) && (object->enabled & 2)) {
        Scene_QueueTriggerTimer(&g_world, trigger);
        return;
    }
    Link_DispatchTrigger(trigger);
}

void Link_DispatchTriggerExit(Record14 *trigger) {
    Record14 copy;
    u8 *bytes = (u8 *)trigger;

    bytes[14] |= 0x20;
    if (bytes[17] == 1) {
        copy = *trigger;
        copy.mode = 2;
        copy.state = 0;
        Link_DispatchTrigger(&copy);
    }
}

/* Clears bits 0x2000 and 0x100 of the flag word at offset 0x100 of an object. */

void Link_ClearActorFlagMask(struct LevelActor *object) {
    object->flags &= ~0x2000;
    object->flags &= ~0x100;
}

void Link_SetActorFlagMask(LevelActor *actor) {
    Gobjinst_AdvanceActorRootMotion(actor);
    actor->flags = (s32) (actor->flags | 0x2100);
}

#if __SIZEOF_POINTER__ > 4
void Link_RequestOwnerTrack(void *owner, void *unused1, void *trackId) {
    (void)unused1;
    if (g_world.mode == 4) {
        Scene_ResetTransitionViewport();
        Track_RequestTrackByIds((struct SharedTrackObject *)owner, (TrackRequestIds *)trackId);
    }
}

void Link_RequestGlobalTrack(void *trackId) {
    if (g_world.mode == 4) {
        Scene_ResetTransitionViewport();
        Track_RequestTrackByIds(0, (TrackRequestIds *)trackId);
    }
}
#else
void Link_RequestOwnerTrack(s32 owner, s32 unused1, s32 trackId) {
    if (g_world.mode == 4) {
        Scene_ResetTransitionViewport();
#line 156
        Track_RequestTrackByIds(GUEST_PTR(owner, void *), GUEST_PTR(trackId, void *));
#line 157
    }
}

void Link_RequestGlobalTrack(s32 trackId) {
    if (g_world.mode == 4) {
        Scene_ResetTransitionViewport();
#line 163
        Track_RequestTrackByIds(0, GUEST_PTR(trackId, void *));
#line 164
    }
}
#endif
#line 166

void Link_CaptureActorTransform(void *actor, void *transform) {
    (((struct TriggerActorTransformView *) ((s8 *) actor))->flags) = (s32) ((((struct TriggerActorTransformView *) ((s8 *) actor))->flags) | 0x40000000);
    (((struct TriggerTargetTransformView *) ((s8 *) transform))->capturedPositionX) = (f32) (((struct TriggerActorTransformView *) ((s8 *) actor))->positionX);
    (((struct TriggerTargetTransformView *) ((s8 *) transform))->capturedPositionY) = (f32) (((struct TriggerActorTransformView *) ((s8 *) actor))->positionY);
    (((struct TriggerTargetTransformView *) ((s8 *) transform))->capturedPositionZ) = (f32) (((struct TriggerActorTransformView *) ((s8 *) actor))->positionZ);
    (((struct TriggerTargetTransformView *) ((s8 *) transform))->capturedYaw) = (f32) (((struct TriggerActorTransformView *) ((s8 *) actor))->yaw);
}

void Link_DispatchTriggerAudio(s32 actorAddress, s32 event, Trigger *trigger) {
    if (trigger->trackArgument >= 256) {
        SoundElement_PlayDialogGroup(trigger->trackArgument);
        return;
    }
    SoundElement_SetMusicPlaybackEnabled(trigger->trackArgument);
}

void Link_DeactivateActorState(struct Shared_Actor *actor, s32 *stateFlags) {
    s32 flags;

    Barrel_StopActorLoopingSound(actor, stateFlags);
    *stateFlags |= 0x20;
    flags = actor->weaponFlags & 0xFFFEFFFF;
    flags = flags & ~0x2000;
    flags = flags & ~0x100;
    actor->weaponFlags = flags;
    if (flags & 0x80000) {
        Animpool_ReleaseSceneEffect(actor);
    }
}

void Link_PlayTriggerSoundCallback(int unused0, int unused1, void *trigger) {
    TriggerSoundIdView *triggerRecord = trigger;
    SoundElement_PlayFlatSound(triggerRecord->soundId);
}

void Link_SelectTriggerMusic(void *trigger) {
    SoundElement_SetMusicPlaybackEnabled((s32) (((struct ResourceShortIdView *) ((s8 *) trigger))->resourceId));
}

void Link_PlayTriggerSound(void *trigger) {
    SoundElement_PlayFlatSound((((struct TriggerSoundIdView *) ((s8 *) trigger))->soundId));
}

/* 80279208.CPP */
/* Updates a table of triggers against masks: for each trigger the world accepts (always in world mode 4, otherwise when Scene_TestTriggerStateBit refuses it), a trigger not yet entered whose mask meets the enter mask is marked entered and runs its enter action (the id's action through Scene_TestTriggerKindFlags and Scene_DispatchSecondaryTriggersOfKind, or Link_DispatchTriggerExit without an id); it then counts as active when its mask meets the require mask, meets the enter mask, passes the paired exclude masks, is not flagged 0x1000 without 0x100 and passes Link_CheckTriggerMessage, and an active trigger runs its fire action once (through Scene_SetTriggerStateBit, Scene_DecrementTriggerCounter, Scene_TestTriggerCounterZero and Scene_ActivateTriggersOfKind for an id, or Link_ActivateTrigger without one). */

extern s32 Scene_TestTriggerStateBit(Shared_World *world, Trigger *trigger);

extern s32 Scene_TestTriggerKindFlags(Shared_World *world, s32 id);

extern void Scene_DispatchSecondaryTriggersOfKind(Shared_World *world, s32 id);

extern void Scene_DecrementTriggerCounter(Shared_World *world, s32 id);

extern s32 Scene_TestTriggerCounterZero(Shared_World *world, s32 id);

extern void Scene_ActivateTriggersOfKind(Shared_World *world, s32 id);

void Link_SetTriggerTrackCallback(int unused0, int unused1, void *trigger) {
    ResourceShortIdView *triggerRecord = trigger;
    SoundElement_SetTrackAndPeriodicPlayback(triggerRecord->resourceId);
}

void Link_SetTriggerTrack(void *trigger) {
    SoundElement_SetTrackAndPeriodicPlayback((((struct ResourceShortIdView *) ((s8 *) trigger))->resourceId));
}

void Link_ClearActorStateBit(struct Shared_Actor *actor) {
    actor->weaponFlags &= ~0x10000;
}

/** Set flag 0x10000 in the word at offset 0x100. */
void Link_SetActorStateBit(void *object) {
    Shared_Actor *actor = object;
    actor->weaponFlags |= 0x10000;
}

void Link_DispatchMatchingTriggers(Trigger *triggers, s32 count, s32 require, s32 enter, s32 exclude, s32 group, struct Player *arg) {
    s32 i;
    s32 active;
    s32 usable;
    Shared_World *world;
    Trigger *trigger;

    for (trigger = triggers, i = 0; i < count; trigger++, i++) {
        world = &g_world;
        usable = 1;
        if (world->mode != 4) {
            usable = Scene_TestTriggerStateBit(world, trigger) == 0;
        }
        if (!usable) {
            continue;
        }
        active = 1;
        if (!(trigger->flags.bytes.state & 0x20) && enter != 0 && (trigger->mask & enter)) {
            trigger->flags.bytes.state |= 0x40;
            if (trigger->flags.bytes.id != 0) {
                if (Scene_TestTriggerKindFlags(world, trigger->flags.bytes.id) != 0) {
                    Scene_DispatchSecondaryTriggersOfKind(world, trigger->flags.bytes.id);
                }
            } else {
                Link_DispatchTriggerExit(trigger);
            }
            active = 1;
        }
        if (require != 0) {
            active = 0;
            if (trigger->mask & require) {
                active = 1;
            }
        }
        if (enter != 0 && !(trigger->mask & enter)) {
            active = 0;
        }
        if ((trigger->mask & group) && !(trigger->mask & group & exclude)) {
            active = 0;
        }
        if ((trigger->flags.bytes.state & 0x11) == 0x10) {
            active = 0;
        }
        if (Link_CheckTriggerMessage(trigger, arg) == 0) {
            active = 0;
        }
        if (!active) {
            continue;
        }
        if (trigger->flags.bytes.id != 0) {
            if (!(trigger->flags.bytes.state & 0x80)) {
                Scene_SetTriggerStateBit(world, trigger, 1);
                trigger->flags.bytes.state |= 0x80;
                Scene_DecrementTriggerCounter(world, trigger->flags.bytes.id);
                if (Scene_TestTriggerCounterZero(world, trigger->flags.bytes.id) != 0) {
                    Scene_ActivateTriggersOfKind(world, trigger->flags.bytes.id);
                }
            }
        } else {
            Link_ActivateTrigger(trigger);
        }
    }
}

/* 80279208_2.CPP */
#undef g_activeLinkSequenceId
extern unsigned char g_activeLinkSequenceId[];
#define g_activeLinkSequenceId STORAGE_VIEW(g_activeLinkSequenceId, s32)

s32 Link_CheckTriggerMessage(void *trigger, struct Player *player) {
    LinkTriggerMessageView *object = trigger;
    NavigationPlatform *platform;

    if (object->sequenceId == g_activeLinkSequenceId) {
        if (player != 0) {
#if __SIZEOF_POINTER__ > 4
            platform = &GUEST_GET(g_navigationPlatformActors, struct NavigationPlatform *)[object->platformIndex];
#else
#line 319
            platform = &g_navigationPlatformActors[object->platformIndex];
#endif
            if ((object->messageKind == 10) && (object->messageState == 1)) {
                return Action_ShowTriggerMessage(platform, &platform->motion, player);
            }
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
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../../../include/PORT/GUEST_CHECKS/SRC_ENGINE_LINK_LINK_DISPATCHMATCHINGTRIGGERS_C.H")
#include "../../../include/PORT/GUEST_CHECKS/SRC_ENGINE_LINK_LINK_DISPATCHMATCHINGTRIGGERS_C.H"
#endif
#endif
/* end of guest layout checks */
