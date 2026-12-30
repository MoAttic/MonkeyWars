#include "PORT/GAME_AUDIO.H"
#include "PORT/MATCH_ROLES.H"
#include <math.h>
#include <stddef.h>
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "COMMON/OBJ.H"
#include "include_asm.h"
#include "RENDER/MATERIAL_COLOR_AND_FOG_VIEWS.H"
#include "COMMON/OBJRECAT30.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/WORLD.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/REC.H"
#include "COMMON/OBJECT_INSTANCE_TRANSFORM_AND_RENDER_VIEWS.H"
#include "COMMON/LISTHEADER.H"
#include "COMMON/TRIPLE.H"
#include "TYPES.H"
#include "LEVEL/ACTION_UPDATEBREAKABLEPROXIMITY.H"
#include "WEAPONS/ACTOR_REQUESTACTORSTATE.H"
#include "COMMON/GAMEPLAY_SOUND_TABLE.H"
#include "COMMON/MENU_MATCH_GLOBALS.H"
#include "COMMON/NAVIGATION_NODE_AND_ROUTE_VIEWS.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/SHARED_GAMESLOT.H"

/* 8020402C.CPP */
extern void *g_breakableNotificationText;
extern u8 *Playerai_FindTransientPlayer(u8 *);
/* 182/182 words in us-rev1 and de (local j targets aside); not exact on the ROM path only because the switch jump table (k_actionUpdateBreakableProximityJumpTable) still lives in a separate rodata file; us/eu/eu-x differ in prologue size */
typedef struct LvDelta {
    f32 x, y, z;
} LvDelta;
void Action_UpdateBreakableProximity(LevelActor *self, Dest *hit) {
    u8 *state = (u8 *)&((ActorDefinitionHeader *)(self->definition))->flags;
#line 45
    u16 kind = self->type;
    SharedPlayer *player;
    Shared_PlayerSettingsRecord *profile;
    CGameStatus *rules;
    SharedPlayer *node;
    LvDelta d;
    f32 distance;
    u32 t1;
    switch (kind) {
    case 1614:
        player = (SharedPlayer *)(void *)Playerai_FindTransientPlayer((u8 *)&g_gameSession.menu[0]);
        if (player != 0 && player->health != 0 && hit->requestedState != hit->state) {
            rules = &g_gameSettings.counters;
            profile = player->record;
            if (rules->m_FragTagFlipTimer == 0 && hit->triggered == 0) {
                if (G_IsMonkey(profile)) {
                    G_MonkeyFree(profile);
                    profile->assigned = 1;
#line 64
                    rules->m_FragTagMode = 1;
                    hit->triggered = 1;
                    G_SoundFlat(3597);
                }
            }
        }
        break;
    case 1619:
    case 1620:
    case 1621:
    case 1622:
        if (hit->requestedState == hit->state) {
            return;
        }
        player = (SharedPlayer *)(void *)Playerai_FindTransientPlayer((u8 *)&g_gameSession.menu[0]);
        if (player == 0 || !G_HasFlag(player->record)) {
#line 80
            return;
        }
        profile = player->record;
        d.x = player->actor.position0.x - self->position0.x;
        d.y = player->actor.position0.y - self->position0.y;
        d.z = player->actor.position0.z - self->position0.z;
        distance = sqrtf(d.x * d.x + d.y * d.y + d.z * d.z);
        if (distance < 123.0f) {
            G_FlagCapture(profile);
            profile->assigned = 1;
            g_gameSettings.counters.m_CTFMode = 0;
            switch (profile->rank) {
#line 95
            case 0:
                G_SoundFlat(742);
                break;
            case 1:
                G_SoundFlat(740);
                break;
            case 2:
                G_SoundFlat(744);
                break;
            case 3:
                G_SoundFlat(748);
                break;
            case 4:
                G_SoundFlat(746);
                break;
            }
            for (node = ((SharedPlayer *)(*(void **)&g_transientPlayerList)); node != 0; node = (SharedPlayer *)node->next) {
                if (node->view != 0) {
                    Camera_PostScreenMessage((struct ScreenMessageOwner *)(void *)(u8 *)g_gameSession.players, node->view, ((void *)(g_breakableNotificationText)));
                }
            }
#line 129
        } else {
            return;
        }
        break;
    }
    if (hit->busy != 0) {
        if (*(u32 *)(void *)state & 2) {
            t1 = (u32)(self->flags & ~0x2000);
            self->flags = (s32)(t1 & (u32)~0x100);
        }
        if (hit->actionDuration != 0) {
            Actor_RequestActorState(self, hit, 0);
        }
        if (self->type == 1612) {
            Actor_RequestActorState(self, hit, 2);
        }
    }
}

enum { FIRST_FLAG_BASE = 1619, LAST_FLAG_BASE = 1622, ACTOR_ACTIVE = 0x100, ACTOR_DRAWN = 0x2000 };

