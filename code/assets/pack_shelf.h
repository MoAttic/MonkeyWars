/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The installed packs and mods that the player turns on and off. An additive pack has a switch of its own
 * (motech/pack_switch.h), and of the mods below mods/ the one in fs_game is on. Both are saved settings, and no file of a pack
 * is touched. The list holds what stands on the disk and never a mode that the game has built in.
 */
#ifndef PACK_SHELF_H
#define PACK_SHELF_H

#include <stdbool.h>
#include <stddef.h>

#include "motech/cvar.h"

#ifdef __cplusplus
extern "C" {
#endif

/** One entry of the list. */
typedef struct Pack_ShelfEntry {
    const char *title;
    bool on; /* what the player chose, which the next reload takes */
} Pack_ShelfEntry;

/** Told when the switch of a pack was turned, here or at the console, so that the packs reload. */
typedef void (*Pack_ShelfChangedFn)(void *user);

/**
 * Makes the additive packs follow the saved switches. Call it before the packs mount.
 * @param cvars The registry, which outlives the shelf. nullptr lets go of the last one, and a pack read later is on.
 * @param changed Told of each turn, nullptr for nobody.
 * @param user Handed to changed.
 */
void Pack_ShelfBind(MoTechCvarRegistry *cvars, Pack_ShelfChangedFn changed, void *user);

/**
 * Holds every pack in the state it stands in, for a match whose fighters and weapons may be those of a pack.
 * @param locked True while such a match plays.
 */
void Pack_ShelfLock(bool locked);

/**
 * Gives an entry of the list: the additive packs in their order, then the mods by id.
 * @param index From 0.
 * @param out Receives the entry.
 * @return False past the end.
 */
bool Pack_ShelfAt(size_t index, Pack_ShelfEntry *out);

/**
 * Turns an entry on or off. A mod that goes on takes the place of the one before it.
 * @param index From 0.
 * @param on What the player chose.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND past the end, MOTECH_ERR_UNSUPPORTED while the shelf is locked, or the refusal of the
 *         registry.
 */
int Pack_ShelfTurn(size_t index, bool on);

/**
 * Puts the switches back to what stands after a reload, which leaves a pack as it is during a match and one that cannot stand
 * beside another pack off.
 * @return True when a switch went back, so the settings are to be saved again.
 */
bool Pack_ShelfFollow(void);

#ifdef __cplusplus
}
#endif

#endif
