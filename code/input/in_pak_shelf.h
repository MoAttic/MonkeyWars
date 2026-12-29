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

/** The most paks a listing holds, and the room of a path with its end mark. */
enum { IN_PAK_SHELF_FILES = 64, IN_PAK_SHELF_PATH = 512 };

/** One pak of the shelf. */
typedef struct IN_PakShelfFile {
    char path[IN_PAK_SHELF_PATH];
} IN_PakShelfFile;

/**
 * Opens the shelf. A slot that was never given a pak takes the one of the first player, and the first player a pak of the
 * shelf. A slot that was unplugged stays so. IN_PakInit has run and the saved settings are read.
 * @param registry The cvar registry of the engine.
 * @param fs The file seam of the card store.
 * @param folder The folder of the paks, made when it is missing.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a missing argument or a folder too long, or the error of the folder or a cvar.
 */
int IN_PakShelfOpen(MoTechCvarRegistry *registry, const MoTechFs *fs, const char *folder);

/**
 * Lists the paks of the shelf by name.
 * @param out Receives the paks.
 * @param capacity Room in out, at most IN_PAK_SHELF_FILES are listed.
 * @return How many there are, MOTECH_ERR_INVALID for a shelf that is not open, or the error of the folder.
 */
int IN_PakShelfList(IN_PakShelfFile *out, int capacity);

/**
 * Gives the pak in the controller of a player.
 * @param player Zero based player.
 * @return Its path, empty for a player who has none.
 */
const char *IN_PakShelfPath(int player);

/**
 * Puts another pak in the controller of a player. Other players may have it in theirs. The one that was in is saved first, and
 * it stays in when the other cannot be used.
 * @param player Zero based player.
 * @param path The path of the pak. A path with no file becomes a new blank pak.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a bad argument, MOTECH_ERR_IO when the pak that was in cannot be saved, or
 *         MOTECH_ERR_FORMAT for a file that is no usable pak.
 */
int IN_PakShelfPlug(int player, const char *path);

/**
 * Takes the pak out of the controller of a player. The pak is saved first and stays on the shelf.
 * @param player Zero based player.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a bad player or a shelf that is not open, MOTECH_ERR_IO when the pak cannot be
 *         saved, or the refusal of the cvar.
 */
int IN_PakShelfUnplug(int player);

#ifdef __cplusplus
}
#endif

#endif
