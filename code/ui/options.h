/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef OPTIONS_H
#define OPTIONS_H

typedef enum { PAK_CONTROLLER, N64C_PAK_RUMBLE, PAK_EXPANSION } MwuiPak;

/* Boot Paks are read by the menu and archived on the window thread. Rumble
 * uses the input tuning owner because it can change on the running system. */
int boot_pak_enabled(MwuiPak pak);
void boot_pak_ask(MwuiPak pak, int enabled);
int boot_pak_answer(void);

#endif
