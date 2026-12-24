/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Answers the actions of the trial catalog, trial options, Trials submenu and Trials notice screens. Every move between these screens is a plain open and close with no sound: only screen 25, the
 * match start screen of another slice, whooshes.
 */
#include <stdint.h>

#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "PORT/MENU_SEAM.H"
#include "TYPES.H"
#include "input/in_pad.h"
#include "motech/status.h"
#include "ui/screens/pak_pages.h"
#include "ui/screens/trials_screens.h"
#include "ui/ui_screen.h"

extern struct ResultsOptionEntry g_trialCatalogueStages[];
extern void Random_SetSelectedStage(s32 kind, s32 level);

/** Controllers a Two Player Trial needs. */
constexpr int TRIALS_PADS_NEEDED = 2;
/** The play modes of the two trial kinds, which also pick the stage preset the match starts with. */
constexpr int TRIALS_MODE_ONE_PLAYER = 1;
constexpr int TRIALS_MODE_TWO_PLAYER = 2;

static int trials_level;
/** The player the Badges screen shows. */
static int badges_player;

/**
 * Closes one screen and opens another.
 * @param from Owner to close.
 * @param to Owner to open.
 * @return MOTECH_OK or the first failing status.
 */
static int trials_go(int from, int to) {
    const int closed = UI_ScreenClose(from);
    if (closed != MOTECH_OK) {
        return closed;
    }
    return UI_ScreenOpen(to);
}

/**
 * Leaves one screen for character select, whose selection state is created for the trial in force.
 * @param from Owner to close. It opens again when character select refuses, so the player keeps a page.
 * @return MOTECH_OK or the first failing status.
 */
static int trials_character(int from) {
    const int closed = UI_ScreenClose(from);
    if (closed != MOTECH_OK) {
        return closed;
    }
    const int opened = G_MenuOpenCharacterSelect();
    if (opened != MOTECH_OK) {
        const int restored = UI_ScreenOpen(from);
        return restored != MOTECH_OK ? restored : opened;
    }
    return MOTECH_OK;
}

/** Selects the stage of the chosen trial for the next match: its match kind and its level. */
static void trials_select_stage(void) {
    const struct ResultsOptionEntry *stage = &g_trialCatalogueStages[trials_level];
    Random_SetSelectedStage(stage->first, stage->second);
}

/**
 * Takes an overlay down and shows the menu screen beneath it again, or the main menu when none is open.
 * @param overlay Owner of the overlay.
 * @return MOTECH_OK or the first failing status.
 */
static int trials_dismiss(int overlay) {
    const int closed = UI_ScreenClose(overlay);
    if (closed != MOTECH_OK) {
        return closed;
    }
    const int under = UI_ScreenTop(UI_LAYER_MENU);
    return under >= 0 ? UI_ScreenRefresh(under) : UI_ScreenOpen(TRIALS_NEXT_MAIN);
}

/**
 * Counts the controllers plugged in.
 * @return Number of players with a controller.
 */
static int trials_pads(void) {
    return __builtin_popcount((unsigned)IN_PadPresence());
}

/**
 * Answers the trial catalog.
 * @param action Solved menu action.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int trials_catalog(const MwuiAction *action) {
    if (action->kind == MWUI_ACT_BACK || (action->kind == MWUI_ACT_ACTIVATE && action->id == TRIALS_ID_BACK)) {
        return trials_character(TRIALS_OWNER_CATALOG);
    }
    if (action->kind != MWUI_ACT_ACTIVATE) {
        return MOTECH_OK;
    }
    const int index = action->id - TRIALS_ID_LEVEL_FIRST;
    if (index < 0 || index >= TRIALS_LEVEL_COUNT) {
        return MOTECH_ERR_NOT_FOUND;
    }
    trials_level = index;
    trials_select_stage();
    return trials_go(TRIALS_OWNER_CATALOG, TRIALS_NEXT_MATCH_START);
}

/**
 * Answers the trial options.
 * @param action Solved menu action.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int trials_options(const MwuiAction *action) {
    if (action->kind == MWUI_ACT_BACK || (action->kind == MWUI_ACT_ACTIVATE && action->id == TRIALS_ID_BACK)) {
        return trials_character(TRIALS_OWNER_OPTIONS);
    }
    if (action->kind == MWUI_ACT_ACTIVATE && action->id == TRIALS_ID_START) {
        trials_select_stage(); /* the play mode stays: it picks the preset of the two player trial */
        return trials_go(TRIALS_OWNER_OPTIONS, TRIALS_NEXT_MATCH_START);
    }
    return action->kind == MWUI_ACT_FOCUS || action->kind == MWUI_ACT_NONE ? MOTECH_OK : MOTECH_ERR_NOT_FOUND;
}

