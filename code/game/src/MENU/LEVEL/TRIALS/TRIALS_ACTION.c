/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Holds the trial map and answers the actions of the trial map, its quit question, the list, the players and the notice
 * of the Trials and the Badges screen. Every move between these screens is a plain open and close with no sound: only the match start of
 * another slice (G_PauseOpenMatchStart) whooshes.
 */
#include <ctype.h>
#include <stdint.h>
#include "qcommon/com_format.h"

#include "COMMON/LEVEL_GOAL.H"
#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/REQUESTRECAT10.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "COMMON/RESULTS_HEADING_CHARACTER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "FRONTEND/RESULTSOPTIONSSCREEN.H"
#include "FRONTEND/RESULTS_MARKLINKEDTRIALSAVAILABLE.H"
#include "MENU/PAUSELOADOUT.H"
#include "PORT/GAME_OPTIONS.H"
#include "PORT/MENU_SEAM.H"
#include "PORT/PLAYER_FLOW.H"
#include "TRIALS/TRIALS_FLOW.H"
#include "TRIALS/TRIALS_MATCH.H"
#include "TYPES.H"
#include "input/in_pad.h"
#include "motech/status.h"
#include "ui/screens/console_frame.h"
#include "ui/screens/pause_ids.h"
#include "ui/screens/rom_text.h"
#include "ui/screens/select_state.h"
#include "ui/screens/trial_drawer.h"
#include "ui/screens/trials_screens.h"
#include "ui/ui_screen.h"

extern struct ResultsOptionEntry g_trialCatalogueStages[];
extern struct ResultsHeadingCharacter g_resultCharacterHeadings[];
extern void Random_SetSelectedStage(s32 kind, s32 level);
extern void Scene_CopyLevelName(Shared_World *world, s32 level, void *name, s32 capacity);
extern s32 Defs_TestBit(void *bits, s32 index);
extern void Defs_SetBitValue(u8 *bits, s32 index, s32 value);

static_assert(TRIALS_LEVEL_COUNT == (int)TRIAL_CATALOGUE_COUNT, "the trial map shows every trial");

/** The neighbours of a stage in its row of g_trialCatalogueStages. */
enum { STAGE_RIGHT, STAGE_LEFT, STAGE_UP, STAGE_DOWN };

/** Controllers a Two Player Trial needs. */
constexpr int TRIALS_PADS_NEEDED = 2;
/** The play modes of the two trial kinds, which also pick the stage preset the match starts with. */
constexpr int TRIALS_MODE_ONE_PLAYER = 1;
constexpr int TRIALS_MODE_TWO_PLAYER = 2;
/** The play modes that keep finished trials, 1 to 4. */
constexpr int TRIALS_MODE_COUNT = 4;
/** Bytes of a level name with its terminator. */
constexpr int TRIALS_NAME_BYTES = 64;

/** The name of the trial under the cursor. */
static char trials_name[TRIALS_NAME_BYTES];
/** The trial the cursor stands on as long as the map is open, however often its page is built, or TRIALS_NOT_KEPT for a map that opens. */
constexpr int TRIALS_NOT_KEPT = -1;
static int trials_kept = TRIALS_NOT_KEPT;
/** The place of the Trial chosen last in the list. */
static int trials_place;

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
 * to are open. Unlock All Trials opens them all.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a play mode with no trials, or MOTECH_ERR_NOT_FOUND for a trial with no preset.
 */
