#include "PORT/GAME_AUDIO.H"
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
#if defined(VERSION_EU_X)
#define Action_UpdateBreakableProximity Action_UpdateBreakableProximityEuropeanExtended
#elif defined(VERSION_EU)
#define Action_UpdateBreakableProximity Action_UpdateBreakableProximityEuropean
#endif
#define LV_FIELD(base, type, offset) (*(type *)((u8 *)(base) + (offset)))
#if defined(VERSION_EU) || defined(VERSION_EU_X)
extern s32 g_breakableNotificationText[];
#else
extern s32 g_breakableNotificationText;
#endif
extern u8 *Playerai_FindTransientPlayer(u8 *);
extern void Playerai_UpdateTeamScore(void *, void *, s32);
/* 182/182 words in us-rev1 and de (local j targets aside); not exact on the ROM path only because the switch jump table (k_actionUpdateBreakableProximityJumpTable) still lives in a separate rodata file; us/eu/eu-x differ in prologue size */
typedef struct LvDelta {
    f32 x, y, z;
} LvDelta;
void Action_UpdateBreakableProximity(LevelActor *self, u8 *hit) {
    u8 *state = (u8 *)&((ActorDefinitionHeader *)(self->definition))->flags;
#line 45
    u16 kind = self->type;
    SharedPlayer *player;
    u8 *profile;
    u8 *table;
    u8 *table2;
    u8 *record;
    SharedPlayer *node;
    LvDelta d;
    u8 *settings, *status, *list;
    f32 distance;
    u32 t1;
    switch (kind) {
    case 1614:
        player = (SharedPlayer *)Playerai_FindTransientPlayer((u8 *)&g_gameSession.menu[0]);
        if (player != 0 && player->health != 0 && LV_FIELD(hit, s8, 54) != LV_FIELD(hit, s8, 52)) {
            table = (u8 *)&g_gameSettings.counters;
            profile = (u8 *)player->record;
            if (LV_FIELD(table, s32, 104) == 0 && LV_FIELD(hit, s32, 300) == 0) {
                if (LV_FIELD(profile, u8, 143) == 1) {
                    LV_FIELD(profile, u8, 143) = 0;
                    LV_FIELD(profile, u8, 144) = 1;
#line 64
                    LV_FIELD(table, s32, 116) = 1;
                    LV_FIELD(hit, s32, 300) = 1;
                    G_SoundFlat(3597);
                }
            }
        }
        break;
    case 1619:
    case 1620:
    case 1621:
    case 1622:
        if (LV_FIELD(hit, s8, 54) == LV_FIELD(hit, s8, 52)) {
            return;
        }
        player = (SharedPlayer *)Playerai_FindTransientPlayer((u8 *)&g_gameSession.menu[0]);
        if (player == 0 || LV_FIELD((u8 *)player->record, u8, 143) == 0) {
#line 80
            return;
        }
        profile = (u8 *)player->record;
        d.x = player->actor.position0.x - self->position0.x;
        d.y = player->actor.position0.y - self->position0.y;
        d.z = player->actor.position0.z - self->position0.z;
        distance = sqrtf(d.x * d.x + d.y * d.y + d.z * d.z);
        if ((f32)(s32)distance < 122.88f) {
            LV_FIELD(profile, u8, 143) = 0;
            LV_FIELD(profile, u8, 144) = 1;
            LV_FIELD(profile, u16, 8) += 1;
#line 90
            Playerai_UpdateTeamScore(player, player, 3);
            table2 = (u8 *)&g_gameSettings.counters;
            LV_FIELD(table2, s32, 132) = 0;
            LV_FIELD(table2, s32, 128) = 0;
            switch (LV_FIELD(profile, u8, 146)) {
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
#if defined(VERSION_EU) || defined(VERSION_EU_X)
            list = (u8 *)&g_transientPlayerList;
            node = ((SharedPlayer *)(*(void **)list));
            if (node != 0) {
                status = list + (((ptrdiff_t)offsetof(Shared_MenuData, object)) - ((ptrdiff_t)offsetof(Shared_MenuData, transientPlayers)));
                settings = list + (((ptrdiff_t)offsetof(Shared_MenuData, game)) - ((ptrdiff_t)offsetof(Shared_MenuData, transientPlayers)));
                for (; node != 0; node = (SharedPlayer *)node->next) {
                    if (node->view != 0) {
                        Camera_PostScreenMessage(status, node->view, g_breakableNotificationText[LV_FIELD(settings, u8, 1409)]);
                    }
                }
            }
#else
            for (node = ((SharedPlayer *)(*(void **)&g_transientPlayerList)); node != 0; node = (SharedPlayer *)node->next) {
                if (node->view != 0) {
                    Camera_PostScreenMessage((u8 *)&g_frontendScreenStatus, node->view, ((void *)(g_breakableNotificationText)));
                }
            }
#line 129
#endif
        } else {
            return;
        }
        break;
    }
    if (LV_FIELD(hit, s8, 203) != 0) {
        if (LV_FIELD(state, u32, 0) & 2) {
            t1 = self->flags & ~0x2000;
            self->flags = t1 & ~0x100;
        }
        if (LV_FIELD(hit, s32, 296) != 0) {
            Actor_RequestActorState(self, hit, 0);
        }
        if (self->type == 1612) {
            Actor_RequestActorState(self, hit, 2);
        }
    }
}

typedef struct SoundParent { char pad0[0x5DC]; void *emitter; } SoundParent;
extern void Gsky_PostTargetedScreenMessage(void *, void *, void *, int, f32);
/* The early returns are gotos to one exit label: with plain early returns EU/EU-X build beqz for the flags
 * test where the ROM has beql (delay slot annulled); this shape gives the ROM word in all five versions. */
s32 Action_ShowTriggerMessage(struct NavigationPlatform *object, Dest *guard, SharedPlayer *player) {
    ActorMotionDefinition *record;
    SoundParent *parent;
    void *emitter, *fallback;
    s16 index;
    s32 callback;
    record = &((struct ActorMotionResource *)(object->resource))->motion;
#line 165
    if (record->soundEnabled == 0) goto out1;
    if (guard->state != 0) goto out1;
    if (((SharedPlayer *)player)->actor.kind != 1) goto out1;
    if ((((SharedPlayer *)player)->actor.flags & 0x300000) == 0) goto out1;
    index = record->soundIndex;
    parent = ((SoundParent *)(((SharedPlayer *)player)->actor.behavior.animation));
    if (index != 0) {
        emitter = ((void *)(parent->emitter));
        fallback = &g_fallbackScreenMessageEmitter;
        if (emitter != 0) fallback = emitter;
        Gsky_PostTargetedScreenMessage(&g_frontendScreenStatus, fallback, ((void *)(gameplaySoundValue(index))), ((int)(object)), gameplaySoundWeight());
        index = record->soundIndex;
        callback = gameplaySoundHook(index);
        if (callback != 0) G_SoundFlat(callback);
    }
    return 0;
out1:
    return 1;
}

extern s32 Rumble_TestActorStateBit(void *, void *);

extern void Rumble_SetActorStateBit(Shared_World *, void *, s32);

extern void Link_DispatchActorLinks(void *actor, s32 eventMask, void *eventSource);

struct RibbonWorld;
extern void Fx_RecycleOwnerParticles(struct RibbonWorld *, s32);

extern void Scene_SetLevelActorStateBit(void *a, int b, int c, int d);

/* Supplies the nonnegative blend remaining after the incoming strength is
 * scaled, then applies the actor animation using the original lookup. */
struct ActionFadeInput {
    char pad0[0x40];
    f32 strength;
};

extern void Gobjinst_DrawActorModelWithViewEffects(FadedActorRenderView *, void *, Lookup *);

/** Run the object's optional update hook, then copy one of two byte pairs into the record header. */

void Actionai_CopyTrackBytes(char *ownerRecord, char *eventRecord) {
    LevelActor *owner = (void *)ownerRecord;
    ActionTrackCallbackRecord *event = (void *)eventRecord;
    char *base = &(((struct NavigationTrack *)(owner->definition)))->segment;
#line 213
    Hook *hook = ((Hook *)(event->callbackHook));
#line 214

    if (hook != 0 && ((uintptr_t)(hook->fn))!= 0) {
#line 216
        ((void (*)(void *, void *))(hook->fn))(ownerRecord, eventRecord);
#line 217
    }
    if (eventRecord[52] == 0) {
        ownerRecord[1] = base[14];
        ownerRecord[3] = base[15];
    } else {
        ownerRecord[1] = base[26];
        ownerRecord[3] = base[27];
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
    actor->flags = actor->flags & 0xFFFEFFFF;
}

/** Update actor state and clear flags for the relevant actor classes. */
void Action_ActivateBreakableState(SharedPlayer *actor, void *state) {
    s32 flags;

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
s32 Actionai_UpdateTriggerFlag(LevelActor *actor) {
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

void Action_ClearBreakableState(void *actor, void *actorMotionState) {
    Dest *state = actorMotionState;
    Rumble_SetActorStateBit(&g_world, actor, 0);
    Link_DispatchActorLinks(actor, 0x200000, actor);
}

s32 Actionai_UpdateHealthFlag(LevelActor *actor) {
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

void Action_SetBreakableState(void *actor) {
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
    Fx_RecycleOwnerParticles(&g_actorParticleScene, ((s32)(actor)));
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

void Actionai_SetDrawHandler(void *unused0, void *motionState) {
    Dest *state = motionState;
    ((state->draw) = (&Actionai_DrawFadedActor));
#line 329
}

/** Clear two flag groups when the object's 0x1B0 field exceeds a tunable. */
void Actionai_ClearMotionFlags(LevelActor *object) {
    if (object->behavior.motionThreshold > k_actionMotionThreshold) {
        int flags = object->flags;
        flags &= ~0x2000;
        flags &= ~0x100;
        object->flags = flags;
    }
}

void Action_RequestStateOn(void *a, void *b) {
    Actor_RequestActorState(a, b, 1); }

void Actionai_EnableTrigger(Trigger *trigger) {
    Scene_SetLevelActorStateBit(&g_world, trigger->owner, trigger->actor, 1);
}

void Action_RequestStateOff(void *a, void *b) {
    Actor_RequestActorState(a, b, 0); }

void Actionai_DisableTrigger(Trigger *trigger) {
    Scene_SetLevelActorStateBit(&g_world, trigger->owner, trigger->actor, 0);
}

void Actionai_DrawFadedActor(FadedActorRenderView *actor, struct ActionFadeInput *input, Lookup *lookup) {
    f32 remaining = k_actionFadeMaximum - input->strength * k_actionFadeStrengthScale;
    g_menuModelFillEnabled = 1;
    if (remaining < 0.0f) {
        remaining = 0.0f;
    }
    g_menuModelFillColor[3] = remaining;
    Gobjinst_DrawActorModelWithViewEffects(actor, input, lookup);
}

#if defined(VERSION_EU)
unsigned int func_80204808_de_padding_548C[1] = {
    0x00000000,
};
#endif

#if defined(VERSION_DE) || defined(VERSION_US)
#if defined(VERSION_DE)
unsigned int func_80204868_de_padding_5468[2] = {
    0xF041C0A8, 0xC1C218FD,
};
#endif
#if defined(VERSION_US)
char func_80204868_de_padding_5468[8] =
    "ES\004.eosR";
#endif
#endif

/* 800C6B5C.CPP */
#if defined(VERSION_DE) || defined(VERSION_US) || defined(VERSION_US_REV1)
/* ROM-grounded data: src/k_ActionUpdatebreakableproximityFourWords_ActionUpdatebreakableproximity.c */
const float k_ActionUpdatebreakableproximityFourWords[1] = {
    4.0f,
};
#endif
#if defined(__has_include)
#endif
/* end of guest layout checks */
