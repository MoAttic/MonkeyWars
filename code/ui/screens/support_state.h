/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The support screen of the third start (motech/support_splash.h): the copy it shows, whether it still waits for the
 *         press of the title, and the links of its two rows. The start of the program arms it and the title screens show it.
 */
#ifndef UI_SCREENS_SUPPORT_STATE_H
#define UI_SCREENS_SUPPORT_STATE_H

#include "motech/support_splash.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Node ids of the rows of the support screen. */
enum {
    SUPPORT_ID_LINK = 700,
    SUPPORT_ID_MORE_WORK = 701,
    SUPPORT_ID_CONTINUE = 702
};

/** Opens a web address outside the game. The address lives as long as the program. */
typedef void (*SupportOpenLink)(const char *url);

/** The room of the line under a link that names where it leads. */
enum { SUPPORT_HELPER_CAP = 96 };

/** What the screen shows. */
typedef struct SupportCopy {
    MoTechSupportSplash splash;
    char link_helper[SUPPORT_HELPER_CAP];
    char more_work_helper[SUPPORT_HELPER_CAP];
} SupportCopy;

/**
 * Makes the screen wait for the press of the title.
 * @param splash The copy of an open splash with both of its links, whose addresses outlive the screen.
 * @param open_link Opens the address of a row.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a null argument, a missing link or an address with no room in its line, in which
 *         case nothing changes.
 */
[[nodiscard]] int Support_Arm(const MoTechSupportSplash *splash, SupportOpenLink open_link);

/**
 * Tells whether the screen still has to be shown.
 * @return True from Support_Arm to Support_Done.
 */
bool Support_Waits(void);

/**
 * Gives the copy of the screen, which stays while the screen folds away.
 * @return The copy last armed.
 */
const SupportCopy *Support_Copy(void);

/**
 * Opens the address of a link row.
 * @param id The row.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a row that is no link and for a screen that was never armed.
 */
[[nodiscard]] int Support_Follow(int id);

/** Ends the wait: the screen does not come again. */
void Support_Done(void);

#ifdef __cplusplus
}
#endif

#endif
