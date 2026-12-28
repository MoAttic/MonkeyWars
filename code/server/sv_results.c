/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "server/sv_results.h"

#include "game/include/PORT/SCREEN_SWITCH.H"
#include "ui/screens/pause_ids.h"
#include "ui/screens/results_screens.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"

/**
 * Leaves the results of a finished match for the main menu, where the next match starts.
 *
 * @return True when the results stood open.
 */
bool Sv_ResultsLeave(void) {
    if (UI_ScreenTop(UI_LAYER_MENU) != RESULTS_OWNER_RESULTS)
        return false;
    G_PauseReleaseMatch();
    G_ScreenSwitch(PAUSE_EXIT_MAIN_MENU);
    return true;
}
