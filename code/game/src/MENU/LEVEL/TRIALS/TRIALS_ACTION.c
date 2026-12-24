/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Holds the trial map and answers the actions of the trial map, Trials submenu, Trials notice and Badges screens. Every
 * move between these screens is a plain open and close with no sound: only screen 25, the match start screen of another slice,
 * whooshes.
 */
#include <ctype.h>
#include <stdint.h>

#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "FRONTEND/RESULTSOPTIONSSCREEN.H"
#include "FRONTEND/RESULTS_MARKLINKEDTRIALSAVAILABLE.H"
#include "PORT/GAME_OPTIONS.H"
#include "PORT/MENU_SEAM.H"
#include "TYPES.H"
#include "input/in_pad.h"
#include "motech/status.h"
#include "ui/screens/pak_pages.h"
#include "ui/screens/trials_screens.h"
#include "ui/ui_screen.h"

extern struct ResultsOptionEntry g_trialCatalogueStages[];
extern void Random_SetSelectedStage(s32 kind, s32 level);
extern void Scene_CopyLevelName(Shared_World *world, s32 level, void *name, s32 capacity);
extern s32 Defs_TestBit(void *bits, s32 index);
extern void Defs_SetBitValue(u8 *bits, s32 index, s32 value);

static_assert(TRIALS_LEVEL_COUNT == (int)TRIAL_CATALOGUE_COUNT, "the trial map shows every trial");

/** Controllers a Two Player Trial needs. */
constexpr int TRIALS_PADS_NEEDED = 2;
/** The play modes of the two trial kinds, which also pick the stage preset the match starts with. */
constexpr int TRIALS_MODE_ONE_PLAYER = 1;
constexpr int TRIALS_MODE_TWO_PLAYER = 2;
/** The play modes that keep finished trials, 1 to 4. */
constexpr int TRIALS_MODE_COUNT = 4;
/** Seats that can hold a player with a profile. */
constexpr int TRIALS_SEATS = 4;
/** Bytes of a level name with its terminator. */
constexpr int TRIALS_NAME_BYTES = 64;

/** The name of the trial under the cursor. */
static char trials_name[TRIALS_NAME_BYTES];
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

/**
 * Reads the name of a trial's level in capitals, as the map shows it.
 * @param trial Trial number.
 * @return MOTECH_OK, or MOTECH_ERR_NOT_FOUND for a level with no name.
 */
static int trials_read_name(int trial) {
    char name[TRIALS_NAME_BYTES] = "";
    Scene_CopyLevelName(&g_world, g_trialCatalogueStages[trial].second, name, (s32)sizeof name - 1);
    if (name[0] == '\0') {
        return MOTECH_ERR_NOT_FOUND;
    }
    for (size_t i = 0; i < sizeof name; i++) {
        trials_name[i] = (char)toupper((unsigned char)name[i]);
    }
    return MOTECH_OK;
}

/**
 * Fills the trial map: the first trial, every trial the seated player finished in this play mode and every trial those lead
 * to are open. Enable All Unlocks opens them all.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a play mode with no trials, or MOTECH_ERR_NOT_FOUND for a trial with no preset.
 */
static int trials_load(void) {
    TrialCatalogue *map = &g_trialCatalogue;
    const int mode = g_gameSettings.controllerMode;
    const bool all = G_OptionToggle("g_enableAllUnlocks");

    if (mode < 1 || mode > TRIALS_MODE_COUNT) {
        return MOTECH_ERR_INVALID;
    }
    *map = (TrialCatalogue){0};
    for (int i = 0; i < TRIALS_SEATS; i++) {
        if (g_gameSettings.playerSettings[i].enabled == 1) {
            map->player = i;
            break;
        }
    }
    u8 *finished = g_localPlayerProfiles[map->player].levelFlags[mode - 1];
    for (int i = 0; i < TRIALS_LEVEL_COUNT; i++) {
        Defs_SetBitValue(map->owned, i, all || Defs_TestBit(finished, i));
    }
    for (int i = 0; !all && i < TRIALS_LEVEL_COUNT; i++) {
        if (Defs_TestBit(finished, i)) {
            const int linked = Results_MarkLinkedTrialsAvailable(i);
            if (linked != MOTECH_OK) {
                return linked;
            }
        }
    }
    for (int i = 0; i < TRIALS_LEVEL_COUNT; i++) {
        if (Defs_TestBit(map->pending, i)) {
            Defs_SetBitValue(map->owned, i, 1);
        }
    }
    const int suggested = Results_SelectSuggestedTrial();
    Defs_SetBitValue(map->owned, 0, 1);
    return suggested;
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
 * Answers the trial map: a cell under the cursor shows its name, a chosen cell starts its trial.
 * @param owner Screen the map is on, 10 or 15.
 * @param action Solved menu action.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for an id the map does not own, or MOTECH_ERR_INVALID for a trial that is not open.
 */
static int trials_catalog(int owner, const MwuiAction *action) {
    if (action->kind == MWUI_ACT_BACK || (action->kind == MWUI_ACT_ACTIVATE && action->id == TRIALS_ID_BACK)) {
        return trials_character(owner);
    }
    if (action->kind != MWUI_ACT_ACTIVATE && action->kind != MWUI_ACT_FOCUS) {
        return MOTECH_OK;
    }
    if (action->id == TRIALS_ID_BACK) {
        return MOTECH_OK;
    }
    const int trial = action->id - TRIALS_ID_LEVEL_FIRST;
    if (trial < 0 || trial >= TRIALS_LEVEL_COUNT) {
        return MOTECH_ERR_NOT_FOUND;
    }
    if (!Defs_TestBit(g_trialCatalogue.owned, trial)) {
        return MOTECH_ERR_INVALID;
    }
    g_trialCatalogue.selection = trial;
    if (action->kind == MWUI_ACT_FOCUS) {
        return trials_read_name(trial);
    }
    /* The play mode stays: it picks the preset of the two player trial. */
    Random_SetSelectedStage(g_trialCatalogueStages[trial].first, g_trialCatalogueStages[trial].second);
    return UI_ScreenOpen(TRIALS_NEXT_MATCH_START); /* over the map, so back from the notice is the map again */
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
        Pak_BeginTrials(); /* a player of a card, or its Continue row, leads on to character select */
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
    case TRIALS_OWNER_OPTIONS:
        return trials_catalog(owner, action);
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
 * Reads the trial map of the play mode in force from the profile of the first seated player.
 * @param catalog Receives the map.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a missing destination or a play mode with no trials, or MOTECH_ERR_NOT_FOUND
 *         when the pack lacks the presets or the name of a trial.
 */
int G_TrialsCatalog(TrialsCatalog *catalog) {
    if (!catalog) {
        return MOTECH_ERR_INVALID;
    }
    const int loaded = trials_load();
    if (loaded != MOTECH_OK) {
        return loaded;
    }
    for (int i = 0; i < TRIALS_LEVEL_COUNT; i++) {
        catalog->open[i] = Defs_TestBit(g_trialCatalogue.owned, i) != 0;
    }
    catalog->focus = g_trialCatalogue.selection;
    return trials_read_name(catalog->focus);
}

/**
 * Reads the name of the trial under the cursor.
 * @return The name of its level in capitals, valid until the cursor moves.
 */
const char *G_TrialsName(void) {
    return trials_name;
}
