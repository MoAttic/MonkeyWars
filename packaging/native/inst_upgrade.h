/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef INST_UPGRADE_H
#define INST_UPGRADE_H
/* What happens to the files an earlier release left, before the new game reads them: in Setup and on a Portable start. */
#include <stdbool.h>
#include <stddef.h>

/* The Controller Pak an earlier release kept at the root of the install folder or of the user folder. */
#define INST_UPGRADE_ROOT_PAK "controller-pak.mpk"

/* The shader archive an earlier release kept beside the game. */
#define INST_UPGRADE_STALE_SHADERS "fast3d-shaders.o2r"

/* Moves each root pak of an earlier release onto the shelf <user_dir>/saves, where COM_PAK_FIRST is the canonical pak. A
 * root pak that holds the bytes of a shelved pak is deleted. One that differs is kept under another name. Then deletes
 * <install_dir>/INST_UPGRADE_STALE_SHADERS. False with the cause in err, a root pak that did not move left where it was. */
bool inst_upgrade_carry(const char *install_dir, const char *user_dir, char *err, size_t err_cap);

/* Removes the <install_dir>/base tree of an earlier release. Only a folder that holds an install (version.txt) is touched.
 * Cartridge dumps in the tree move to <user_dir>/roms. Links are removed and never followed. False with the cause in err. */
bool inst_upgrade_remove_base(const char *install_dir, const char *user_dir, char *err, size_t err_cap);

/* Writes the bytes of from into to. False with errno set when either file fails. */
bool inst_upgrade_copy_file(const char *from, const char *to);

#endif
