/* SPDX-License-Identifier: GPL-3.0-or-later */
/* What a pack brings against its cue table: the look at an additive pack before it is mounted. The game and the server take
 * the same look, so both accept and hide the same entries. */
#ifndef PACK_CUES_H
#define PACK_CUES_H

#include <stddef.h>

#include "assets/pack_additive.h"
#include "assets/pack_pickup.h"
#include "audio/s_cues.h"

/**
 * Names the owners of cues in a pack: its characters, its arenas, the looks of its pickups, its weapons and then the hidden
 * ones, whose rows are read over.
 * @param pack The pack.
 * @param pickups Its pickups, nullptr for a pack that brings none.
 * @param out Receives the source, whose owners point into both.
 * @return The owner array to free after the source, or nullptr when memory is gone.
 */
S_PackOwner *Pack_CueOwners(const Pack_Additive *pack, const Pack_PickupSet *pickups, S_PackSource *out);

/**
 * Hides each owner that data/<pack>/cue-table.json does not answer for and each character that misses a document. A table
 * that is wrong as a whole refuses the pack, and so does data/<pack>/pickups.json or a pickup without its sounds. No
 * character is loaded here: its first use does that. It is a Pack_AdditiveCheckFn.
 * @param user Unused.
 * @param packed The file system of the pack.
 * @param pack The pack.
 * @param why Receives the reason of a refusal.
 * @param capacity Size of why.
 * @return True when the pack may be mounted.
 */
bool Pack_EntriesCheck(void *user, const MoTechVfs *packed, const Pack_Additive *pack, char *why, size_t capacity);

#endif
