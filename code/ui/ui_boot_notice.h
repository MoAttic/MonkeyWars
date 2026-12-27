/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef UI_BOOT_NOTICE_H
#define UI_BOOT_NOTICE_H

/**
 * @module The options notice before the first boot screen: it says that the port adds enhancements and that the options
 *         adjust them, and stays until a press. The boot sequence waits for it.
 */

/** The words of the notice: plain sentences, set in capitals and wrapped by UI_BootNoticeLines. */
#define UI_BOOT_NOTICE \
    "This port adds enhancements in the spirit of the original game. " \
    "Consult the options to adjust for a classic N64 experience."
#define UI_BOOT_NOTICE_PROMPT "Press any button to continue"

/** One line of the notice, in the capitals of the boot font. */
typedef struct UI_BootNoticeLine {
    char text[65]; /* a whole sentence of the notice, and as much as a line of the boot font holds */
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
