/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module ADD CONTENT: the content installer of MoTech (motech/installer.h) open over the menus, from the press on the row to the packs
 *         that play. While it is open it takes every input and the music is silent. Its work gets a few milliseconds of each picture.
 *
 *         Once it is closed the music comes back. When it added something, the light of the levels is baked and then the packs are
 *         loaded again. Both wait while the game says so, as for the end of a match. Only the thread of the game calls these.
 */
#ifndef SYS_ADD_CONTENT_H
#define SYS_ADD_CONTENT_H

#include <stdbool.h>

#include "motech/pointer.h"
#include "packaging/native/inst_content.h"
#include "sys/sys_boot_bar.h"

/** What the game does for the installer. Every call is set. */
typedef struct SysAddContentHooks {
    bool (*waits)(void); /* whether new packs cannot be loaded now */
    void (*hold_music)(bool held);
    void (*reload)(void); /* loads the packs again */
} SysAddContentHooks;

/**
 * Opens the installer.
 * @param setup The game, the user folder and the places to look in, which outlive the installer and the work after it.
 * @param hooks The calls, which outlive them too.
 * @param font The built in font, nullptr for a panel with no text.
 * @return MOTECH_OK, MOTECH_ERR_EXISTS while one is open or works, MOTECH_ERR_NOMEM, or the refusal of motech_installer_create.
 */
[[nodiscard]] int Sys_AddContentOpen(const InstContentSetup *setup, const SysAddContentHooks *hooks, const SysBootFont *font);

/**
 * Tells whether the installer takes the input: from its opening to its close, and while the light after an install is baked.
 * @return True while it does.
 */
bool Sys_AddContentActive(void);

/** Gives a key or a button to the installer. Nothing happens while none is open. */
void Sys_AddContentInput(MoTechInsetInput input);

/**
 * Gives a move, a press or a turn of the wheel to the installer. Another event and a point beside the picture do nothing.
 * @param event The event, its point in the window.
 * @param surface The sizes of the window and of the target the panel is laid out on.
 */
void Sys_AddContentPointer(const MoTechPointerEvent *event, MoTechPointerSurface surface);

/** Works for a few milliseconds, closes the installer once the player left it and sees to what it added. Call it once a picture. */
void Sys_AddContentTick(void);

/** Ends everything with the game. An install that runs is cancelled, and what was added is loaded at the next start. */
void Sys_AddContentShutdown(void);

#endif
