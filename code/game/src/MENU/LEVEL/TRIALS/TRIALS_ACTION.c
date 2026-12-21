/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Answers the actions of the trial catalog, trial options, player stats, profile reset, Trials submenu and
 * Trials notice screens. Every move between these screens is a plain open and close with no sound: only screen 25, the
 * match start screen of another slice, whooshes.
 */
#include <stdint.h>

#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "PORT/MENU_SEAM.H"
#include "TYPES.H"
#include "input/in_pad.h"
#include "motech/status.h"
#include "ui/screens/trials_screens.h"
#include "ui/ui_screen.h"

/** Controllers a Two Player Trial needs. */
constexpr int TRIALS_PADS_NEEDED = 2;
/** Local player slots whose profile a reset clears. */
constexpr int TRIALS_PLAYER_COUNT = 4;
/** The game settings byte that picks the stage preset kind, 0 for no preset. */
constexpr int TRIALS_SETTINGS_PRESET_BYTE = 13;

static int trials_rules;
static int trials_level;
static int trials_player;

/**
 * Wraps a choice turned by delta into 0 to count minus one.
 * @param value Current choice.
 * @param delta Turn, negative or positive.
 * @param count Number of choices above zero.
 * @return The turned choice.
 */
static int trials_turn(int value, int delta, int count) {
    return ((value + delta) % count + count) % count;
}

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
 * Clears the profile of every local player.
 * @behavior Runs the profile initializer of each slot.
 */
static void trials_reset_profiles(void) {
    for (int slot = 0; slot < TRIALS_PLAYER_COUNT; ++slot) {
        Player_InitializeProfileSlot(slot);
    }
}

/**
 * Answers the trial catalog.
 * @param action Solved menu action.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int trials_catalog(const MwuiAction *action) {
    if (action->kind == MWUI_ACT_BACK || (action->kind == MWUI_ACT_ACTIVATE && action->id == TRIALS_ID_BACK)) {
        return trials_go(TRIALS_OWNER_CATALOG, TRIALS_NEXT_CHARACTER);
    }
    if (action->kind != MWUI_ACT_ACTIVATE) {
        return MOTECH_OK;
    }
    const int index = action->id - TRIALS_ID_LEVEL_FIRST;
    if (index < 0 || index >= TRIALS_LEVEL_COUNT) {
        return MOTECH_ERR_NOT_FOUND;
    }
    trials_level = index;
    g_selectedLevelId = index;
    return trials_go(TRIALS_OWNER_CATALOG, TRIALS_NEXT_MATCH_START);
}

/**
 * Answers the trial options.
 * @param action Solved menu action.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int trials_options(const MwuiAction *action) {
    if (action->kind == MWUI_ACT_BACK || (action->kind == MWUI_ACT_ACTIVATE && action->id == TRIALS_ID_BACK)) {
        return trials_go(TRIALS_OWNER_OPTIONS, TRIALS_NEXT_CHARACTER);
    }
    if (action->id == TRIALS_ID_RULES && (action->kind == MWUI_ACT_ADJUST || action->kind == MWUI_ACT_ACTIVATE)) {
        trials_rules = trials_turn(trials_rules, action->kind == MWUI_ACT_ADJUST ? action->delta : 1, TRIALS_RULES_COUNT);
        return MOTECH_OK;
    }
    if (action->kind == MWUI_ACT_ACTIVATE && action->id == TRIALS_ID_START) {
        ((uint8_t *)&g_gameSettings)[TRIALS_SETTINGS_PRESET_BYTE] = (uint8_t)(trials_rules + 1);
        return trials_go(TRIALS_OWNER_OPTIONS, TRIALS_NEXT_MATCH_START);
    }
    return action->kind == MWUI_ACT_FOCUS || action->kind == MWUI_ACT_NONE ? MOTECH_OK : MOTECH_ERR_NOT_FOUND;
}

/**
 * Answers the player stats.
 * @param action Solved menu action.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int trials_stats(const MwuiAction *action) {
    if (action->kind == MWUI_ACT_BACK || (action->kind == MWUI_ACT_ACTIVATE && action->id == TRIALS_ID_BACK)) {
        return trials_go(TRIALS_OWNER_STATS, TRIALS_NEXT_MAIN);
    }
    if (action->id == TRIALS_ID_PLAYER && (action->kind == MWUI_ACT_ADJUST || action->kind == MWUI_ACT_ACTIVATE)) {
        trials_player = trials_turn(trials_player, action->kind == MWUI_ACT_ADJUST ? action->delta : 1,
                                    TRIALS_PLAYER_COUNT);
        return UI_ScreenRefresh(TRIALS_OWNER_STATS);
    }
    if (action->kind == MWUI_ACT_ACTIVATE && action->id == TRIALS_ID_RESET) {
        return UI_ScreenOpen(TRIALS_OWNER_RESET);
    }
    return action->kind == MWUI_ACT_FOCUS || action->kind == MWUI_ACT_NONE ? MOTECH_OK : MOTECH_ERR_NOT_FOUND;
}

/**
 * Answers the profile reset confirmation.
 * @param action Solved menu action.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int trials_reset(const MwuiAction *action) {
    if (action->kind == MWUI_ACT_BACK || (action->kind == MWUI_ACT_ACTIVATE && action->id == TRIALS_ID_NO)) {
        return trials_dismiss(TRIALS_OWNER_RESET);
    }
    if (action->kind == MWUI_ACT_ACTIVATE && action->id == TRIALS_ID_YES) {
        trials_reset_profiles();
        const int closed = UI_ScreenClose(TRIALS_OWNER_RESET);
        if (closed != MOTECH_OK) {
            return closed;
        }
        const int under = UI_ScreenTop(UI_LAYER_MENU);
        if (under >= 0) {
            return trials_go(under, TRIALS_NEXT_MAIN);
        }
        return UI_ScreenOpen(TRIALS_NEXT_MAIN);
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
        g_gameSettings.controllerMode = 1;
        return trials_go(TRIALS_OWNER_SUBMENU, TRIALS_NEXT_PAK_PROFILE);
    }
    if (action->kind == MWUI_ACT_ACTIVATE && action->id == TRIALS_ID_TWO_PLAYER) {
        if (trials_pads() < TRIALS_PADS_NEEDED) {
            return UI_ScreenOpen(TRIALS_OWNER_NOTICE);
        }
        g_gameSettings.controllerMode = 2;
        return trials_go(TRIALS_OWNER_SUBMENU, TRIALS_NEXT_CHARACTER);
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
    case TRIALS_OWNER_STATS:
        return trials_stats(action);
    case TRIALS_OWNER_RESET:
        return trials_reset(action);
    case TRIALS_OWNER_SUBMENU:
        return trials_submenu(action);
    case TRIALS_OWNER_NOTICE:
        return trials_notice(action);
    default:
        return MOTECH_ERR_NOT_FOUND;
    }
}

/**
 * Reads the choices the trial screens show.
 * @param rules Receives the rule set choice.
 * @param level Receives the selected trial.
 * @param player Receives the player whose stats show.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a missing destination.
 */
int G_TrialsChoices(int *rules, int *level, int *player) {
    if (!rules || !level || !player) {
        return MOTECH_ERR_INVALID;
    }
    *rules = trials_rules;
    *level = trials_level;
    *player = trials_player;
    return MOTECH_OK;
}
