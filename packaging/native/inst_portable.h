/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef INST_PORTABLE_H
#define INST_PORTABLE_H
/* Portable mode and first launch extraction, with no SDL and no game facts.
 *
 * Portable: the player passes --portable, or leaves a portable.txt beside the executable. Settings, saves, logs and the
 * extracted packs then live in <program>/user, the folder Shimmy's Portable install mode names, and nothing is written to the
 * home folder.
 *
 * Archive install: an unpacked archive has no installer to run. When the program folder holds a ROM and nothing has been
 * extracted yet, the first launch takes that ROM as if --rom had named it. */
#include <stdbool.h>
#include <stddef.h>

#define INST_PORTABLE_MARKER "portable.txt"
#define INST_PORTABLE_USER "user"

/* True for --portable (flag) or when portable.txt is a file in program_dir. */
bool inst_portable_requested(const char *program_dir, bool flag);

/* program_dir/user into out. 0 ok, -1 when it does not fit. */
int inst_portable_user_dir(const char *program_dir, char *out, size_t capacity);

/* The ROM a first launch extracts: the first file of program_dir (by name, in byte order) with a .z64, .v64 or .n64 name in
 * any letter case. extracted true means a pack is already laid, so there is nothing to do. True with the path in rom. */
bool inst_portable_auto_rom(const char *program_dir, bool extracted, char *rom, size_t capacity);

#endif
