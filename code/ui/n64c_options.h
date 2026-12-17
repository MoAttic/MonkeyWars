/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef N64C_OPTIONS_H
#define N64C_OPTIONS_H

#if RAGE_NATIVE_SETTINGS
typedef enum { N64C_PAK_CONTROLLER, N64C_PAK_RUMBLE, N64C_PAK_EXPANSION } N64cPak;

/* Boot Paks are read by the menu and archived on the window thread. Rumble
 * uses the input tuning owner because it can change on the running system. */
int n64c_boot_pak_enabled(N64cPak pak);
void n64c_boot_pak_ask(N64cPak pak, int enabled);
int n64c_boot_pak_answer(void);
#endif

#endif
