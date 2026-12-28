/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The packs a dedicated server mounts. They pass the same checks as in the game, so a
 * server numbers the arenas and the fighters of the packs as its clients do.
 */
#ifndef SV_CONTENT_H
#define SV_CONTENT_H

#include "motech/pack.h"

/**
 * Mounts the game pack, the additive packs and the mod, and gives the match commands the names they
 * hold.
 *
 * @param vfs The empty file system.
 * @param user The user folder.
 * @param game_id The game whose packs to mount.
 * @param mod Folder name of the mod, empty for none.
 * @return MOTECH_OK, or the status of the refused mount.
 */
[[nodiscard]] int Sv_ContentMount(MoTechVfs *vfs, const char *user, const char *game_id,
                                  const char *mod);

#endif
