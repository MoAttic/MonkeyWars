/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Registers all declarative UI screen slices in deterministic order.
 */
#include "ui/screens/honors_screens.h"
#include "ui/screens/trial_matchup.h"
#include "ui/ui_screen.h"

/**
 * Registers every declarative UI screen group into the screen registry.
 */
void UI_ScreensRegisterAll(void) {
    UI_ScreensTitle();
    UI_ScreensSupport();
    UI_ScreensCovers();
    UI_ScreensPause();
    UI_ScreensOptions();
    UI_ScreensPlayers();
    UI_ScreensSelect();
    UI_ScreensMatch();
    UI_ScreensHeadcount();
    UI_ScreensTrials();
    UI_ScreensMatchup();
    UI_ScreensHonors();
    UI_ScreensResults();
    UI_ScreensPak();
    UI_ScreensContent();
    UI_ScreensPack();
}