static int trials_load(void) {
    TrialCatalogue *map = &g_trialCatalogue;
    const int mode = g_gameSettings.controllerMode;
    const bool all = G_OptionToggle("g_unlockAllTrials");

    if (mode < 1 || mode > TRIALS_MODE_COUNT) {
        return MOTECH_ERR_INVALID;
    }
    *map = (TrialCatalogue){0};
    for (int i = 0; i < IN_PLAYERS; i++) {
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
 * Opens the Options page over the map, on the glass of the steel console with the fighters as they stand beside the map: each with its
 * loadout on the mission tree, and as wide as its window in The Netherscape. The cursor of the map stands on the same trial when the page
 * closes.
 * @return MOTECH_OK or the refusal of the Options page, which leaves the tree as it was.
 */
static int trials_options(void) {
    ConsoleFrame frame = {.up = true, .narrow = true, .wide = g_gameSettings.controllerMode == PLAY_MODE_TRIALS_GRAPH,
                          .fighters = Menu_TrialPair() ? MENU_TRIAL_FIGHTERS : 1};
    int seats[MENU_TRIAL_FIGHTERS];
    const int seated = Menu_TrialSeats(seats);
    for (int i = 0; i < seated; i++) {
        frame.loadout[i].badges = Menu_TrialLoadout(seats[i], frame.loadout[i].badge, CONSOLE_FRAME_BADGES);
    }
    ConsoleFrame_Set(&frame); /* before the open, which builds the page */
    const int opened = UI_ScreenOpen(TRIALS_NEXT_OPTIONS);
    if (opened != MOTECH_OK) {
        ConsoleFrame_Set(nullptr);
    }
    return opened;
}

void G_TrialsMapClosed(void) {
    trials_kept = TRIALS_NOT_KEPT;
    TrialDrawer_Shut();
}

/**
 * Answers the quit question of the mission tree: YES closes the question and the tree and opens the main menu, NO and back
 * take the question down and leave the tree as it stands.
 * @param action Solved menu action.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int trials_quit(const MwuiAction *action) {
    const bool declined = action->kind == MWUI_ACT_ACTIVATE && action->id == TRIALS_ID_NO;
    if (action->kind == MWUI_ACT_BACK || declined) {
        return UI_ScreenClose(TRIALS_OWNER_QUIT);
    }
    if (action->kind == MWUI_ACT_ACTIVATE && action->id == TRIALS_ID_YES) {
        int status = UI_ScreenClose(TRIALS_OWNER_QUIT);
        for (int top = UI_ScreenTop(UI_LAYER_MENU); status == MOTECH_OK && top >= 0; top = UI_ScreenTop(UI_LAYER_MENU)) {
            status = UI_ScreenClose(top);
        }
        return status == MOTECH_OK ? UI_ScreenOpen(TRIALS_NEXT_MAIN) : status;
    }
    return action->kind == MWUI_ACT_FOCUS || action->kind == MWUI_ACT_NONE ? MOTECH_OK : MOTECH_ERR_NOT_FOUND;
}

/**
 * Goes on from the drawer into the trial it shows.
 * @return MOTECH_OK or the refusal of the start.
 */
static int trials_start(void) {
    const struct ResultsOptionEntry *stage = &g_trialCatalogueStages[g_trialCatalogue.selection];
    /* The play mode stays: it picks the preset of the two player trial. */
    Random_SetSelectedStage(stage->first, stage->second);
    return G_PauseOpenMatchStart(); /* over the map, so back from the notice is the map again */
}

/**
 * Moves the cursor of the mission tree to a trial. A page with the drawer out says its new words at once.
 * @param owner The page of the tree.
 * @param trial The trial, which is open.
 * @param drawn Whether the page is built again in any case.
 * @return MOTECH_OK, or MOTECH_ERR_NOT_FOUND for a level with no name.
 */
static int trials_pick(int owner, int trial, bool drawn) {
    g_trialCatalogue.selection = trial;
    trials_kept = trial;
    const int named = trials_read_name(trial);
    const bool builds = drawn || TrialDrawer_IsOut();
    return named == MOTECH_OK && builds ? UI_ScreenRefresh(owner) : named;
}

/**
 * Answers a tap on an open trial: the one the drawer shows starts, and any other one is shown.
 * @param owner The page of the tree.
 * @param trial The trial.
 * @return MOTECH_OK or the first failing status.
 */
static int trials_tap(int owner, int trial) {
    if (TrialDrawer_IsOut() && trial == g_trialCatalogue.selection) {
        return trials_start();
    }
    TrialDrawer_Show();
    return trials_pick(owner, trial, true);
}

/**
 * Answers back on a map: the drawer slides in. With none out, a run is kept and goes on from the list, and the mission tree asks whether
 * to leave. The question stands over the tree, which stays as it is under it.
 * @param owner The page of the map.
 * @param run Whether it is the map of a run.
 * @return MOTECH_OK or the first failing status.
 */
static int trials_back(int owner, bool run) {
    if (TrialDrawer_IsOut()) {
        TrialDrawer_Hide();
        return UI_ScreenRefresh(owner);
    }
    return run ? trials_go(owner, TRIALS_OWNER_SUBMENU) : UI_ScreenOpen(TRIALS_OWNER_QUIT);
}

/**
 * Answers the mission tree. A step moves the cursor to a stage. A tap on a stage slides the drawer out and shows it there, and a tap on
 * the stage the drawer shows, or on the drawer, starts its trial. Back slides the drawer in, and with no drawer out it asks whether to
 * leave. Back on the map of a run leads to the list then, for the run is kept. The strap of the tree and the list of a run open the options.
 * @param owner The page of the tree.
 * @param action Solved menu action.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for an id the tree does not own, or MOTECH_ERR_INVALID for a trial that is not open.
 */
static int trials_catalog(int owner, const MwuiAction *action) {
    const bool run = g_gameSettings.controllerMode == PLAY_MODE_TRIALS_GRAPH;
    if (action->kind == MWUI_ACT_BACK) {
        return trials_back(owner, run);
    }
    if (action->id == TRIALS_ID_OPTIONS) {
        return action->kind == MWUI_ACT_ACTIVATE ? trials_options() : MOTECH_OK;
    }
    if (run) {
        return TrialsFlow_MapAction(action);
    }
    if (action->kind != MWUI_ACT_ACTIVATE && action->kind != MWUI_ACT_FOCUS) {
        return MOTECH_OK;
    }
    if (action->id == TRIALS_ID_DRAWER) {
        return TrialDrawer_IsOut() ? trials_start() : MOTECH_OK;
    }
    if (action->id < TRIALS_ID_LEVEL_FIRST || action->id >= TRIALS_ID_LEVEL_FIRST + TRIALS_LEVEL_COUNT) {
        return MOTECH_ERR_NOT_FOUND;
    }
    const int trial = action->id - TRIALS_ID_LEVEL_FIRST;
    if (!Defs_TestBit(g_trialCatalogue.owned, trial)) {
        return MOTECH_ERR_INVALID;
    }
    return action->kind == MWUI_ACT_FOCUS ? trials_pick(owner, trial, false) : trials_tap(owner, trial);
}

/**
 * Reads who plays a Trial.
 * @param campaign The Trial.
 * @return The count played last, or one player when nobody chose or the Trial has no seat for it.
 */
static Headcount trials_count(const TrialsCampaign *campaign) {
    const HeadcountLimits limits = Headcount_TrialLimits(campaign->seats);
    const Headcount count = UI_SelectStateGet()->trial.count;
    return Headcount_Fits(&limits, count) ? count : (Headcount){.humans = 1};
}

int G_TrialsPrepare(Headcount count, bool *ready) {
    UI_SelectTrial *trial = &UI_SelectStateGet()->trial;
    const TrialsCampaign *campaign = TrialsCampaign_At(trials_place);
    *ready = false;
    trial->campaign = *campaign;
    trial->count = count;
    if (count.humans == TRIALS_FIGHTERS && trials_pads() < TRIALS_PADS_NEEDED) {
        return UI_ScreenOpen(TRIALS_OWNER_NOTICE);
    }
    if (campaign->graph[0] != '\0') {
        g_gameSettings.controllerMode = PLAY_MODE_TRIALS_GRAPH; /* the save file of the first player keeps the run */
    } else {
        const bool alone = count.humans + count.bots == 1;
        g_gameSettings.controllerMode = alone ? TRIALS_MODE_ONE_PLAYER : TRIALS_MODE_TWO_PLAYER;
    }
    *ready = true;
    return MOTECH_OK;
}

/**
 * Tells whether an action leaves a page: the back button, or a press on the row that says so.
 * @param action Solved menu action.
 * @param row The row.
 * @return True for either.
 */
static bool trials_leaves(const MwuiAction *action, int row) {
    const bool pressed = action->kind == MWUI_ACT_ACTIVATE && action->id == row;
    return pressed || action->kind == MWUI_ACT_BACK;
}

/**
 * Takes a Trial and leaves the list for the screen that asks who plays it.
 * @param place The place of the Trial in the list, from 0.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for a place past the end of the list or a list that is not open, or the refusal of the screen.
 */
static int trials_choose(int place) {
    if (TrialsCampaign_At(place) == nullptr) {
        return MOTECH_ERR_NOT_FOUND;
    }
    trials_place = place;
    const int closed = UI_ScreenClose(TRIALS_OWNER_SUBMENU);
    return closed != MOTECH_OK ? closed : G_PlayerFlowOpen(PLAYER_FLOW_TRIAL);
}

/**
 * Answers the list of the Trials: a Trial leads to the number of its players, and a disabled one is refused.
 * @param action Solved menu action.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int trials_list(const MwuiAction *action) {
    const bool accept = action->kind == MWUI_ACT_ACTIVATE;
    if (trials_leaves(action, TRIALS_ID_BACK)) {
        return trials_go(TRIALS_OWNER_SUBMENU, TRIALS_NEXT_MAIN);
    }
    if (action->kind == MWUI_ACT_FOCUS) {
        /* A long list turns with the cursor. */
        return TrialsCampaign_Count() > TRIALS_LIST_ROWS ? UI_ScreenRefresh(TRIALS_OWNER_SUBMENU) : MOTECH_OK;
    }
    if (!accept) {
        return MOTECH_OK;
    }
    if (action->id < TRIALS_ID_LIST_FIRST) {
        return MOTECH_ERR_NOT_FOUND;
    }
    const int place = action->id - TRIALS_ID_LIST_FIRST;
    const TrialsCampaign *campaign = TrialsCampaign_At(place);
    return campaign != nullptr && campaign->disabled ? MOTECH_ERR_UNSUPPORTED : trials_choose(place);
}