/* A base takes the flag of Capture the Flag. The cartridge lists the arenas with bases under that match type alone and has no rule
 * to hide them. Here such an arena plays other matches too, and a base would hang there with no use. The links of the arena ask
 * a base for a new state when a fighter crosses its spot, and any request shows it, so an idle base takes none. */
static bool is_idle_base(const LevelActor *actor) {
    return actor->type >= FIRST_FLAG_BASE && actor->type <= LAST_FLAG_BASE && !G_CaptureRuns();
}

extern void Gsky_PostTargetedScreenMessage(void *, void *, void *, intptr_t, f32);
/* The early returns are gotos to one exit label: with plain early returns EU/EU-X build beqz for the flags
 * test where the ROM has beql (delay slot annulled); this shape gives the ROM word in all five versions. */
s32 Action_ShowTriggerMessage(LevelActor *object, Dest *guard, SharedPlayer *player) {
    ActorMotionDefinition *record;
    SharedPlayer *parent;
    void *emitter, *fallback;
    s16 index;
    s32 callback;
    if (is_idle_base(object)) {
        return 0;
    }
    record = &((struct ActorMotionResource *)(object->definition))->motion;
#line 165
    if (record->soundEnabled == 0) goto out1;
    if (guard->state != 0) goto out1;
    if (((SharedPlayer *)player)->actor.kind != 1) goto out1;
    if ((((SharedPlayer *)player)->actor.flags & 0x300000) == 0) goto out1;
    index = record->soundIndex;
    parent = ((SharedPlayer *)(player->actor.behavior.animation));
    if (index != 0) {
        emitter = parent->view;
        fallback = &g_gameSession.players->rendering;
        if (emitter != 0) fallback = emitter;
        Gsky_PostTargetedScreenMessage(g_gameSession.players, fallback, gameplaySoundValue(index), (intptr_t)object, gameplaySoundWeight());
        index = record->soundIndex;
        callback = gameplaySoundHook(index);
        if (callback != 0) G_SoundFlat((uint32_t)callback);
    }
    return 0;
out1:
    return 1;
}

extern s32 Rumble_TestActorStateBit(void *, void *);

extern void Rumble_SetActorStateBit(Shared_World *, void *, s32);

extern void Link_DispatchActorLinks(void *actor, s32 eventMask, void *eventSource);

struct RibbonWorld;
extern void Fx_RecycleOwnerParticles(struct RibbonWorld *, void *);

extern void Scene_SetLevelActorStateBit(void *a, int b, int c, int d);

/* Supplies the nonnegative blend remaining after the incoming strength is
 * scaled, then applies the actor animation using the original lookup. */

extern void Gobjinst_DrawActorModelWithViewEffects(LevelActor *, void *, Lookup *);

/** Run the object's optional update hook, then copy one of two byte pairs into the record header. */

void Actionai_CopyTrackBytes(LevelActor *owner, Dest *event) {
    const s8 *base = (const s8 *)&(((struct NavigationTrack *)(owner->definition)))->segment;
    StateEntry *hook = ((StateEntry *)(event->entry));

    if (hook != 0 && hook->update != 0) {
        hook->update(owner, event);
    }
    if (event->state == 0) {
        owner->team = base[14];
        owner->renderPass = base[15];
    } else {
        owner->team = base[26];
        owner->renderPass = base[27];
    }
}

void Actionai_InitBreakableMotion(LevelActor *actor, Dest *motionState) {
    ((motionState->table) = (&g_actionMotionDispatchTable));
#line 229
    ((motionState->enter) = (&Actionai_CopyTrackBytes));
#line 230
    motionState->actionTimer = 0;
    motionState->actionDuration = 0;
    if ((((BreakableDefinition *)(actor->definition)))->flags & 1) {
#line 234
        actor->flags = actor->flags | 0x10000;
        return;
    }
    actor->flags = (s32)((unsigned int)actor->flags & 0xFFFEFFFF);
}

/** Update actor state and clear flags for the relevant actor classes. */
void Action_ActivateBreakableState(struct LevelActor *levelActor, struct Dest *state) {
    SharedPlayer *actor = (SharedPlayer *)levelActor;
    s32 flags;

    if (is_idle_base(levelActor)) {
        levelActor->flags = (s32)((u32)levelActor->flags & ~((u32)ACTOR_ACTIVE | (u32)ACTOR_DRAWN));
        return;
    }
    if (Rumble_TestActorStateBit(&g_world, actor) == 1) {
        Actor_RequestActorState(actor, state, 1);
        switch (actor->actor.type) {
        case 1612:
            flags = actor->actor.flags & ~0x2000;
            actor->actor.flags = flags & ~0x100;
            break;
        case 1611:
        case 1614:
            actor->actor.flags &= 0xF7FFFFFF;
            break;
        }
    } else {
        g_actionStateTransitionPending = 1;
        Actor_RequestActorState(actor, state, 0);
        g_actionStateTransitionPending = 0;
    }
}

