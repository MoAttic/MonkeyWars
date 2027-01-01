/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Game side menu action router seam called by UI_ScreenInput and screen lifecycle.
 */
#ifndef PORT_MENU_SEAM_H
#define PORT_MENU_SEAM_H

#include <stdbool.h>

#include "ui/mwui_input.h"
#include "ui/preview_blink.h"

struct PlayerSelectAnswer;

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Dispatches one declarative UI action to the owning screen slice handler.
 * @param owner Screen owner identifier from screens.h.
 * @param action Solved menu action from UI_ScreenInput.
 * @return MOTECH_OK on handling or a negative MoTechStatus error code.
 */
int G_MenuAction(int owner, const MwuiAction *action);

/** Handles title, boot, legal, and main menu actions. */
int G_MenuTitleAction(int owner, const MwuiAction *action);
/** Takes the press of the title for the player when the intro is skipped: the main menu opens in its place. */
int G_MenuTitleSkip(void);
/** Handles pause, TAB, and confirmation actions. */
int G_MenuPauseAction(int owner, const MwuiAction *action);
/** Handles options, video, sound, game, cheats, and credits actions. */
int G_MenuOptionsAction(int owner, const MwuiAction *action);
/** Handles player, bindings, and input device actions. */
int G_MenuPlayersAction(int owner, const MwuiAction *action);
/** Handles character and equipment select actions. */
int G_MenuSelectAction(int owner, const MwuiAction *action);
/** Handles scenario, arena, match options and multiplayer actions. */
int G_MenuMatchAction(int owner, const MwuiAction *action);
/** Handles trials catalog, map, stats, and reset actions. */
int G_MenuTrialsAction(int owner, const MwuiAction *action);
/** Forgets the stage the cursor stood on and puts the drawer away, once a map of the Trials has closed. */
void G_TrialsMapClosed(void);
/** Handles the actions of HONORS, PLAYER AWARDS and CAREER STATS. */
int G_MenuHonorsAction(int owner, const MwuiAction *action);
/** Handles match results and model preview actions. */
int G_MenuResultsAction(int owner, const MwuiAction *action);
/** Handles the actions of Player Select. */
int G_MenuPakAction(int owner, const MwuiAction *action);
/**
 * Handles the actions of Content Options. A seated player follows a new name on the Controller Pak, and one who was deleted or
 * whose pak left is saved to none.
 * @param action The action.
 * @return The status of Content_Action.
 */
int G_MenuContentAction(const MwuiAction *action);

/**
 * Applies the keys typed on the keyboard to the name that Content Options changes, once a frame. The seated players follow as they do
 * for an action.
 * @return MOTECH_OK or the refusal of the page.
 */
int G_MenuContentKeys(void);

/**
 * Does what an action or a typed key of Player Select asked for and builds the page again. The pick of one player alone and CONTINUE
 * make way for the next page.
 * @param answer The wish.
 * @return MOTECH_OK or the first failing status.
 */
int G_MenuPlayerSelectAnswer(const struct PlayerSelectAnswer *answer);

/**
 * Opens Player Select, which leads a match on to its map page and a Trial to character select. The game settings hold the play mode already.
 * @param players The local players, from 1.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for more players than the game has profiles, or the refusal of the page.
 */
int G_MenuOpenPlayerSelect(int players);

/**
 * Opens character select for the play mode of the game settings: it seats the players of the mode, creates the selection
 * state the rows act on and opens the page. No caller opens the page itself, since a page with no state refuses its rows.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a mode that chooses no character, or the refusal of the state or the page.
 */
int G_MenuOpenCharacterSelect(void);

/** How long character select shows every fighter ready before the next page. The cartridge changes the page at once and shows them
 * while the old page closes. Here both pages share their consoles and nothing closes, so the page waits instead. */
static constexpr double MENU_READY_SECONDS = PREVIEW_BLINK_SECONDS + 0.4;

/**
 * Counts the time every fighter of character select is ready. After MENU_READY_SECONDS it seats the match roster and opens the page
 * that follows: the trial catalog in a one player trial, the last page of a match of bots alone, else the weapon loadout. A fighter
 * who is taken back starts the time anew.
 * @param seconds Length of the step.
 * @return MOTECH_OK, or the refusal of the page that follows, in which case character select stays open and tries again.
 */
int G_MenuReadyStep(double seconds);

/**
 * Runs the blinks of the weapon loadout and counts the time every player there is ready. After MENU_READY_SECONDS it writes the
 * loadouts to the match and opens the page that follows, or gives the racks of a run back to its map. A player who chooses again starts
 * the time anew.
 * @param seconds Length of the step.
 * @return MOTECH_OK, or the refusal of a rack, after which every player chooses again, or of the page that follows.
 */
int G_EquipReadyStep(double seconds);

/**
 * Leads Create Match on to its last page, the match options, from the weapons or for bots alone from their characters. The page it
 * is opened from has closed.
 * @return MOTECH_OK or the refusal of the page.
 */
int G_MenuOpenMatchOptions(void);

/**
 * Plays the trials of the play mode in force on, for one player or two: seats the characters the loaded players played last and opens
 * the map. A guest or a bot beside the first player gets the character its panel of character select opens on, and two players carry
 * the racks the loadout page starts from.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a profile whose character plays no trial, or the refusal of a rack or the page.
 */
int G_MenuContinueTrials(void);

/**
 * Tells whether a match stands paused behind the menu.
 * @return True from the pause bay until the match resumes or is released.
 */
bool G_MatchPaused(void);

/**
 * Notifies game state that a declarative screen opened.
 * @param owner Screen owner identifier.
 */
void G_MenuOpened(int owner);

/**
 * Notifies game state that a declarative screen closed.
 * @param owner Screen owner identifier.
 */
void G_MenuClosed(int owner);

/**
 * Steps the menu state that advances with game time: the sweeps, the title and the credits by the time of the tick, and the 3D
 * view of the arena, which the cartridge steps once an authored frame. Called once an engine tick.
 *
 * @param seconds Length of the tick.
 * @param authored Whether the tick built an authored frame.
 */
void G_MenuFrameTick(double seconds, bool authored);

/**
 * Sweeps the finished match to black with the menu whoosh, then opens a results screen.
 * @param owner Screen 17 or 18.
 */
void G_ResultsOpen(int owner);

/**
 * Reports whether the native frontend currently owns the screen.
 * @return true while any frontend screen is active.
 */
bool G_FrontendActive(void);

/**
 * Reads the frontend mode one flag.
 * @return The current mode one flag value.
 */
int G_FrontendModeOne(void);

/**
 * Writes the frontend mode one flag.
 * @param flag New mode one flag value.
 */
void G_FrontendSetModeOne(int flag);

/** Asks the frontend to close at the next frame tick. */
void G_FrontendRequestClose(void);

#ifdef __cplusplus
}
#endif

#endif
