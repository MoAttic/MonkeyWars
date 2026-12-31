/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module What the two halves of the shelf share. pack_shelf_switch.c holds the switches of the additive packs, which the server
 * links too. pack_shelf.c holds the list, which needs the mods and with them the window library.
 */
#ifndef PACK_SHELF_INTERNAL_H
#define PACK_SHELF_INTERNAL_H

#include "motech/cvar.h"

/** Gives the registry of Pack_ShelfBind, nullptr for none. */
MoTechCvarRegistry *Pack_ShelfSettings(void);

/** Tells whether Pack_ShelfLock holds the packs. */
bool Pack_ShelfLocked(void);

#endif
