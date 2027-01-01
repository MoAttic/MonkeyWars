/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The files of each installed edition of the game. <user>/config/packs/<game_id>/<edition>.files lists what the pack of an
 * edition held when it was extracted, so that a later start can tell a file that is gone. A record also tells that the player
 * once had the edition.
 *
 * A pack with no record, or one of another extraction than its record, is recorded as it stands once it holds every file that
 * the game asks for. A file that a player adds or changes is never a fault.
 */
#ifndef INST_RECORD_H
#define INST_RECORD_H

#include <stdbool.h>
#include <stddef.h>

#include "packaging/native/inst.h"
#include "motech/pack_archive.h"


/** The installed pack of one edition beside the files it should hold. */
typedef struct {
    MoTechArchive *pk3;      /**< nullptr when the whole pack is gone. */
    char *text;         /**< What files points into. */
    const char **files; /**< Every path the pack should hold, each a path that motech_pack_path_valid takes below <edition>.pk3/. */
    size_t count;
} InstEdition;

/**
 * Opens the pack of an edition with the files it should hold. Writes the record of a whole pack that has none yet.
 * @param game The game.
 * @param user The user folder.
 * @param edition_id The edition.
 * @param out Receives the edition on MOTECH_OK. inst_edition_close frees it.
 * @return MOTECH_OK, also for a pack that is gone and has a record, MOTECH_ERR_NOT_FOUND for an edition that was never
 * installed, MOTECH_ERR_FORMAT for a pack or a record that cannot be read, or MOTECH_ERR_NOMEM.
 */
int inst_edition_open(const InstGame *game, const char *user, const char *edition_id, InstEdition *out);

/** Frees an edition. */
void inst_edition_close(InstEdition *edition);

/**
 * Tells whether the pack of an edition still holds each of its files.
 * @param game The game.
 * @param user The user folder.
 * @param edition_id The edition.
 * @return false for a pack that is gone, cannot be read or lacks a file.
 */
bool inst_edition_whole(const InstGame *game, const char *user, const char *edition_id);

/** Records the files of a pack that was extracted now, in place of what its edition held before. */
void inst_edition_renew(const InstGame *game, const char *user, const char *edition_id);

/**
 * Tells whether the player ever had an edition.
 * @param game The game.
 * @param user The user folder.
 * @return The first edition of the catalog that has a record, nullptr for none.
 */
const InstDump *inst_edition_recorded(const InstGame *game, const char *user);

#endif
