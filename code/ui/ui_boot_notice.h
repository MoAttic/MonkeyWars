/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef UI_BOOT_NOTICE_H
#define UI_BOOT_NOTICE_H

/**
 * @module The options notice before the first boot screen: it says that the game adds enhancements, names the menu item
 *         that resets to the classic options, and stays until a press. The boot sequence waits for it.
 */

/** The words of the notice: plain sentences, set in capitals and wrapped by UI_BootNoticeLines. */
#define UI_BOOT_NOTICE \
    "Attempts to create enhancements in the spirit of the original game. " \
    "To reset to N64, select Reset to N64 Experience under N64 Options in Game Options."
#define UI_BOOT_NOTICE_PROMPT "Press any button to continue"

/** One line of the notice, in the capitals of the boot font. */
typedef struct UI_BootNoticeLine {
    char text[49];
    float gap; /* the room above the line, in heights of a line */
} UI_BootNoticeLine;

enum { UI_BOOT_NOTICE_LINES_MAX = 10 };

/**
 * Wraps the notice and its prompt into lines from top to bottom. Each sentence starts its own line.
 * @param out receives the lines
 * @return how many lines, 0 when the words do not fit them
 */
int UI_BootNoticeLines(UI_BootNoticeLine out[UI_BOOT_NOTICE_LINES_MAX]);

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
