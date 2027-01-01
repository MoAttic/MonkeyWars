/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Generic pack importer interface and launch-time ROM inbox scanner over <USER_DIR>/roms/ and an
 * optional read-only extra folder. A player's ROM is only read: it is never deleted, moved or renamed, and a later build
 * extracts from it again.
 *
 * Rage Wars registers itself as an InstPackImporter ("ragewars") so future game importers
 * plug into the exact same inbox -> .pk3 extraction -> VFS pipeline.
 */
#ifndef INST_INBOX_H
#define INST_INBOX_H

#include <stdbool.h>
#include <stddef.h>

#include "packaging/native/inst.h"
#include "packaging/native/inst_import.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Bytes of the card of a Controller Pak. */
#define INST_CPAK_BYTES 32768u

/** Maximum files reported in one inbox scan result. */
#define INST_INBOX_MAX_ITEMS 32

/** Contract of the importer that packs one game. */
typedef struct InstPackImporter {
    const char *game_id;      /**< Target folder under <USER_DIR>/games/<game_id>/ (e.g. "ragewars"). */
    const char *display_name; /**< Human-readable game title. */

    /**
     * Loads path and tells whether it is a supported ROM/media file for this game.
     * @param media Receives the loaded file when it is one. extract_pk3 reads it and release frees it.
     * @return true when recognized & supported (filling edition_id and edition_label), false with reason in err.
     */
    bool (*identify)(const char *path, void **media, char *edition_id, size_t edition_cap, char *edition_label,
                     size_t label_cap, char *err, size_t err_cap, void *ctx);

    /**
     * Extracts an identified file into an atomic uncompressed STORE-mode .pk3 at out_pk3_path, verified before it is
     * installed there.
     * @return 0 on success, -1 on I/O or extraction error (err set), 1 if cancelled.
     */
    int (*extract_pk3)(const void *media, const char *user_dir, InstImportProgressFn progress, void *progress_ctx,
                       char *out_pk3_path, size_t out_pk3_cap, char *err, size_t err_cap, void *ctx);

    /** Frees what identify loaded. */
    void (*release)(void *media, void *ctx);

    /** The place of an edition in the order of extraction. The lowest comes first: later packs may build on its pack. */
    size_t (*rank)(const char *edition_id, void *ctx);

    /**
     * Tells whether an edition needs no extraction: its installed pack is current, or the pack of
     * another edition leaves it nothing to add.
     * @return true when its ROM must not be extracted again.
     */
    bool (*keeps_pack)(const char *user_dir, const char *edition_id, void *ctx);

    /**
     * Ends a run that installed at least one pack, once, after the last one. nullptr when the game has nothing to do then.
     * @return 0 on success, -1 on failure (err set). The packs stay installed then.
     */
    int (*finish)(const char *user_dir, InstImportProgressFn progress, void *progress_ctx, char *err, size_t err_cap,
                  void *ctx);

    const char *version; /**< Build version; a ROM remembered by another version is identified again. */

    void *ctx;
} InstPackImporter;

typedef struct {
    char game_id[64];
    char edition_id[64];
    char edition_label[128];
    char pk3_path[INST_PATH];
} InstInboxInstalled;

typedef struct {
    char filename[256];
    char reason[512];
} InstInboxRejected;

/** What an inbox run has done. It is filled as the run goes on, so a progress callback may read it. */
typedef struct {
    size_t candidates_found;
    char working[64]; /**< Edition being extracted, and after the last one the first that was installed. "" before. */
    size_t installed_count;
    InstInboxInstalled installed[INST_INBOX_MAX_ITEMS];
    size_t current_count; /**< ROMs that needed no extraction. */
    size_t cpak_installed_count;
    char last_cpak_path[INST_PATH];
    size_t rejected_count;
    InstInboxRejected rejected[INST_INBOX_MAX_ITEMS];
    bool io_error;
    char error[512];
} InstInboxResult;

/**
 * Builds the Rage Wars InstPackImporter backed by the given InstGame manifest (usually &inst_game).
 * @param game Manifest descriptor (must outlive returned importer).
 * @return Initialized InstPackImporter.
 */
InstPackImporter inst_ragewars_importer(const InstGame *game);

/**
 * Returns true when inst_inbox_process has work: a Controller Pak in <user_dir>/roms/, a ROM file not seen before, or a
 * seen ROM whose pack is not kept. Reads no ROM.
 * @param user_dir User root directory.
 * @param extra_dir Read-only extra ROM folder, or NULL.
 * @param importers Array of registered MoTech pack importers.
 * @param importer_count Number of importers.
 * @return true when work is pending.
 */
bool inst_inbox_has_pending(const char *user_dir, const char *extra_dir, const InstPackImporter *importers,
                            size_t importer_count);

/**
 * Tells whether a ROM is there whose pack inst_inbox_process would make, now that its pack is missing or lost a file. It reads
 * a ROM it has not seen before, and a file that is no ROM of a game is none.
 * @param user_dir User root directory.
 * @param extra_dir Read-only extra ROM folder, or NULL.
 * @param importers Array of registered MoTech pack importers.
 * @param importer_count Number of importers.
 * @return true when a run would extract a pack.
 */
bool inst_inbox_finds_rom(const char *user_dir, const char *extra_dir, const InstPackImporter *importers, size_t importer_count);

