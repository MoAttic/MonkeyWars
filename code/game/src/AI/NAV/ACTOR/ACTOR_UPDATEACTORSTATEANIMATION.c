#include "include_asm.h"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "COMMON/FIELD_VEC_B0.H"
#include "COMMON/TRIPLE.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "WEAPONS/ACTOR_REQUESTACTORSTATE.H"


extern s32 Defs_IsAddressInCodeRanges(int StateCallback);
extern s32 Defs_IsAddressInStaticRanges(u32);
#include "COMMON/GOBJINST_ANIMATION_KIND.H"
extern s32 Gobjinst_ChooseAnimationVariant(void *, s32, s32);


void Actor_UpdateActorStateAnimation(Source110 *src, Dest *dst) {
    StateEntry *entry;
    StateCallback callback;
    f32 factor;
#if __SIZEOF_POINTER__ > 4
    s32 raw_kind = 0;
    s32 native_callback = 0;
#endif

#if __SIZEOF_POINTER__ > 4
    entry = GUEST_GET(dst->entry, StateEntry *);
#else
#line 21
    entry = dst->entry;
#endif
#line 22
    if (entry != 0) {
        if (dst->old_state != dst->state) {
            if (entry->scale >= 0.0f) {
                dst->entry_scale = entry->scale;
            }
            dst->old_entry_flags = dst->entry_flags;
            dst->entry_flags = entry->flags;
            src->state_changed = 0;
#if __SIZEOF_POINTER__ > 4
            callback = GUEST_GET_CB(entry->callback, StateCallback);
            native_callback = callback != 0;
            /* A word that is no callback token is an animation kind in the static data (the fire states hold one).
               The token resolver answers NULL for it, which left the state with no animation and no fire effect. */
            if (callback == 0) {
                const u32 kind_word = GUEST_GET_WORD(entry->callback);
                if (kind_word != 0 && Defs_IsAddressInStaticRanges(kind_word) != 0)
                    callback = (StateCallback)n64c_guest_pointer(kind_word);
                else
                    raw_kind = (s32)kind_word; /* any other nonzero word is the kind itself, as the 32 bit build reads it */
            }
#else
#line 30
            callback = entry->callback;
#endif
#line 31
#if __SIZEOF_POINTER__ > 4
            /* The kind a state picks is an integer. It lives in its own variable: a pointer read with GUEST_WORD
               maps a small integer to 0. A callback returns it in the low word, the static kind list answers a s16. */
            if (callback != 0 || raw_kind != 0) {
                s32 kind;
                if (callback == 0) {
                    kind = raw_kind;
                } else if (native_callback) {
                    /* A token the resolver answered names native text, which lies in no guest code range: the 32 bit
                       build calls the function there, so does this one (it took the token as the kind otherwise). */
                    kind = (s32)(__UINTPTR_TYPE__)callback(src, dst);
                } else if (Defs_IsAddressInStaticRanges(GUEST_WORD(u32, callback)) != 0) {
                    kind = (s32)Gobjinst_ChooseAvailableAnimationKind(src, (s16 *)callback, dst->state_result);
                } else {
                    kind = GUEST_WORD(s32, callback);
                }
                if (kind != 0) {
                    if (kind != -1) {
                        dst->state_result = Gobjinst_ChooseAnimationVariant(src, kind, dst->state_result);
                        dst->result = (s16)kind;
#else
            if (callback != 0) {
                if (Defs_IsAddressInCodeRanges(GUEST_TOKEN(unsigned int, callback)) != 0) {
                    callback = callback(src, dst);
#line 34
                } else if (Defs_IsAddressInStaticRanges((u32)callback) != 0) {
#line 35
                    callback = (StateCallback)Gobjinst_ChooseAvailableAnimationKind(src, (s16 *)callback, dst->state_result);
                }
                if (callback != 0) {
                    if (callback != (StateCallback)-1) {
#line 39
                        dst->state_result = Gobjinst_ChooseAnimationVariant(src, (s32)callback, dst->state_result);
                        dst->result = (s16)callback;
#endif
#line 41
                        if (src->current_state == dst->state_result) {
                            src->limit = 0.0f;
                        }
                    }
                    dst->count = 0;
                    dst->flags &= ~1U;
                }
            }
            dst->old_state = (u8)dst->state;
        } else if ((dst->state_result == -1) || (dst->result == -1)) {
            dst->count++;
            dst->flags |= 1;
        } else if (src->current_state == dst->state_result) {
            if (!(dst->flags & 1)) {
                s32 difference = src->counter - entry->threshold;
                double converted = difference;
                if (difference < 0) {
                    converted += g_actorAnimationUnsignedConversionBias;
                }
                if ((f32)converted <= src->limit) {
                    dst->count++;
                    dst->flags |= 1;
                }
            }
            if (src->state_changed != 0) {
                src->state_changed = 0;
                if (!(dst->flags & 1)) {
                    dst->count++;
                }
                dst->flags &= ~1U;
            }
        }

        if (dst->entry_flags & 0x10) {
            factor = dst->entry_scale;
        } else {
            factor = dst->scale * dst->entry_scale;
        }
        g_frameElapsedTime *= factor;
        Gobjinst_RequestAnimationIndex(src, dst->state_result, (dst->entry_flags >> 5) & 1);
        if ((dst->state_result != -1) && (src->previous_state != dst->state_result)) {
            dst->count = 0;
            dst->flags &= ~1U;
            src->state_changed = 0;
        }
        if (src->flags & 0x08000000) {
            dst->count++;
        }
    }
}

#include "COMMON/WORLD.H"
#include "COMMON/WORLD.H"
extern void Barrel_StopActorLoopingSound(void *, void *);

s32 Actor_RequestActorState(void *actor, void *stateController, s32 action) {
    struct ActorStateTable *node;
    StateEntry *entry;
    StateEntry *scan;
    s32 flags;

    if (g_world.mode == 2) {
        return 1;
    }
    if (g_world.mode == 4) {
        ((Source110 *)actor)->flags |= 0x100;
    }

    ((Dest *)stateController)->requestedState = ((Dest *)stateController)->state;
    ((Source110 *)actor)->animationChanged = 1;
    ((Source110 *)actor)->stateChanged = 1;
#if __SIZEOF_POINTER__ > 4
    if ((GUEST_GET_WORD(((Dest *)stateController)->entry)!= 0) && (((Dest *)stateController)->state == action)) {
#else
#line 112
    if ((((Dest *)stateController)->entry != 0) && (((Dest *)stateController)->state == action)) {
#endif
#line 113
        return 1;
    }

#if __SIZEOF_POINTER__ > 4
    node = GUEST_GET(((Dest *)stateController)->table, struct ActorStateTable *);
#else
#line 116
    node = ((Dest *)stateController)->table;
#endif
#line 117
    entry = 0;
    ((Dest *)stateController)->state = action;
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
#if __SIZEOF_POINTER__ > 4
            node = GUEST_GET(node->next, struct ActorStateTable *);
#else
#line 133
            node = node->next;
#endif
#line 134
        }
    }

    if (entry == 0) {
        return 0;
    }

#if __SIZEOF_POINTER__ > 4
    GUEST_SET(((Dest *)stateController)->entry, entry);
#else
#line 141
    ((Dest *)stateController)->entry = entry;
#endif
#line 142
    ((Source110 *)actor)->renderFlags &= 0x1F80007F;
    if ((((Source110 *)actor)->flags & 0x08000000) == 0) {
        ((Dest *)stateController)->count = 0;
        ((Dest *)stateController)->flags &= ~1U;
    }
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(((Dest *)stateController)->sound)!= 0) {
#else
#line 147
    if (((Dest *)stateController)->sound != 0) {
#endif
#line 148
        Barrel_StopActorLoopingSound(actor, stateController);
    }
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(entry->enter)!= 0) {
#else
#line 150
    if (entry->enter != 0) {
#endif
#line 151
#if __SIZEOF_POINTER__ > 4
        GUEST_GET_CB(entry->enter, void (*)(struct Source110 *, struct Dest *))(actor, stateController);
#else
#line 151
        entry->enter(actor, stateController);
#endif
#line 152
    }
    flags = entry->flags;
    ((Dest *)stateController)->entry_flags = flags;
    if (flags & 4) {
        ((Source110 *)actor)->velocity.x = 0;
        ((Source110 *)actor)->velocity.y = 0;
        ((Source110 *)actor)->velocity.z = 0;
    }
    return ((Dest *)stateController)->state == action;
}