int G_TrialsList(TrialsList *list) {
    if (!list) {
        return MOTECH_ERR_INVALID;
    }
    *list = (TrialsList){.count = TrialsCampaign_Count(), .place = trials_place};
    return MOTECH_OK;
}

int G_TrialsSeats(HeadcountChoice *choice) {
    if (!choice) {
        return MOTECH_ERR_INVALID;
    }
    const TrialsCampaign *campaign = TrialsCampaign_At(trials_place);
    *choice = (HeadcountChoice){.limits = Headcount_TrialLimits(campaign->seats), .count = trials_count(campaign)};
    return MOTECH_OK;
}

const char *G_TrialsListTitle(int place) {
    const TrialsCampaign *campaign = TrialsCampaign_At(place);
    return campaign != nullptr ? campaign->title : nullptr;
}

bool G_TrialsListDisabled(int place) {
    const TrialsCampaign *campaign = TrialsCampaign_At(place);
    return campaign == nullptr || campaign->disabled;
}

TrialsNotice G_TrialsNotice(void) {
    return (TrialsNotice){RomText(ROM_TEXT_PLAYER_2), RomText(ROM_TEXT_NO_CONTROLLER)};
}

/**
 * Answers the Trials notice.
 * @param action Solved menu action.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int trials_notice(const MwuiAction *action) {
    if (trials_leaves(action, TRIALS_ID_OK)) {
        return trials_dismiss(TRIALS_OWNER_NOTICE);
    }
    return action->kind == MWUI_ACT_FOCUS || action->kind == MWUI_ACT_NONE ? MOTECH_OK : MOTECH_ERR_NOT_FOUND;
}

/**
 * Answers the intro of a new climb: accept and back alike go on to character select. The intro opens again when that page
 * refuses.
 * @param action Solved menu action.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int trials_intro(const MwuiAction *action) {
    if (!trials_leaves(action, TRIALS_ID_OK)) {
        return action->kind == MWUI_ACT_FOCUS || action->kind == MWUI_ACT_NONE ? MOTECH_OK : MOTECH_ERR_NOT_FOUND;
    }
    const int closed = UI_ScreenClose(TRIALS_OWNER_INTRO);
    if (closed != MOTECH_OK) {
        return closed;
    }
    const int opened = G_MenuOpenCharacterSelect();
    if (opened == MOTECH_OK) {
        return MOTECH_OK;
    }
    const int restored = UI_ScreenOpen(TRIALS_OWNER_INTRO);
    return restored != MOTECH_OK ? restored : opened;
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
        return trials_list(action);
    case TRIALS_OWNER_NOTICE:
        return trials_notice(action);
    case TRIALS_OWNER_QUIT:
        return trials_quit(action);
    case TRIALS_OWNER_INTRO:
        return trials_intro(action);
    case UI_SELECT_OWNER_BAG:
        return TrialsFlow_BagAction(action);
    default:
        return MOTECH_ERR_NOT_FOUND;
    }
}

/**
 * Marks the stages the tree draws. A one player tree holds the first stage and those the presets of the character lead to, any
 * other tree holds them all.
 * @param drawn Receives a mark for each stage.
 * @return MOTECH_OK, or MOTECH_ERR_NOT_FOUND for a trial with no preset.
 */
