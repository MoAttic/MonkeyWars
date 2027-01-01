/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The states of an actor and the tables that hold them. Each state names where its animation comes from, so the
 * game never has to tell a function from a list by its address: a linker may put both in one executable segment.
 */
#ifndef COMMON_ACTOR_STATE_TABLE_H
#define COMMON_ACTOR_STATE_TABLE_H

#include "COMMON/CALLBACK_TYPES.H"
#include "TYPES.H"

struct CCollisionInfo2_t;

/** Where the animation kind of a state comes from. */
typedef enum StateAnimationSource {
    STATE_ANIMATION_KIND,    /* the kind itself, 0 for a state that leaves the animation alone */
    STATE_ANIMATION_CHOICES, /* one of a weighted list */
    STATE_ANIMATION_PICK,    /* the answer of a function */
} StateAnimationSource;

/** The animation of a state: its source, and the one member that the source names. */
typedef struct StateAnimation {
    StateAnimationSource source;
    union {
        s32 kind;
        const s16 (*choices)[2]; /* pairs of a kind and its weight, ended by the kind -1 */
        ActorAnimationCallback *pick;
    } from;
} StateAnimation;

#define STATE_ANIMATION_KIND_OF(number) {.source = STATE_ANIMATION_KIND, .from.kind = (number)}
#define STATE_ANIMATION_CHOICES_OF(list) {.source = STATE_ANIMATION_CHOICES, .from.choices = (list)}
#define STATE_ANIMATION_PICK_OF(function) {.source = STATE_ANIMATION_PICK, .from.pick = (function)}

typedef struct StateEntry {
    s32 id;
    ActorStateCallback *enter;
    ActorStateCallback *update;
    struct CCollisionInfo2_t *collision; /* the response the actor moves with in this state */
    StateAnimation animation;
    f32 scale;
    s32 threshold;
    u32 flags;
} StateEntry;

/** The row that ends the entries of a table. Every table has one, also a table without states. */
#define STATE_ENTRY_END {.id = -1}

/** The states of one kind of actor. A state that the entries lack is looked up in the next table. */
typedef struct ActorStateTable {
    const struct ActorStateTable *next;
    const StateEntry *entries;
} ActorStateTable;

extern const ActorStateTable g_actionEnterDispatchTable;
extern const ActorStateTable g_actionMotionDispatchTable;
extern const ActorStateTable g_damageDispatchTable;
extern const ActorStateTable g_movingMotionDispatchTable;
extern const ActorStateTable g_packWeaponStates;
extern const ActorStateTable g_spawnActorDispatchTable;
extern const ActorStateTable g_triggeredMotionDispatchTable;
extern const ActorStateTable g_turretDispatchTable;
extern const ActorStateTable g_weaponFireStateCallbackTable;

#endif
