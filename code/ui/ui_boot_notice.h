/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef UI_BOOT_NOTICE_H
#define UI_BOOT_NOTICE_H

/**
 * @module The options notice before the first boot screen: it says that the enhanced options are on by default, names the
 *         menu item that sets the classic ones, and stays until a press. The boot sequence waits for it.
 */

/** One line of the notice, in the capitals of the boot font. */
typedef struct UI_BootNoticeLine {
    const char *text;
    bool gold; /* gold for the menu names and the prompt, white for the rest */
    float gap; /* the room above the line, in heights of a line */
} UI_BootNoticeLine;

enum { UI_BOOT_NOTICE_LINES = 6 };

/** The lines of the notice from top to bottom. */
extern const UI_BootNoticeLine UI_BOOT_NOTICE[UI_BOOT_NOTICE_LINES];

/**
 * Starts the notice.
 * @param show True when this start shows the boot sequence on a screen.
 * @behavior Does nothing when show is false.
 */
void UI_BootNoticeArm(bool show);

/**
 * Whether the notice still waits for its press, so the boot sequence must wait.
 * @return True from a taken arm until the press.
 */
bool UI_BootNoticeActive(void);

/**
 * Advances the notice one engine tick.
 * @param pressed True when a key or button was pressed since the last tick.
 * @behavior The first tick drops its press, which was made before the notice was seen. The next press ends the notice. Does
 *           nothing when the notice is not active.
 */
void UI_BootNoticeTick(bool pressed);

#endif