/**
 * Answers the Trials submenu.
 * @param action Solved menu action.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int trials_submenu(const MwuiAction *action) {
    if (action->kind == MWUI_ACT_BACK || (action->kind == MWUI_ACT_ACTIVATE && action->id == TRIALS_ID_BACK)) {
        return trials_go(TRIALS_OWNER_SUBMENU, TRIALS_NEXT_MAIN);
    }
    if (action->kind == MWUI_ACT_ACTIVATE && action->id == TRIALS_ID_ONE_PLAYER) {
        g_gameSettings.controllerMode = TRIALS_MODE_ONE_PLAYER;
        Pak_BeginTrials(); /* its Continue row leads on to character select */
        return trials_go(TRIALS_OWNER_SUBMENU, TRIALS_NEXT_PAK_PROFILE);
    }
    if (action->kind == MWUI_ACT_ACTIVATE && action->id == TRIALS_ID_TWO_PLAYER) {
        if (trials_pads() < TRIALS_PADS_NEEDED) {
            return UI_ScreenOpen(TRIALS_OWNER_NOTICE);
        }
        g_gameSettings.controllerMode = TRIALS_MODE_TWO_PLAYER;
        return trials_character(TRIALS_OWNER_SUBMENU);
    }
    return action->kind == MWUI_ACT_FOCUS || action->kind == MWUI_ACT_NONE ? MOTECH_OK : MOTECH_ERR_NOT_FOUND;
}

/**
 * Answers the Trials controller notice.
 * @param action Solved menu action.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int trials_notice(const MwuiAction *action) {
    if (action->kind == MWUI_ACT_BACK || (action->kind == MWUI_ACT_ACTIVATE && action->id == TRIALS_ID_OK)) {
        return trials_dismiss(TRIALS_OWNER_NOTICE);
    }
    return action->kind == MWUI_ACT_FOCUS || action->kind == MWUI_ACT_NONE ? MOTECH_OK : MOTECH_ERR_NOT_FOUND;
}

/**
 * Answers the Badges screen: the player row steps through the four players, back leaves for the main menu.
 * @param action Solved menu action.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int trials_badges(const MwuiAction *action) {
    if (action->kind == MWUI_ACT_BACK || (action->kind == MWUI_ACT_ACTIVATE && action->id == TRIALS_ID_BACK)) {
        return trials_go(BADGES_OWNER, TRIALS_NEXT_MAIN);
    }
    if (action->id == BADGES_ID_PLAYER && (action->kind == MWUI_ACT_ACTIVATE || action->kind == MWUI_ACT_ADJUST)) {
        const int step = action->kind == MWUI_ACT_ADJUST && action->delta < 0 ? BADGES_PLAYERS - 1 : 1;
        badges_player = (badges_player + step) % BADGES_PLAYERS;
        return UI_ScreenRefresh(BADGES_OWNER);
    }
    return action->kind == MWUI_ACT_FOCUS || action->kind == MWUI_ACT_NONE ? MOTECH_OK : MOTECH_ERR_NOT_FOUND;
}

/**
 * Answers one action of a trials screen.
 * @param owner Screen owner id, one of the TRIALS_OWNER values.
 * @param action Solved menu action.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for no action, or MOTECH_ERR_NOT_FOUND for an owner or node this slice does not
 *         know.
 */
int G_MenuTrialsAction(int owner, const MwuiAction *action) {
    if (!action) {
        return MOTECH_ERR_INVALID;
    }
    switch (owner) {
    case TRIALS_OWNER_CATALOG:
        return trials_catalog(action);
    case TRIALS_OWNER_OPTIONS:
        return trials_options(action);
    case TRIALS_OWNER_SUBMENU:
        return trials_submenu(action);
    case TRIALS_OWNER_NOTICE:
        return trials_notice(action);
    case BADGES_OWNER:
        return trials_badges(action);
    default:
        return MOTECH_ERR_NOT_FOUND;
    }
}

/**
 * Reads the player the Badges screen shows.
 * @param player Receives the player slot.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a missing destination.
 */
int G_BadgesChoices(int *player) {
    if (!player) {
        return MOTECH_ERR_INVALID;
    }
    *player = badges_player;
    return MOTECH_OK;
}

/**
 * Reads the choice the trial screens show.
 * @param level Receives the selected trial.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a missing destination.
 */
int G_TrialsChoices(int *level) {
    if (!level) {
        return MOTECH_ERR_INVALID;
    }
    *level = trials_level;
    return MOTECH_OK;
}
