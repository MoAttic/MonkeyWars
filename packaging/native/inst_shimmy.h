/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef INST_SHIMMY_H
#define INST_SHIMMY_H
/* The port's adapter onto the Shimmy kit. The Shimmy game descriptor is built from the generated install facts, versions
 * compare through Shimmy after our Debian "~" prerelease mark reads as SemVer "-", and the install mode (Standard, or
 * Portable when portable.txt sits beside the binary) picks the user and crash folders. Shimmy owns the setup wizard,
 * shortcuts, uninstaller and crash report on every platform. This port gives it the N64 ROM callbacks: validation,
 * the cartridge packs laid into the stage, the Frag Tag monkey face (sprite 507) as the game icon, and the clean game
 * binary with its shader archive and default settings. */
#include "packaging/native/inst.h"
#include "shimmy/paths.h"
#include "shimmy/shimmy.h"
#include <stdbool.h>
#include <stddef.h>

/* The brand accent of the setup wizard, the crash report and the uninstaller (0xRRGGBB). */
#define INST_SHIMMY_ACCENT 0x0067C0u
/* Report Issue opens this page with the crash title and report filled in. */
#define INST_SHIMMY_ISSUE_URL "https://github.com/MoAttic/MonkeyWars/issues/new"
/* The support page the setup Finish screen and the uninstaller completion screen link. */
#define INST_SHIMMY_SUPPORT_URL "https://ko-fi.com/moalawi"
/* Side of the square game icon styled from the Frag Tag monkey face. */
#define INST_SHIMMY_GAME_ICON_SIZE 256

/* Side of the square installer M the descriptor, window icons and dialog headers carry. */
#define INST_SHIMMY_ICON_SIZE 256

/* User data an upgrade keeps and only Remove Everything removes, relative to the install folder. */
extern const char *const inst_shimmy_preserved[];
extern const size_t inst_shimmy_preserved_count;

/* The embedded MonkeyWars M styled once with its floating glow (inst_icon_glow_rgba), as
 * INST_SHIMMY_ICON_SIZE square RGBA8888 pixels and as PNG. NULL when the asset does not decode. */
const uint8_t *inst_shimmy_icon_rgba(int *size);
const uint8_t *inst_shimmy_icon_png(size_t *size);

/* Fills `desc` with the Shimmy descriptor of `game` installing `version` (the build's semantic version). Its installer
 * and game icons are the glowing M of inst_shimmy_icon_png. */
void inst_shimmy_describe(const InstGame *game, const char *version, ShimmyGameDescriptor *desc);

/* The descriptor of this build: inst_game at inst_build_version read as SemVer. */
const ShimmyGameDescriptor *inst_shimmy_game(void);

/* One named file of the payload. */
typedef struct {
    const char *name;
    const uint8_t *bytes;
    size_t size;
} InstShimmyFile;

/* The folder of the install folder that holds the software OpenGL (shim/fast3d/f3d_mesa_bundle.h). */
#define INST_SHIMMY_SOFTWARE_DIR "software"

/* The program files MonkeyWars Setup carries and writes into the install folder. */
typedef struct {
    const uint8_t *game;     /* the clean game executable */
    size_t game_size;
    const uint8_t *shaders;  /* fast3d-shaders.o2r, written beside the game */
    size_t shaders_size;
    const uint8_t *defaults; /* default.cfg, written beside the game */
    size_t defaults_size;
    /* Windows: Mesa's software OpenGL (opengl32.dll, libgallium_wgl.dll), written into INST_SHIMMY_SOFTWARE_DIR and
     * never beside the game, where it would hide the system opengl32.dll. The game loads it only when the system
     * OpenGL cannot run it. */
    const InstShimmyFile *software;
    size_t software_count;
} InstShimmyPayload;

/* Adds the setup callbacks to `desc`: multi-media ROM selection, validation, extraction of the set, the game icon and,
 * with `payload`, the clean game binary. `payload` must outlive `desc`. */
void inst_shimmy_setup(ShimmyGameDescriptor *desc, const InstShimmyPayload *payload);

/* ShimmyValidateMediaFn: accepts a known dump of a cartridge the port lays as a pack. The edition is its dump id and
 * label, so the setup keeps one ROM per cartridge. */
bool inst_shimmy_validate_media(const char *path, char *edition_key, size_t edition_key_cap, char *edition_label,
                                size_t edition_label_cap, char *err, size_t err_cap, void *userdata);

/* ShimmyExtractMediaSetFn: lays the packs of every ROM of the set into <stage_dir>/base/packs with their record. */
bool inst_shimmy_extract_media_set(const char *const *paths, size_t path_count, const char *stage_dir,
                                   ShimmyProgressFn progress_cb, void *progress_userdata, char *err, size_t err_cap,
                                   void *userdata);

/* ShimmyExtractIconFn: the Frag Tag monkey face (sprite 507) of the ROM, INST_SHIMMY_GAME_ICON_SIZE square RGBA8888. */
bool inst_shimmy_extract_icon(const char *path, uint8_t **rgba, int *width, int *height, void *userdata);

/* ShimmyInstallBinaryFn: writes the payload's game, shaders and defaults (userdata, an InstShimmyPayload) into
 * install_dir and its software files into install_dir/software, each through a temporary file renamed into place. */
bool inst_shimmy_install_binary(const ShimmyGameDescriptor *desc, const char *install_dir, const char *edition_key,
                                char *err, size_t err_cap, void *userdata);

/* Resolves this build's Standard or Portable paths for the running binary. `option` (--user-dir), when given, holds the
 * whole run: it replaces the user folder, and crash reports go to its crashes/ folder, which the next start with the same
 * --user-dir shows. On refusal `err` names the cause. */
bool inst_shimmy_paths(const char *option, ShimmyPaths *paths, char *err, size_t err_size);

/* The user folder alone: `option` (--user-dir) when given, else the install mode's user folder. 0 ok, -1 with the cause
 * in `err`. */
int inst_shimmy_user_dir(const char *option, char *out, size_t capacity, char *err, size_t err_size);

/* Compares an installed version with the target. An empty installed version is a fresh install. */
ShimmyVersionSummary inst_shimmy_compare(const char *installed, const char *target);

/* Checks that a shortcut runs `binary_path` with no arguments. On refusal `err` names the cause. */
bool inst_shimmy_clean_shortcut(const char *binary_path, char *err, size_t err_size);

#endif