/* The kind-10 actor initializer installs the state table containing this callback. */
s32 Actionai_UpdateTriggerFlag(LevelActor *actor, struct Dest *unusedBehavior) {
    (void)unusedBehavior;
    void *resource = ((void *)(actor->definition));
#line 266
    BreakableDefinition *definition = resource;
    s32 val;

    val = definition->triggerValue;
    if (val != 0) {
        actor->flags = actor->flags | 0x2000;
    } else {
        actor->flags = actor->flags & ~0x2000;
    }
    return val;
}

void Action_ClearBreakableState(struct LevelActor *actor, struct Dest *actorMotionState) {
    (void)actorMotionState;
    Rumble_SetActorStateBit(&g_world, actor, 0);
    Link_DispatchActorLinks(actor, 0x200000, actor);
}

s32 Actionai_UpdateHealthFlag(LevelActor *actor, struct Dest *unusedBehavior) {
    (void)unusedBehavior;
    s32 val;

    val = (((BreakableDefinition *)(actor->definition)))->health;
#line 289
    if (val != 0) {
        actor->flags = actor->flags | 0x2000;
    } else {
        s32 flags = actor->flags & ~0x2000;
        flags &= ~0x100;
        actor->flags = flags;
    }
    return val;
}

void Action_SetBreakableState(struct LevelActor *actor, struct Dest *unusedBehavior) {
    (void)unusedBehavior;
    BreakableDefinition *breakableDefinition;
    s32 hitFlags;
    s32 masked;
    Shared_World *pFlag;

    breakableDefinition = ((BreakableDefinition *)(((LevelActor *)actor)->definition));
#line 306
    pFlag = &g_world;
    Rumble_SetActorStateBit(pFlag, actor, 1);
    if (g_actionStateTransitionPending == 0) {
        Link_DispatchActorLinks(actor, 0x80000, actor);
    }
    Fx_RecycleOwnerParticles((struct RibbonWorld *)(void *)&g_actorParticleScene, actor);
#line 312
    if (pFlag->mode != 4) {
        hitFlags = ((LevelActor *)actor)->flags | 0x08000000;
        ((LevelActor *)actor)->flags = hitFlags;
        if (breakableDefinition->flags & 2) {
            masked = hitFlags & ~0x2000;
            masked = masked & ~0x100;
            ((LevelActor *)actor)->flags = masked;
        }
        if ((((BreakableDefinition *)(((LevelActor *)actor)->definition)))->health == 0) {
#line 321
            ((LevelActor *)actor)->flags = ((LevelActor *)actor)->flags & ~0x100;
        }
    }
}

void Actionai_SetDrawHandler(struct LevelActor *unused0, struct Dest *motionState) {
    (void)unused0;
    Dest *state = motionState;
    ((state->draw) = (&Actionai_DrawFadedActor));
#line 329
}

/** Clears two flags of an actor once it has been in its state for longer than the motion threshold. */
void Actionai_ClearMotionFlags(LevelActor *object, struct Dest *unusedBehavior) {
    (void)unusedBehavior;
    if (object->behavior.stateTimer > k_actionMotionThreshold) {
        int flags = object->flags;
        flags &= ~0x2000;
        flags &= ~0x100;
        object->flags = flags;
    }
}

void Action_RequestStateOn(struct LevelActor *a, struct Dest *b, struct Trigger *unusedTriggerRecord) {
    (void)unusedTriggerRecord;
    if (!is_idle_base(a)) {
        Actor_RequestActorState(a, b, 1);
    }
}

void Actionai_EnableTrigger(Trigger *trigger) {
    Scene_SetLevelActorStateBit(&g_world, trigger->owner, trigger->actor, 1);
}

void Action_RequestStateOff(struct LevelActor *a, struct Dest *b, struct Trigger *unusedTriggerRecord) {
    (void)unusedTriggerRecord;
    if (!is_idle_base(a)) {
        Actor_RequestActorState(a, b, 0);
    }
}

void Actionai_DisableTrigger(Trigger *trigger) {
    Scene_SetLevelActorStateBit(&g_world, trigger->owner, trigger->actor, 0);
}

void Actionai_DrawFadedActor(LevelActor *actor, Dest *input, struct ActorRenderSettings *lookup) {
    f32 remaining = k_actionFadeMaximum - input->stateTimer * k_actionFadeStrengthScale;
    g_menuModelFillEnabled = 1;
    if (remaining < 0.0f) {
        remaining = 0.0f;
    }
    g_menuModelFillColor[3] = remaining;
    Gobjinst_DrawActorModelWithViewEffects(actor, input, (Lookup *)lookup);
}



/* 800C6B5C.CPP */
/* ROM-grounded data: src/k_ActionUpdatebreakableproximityFourWords_ActionUpdatebreakableproximity.c */
const float k_ActionUpdatebreakableproximityFourWords[1] = {
    4.0f,
};
#if defined(__has_include)
#endif
/* end of guest layout checks */