/**
 * Counts the ROM files inst_inbox_process has work for, which is the most it extracts. Controller Paks do not count. Reads
 * no ROM of a game, so a new file that is none counts too. The ROM of an example mod in the inbox does not.
 * @param user_dir User root directory.
 * @param extra_dir Read-only extra ROM folder, or NULL.
 * @param importers Array of registered MoTech pack importers.
 * @param importer_count Number of importers.
 * @return The number of files, 0 for a folder that cannot be read.
 */
size_t inst_inbox_pending_roms(const char *user_dir, const char *extra_dir, const InstPackImporter *importers,
                               size_t importer_count);

/**
 * Tells why the ROM folders give no game: they hold ROM files and no importer takes one of them. A run remembers a refused
 * file and does not report it again, so a start that asks for a ROM reads the files anew. Controller Paks do not count.
 * @param user_dir User root directory.
 * @param extra_dir Read-only extra ROM folder, or NULL.
 * @param importers Array of registered MoTech pack importers.
 * @param importer_count Number of importers.
 * @param reason Receives the reason of the first refused file, the inbox before the read-only folder.
 * @param reason_cap Capacity of reason.
 * @return True with a reason. False when there is no ROM file or an importer takes one.
 */
bool inst_inbox_refusal(const char *user_dir, const char *extra_dir, const InstPackImporter *importers, size_t importer_count,
                        char *reason, size_t reason_cap);

/**
 * Copies an external ROM file into <user_dir>/roms/ so --rom and native OS file pickers
 * flow through the exact same inbox pipeline without modifying or deleting the caller's original file.
 * If src_path is already inside <user_dir>/roms/, or a file there holds the same bytes, no copy is made. A different file
 * of the same name is never overwritten: the copy takes a numbered name.
 * @param user_dir User root directory.
 * @param src_path Source ROM file path.
 * @param staged_out Optional buffer receiving the staged path inside <user_dir>/roms/.
 * @param staged_cap Capacity of staged_out.
 * @param err Error buffer on failure.
 * @param err_cap Capacity of err.
 * @return 0 on success, -1 on failure.
 */
int inst_inbox_stage_rom(const char *user_dir, const char *src_path, char *staged_out, size_t staged_cap, char *err,
                         size_t err_cap);

/**
 * Validates that path is a valid 32 KiB N64 Controller Pak (32768 bytes) or DexDrive container
 * (36928 bytes beginning with "123-456-STD").
 * @param path File path to inspect.
 * @param out_is_dex Optional flag set to true for DexDrive containers, false for raw 32 KiB images.
 * @param err Optional error buffer on invalid file.
 * @param err_cap Capacity of err.
 * @return true when valid, false otherwise.
 */
bool inst_inbox_validate_cpak(const char *path, bool *out_is_dex, char *err, size_t err_cap);

/**
 * Validates src_path as an N64 Controller Pak or DexDrive container and copies it atomically into
 * <user_dir>/saves/<stem>.mpk, or <stem>-1.mpk and up while another pak has that name. A pak that is there already is
 * not copied again.
 * @param user_dir User root directory.
 * @param src_path Source Controller Pak file.
 * @param out_saved_path Optional buffer receiving the destination path under <user_dir>/saves/.
 * @param out_saved_cap Capacity of out_saved_path.
 * @param err Error buffer on failure.
 * @param err_cap Capacity of err.
 * @return 0 on success, -1 on validation or I/O failure.
 */
int inst_inbox_import_cpak(const char *user_dir, const char *src_path, char *out_saved_path, size_t out_saved_cap,
                           char *err, size_t err_cap);

/**
 * Validates path as inst_inbox_validate_cpak does and reads its 32 KiB card, past the header of a DexDrive container.
 * The file is only read.
 * @param path Controller Pak file.
 * @param image Receives INST_CPAK_BYTES bytes.
 * @param err Error buffer on failure.
 * @param err_cap Capacity of err.
 * @return 0 on success, -1 on validation or I/O failure.
 */
int inst_inbox_read_cpak(const char *path, unsigned char *image, char *err, size_t err_cap);

/**
 * Processes every candidate ROM in <user_dir>/roms/ and then in extra_dir using the registered importers. Each file is
 * loaded once. All are identified first, and then extracted in the order of their editions (InstPackImporter.rank):
 *   - A recognized ROM whose pack is not kept is extracted atomically into <user_dir>/games/<game_id>/<edition>.pk3 and
 *     verified. The ROM is never deleted. A second copy of an edition is not extracted.
 *   - An unrecognized or corrupt file stays where it is. The result lists one of <user_dir>/roms/ with the reason, once: a
 *     later run passes over it until the file or the build changes.
 *   - extra_dir is only read: nothing in it is written, moved or deleted, and its Controller Paks are ignored.
 *   - A Controller Pak in <user_dir>/roms/ is imported into <user_dir>/saves/ and consumed.
 * @param user_dir User root directory.
 * @param extra_dir Read-only extra ROM folder, or NULL.
 * @param importers Array of registered MoTech pack importers.
 * @param importer_count Number of importers.
 * @param progress Optional live progress callback spanning [0.0, 1.0]. It is also called right after each pack is installed
 *                 and counted in result.
 * @param progress_ctx Opaque callback context.
 * @param result Receives summary of installed, kept and refused items.
 * @return 0 on completion (even if some files were refused), -1 on fatal I/O error.
 */
int inst_inbox_process(const char *user_dir, const char *extra_dir, const InstPackImporter *importers,
                       size_t importer_count, InstImportProgressFn progress, void *progress_ctx,
                       InstInboxResult *result);

#ifdef __cplusplus
}
#endif

#endif
