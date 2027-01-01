/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The catalog of the items a Trials run carries: what each kind is called, the model it wears in the arena and on the page of
 * the items, and the pickup of the arenas it works as. Every page, drop and effect of an item reads this alone.
 */
#ifndef TRIALS_TRIALS_ITEMS_H
#define TRIALS_TRIALS_ITEMS_H

#include "TYPES.H"
#include "trials/trials_run.h"

/** One kind of item. */
typedef struct TrialsItemLook {
    const char *name;    /* on the pages */
    const char *message; /* as a player of the run picks it up */
    s32 model;
    s32 pickup;          /* the pickup that holds the same, whose sound it makes */
    f32 size, drop;      /* on the page: the scale, and the grid cells it stands below the middle of its square */
} TrialsItemLook;

/**
 * Finds how a kind of item looks. The ally and the reroll have no model of their own, so each borrows a head of the arena page, and the
 * ultra health has none that shows, so it wears the large medical pack. A pickup has its origin at its foot, a head in its middle.
 * @param item The item, not TRIALS_NO_ITEM.
 * @return Its row.
 */
static inline const TrialsItemLook *TrialsItem_Look(TrialsItem item) {
    static const TrialsItemLook looks[TRIALS_ITEMS] = {
        [TRIALS_ITEM_ALLY] = {"ALLY", "Ally added to items", 3751, 3033, 0.022f, -2.0f},
        [TRIALS_ITEM_SUPPLY] = {"SUPPLY", "Supply added to items", 3033, 3033, 0.028f, 12.0f},
        [TRIALS_ITEM_REROLL] = {"REROLL", "Reroll added to items", 3750, 3033, 0.022f, -2.0f},
        [TRIALS_ITEM_BULLETS] = {"BULLET ROUNDS", "Bullets added to items", 3014, 3014, 0.028f, 8.7f},
        [TRIALS_ITEM_ENERGY] = {"ENERGY ROUNDS", "Energy added to items", 3012, 3012, 0.028f, 10.8f},
        [TRIALS_ITEM_EXPLOSIVES] = {"EXPLOSIVE ROUNDS", "Explosives added to items", 3016, 3016, 0.028f, 8.7f},
        [TRIALS_ITEM_ULTRA_HEALTH] = {"ULTRA HEALTH", "Ultra health added to items", 1723, 1704, 0.049f, 8.8f}};
    return &looks[item];
}

#endif
