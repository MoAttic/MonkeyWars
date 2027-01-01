/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef INST_SHIMMY_H
#define INST_SHIMMY_H
/* The port's adapter onto the Shimmy kit. The Shimmy game descriptor is built from the generated install facts, versions
 * compare through Shimmy after our Debian "~" prerelease mark reads as SemVer "-", and the install mode (Standard, or
 * Portable when portable.txt sits beside the binary) picks the user and crash folders. Shimmy owns the setup wizard,
 * shortcuts, uninstaller and crash report. This port gives it the glowing M as the brand icon and the clean game
 * binary with its default settings. Setup takes no ROM: the game asks for one on its first start. */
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

/* Side of the square installer M the descriptor, window icons and dialog headers carry. */
#define INST_SHIMMY_ICON_SIZE 256

/* User data an upgrade keeps and only Remove Everything removes, relative to the install folder. The ROM and disc images
 * of the player stay even then: the descriptor's is_player_image names them. */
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

/* Files an earlier Setup laid into the install folder that no build loads: the OpenGL libraries of the Windows releases
 * that drew through OpenGL. Setup deletes them on upgrade, and then their software folder when nothing else is in it. */
extern const char *const inst_shimmy_superseded[];
extern const size_t inst_shimmy_superseded_count;
#define INST_SHIMMY_SUPERSEDED_DIR "software"

/* The program files MonkeyWars Setup carries and writes into the install folder. */
typedef struct {
    const uint8_t *game;     /* the clean game executable */
    size_t game_size;
    const uint8_t *defaults; /* default.cfg, written beside the game */
    size_t defaults_size;
    const uint8_t *server; /* the dedicated server, written beside the game. NULL where none is built */
    size_t server_size;
} InstShimmyPayload;

/* With `payload`, adds to `desc` the callback that installs the clean game binary. `payload` must outlive `desc`. */
void inst_shimmy_setup(ShimmyGameDescriptor *desc, const InstShimmyPayload *payload);

/* ShimmyInstallBinaryFn: writes the payload's game, defaults and server (userdata, an InstShimmyPayload) into
 * install_dir, each through a temporary file renamed into place, then deletes the superseded files, moves the root
 * Controller Pak, deletes the stale shader archive, removes the base tree of an earlier release (inst_upgrade.h) and
 * writes the uninstaller and its entry (inst_register.h). The server takes the game's name with "_server". False with
 * the cause in err when a file cannot be written or deleted, or when the server is empty. */
bool inst_shimmy_install_binary(const ShimmyGameDescriptor *desc, const char *install_dir, char *err, size_t err_cap,
                                void *userdata);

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
