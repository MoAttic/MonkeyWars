/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The bosses of all additive packs: every data/<pack>/bosses/<id>.json that is whole, whose arena a pack holds and whose
 * body a pack holds. A file that breaks a rule is left out with its reason on stderr, and the rest of its pack still loads.
 */
#ifndef BOSS_CATALOG_H
#define BOSS_CATALOG_H

#include <stddef.h>

#include "motech/pack.h"
#include "trials/boss_spec.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Reads the bosses after the packs are mounted, in place of those it held.
 * @param vfs The mounted VFS.
 * @return MOTECH_OK, also when a boss was left out, or MOTECH_ERR_NOMEM, which leaves none.
 */
int BossCatalog_Open(MoTechVfs *vfs);

/** Drops every boss. Call it before the packs close. */
void BossCatalog_Close(void);

/**
 * Gives a boss, in the order of the names.
 * @return The boss, which stands until the catalog opens again or closes, or nullptr past the last one.
 */
const BossSpec *BossCatalog_At(size_t place);

/** Finds a boss by "<pack>:<id>". @return The boss, or nullptr. */
const BossSpec *BossCatalog_Find(const char *name);

/** Tells whether a boss is a mini-boss. @return False also for no such boss. */
bool BossCatalog_IsMini(const char *name);

/** Gives the character number of the body of a boss by its name, or -1 for no such boss. */
int BossCatalog_Body(const char *name);

/** Gives the level of the arena of a boss by its name, or -1 for no such boss. */
int BossCatalog_Level(const char *name);

#ifdef __cplusplus
}
#endif

#endif
