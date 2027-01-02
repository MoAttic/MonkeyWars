/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The packs that the game declares to the audit of MoTech (motech/pack_audit.h) and where they are kept. Rage Wars is
 * essential: the game does not start without it. The packs made from the cartridges and discs of other games are optional.
 *
 * Rage Wars is one pack of every edition that was extracted, each with the files of its record (inst_record.h). An optional
 * pack should hold the files that its own data/<id>/extract-manifest.json lists. A file of the player in overrides/ or in the
 * mod that is on never breaks a pack, and stands in for a file that the pack lost. ROMs are only read.
 */
#ifndef INST_PACKS_H
#define INST_PACKS_H

#include <stdbool.h>
#include <stddef.h>

#include "moa_example_mods.h"
#include "motech/pack_audit.h"
#include "packaging/native/inst.h"
#include "packaging/native/inst_inbox.h"

/** The place of each pack in the set and in the results. */
enum { INST_PACK_RAGE_WARS, INST_PACK_TUROK1, INST_PACK_TUROK2, INST_PACK_TUROK3, INST_PACK_GTASA, INST_PACKS_COUNT };

/**
 * Makes a pack again. It reads the ROM alone and puts the new pack over the old one in one step.
 * @param ctx The ctx of InstPacks.
 * @param pack The place of the pack.
 * @param rom The ROM of an optional pack, nullptr for Rage Wars, whose ROMs the inbox finds.
 * @return MOTECH_OK or why it was not made.
 */
typedef int (*InstPacksExtractFn)(void *ctx, size_t pack, const MoaModsRom *rom);

/** One audit. The caller sets the fields up to ctx and zeroes the rest. */
typedef struct {
    const InstGame *game;
    const InstPackImporter *importer; /**< Finds the ROMs of Rage Wars. */
    const char *user;
    const char *extra_roms; /**< A second, read-only ROM folder, or nullptr. */
    const char *mod;        /**< The folder in mods/ that is on, "" for none. */
    InstPacksExtractFn extract;
    void *ctx;
    bool looking; /**< A look asks for no ROM. */
    bool asked[INST_PACKS_COUNT], found[INST_PACKS_COUNT];
    MoaModsRom roms[INST_PACKS_COUNT];
} InstPacks;

/**
 * Names a pack.
 * @param pack Below INST_PACKS_COUNT.
 * @return Its id, its title and whether the game needs it.
 */
const MoTechPackEntry *inst_packs_entry(size_t pack);

/**
 * The edition of Rage Wars that a failed result is about.
 * @param packs The audit.
 * @param result The result of Rage Wars.
 * @return The edition of the first file it names, else the first one the player had, else the first of the catalog.
 */
const InstDump *inst_packs_edition(const InstPacks *packs, const MoTechPackResult *result);

/**
 * Looks at every pack and asks for no ROM.
 * @param packs The audit.
 * @param results Receives a result for each pack.
 * @return What motech_pack_audit does.
 */
[[nodiscard]] int inst_packs_look(InstPacks *packs, MoTechPackResult results[INST_PACKS_COUNT]);

/**
 * Tells whether a pack lost or broke a file and its ROM is there, so that inst_packs_repair can make it again. An essential
 * pack that the player never had is the work of the inbox.
 * @param packs The audit.
 * @param pack The place of the pack.
 * @param result Its result.
 * @return true when the pack can be made again.
 */
bool inst_packs_repairable(InstPacks *packs, size_t pack, const MoTechPackResult *result);

/**
 * Audits one pack and makes it again from its ROM.
 * @param packs The audit.
 * @param pack The place of the pack.
 * @param result Receives how it stands afterwards.
 * @return What motech_pack_audit_one does.
 */
[[nodiscard]] int inst_packs_repair(InstPacks *packs, size_t pack, MoTechPackResult *result);

/**
 * Records that the game refused to mount an optional pack whose files are all there, and whether its ROM is there.
 * @param packs The audit.
 * @param pack The place of the pack, not INST_PACK_RAGE_WARS.
 * @param why The refusal of the loader.
 * @param result Receives a failure of the whole pack.
 * @param reason Receives why as a screen prints it: printable ASCII, without the path of its pack.json.
 * @param capacity Its size, above 0.
 */
void inst_packs_refuse(InstPacks *packs, size_t pack, const char *why, MoTechPackResult *result, char *reason, size_t capacity);

/**
 * Judges the results.
 * @param packs The audit.
 * @param results The results of every pack.
 * @return What the start does next.
 */
MoTechPackVerdict inst_packs_verdict(InstPacks *packs, const MoTechPackResult results[INST_PACKS_COUNT]);

#endif
