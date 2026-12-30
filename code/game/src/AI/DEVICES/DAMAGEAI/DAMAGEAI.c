#include <math.h>
#include "PORT/GAME_AUDIO.H"
#include "include_asm.h"
#include "WEAPONS/ACTOR_REQUESTACTORSTATE.H"
#include "COMMON/ANIMATIONTRIGGERDEFINITION.H"
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/WORLD.H"
#include "COMMON/OBJRECAT30.H"

/* Applies a hit to a damageable actor: when its definition takes the hit (flag 1 for hits without bit
   0x200, flag 2 for hits with it) it lowers the behavior health by the damage, not below zero, turns the
   remaining percentage into the damage stage with the lowest threshold above it to set the action timer,
   action duration and team byte, and requests an actor state (kind 2 when the definition has flag 0x40,
   else 1) once the health reaches zero. */
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/ANIMATIONTRIGGERDEFINITION.H"
#include "COMMON/GAMEPLAY_REACTIONS.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "AI/DEVICES/DAMAGEAI/DAMAGEAI.H"







void DamageAI_ApplyHitEuropeanExtended(LevelActor *obj, struct Dest *health, CDamageInfo *hit)
{
    s32 canHit = 0;
    s32 flags;
    s32 remaining;
    u8 percent;
    u8 best;
    s32 bestIndex;
    s32 i;
    s32 kind;
    Damage *damage;

    flags = ((struct Descriptor *)(obj->definition))->damage.flags;
    damage = &((struct Descriptor *)(obj->definition))->damage;
    bestIndex = canHit;
    if (((u32)flags & 1U) != 0U) {
        canHit = ((u32)hit->flags & 0x200U) == 0U;
    }
    if (((u32)flags & 2U) != 0U && ((u32)hit->flags & 0x200U) != 0U) {
        canHit = 1;
    }
    if (canHit) {
        remaining = health->health - hit->m_Hits;
        if (remaining < 0) {
            remaining = 0;
        }
        best = 100;
        health->health = remaining;
        /* A definition without health would divide by zero, and a healing hit would leave the byte's range. */
        percent = health->maxHealth > 0
                      ? (u8)(fminf(((f32)remaining / (f32)health->maxHealth) * 100.0f, 100.0f))
                      : 0U;
        for (i = 0; i < 4; i++) {
            if (damage->threshold[i] < best && damage->threshold[i] != 0 &&
                percent < damage->threshold[i]) {
                best = damage->threshold[i];
                bestIndex = i;
            }
        }
        health->actionTimer = damage->model[bestIndex];
        health->actionDuration = damage->time[bestIndex];
        obj->team = (s8)damage->model[bestIndex];
        if (health->health == 0) {
            kind = 1;
            if (((u32)((struct Descriptor *)(obj->definition))->damage.flags & 0x40U) != 0U) {
                kind = 2;
            }
            Actor_RequestActorState(obj, health, kind);
        }
    }
}





extern s32 Rumble_TestActorStateBit(void *, void *);


/** Initialize the dest record's vtable-like fields from source's flag byte. */
void DamageAI_InitializeDispatch(LevelActor *source, Dest *dest) {
    dest->table = &g_damageDispatchTable;
    dest->enter = DamageAI_InvokeOwnerCallback;
    dest->draw = Device_DrawSpawnedModel;
    dest->hit = DamageAI_ApplyHitEuropeanExtended;
    dest->actionTimer = 0;
    /* The render pass is a signed byte: widen its sign by hand. */
    const u8 pass = (u8)source->renderPass;
    dest->actionDuration = pass >= 128U ? (s32)pass - 256 : (s32)pass;
}

void DamageAI_RequestCurrentActorState(LevelActor *actor, struct Dest *requestContext) {
    if (Rumble_TestActorStateBit(&g_world, actor) == 1) {
        Actor_RequestActorState(actor, requestContext, 1);
    } else {
        Actor_RequestActorState(actor, requestContext, 0);
        actor->flags = (s32)((u32)actor->flags | 0x10000U);
    }
}

void DamageAI_InvokeOwnerCallback(struct LevelActor *callbackContext, Dest *callbackOwner) {
    StateEntry *obj = ((StateEntry *)(callbackOwner->entry));
    if (obj != 0) {
        if (obj->update != 0) {
            obj->update(callbackContext, callbackOwner);
        }
    }
}

/** Return the nested record's field, or a fallback constant when zero. */
int DamageAI_GetActivationSound(struct LevelActor *owner, struct Dest *unusedBehavior) {
    (void)unusedBehavior;
    int activationSound = (((Hold5324 *)(((LevelActor *)owner)->definition)))->r.sound;
#line 250
    if (activationSound != 0) {
        return activationSound;
    }
    return 21300;
}

int DamageAI_GetActivationMode(struct LevelActor *actor, struct Dest *unusedBehavior) {
    (void)unusedBehavior;
    return ((Hold54E0 *)(((LevelActor *)actor)->definition))->r.activationMode;
#line 258
}

void DamageAI_ActivateActor(LevelActor *actor, Dest *activationContext) {
    s32 mode;
    Rec5324 *rec;
    Shared_World *pFlag;

    rec = &((Hold5324 *)(actor->definition))->r;
#line 266
    pFlag = &g_world;
    Rumble_SetActorStateBit(pFlag, actor, 1);
    Link_DispatchActorLinks(actor, 0x40000, actor);
    if (activationContext->health == 0) {
        actor->flags = (s32)((u32)actor->flags & ~0x10000U);
    }
    if (rec->activationMode == 0) {
        actor->flags = (s32)((u32)actor->flags & ~0x2100U);
    }
    mode = pFlag->mode;
    if (mode == 4) {
        if (rec->soundId != -1) {
            G_SoundAt((uint32_t)rec->soundId, actor->position0, -1);
        }
        if (rec->spawnEffectKind != -1) {
            Triple effectPosition;
            __builtin_memcpy(&effectPosition, &actor->position0, sizeof effectPosition);
            Barrel_SpawnActorEffect(actor, rec->spawnEffectKind, effectPosition, 0);
        }
        Barrel_SpawnFlaggedEffects((struct SharedPlayer *)actor, (s32 *)activationContext, 4, rec->primaryEffectMask, rec->secondaryEffectMask);
        /* Fx_RecycleOwnerParticles unlinks the walker by the object pointer. */
        Fx_RecycleOwnerParticles((struct RibbonWorld *)(void *)&g_actorParticleScene, actor);
#line 288
        if (pFlag->mode != mode) {
            goto block_10;
        }
    } else {
block_10:
        actor->flags = (s32)(((u32)actor->flags & ~0x100U) | 0x08000000U);
    }
}

/** Clear two flags when the controlling byte and nested flag are set. */
void DamageAI_ClearCollisionFlagsOnHit(LevelActor *breakableHitContext, struct Dest *hitState) {
    char *nested = ((char *)(breakableHitContext->definition));
#line 300
    if (hitState->busy != 0 &&
        ((u32)((struct Descriptor *)(void *)nested)->damage.flags & 0x4U) != 0U) {
        breakableHitContext->flags = (s32)((u32)breakableHitContext->flags & ~0x2100U);
    }
}

/** Return the word at offset 0x40 through the pointer stored at offset 0x18. */
int DamageAI_GetDefinitionValue(struct LevelActor *object, struct Dest *unusedBehavior) {
    (void)unusedBehavior;
    return (((struct Access_s32_40 *)(((LevelActor *) object)->definition)))->field;
#line 312
}
