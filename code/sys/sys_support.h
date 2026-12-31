/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The boot count of the game and the support screen of the third boot. The count is a file of its own beside config.cfg,
 *         and it is the only thing kept: no flag says that the screen was seen.
 */
#ifndef SYS_SUPPORT_H
#define SYS_SUPPORT_H

#include "motech/fs.h"
#include "motech/support_splash.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The file of the count in the config folder. */
#define SYS_BOOT_COUNT_FILE "boot_count"

/**
 * Counts this boot and decides whether the support screen opens on it.
 * @behavior A run with a window adds itself to the count and has it on disk before it asks, so a crash on the screen counts and
 *           the next boot is past it. A headless or TestBench run writes nothing and stays closed. A missing file is a count of 0.
 * @param fs The files.
 * @param config_dir The config folder of the user.
 * @param run How the game runs.
 * @param out Receives the copy of an open screen.
 * @param opened Receives whether the screen opens.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a null argument, MOTECH_ERR_FORMAT for a file that holds no count, or the refusal of
 *         the read or the write. On a refusal nothing opens.
 */
[[nodiscard]] int Sys_SupportBoot(const MoTechFs *fs, const char *config_dir, MoTechSupportSplashRun run,
                                  MoTechSupportSplash *out, bool *opened);

/**
 * Tells whether TestBench drives this run.
 * @return True with the variable of the shared link opener set (shimmy/runtime/url.h).
 */
bool Sys_SupportTestBench(void);

/**
 * Opens an address in the browser of the player from any thread. A refusal is logged.
 * @param url The address, which outlives the call.
 */
void Sys_SupportOpenLink(const char *url);

#ifdef __cplusplus
}
#endif

#endif
