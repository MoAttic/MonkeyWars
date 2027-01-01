/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The shelf of Controller Paks: the folder of card files the paks of the players come from. One pak can be in the
 * controllers of several players, who then share one card (in_pak.h). A player who plays unplugged has none, and nothing is
 * read or written for that player.
 */
#ifndef IN_PAK_SHELF_H
#define IN_PAK_SHELF_H

#include <stdbool.h>
#include <stddef.h>

#include "motech/cvar.h"
#include "motech/fs.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The room of the path of a pak with its end mark. */
enum { IN_PAK_SHELF_PATH = 512 };

/**
 * Opens the shelf. A slot that was never given a pak takes the one of the first player, and the first player a pak of the
 * shelf. The first player always has one. Another slot that was unplugged stays so. IN_PakInit has run and the saved settings are read.
 * @param registry The cvar registry of the engine.
 * @param fs The file seam of the card store.
 * @param folder The folder of the paks, made when it is missing.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a missing argument or a folder too long, or the error of the folder or a cvar.
 */
int IN_PakShelfOpen(MoTechCvarRegistry *registry, const MoTechFs *fs, const char *folder);

/**
 * Gives the pak in the controller of a player.
 * @param player Zero based player.
 * @return Its path, empty for a player who has none.
 */
const char *IN_PakShelfPath(int player);

#ifdef __cplusplus
}
#endif

#endif
