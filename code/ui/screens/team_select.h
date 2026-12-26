/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The TEAMS page, where the team of every fighter of the next match is chosen, and the parts of it that the match
 *         options page shows. The game side is PORT/TEAM_ASSIGN.H and FRONTEND/TEAM_ASSIGN.
 */
#ifndef UI_SCREENS_TEAM_SELECT_H
#define UI_SCREENS_TEAM_SELECT_H

#include <stdbool.h>
#include <stdint.h>

#include "ui/mwui_input.h"
#include "ui/mwui_menu.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The screen owner of the page. */
enum { TEAM_SELECT_OWNER = 20043 };

/** Node ids of the page. The row of the fighter at place n of the deal is TEAM_SELECT_ID_ROW + n. */
enum {
    TEAM_SELECT_ID_DEAL = 1, /* the strap: deals every fighter out again */
    TEAM_SELECT_ID_ARENA = 2,
    TEAM_SELECT_ID_ROW = 1000
};

/** The fighters the page shows at once, and the swatches the TEAMS row of the match options has room for on a 4:3 screen. */
enum { TEAM_SELECT_ROWS = 8, TEAM_SELECT_OPTION_SWATCHES = 5 };

/** Bytes of the name of a mode, with its terminator. */
enum { TEAM_SELECT_MODE_BYTES = 32 };

/** One fighter the page shows. */
typedef struct TeamSelectRow {
    bool bot;
    uint32_t number; /* from 1, people and bots counted apart */
    int portrait;    /* for UI_PortraitKey */
    uint32_t team;   /* from 0 */
} TeamSelectRow;

/** What the page shows. */
typedef struct TeamSelectView {
    uint32_t fighters;
    uint32_t teams;      /* 0 for off, a page that does not open */
    uint32_t cursor;     /* the place of the fighter under the cursor */
    uint32_t first;      /* the place of the first row on show */
    bool one_holds_all;  /* one team holds everyone, so the match may not start */
    char mode[TEAM_SELECT_MODE_BYTES];
    TeamSelectRow row[TEAM_SELECT_ROWS]; /* the fighters from first on */
} TeamSelectView;

/** How a team looks. */
typedef struct TeamLook {
    uint8_t fill[3];
    uint8_t outline[3]; /* the dark edge around the fill, never left out */
    uint8_t pattern;    /* 0 plain, 1 stripes, 2 checks, 3 dots */
} TeamLook;

/* ---- the game side ------------------------------------------------------------------------------------------------ */

/**
 * Opens the page over the match options.
 * @param mode The name of the mode, shown under the page, shorter than TEAM_SELECT_MODE_BYTES.
 * @return MOTECH_OK, MOTECH_ERR_INVALID while teams are off or for no name or one that does not fit, or the refusal of the page.
 */
int G_TeamSelectOpen(const char *mode);

/** Fills the view of the page and of the match options from the match being set up. */
void G_TeamSelectSnapshot(TeamSelectView *view);

/**
 * Handles one action of the page. Left and right turn the team of the row, the strap deals again, and a press on a row or a
 * step back return to the match options.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for no action, or MOTECH_ERR_NOT_FOUND for an id the page has not.
 */
int G_TeamSelectAction(const MwuiAction *action);

/* ---- the looks and the parts for other pages ---------------------------------------------------------------------- */

/**
 * Gives the look of a team, the same on every machine and for any number of teams.
 * @param team From 0, with no upper bound.
 */
TeamLook Team_Look(uint32_t team);

/**
 * Holds the pictures a page is about to name. Call it before each UI_ScreenOpen and UI_ScreenRefresh of the page, and not from a
 * build, which runs under the lock of the screens.
 * @param view What the page will show.
 * @return MOTECH_OK or the refusal of UI_ScreenImageAdd, such as MOTECH_ERR_INVALID with no assets bound.
 */
int TeamSelect_HoldPage(const TeamSelectView *view);

/** Holds the pictures of the swatches of the match options in the same way. They stay for as long as the assets do. */
int TeamSelect_HoldOptions(uint32_t teams);

/**
 * Builds the swatches of the first teams for the TEAMS row of the match options, to the right of its value.
 * @param out Receives up to TEAM_SELECT_OPTION_SWATCHES nodes in cells of the page, which live until the next call.
 * @param teams How many teams there are. The ones past the room are left out.
 * @return How many nodes there are.
 */
int TeamSelect_OptionSwatches(MwuiNode out[TEAM_SELECT_OPTION_SWATCHES], uint32_t teams);

/** Gives the value of the TEAMS row, "OFF" or the number of teams, in a buffer that lives until the next call. */
const char *TeamSelect_OptionValue(uint32_t teams);

/** The notice of a match one team holds, for the match options above START GAME. */
extern const MwuiNode TEAM_SELECT_OPTION_NOTICE;

/** The alpha of START GAME while the match may not start: 30 percent of its own ink. */
enum { TEAM_SELECT_REFUSED_ALPHA = 77 };

/** Registers the page. */
void UI_ScreensTeams(void);

#ifdef __cplusplus
}
#endif

#endif
