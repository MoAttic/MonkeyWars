/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The content header of the packs that are mounted now, with one digest of the gameplay files and one of the
 * cosmetic files of each. qcommon/com_content.h holds the header, its text and the comparison.
 */
#ifndef PACK_MANIFEST_H
#define PACK_MANIFEST_H

#include <stddef.h>

#include "qcommon/com_content.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Tells whether a pack file only changes how the game looks or sounds. Every file that is not known to do only that is a
 * gameplay file, so a new kind of file is checked until someone lists it here.
 * @param path The path of the file in its pack.
 * @param pack_id The additive pack that the path belongs to, nullptr for a path of the game.
 * @return true for textures, images, fonts, sounds, music, interface data and the light and sky of a level.
 */
bool Pack_PathCosmetic(const char *path, const char *pack_id);

/**
 * Builds the content header of this program and what it has mounted. Editions, the active mod and the overrides count with
 * the files that win in each, and a loose file that the game cannot read counts for nothing. It reads and hashes every
 * mounted file, so it runs for a join, a recording or a diagnosis and never in a frame. Call it on the thread that mounts
 * and reloads the packs.
 * @param out Receives the header, which Com_ContentFree releases. It is empty after a failure. strict is false.
 * @param why Receives the reason of a failure.
 * @param capacity Size of why.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND when nothing is mounted, MOTECH_ERR_NOMEM, or the status of a file that cannot be
 * read.
 */
int Pack_ContentManifest(Com_ContentManifest *out, char *why, size_t capacity);

/**
 * Finds the active mod when it changes the rules: it holds at least one file that is not cosmetic. It lists the files of the mod
 * and reads none. Call it on the thread that mounts and reloads the packs.
 * @return The mod id, valid until the next reload, or nullptr for no mod and for a cosmetic one. A mod whose files cannot be
 * listed counts as one that changes the rules.
 */
const char *Pack_GameplayMod(void);

#ifdef __cplusplus
}
#endif

#endif
