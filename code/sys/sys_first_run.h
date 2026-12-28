/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module First-Run Install Screen and native OS ROM file picker (SDL_ShowOpenFileDialog).
 *
 * When no Rage Wars pack is installed after scanning <USER_DIR>/roms/, shows the install screen (sys_prepack.h) at the
 * native window resolution without needing any mounted .pk3 assets: one button and the supported versions. The button
 * opens the native OS file picker (Android SAF, Linux XDG portal, Windows), the MoTech ROM extractor runs under the
 * loading screen, and the game starts. On a desktop the window leaves fullscreen while the screen shows, so the picker
 * never does it for the player, and takes it back once a ROM is in.
 */
#ifndef SYS_FIRST_RUN_H
#define SYS_FIRST_RUN_H

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Callback invoked when the player selects a ROM in the native OS file picker.
 * Should stage and extract the ROM into <USER_DIR>/games/<game_id>/<edition>.pk3.
 * @return true when a valid pack is now installed, false with a human-readable cause in err.
 */
typedef bool (*Sys_FirstRunImportFn)(const char *rom_path, char *err, size_t err_cap, void *ctx);

/* The room a ROM's catalog name takes. */
#define SYS_ROM_SERIAL_MAX 24

/* A known dump of the game (packaging/native/inst.h). */
struct InstDump;

/**
 * Writes the official Nintendo 64 catalog name of a dump, such as NUS-NRWE-USA, from its cartridge id.
 * @param dump the dump
 * @param out receives the name
 * @param cap capacity of out
 */
void Sys_RomSerial(const struct InstDump *dump, char *out, size_t cap);

typedef enum {
    SYS_FIRST_RUN_IMPORTED, /* a valid pack was installed and the start goes on */
    SYS_FIRST_RUN_LEFT,     /* the player quit, cancelled or closed the window */
    SYS_FIRST_RUN_FAILED,   /* the screen could not be shown */
} Sys_FirstRunResult;

/**
 * Runs the install screen until either a valid ROM is picked and extracted or the player leaves it.
 * @param dumps The known dumps. The supported ones are listed, one a line.
 * @param dump_count How many dumps.
 * @param initial_notice Optional notice text (e.g. if a rejected file was moved to roms/rejected/).
 * @param import_fn Callback processing the picked ROM path.
 * @param ctx Opaque context for import_fn.
 * @return SYS_FIRST_RUN_FAILED when the screen cannot open or draw, the window stays fullscreen or the list does not fit
 *         the screen's text.
 */
Sys_FirstRunResult Sys_FirstRunPromptRom(const struct InstDump *dumps, size_t dump_count, const char *initial_notice,
                                         Sys_FirstRunImportFn import_fn, void *ctx);

/**
 * Sets whether the native file pickers refuse at once without opening a dialog. Follows the com_noDialog cvar.
 * @param refuse True to refuse every picker, false to allow them.
 */
void Sys_DialogsRefuse(bool refuse);

/**
 * Opens the native OS ROM file picker (SDL_ShowOpenFileDialog) synchronously while pumping SDL events.
 * Works on Linux (XDG Desktop Portal), Windows, macOS, and Android (SAF).
 * @param out_path Receives the selected file path on true.
 * @param out_cap Capacity of out_path.
 * @return true if the user selected a file, false if cancelled or dialog failed.
 */
bool Sys_PickRomDialog(char *out_path, size_t out_cap);

/**
 * Opens the native OS Controller Pak file picker (SDL_ShowOpenFileDialog) filtering .mpk/.pak/.n64/.dex.
 * @param out_path Receives the selected file path on true.
 * @param out_cap Capacity of out_path.
 * @return true if the user selected a file, false if cancelled or dialog failed.
 */
bool Sys_PickControllerPakDialog(char *out_path, size_t out_cap);

/**
 * Opens the native OS Controller Pak picker, validates & atomically imports the selected file into
 * <USER_DIR>/saves/, updates in_pak<slot+1>, saves config.cfg, and reloads the slot live with zero restart.
 * The Controller Pak screen calls it through Pak_ImportSet.
 * @param slot Zero-based player slot (0..3).
 * @param out_label Optional buffer receiving the imported filename (basename) on success.
 * @param label_cap Capacity of out_label.
 * @return MOTECH_OK on load or user cancel (out_label empty on cancel), negative MoTechStatus on invalid/error.
 */
int Sys_PickAndLoadControllerPak(int slot, char *out_label, size_t label_cap);

#ifdef __cplusplus
}
#endif

#endif
