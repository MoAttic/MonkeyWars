/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The save file of one player: <user>/saves/<pak>.<identity>.save.json, a monkeywars.save/1 document. The Controller Pak
 * holds Turok: Rage Wars alone. This file holds everything else: the counts and the finished unlock steps of the packs, the
 * counts of the modes of the menus, the record of each mod that changes the rules, and for each Trials map the run to go on with,
 * the beaten bosses and the best scores.
 *
 * A player with no card has a save that lives in memory alone, as nothing else of such a player is kept either.
 */
#ifndef PLAYER_SAVE_H
#define PLAYER_SAVE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "assets/pack_additive.h"
#include "motech/fs.h"
#include "trials/trials_run.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The schema member of the document. */
#define PLAYER_SAVE_SCHEMA "monkeywars.save/1"

typedef struct PlayerSave PlayerSave;

/** One line of a score board: the higher score first, then the higher floor, then the older entry. */
typedef struct TrialsScore {
    int64_t score;
    int floor;
    bool done;
    uint64_t seed;
    int64_t when; /* seconds since 1970, UTC */
} TrialsScore;
enum { TRIALS_BOARD_ROWS = 10 };

/** The most bytes of the record of a mod. */
enum { PLAYER_RECORD_MOST = 1024 };

/**
 * Opens a save.
 * @param fs The file seam. It outlives the save.
 * @param path The file, or nullptr for a save in memory alone. A missing file is an empty save.
 * @param out Receives the save, which PlayerSave_Close frees.
 * @return MOTECH_OK, MOTECH_ERR_FORMAT for a file that is no monkeywars.save/1 document, or the error of the read. A refused file is
 *         left as it is, with the reason on stderr.
 */
int PlayerSave_Open(const MoTechFs *fs, const char *path, PlayerSave **out);

/** Frees a save, nullptr for none. What was not written is lost. */
void PlayerSave_Close(PlayerSave *save);

/** Writes the file in one step, and its folder when it is missing. A save in memory answers MOTECH_OK. */
int PlayerSave_Write(const PlayerSave *save);

/* ---- the packs ---------------------------------------------------------------------------------------------------- */

/**
 * Counts a finished match for a pack and finishes each step whose count is reached and whose step before is done.
 * @param save The save.
 * @param pack The pack.
 * @param frags The frags of the player.
 * @param won The player won.
 * @return MOTECH_OK or MOTECH_ERR_NOMEM.
 */
int PlayerSave_CountMatch(PlayerSave *save, const Pack_Additive *pack, int frags, bool won);

/** Finishes an unlock step for good. */
int PlayerSave_FinishStep(PlayerSave *save, const char *pack, const char *step);

/** Tells whether an unlock step is done. */
bool PlayerSave_StepDone(const PlayerSave *save, const char *pack, const char *step);

/**
 * Counts a finished match for a mode of the menus.
 * @param save The save.
 * @param mode The id of the mode.
 * @param frags The frags of the player.
 * @param won The player won.
 * @return MOTECH_OK or MOTECH_ERR_NOMEM.
 */
int PlayerSave_CountMode(PlayerSave *save, const char *mode, int frags, bool won);

/* ---- the mods ----------------------------------------------------------------------------------------------------- */

/**
 * Keeps the record a player has in a mod, in place of the one before.
 * @param save The save.
 * @param mod The id of the mod.
 * @param record The bytes of the record.
 * @param size How many.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for more than PLAYER_RECORD_MOST bytes or none, or MOTECH_ERR_NOMEM.
 */
int PlayerSave_PutRecord(PlayerSave *save, const char *mod, const uint8_t *record, size_t size);

/**
 * Reads the record of a mod.
 * @param save The save.
 * @param mod The id of the mod.
 * @param record Receives the bytes. A refusal leaves them as they were.
 * @param size How many the record has.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for none, or MOTECH_ERR_FORMAT for one of another size or with a digit that is none.
 */
int PlayerSave_GetRecord(const PlayerSave *save, const char *mod, uint8_t *record, size_t size);

/* ---- the Trials ---------------------------------------------------------------------------------------------------- */

/** Keeps a run in place of the one before on the same map. A match in play is kept as its room on the map. */
int PlayerSave_PutRun(PlayerSave *save, const TrialsRun *run);

/**
 * Reads the run of a map back. It stands on the map, also after a crash in a match, which costs no life.
 * @param save The save.
 * @param provider The map.
 * @param run Receives the run.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for none, MOTECH_ERR_VERSION for a run of another generator, or MOTECH_ERR_FORMAT for one
 *         that does not fit its map. The caller tells the player and drops a run of the last two.
 */
int PlayerSave_GetRun(const PlayerSave *save, const TrialsProvider *provider, TrialsRun *run);

/** Forgets the run of a map. */
void PlayerSave_DropRun(PlayerSave *save, const char *map);

/** Keeps a boss of a map as beaten. */
int PlayerSave_BeatBoss(PlayerSave *save, const char *map, const char *boss);
bool PlayerSave_BossBeaten(const PlayerSave *save, const char *map, const char *boss);

/**
 * Adds the score of a run in OVER or DONE to the board of its map and first fighter, and keeps a map in DONE as finished.
 * @param save The save.
 * @param run The run.
 * @param when The time.
 * @param rank Receives the place from 0, or -1 below the board.
 * @return MOTECH_OK, MOTECH_ERR_CONTRACT for a run in another phase or MOTECH_ERR_NOMEM.
 */
int PlayerSave_AddScore(PlayerSave *save, const TrialsRun *run, int64_t when, int *rank);

/** Reads a board. @return The rows written. */
int PlayerSave_Board(const PlayerSave *save, const char *map, const char *fighter, TrialsScore out[TRIALS_BOARD_ROWS]);

/** Tells whether the player finished a map. */
bool PlayerSave_MapDone(const PlayerSave *save, const char *map);

#ifdef __cplusplus
}
#endif

#endif