static int trials_drawn(bool drawn[TRIALS_LEVEL_COUNT]) {
    const bool all = g_gameSettings.controllerMode != TRIALS_MODE_ONE_PLAYER;
    for (int i = 0; i < TRIALS_LEVEL_COUNT; i++) {
        drawn[i] = all || i == 0;
    }
    for (int i = 0; !all && i < TRIALS_LEVEL_COUNT; i++) {
        const Preset *preset = Results_TrialPreset(i);
        if (preset == nullptr) {
            return MOTECH_ERR_NOT_FOUND;
        }
        for (size_t link = 0; link < sizeof preset->header; link++) {
            const int linked = preset->header[link] - 1; /* a trial number plus one, 0 for no link and 0xFF for no trial */
            if (linked >= 0 && linked < TRIALS_LEVEL_COUNT) {
                drawn[linked] = true;
            }
        }
    }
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
    if (g_gameSettings.controllerMode == PLAY_MODE_TRIALS_GRAPH) {
        return TrialsFlow_Catalog(catalog);
    }
    const int loaded = trials_load();
    if (loaded != MOTECH_OK) {
        return loaded;
    }
    bool drawn[TRIALS_LEVEL_COUNT];
    const int marked = trials_drawn(drawn);
    if (marked != MOTECH_OK) {
        return marked;
    }
    TrialCatalogue *map = &g_trialCatalogue;
    /* A player loaded from the options may not own the trial the cursor was on. */
    if (trials_kept != TRIALS_NOT_KEPT && Defs_TestBit(map->owned, trials_kept)) {
        map->selection = trials_kept;
    }
    trials_kept = map->selection;
    u8 *finished = g_localPlayerProfiles[map->player].levelFlags[g_gameSettings.controllerMode - 1];
    const bool all = G_OptionToggle("g_unlockAllTrials");
    *catalog = (TrialsCatalog){.focus = map->selection};
    for (int i = 0; i < TRIALS_LEVEL_COUNT; i++) {
        const s32 *next = g_trialCatalogueStages[i].neighbors;
        /* An open stage is drawn whatever the presets say: the cursor may stand on it. */
        if (Defs_TestBit(map->owned, i))
            catalog->stage[i] = all || Defs_TestBit(finished, i) ? TRIAL_STAGE_FINISHED : TRIAL_STAGE_PENDING;
        else
            catalog->stage[i] = drawn[i] ? TRIAL_STAGE_SHUT : TRIAL_STAGE_HIDDEN;
        catalog->next[i] = (TrialNeighbours){next[STAGE_RIGHT], next[STAGE_LEFT], next[STAGE_UP], next[STAGE_DOWN]};
    }
    int seats[MENU_TRIAL_FIGHTERS];
    const int seated = Menu_TrialSeats(seats);
    catalog->fighters = Menu_TrialPair() ? MENU_TRIAL_FIGHTERS : 1;
    for (int i = 0; i < seated; i++) {
        catalog->loadout[i].badges = Menu_TrialLoadout(seats[i], catalog->loadout[i].badge, CONSOLE_FRAME_BADGES);
    }
    return trials_read_name(catalog->focus);
}

