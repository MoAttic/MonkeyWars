/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef INST_UPGRADE_H
#define INST_UPGRADE_H
/* What Setup does with the files an earlier release left, before the new game starts for the first time. */
#include <stdbool.h>
#include <stddef.h>

/* The Controller Pak an earlier release kept at the root of the install folder or of the user folder. */
#define INST_UPGRADE_ROOT_PAK "controller-pak.mpk"

/* Moves each root pak of an earlier release onto the shelf <user_dir>/saves, where COM_PAK_FIRST is the canonical pak. A
 * root pak that holds the bytes of a shelved pak is deleted. One that differs is kept under another name. False with the
 * cause in err, the root pak left where it was. */
bool inst_upgrade_paks(const char *install_dir, const char *user_dir, char *err, size_t err_cap);

/* Removes the <install_dir>/base tree of an earlier release. Only a folder that holds an install (version.txt) is touched.
 * Cartridge dumps in the tree move to <user_dir>/roms. Links are removed and never followed. False with the cause in err. */
bool inst_upgrade_remove_base(const char *install_dir, const char *user_dir, char *err, size_t err_cap);

/* Writes the bytes of from into to. False with errno set when either file fails. */
bool inst_upgrade_copy_file(const char *from, const char *to);

#endif
