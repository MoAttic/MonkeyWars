/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The shelf of Controller Paks: the folder of card files the paks of the four controllers come from. Every controller
 * always has a pak in it. A slot with no path gets a pak of its own when the shelf opens, and a new or another pak takes the
 * place of the one that is in.
 */
#ifndef IN_PAK_SHELF_H
#define IN_PAK_SHELF_H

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
 * Opens the shelf and puts a pak in every slot that names none. IN_PakInit has run and the saved settings are read.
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
 * Finds the controller that has a pak in it.
 * @param path The path of the pak.
 * @return The zero based player, or -1 for a pak in no controller.
 */
int IN_PakShelfHolder(const char *path);

/**
 * Puts another pak in the controller of a player. The one that was in is saved first, and it stays in when the other cannot be
 * used.
 * @param player Zero based player.
 * @param path The path of the pak. A path with no file becomes a new blank pak.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a bad argument, MOTECH_ERR_CONTRACT for a pak that another controller has,
 *         MOTECH_ERR_IO when the pak that was in cannot be saved, or MOTECH_ERR_FORMAT for a file that is no usable pak.
 */
int IN_PakShelfPlug(int player, const char *path);

/**
 * Makes a new blank pak on the shelf and puts it in the controller of a player.
 * @param player Zero based player.
 * @return MOTECH_OK, or the errors of IN_PakShelfPlug.
 */
int IN_PakShelfCreate(int player);

#ifdef __cplusplus
}
#endif

#endif