/**
 * Reads the heading of the mission tree.
 * @return "TRIAL OF" and the name of the character of a one player trial, or no words in any other play mode.
 */
const char *G_TrialsHeading(void) {
    static char heading[TRIALS_NAME_BYTES];
    heading[0] = '\0';
    if (g_gameSettings.controllerMode == TRIALS_MODE_ONE_PLAYER) {
        const s32 row = Fighter_RosterRow(g_gameSettings.playerSettings[g_trialCatalogue.player].character);
        Com_Text(heading, sizeof heading, "TRIAL OF %s", *(const char *const *)g_resultCharacterHeadings[row].name);
    }
    return heading;
}

/**
 * Reads the goal of the trial under the cursor.
 * @return The goal line of the start of its match in capitals, no words for a boss of a run, or nullptr when the pack lacks the
 *         preset of the trial.
 */
const char *G_TrialsGoal(void) {
    static char goal[TRIALS_NAME_BYTES];
    if (g_gameSettings.controllerMode == PLAY_MODE_TRIALS_GRAPH) {
        TrialsFlow_Goal(goal, sizeof goal);
    } else {
        const struct ResultsOptionEntry *stage = &g_trialCatalogueStages[g_trialCatalogue.selection];
        const Preset *preset = g_gameSettings.controllerMode == TRIALS_MODE_ONE_PLAYER
                                   ? Results_OnePlayerPreset(g_trialCatalogue.selection,
                                                             g_gameSettings.playerSettings[g_trialCatalogue.player].character)
                                   : Results_TrialPreset(g_trialCatalogue.selection);
        if (preset == nullptr) {
            return nullptr;
        }
        Scene_GoalLine(&(LevelGoal){.kind = stage->first, .goal = stage->second}, preset, g_gameSettings.controllerMode, goal,
                       sizeof goal);
    }
    for (char *at = goal; *at != '\0'; at++) {
        *at = (char)toupper((unsigned char)*at);
    }
    return goal;
}

/**
 * Reads the name of the trial under the cursor.
 * @return The name of its level in capitals, valid until the cursor moves.
 */
const char *G_TrialsName(void) {
    return g_gameSettings.controllerMode == PLAY_MODE_TRIALS_GRAPH ? TrialsFlow_Name() : trials_name;
}

/**
 * Reads what the room under the cursor plays.
 * @return The mode in capitals, or no words in a play mode with no rooms, valid until the next call.
 */
const char *G_TrialsMode(void) {
    return g_gameSettings.controllerMode == PLAY_MODE_TRIALS_GRAPH ? TrialsFlow_Mode() : "";
}
