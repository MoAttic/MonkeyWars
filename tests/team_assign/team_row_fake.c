/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The parts of the TEAMS page that the match options show, for a test that builds the options without that page.
 */
#include "ui/screens/team_select.h"

const MwuiNode TEAM_SELECT_OPTION_NOTICE = {.kind = MWUI_LABEL, .text_key = "=ONE TEAM HOLDS EVERYONE"};

int TeamSelect_OptionSwatches(MwuiNode out[TEAM_SELECT_OPTION_SWATCHES], uint32_t teams) {
    (void)out;
    (void)teams;
    return 0;
}

const char *TeamSelect_OptionValue(uint32_t teams) {
    return teams == 0 ? "OFF" : "ON";
}
