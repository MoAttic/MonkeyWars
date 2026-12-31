#include "COMMON/LEVEL_ACTOR.H"
#include "include_asm.h"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "COMMON/FIELD_VEC_B0.H"
#include "COMMON/TRIPLE.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "WEAPONS/ACTOR_REQUESTACTORSTATE.H"


#include "COMMON/GOBJINST_ANIMATION_KIND.H"
#include "AI/NAV/ACTOR/ACTOR_UPDATEACTORSTATEANIMATION.H"
extern int Defs_IsAddressInStaticRanges(uintptr_t);
extern int Defs_IsAddressInCodeRanges(uintptr_t);
extern s32 Gobjinst_ChooseAnimationVariant(void *, s32, s32);


/* The animation kind an entry names: a number, a function that picks one or a list of choices. */
static s32 Actor_EntryAnimationKind(LevelActor *src, Dest *dst, const StateEntry *entry) {
    const uintptr_t animation = (uintptr_t)entry->callback;

    if (animation <= UINT16_MAX || animation == UINTPTR_MAX) {
        return (s16)animation;
    }
    if (Defs_IsAddressInCodeRanges(animation)) {
        return ((ActorAnimationCallback *)entry->callback)(src, dst);
    }
    if (Defs_IsAddressInStaticRanges(animation)) {
        return Gobjinst_ChooseAvailableAnimationKind(src, entry->callback, dst->state_result);
    }
    __builtin_trap();
}

static void Actor_EnterEntry(LevelActor *src, Dest *dst, const StateEntry *entry) {
    if (entry->scale >= 0.0f) {
        dst->entry_scale = entry->scale;
    }
    dst->old_entry_flags = dst->entry_flags;
    dst->entry_flags = entry->flags;
    src->currentTrack.blending = 0;
    const s32 kind = entry->callback ? Actor_EntryAnimationKind(src, dst, entry) : 0;
    if (kind != 0) {
        if (kind != -1) {
            dst->state_result = (s8)Gobjinst_ChooseAnimationVariant(src, kind, dst->state_result);
            dst->result = (s16)kind;
            if (src->currentTrack.current == dst->state_result) {
                src->currentTrack.time = 0.0f;
            }
        }
        dst->busy = 0;
        dst->flags &= ~1U;
    }
    dst->old_state = dst->state;
}

/* Counts the loops of the running animation: at the entry's mark before the end, and at each restart. */
static void Actor_WatchAnimationEnd(LevelActor *src, Dest *dst, const StateEntry *entry) {
    if (!(dst->flags & 1U)) {
        const s32 difference = (s16)src->currentTrack.frames - entry->threshold;
        double converted = difference;
        if (difference < 0) {
            converted += g_actorAnimationUnsignedConversionBias;
        }
        if ((f32)converted <= src->currentTrack.time) {
            dst->busy++;
            dst->flags |= 1U;
        }
    }
    if (src->currentTrack.blending != 0) {
        src->currentTrack.blending = 0;
        if (!(dst->flags & 1U)) {
            dst->busy++;
        }
        dst->flags &= ~1U;
    }
}

/** Advances the state of an actor and returns the frame step at the pace of that state, for the animation to take. */
f32 Actor_UpdateActorStateAnimation(LevelActor *src, Dest *dst, f32 frameStep) {
    const StateEntry *entry = ((const StateEntry *)(dst->entry));

    if (entry != 0) {
        if (dst->old_state != dst->state) {
            Actor_EnterEntry(src, dst, entry);
        } else if ((dst->state_result == -1) || (dst->result == -1)) {
            dst->busy++;
            dst->flags |= 1U;
        } else if (src->currentTrack.current == dst->state_result) {
            Actor_WatchAnimationEnd(src, dst, entry);
        }

        if (dst->entry_flags & 0x10U) {
            frameStep *= dst->entry_scale;
        } else {
            frameStep *= dst->scale * dst->entry_scale;
        }
        Gobjinst_RequestAnimationIndex(src, dst->state_result, (s32)((dst->entry_flags >> 5U) & 1U));
        if ((dst->state_result != -1) && (src->currentTrack.next != dst->state_result)) {
            dst->busy = 0;
            dst->flags &= ~1U;
            src->currentTrack.blending = 0;
        }
        if ((u32)src->flags & 0x08000000U) {
            dst->busy++;
        }
    }
    return frameStep;
}

#include "COMMON/WORLD.H"
#include "COMMON/WORLD.H"
extern void Barrel_StopActorLoopingSound(void *, void *);

s32 Actor_RequestActorState(void *actor, void *stateController, s32 action) {
    struct ActorStateTable *node;
    StateEntry *entry;
    StateEntry *scan;
    u32 flags;

    if (g_world.mode == 2) {
        return 1;
    }
    if (g_world.mode == 4) {
        ((LevelActor *)actor)->flags = (s32)((u32)((LevelActor *)actor)->flags | 0x100U);
    }

    ((Dest *)stateController)->requestedState = ((Dest *)stateController)->state;
    ((LevelActor *)actor)->currentTrack.active = 1;
    ((LevelActor *)actor)->previousTrack.active = 1;
    if ((((uintptr_t)(((Dest *)stateController)->entry))!= 0) && (((Dest *)stateController)->state == action)) {
#line 113
        return 1;
    }

    node = ((struct ActorStateTable *)(((Dest *)stateController)->table));
#line 117
    entry = 0;
    ((Dest *)stateController)->state = (s8)action;
    ((Dest *)stateController)->stateTimer = 0;
    while (node != 0) {
        scan = node->entries;
        if (scan->id != -1) {
            while (scan->id != -1) {
                if (scan->id == action) {
                    entry = scan;
                    node = 0;
                    break;
                }
                scan = scan + 1;
            }
        }
        if (node != 0) {
            node = node->head.next;
#line 134
        }
    }

    if (entry == 0) {
        return 0;
    }

    ((((Dest *)stateController)->entry) = (entry));
#line 142
    ((LevelActor *)actor)->renderFlags = (s32)((u32)((LevelActor *)actor)->renderFlags & 0x1F80007FU);
    if (((u32)((LevelActor *)actor)->flags & 0x08000000U) == 0) {
        ((Dest *)stateController)->busy = 0;
        ((Dest *)stateController)->flags &= ~1U;
    }
    if (((uintptr_t)(((Dest *)stateController)->sound))!= 0) {
#line 148
        Barrel_StopActorLoopingSound(actor, stateController);
    }
    if (entry->enter != 0) {
        entry->enter(actor, stateController);
    }
    flags = entry->flags;
    ((Dest *)stateController)->entry_flags = flags;
    if (flags & 4U) {
        ((LevelActor *)actor)->position1.x = 0;
        ((LevelActor *)actor)->position1.y = 0;
        ((LevelActor *)actor)->position1.z = 0;
    }
    return ((Dest *)stateController)->state == action;
}
