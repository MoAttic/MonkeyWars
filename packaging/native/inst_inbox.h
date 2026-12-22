/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module MoTech generic pack importer plugin interface and launch-time <USER_DIR>/roms/ inbox scanner.
 *
 * Rage Wars registers itself as a MoTechPackImporter ("ragewars") so future game importers
 * (e.g. Turok 1, Turok 2) plug into the exact same inbox -> .pk3 extraction -> VFS pipeline.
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

/** Maximum files reported in one inbox scan result. */
#define INST_INBOX_MAX_ITEMS 32

/** Generic MoTech game pack importer contract. */
typedef struct MoTechPackImporter {
    const char *game_id;      /**< Target folder under <USER_DIR>/games/<game_id>/ (e.g. "ragewars"). */
    const char *display_name; /**< Human-readable game title. */

    /**
     * Identifies whether path is a supported ROM/media file for this game.
     * @return true when recognized & supported (filling edition_id and edition_label), false with reason in err.
     */
    bool (*identify)(const char *path, char *edition_id, size_t edition_cap, char *edition_label, size_t label_cap,
                     char *err, size_t err_cap, void *ctx);

    /**
     * Extracts path into an atomic verified uncompressed STORE-mode .pk3 at out_pk3_path.
     * @return 0 on success, -1 on I/O or extraction error (err set), 1 if cancelled.
     */
    int (*extract_pk3)(const char *src_path, const char *user_dir, InstImportProgressFn progress, void *progress_ctx,
                       char *out_pk3_path, size_t out_pk3_cap, char *err, size_t err_cap, void *ctx);

    /**
     * Verifies an existing .pk3 archive at pk3_path.
     * @return 0 when valid, -1 on failure (err set).
     */
    int (*verify_pk3)(const char *pk3_path, char *edition_id, size_t edition_cap, char *err, size_t err_cap, void *ctx);

    void *ctx;
} MoTechPackImporter;

typedef struct {
    char game_id[64];
    char edition_id[64];
    char edition_label[128];
    char pk3_path[INST_PATH];
} InstInboxInstalled;

typedef struct {
    char filename[256];
    char rejected_path[INST_PATH];
    char reason[512];
} InstInboxRejected;

typedef struct {
    size_t candidates_found;
    size_t installed_count;
    InstInboxInstalled installed[INST_INBOX_MAX_ITEMS];
    size_t cpak_installed_count;
    char last_cpak_path[INST_PATH];
    size_t rejected_count;
    InstInboxRejected rejected[INST_INBOX_MAX_ITEMS];
    bool io_error;
    char error[512];
} InstInboxResult;

/**
 * Builds the Rage Wars MoTechPackImporter backed by the given InstGame manifest (usually &inst_game).
 * @param game Manifest descriptor (must outlive returned importer).
 * @return Initialized MoTechPackImporter.
 */
MoTechPackImporter inst_ragewars_importer(const InstGame *game);

/**
 * Returns true if <user_dir>/roms/ contains at least one candidate ROM file
 * (.z64, .v64, .n64, .rom, .bin, .zip).
 * @param user_dir User root directory.
 * @return true when candidates exist.
 */
bool inst_inbox_has_candidates(const char *user_dir);

/**
 * Copies an external ROM file into <user_dir>/roms/ so --rom and native OS file pickers
 * flow through the exact same inbox pipeline without modifying or deleting the caller's original file.
 * If src_path is already inside <user_dir>/roms/, no copy is made and staged_out receives src_path.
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
 * Processes every candidate ROM in <user_dir>/roms/ using the registered importers:
 *   - Recognized ROMs are extracted atomically into <user_dir>/games/<game_id>/<edition>.pk3,
 *     verified, and then the consumed ROM in <user_dir>/roms/ is deleted.
 *   - Unrecognized or corrupt files are NEVER deleted: they are moved safely to <user_dir>/roms/rejected/
 *     with a clear logged reason.
 * @param user_dir User root directory.
 * @param importers Array of registered MoTech pack importers.
 * @param importer_count Number of importers.
 * @param progress Optional live progress callback spanning [0.0, 1.0].
 * @param progress_ctx Opaque callback context.
 * @param result Receives summary of installed and rejected items.
 * @return 0 on completion (even if some files were rejected), -1 on fatal I/O error.
 */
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
 * <user_dir>/saves/<stem>.mpk.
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

int inst_inbox_process(const char *user_dir, const MoTechPackImporter *importers, size_t importer_count,
                       InstImportProgressFn progress, void *progress_ctx, InstInboxResult *result);

#ifdef __cplusplus
}
#endif

#endif
