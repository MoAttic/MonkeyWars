/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef UI_BOOT_NOTICE_H
#define UI_BOOT_NOTICE_H

/**
 * @module The port notice, the first screen of the boot sequence that fades in: it says that the port adds enhancements and
 *         that the options adjust them. The session shows it as a boot mode of its own (BOOT_MODE_PORT_NOTICE) right before
 *         the first original screen, with the fades, the time and the press of that one.
 */

/** The words of the notice: plain sentences, set in capitals and wrapped by UI_BootNoticeLines. */
#define UI_BOOT_NOTICE \
    "This port adds enhancements in the spirit of the original game. " \
    "Consult the options to adjust for a classic N64 experience."

/** One line of the notice, in the capitals of the boot font. */
typedef struct UI_BootNoticeLine {
    char text[65]; /* a whole sentence of the notice, and as much as a line of the boot font holds */
    float gap; /* the room above the line, in heights of a line */
} UI_BootNoticeLine;

enum { UI_BOOT_NOTICE_LINES_MAX = 6 };

/**
 * Wraps the notice into lines from top to bottom. Each sentence starts its own line.
 * @param out receives the lines
 * @return how many lines, 0 when the words do not fit them
 */
int UI_BootNoticeLines(UI_BootNoticeLine out[UI_BOOT_NOTICE_LINES_MAX]);

/**
 * Shows the notice or takes it down.
 * @param active True to show it.
 * @behavior While it shows, every frame draws black with the lines of the notice at the middle, under the scenes and under
 *           the veil of the session fade.
 */
void UI_BootNoticeSet(bool active);

/**
 * Whether the notice shows.
 * @return True from a set to the set that takes it down.
 */
bool UI_BootNoticeShown(void);

#endif
