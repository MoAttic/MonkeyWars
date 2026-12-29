/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Holds the trial map and answers the actions of the trial map, its quit question, the list, the players and the notice
 * of the Trials and the Badges screen. Every move between these screens is a plain open and close with no sound: only screen 25, the match start screen of
 * another slice, whooshes.
 */
#include <ctype.h>
#include <stdint.h>
#include <stdio.h>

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
#include "TRIALS/TRIALS_FLOW.H"
#include "TRIALS/TRIALS_MATCH.H"
#include "TYPES.H"
#include "input/in_pad.h"
#include "motech/status.h"
#include "ui/screens/console_frame.h"
#include "ui/screens/headcount.h"
#include "ui/screens/rom_text.h"
#include "ui/screens/select_state.h"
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
/** Seats that can hold a player with a profile. */
constexpr int TRIALS_SEATS = 4;
/** Bytes of a level name with its terminator. */
constexpr int TRIALS_NAME_BYTES = 64;

/** The name of the trial under the cursor. */
static char trials_name[TRIALS_NAME_BYTES];
/** The trial the cursor goes back to when the options over the map close, or TRIALS_NOT_KEPT. */
constexpr int TRIALS_NOT_KEPT = -1;
static int trials_kept = TRIALS_NOT_KEPT;
/** The place of the Trial chosen last in the list. */
static int trials_place;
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
 * Leaves the humans and bots of a Trial for Player Select, which leads on to character select or to a kept run.
 * @param humans The people who play.
 * @param slot The controller of the one who asked, whose pak a Trial for one reads.
 * @return MOTECH_OK or the first failing status. The page opens again when Player Select refuses.
 */
static int trials_profiles(int humans, int slot) {
    const int closed = UI_ScreenClose(TRIALS_OWNER_PLAYERS);
    if (closed != MOTECH_OK) {
        return closed;
    }
    const int opened = G_MenuOpenPlayerSelect(humans, slot);
    if (opened != MOTECH_OK) {
        const int restored = UI_ScreenOpen(TRIALS_OWNER_PLAYERS);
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
 * Opens the Options page over the mission tree, on the glass of the steel console with the loadout of each fighter of the
 * trial beside them. The cursor of the tree stands on the same trial when the page closes.
 * @return MOTECH_OK or the refusal of the Options page, which leaves the tree as it was.
 */
static int trials_options(void) {
    ConsoleFrame frame = {.up = true, .fighters = Menu_TrialPair() ? MENU_TRIAL_FIGHTERS : 1};
    int seats[MENU_TRIAL_FIGHTERS];
    const int seated = Menu_TrialSeats(seats);
    for (int i = 0; i < seated; i++) {
        frame.loadout[i].badges = Menu_TrialLoadout(seats[i], frame.loadout[i].badge, CONSOLE_FRAME_BADGES);
    }
    ConsoleFrame_Set(&frame); /* before the open, which builds the page */
    const int opened = UI_ScreenOpen(TRIALS_NEXT_OPTIONS);
    if (opened != MOTECH_OK) {
        ConsoleFrame_Set(nullptr);
        return opened;
    }
    trials_kept = g_trialCatalogue.selection;
    return MOTECH_OK;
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
 * Answers the mission tree: the stage under the cursor shows its name, a chosen stage starts its trial, the strap opens the
 * options and back asks whether to leave. Back on the map of a run leads to the list, for the run is kept.
 * @param owner The page of the tree.
 * @param action Solved menu action.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for an id the tree does not own, or MOTECH_ERR_INVALID for a trial that is not open.
 */
static int trials_catalog(int owner, const MwuiAction *action) {
    const bool run = g_gameSettings.controllerMode == PLAY_MODE_TRIALS_GRAPH;
    if (action->kind == MWUI_ACT_BACK) {
        /* A run is kept and goes on from the list. The question stands over the tree, which stays as it is under it. */
        return run ? trials_go(owner, TRIALS_OWNER_SUBMENU) : UI_ScreenOpen(TRIALS_OWNER_QUIT);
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
    if (action->id < TRIALS_ID_LEVEL_FIRST || action->id >= TRIALS_ID_LEVEL_FIRST + TRIALS_LEVEL_COUNT) {
        return MOTECH_ERR_NOT_FOUND;
    }
    const int trial = action->id - TRIALS_ID_LEVEL_FIRST;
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
 * Puts the notice over the page that stands.
 * @param why What it says.
 * @return MOTECH_OK or the refusal of the page.
 */
static int trials_tell(UI_TrialNotice why) {
    UI_SelectStateGet()->trial.notice = why;
    return UI_ScreenOpen(TRIALS_OWNER_NOTICE);
}

/**
 * Finds the Trial chosen last. A Trial started from the console opens the page of its players before any list was read.
 * @return The Trial, or nullptr for a list that does not read.
 */
static const TrialsCampaign *trials_chosen(void) {
    if (TrialsCampaign_Count() == 0 && TrialsCampaign_Read() != MOTECH_OK) {
        return nullptr;
    }
    return TrialsCampaign_At(trials_place);
}

/**
 * Reads who plays a Trial.
 * @param campaign The Trial.
 * @return The count chosen last, or one player when nobody chose or the Trial has no seat for it.
 */
static Headcount trials_count(const TrialsCampaign *campaign) {
    const HeadcountLimits limits = Headcount_TrialLimits(campaign->seats);
    const Headcount count = UI_SelectStateGet()->trial.count;
    return Headcount_Fits(&limits, count) ? count : Headcount_Start(&limits, 1);
}

/**
 * Leads from the humans and bots of a Trial to Player Select, in the play mode of the Trial.
 * @param seat Seat of the player who asked.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int trials_begin(int seat) {
    UI_SelectTrial *trial = &UI_SelectStateGet()->trial;
    const TrialsCampaign *campaign = trials_chosen();
    if (campaign == nullptr) {
        return MOTECH_ERR_NOMEM;
    }
    trial->campaign = *campaign;
    trial->count = trials_count(campaign);
    if (trial->count.humans == TRIALS_FIGHTERS && trials_pads() < TRIALS_PADS_NEEDED) {
        return trials_tell(UI_TRIAL_NOTICE_PADS);
    }
    if (!campaign->map) {
        return trials_tell(UI_TRIAL_NOTICE_MAP);
    }
    if (campaign->graph[0] != '\0') {
        g_gameSettings.controllerMode = PLAY_MODE_TRIALS_GRAPH; /* the pak of the first player keeps the run */
    } else {
        const bool alone = trial->count.humans + trial->count.bots == 1;
        g_gameSettings.controllerMode = alone ? TRIALS_MODE_ONE_PLAYER : TRIALS_MODE_TWO_PLAYER;
    }
    return trials_profiles(trial->count.humans, seat);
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
 * Answers the list of the Trials: a Trial leads to the page of its local players, and one whose pack is missing says so.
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
    const TrialsCampaign *campaign = TrialsCampaign_At(action->id - TRIALS_ID_LIST_FIRST);
    if (campaign == nullptr) {
        return MOTECH_ERR_NOT_FOUND;
    }
    trials_place = action->id - TRIALS_ID_LIST_FIRST;
    if (!campaign->installed) {
        UI_SelectStateGet()->trial.campaign = *campaign; /* the notice names it */
        return trials_tell(UI_TRIAL_NOTICE_PACK);
    }
    return trials_go(TRIALS_OWNER_SUBMENU, TRIALS_OWNER_LOCAL);
}

/**
 * Answers the local players of a Trial: a number leads to the page of its humans and bots.
 * @param action Solved menu action.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int trials_local(const MwuiAction *action) {
    if (trials_leaves(action, HEADCOUNT_ID_BACK)) {
        return trials_go(TRIALS_OWNER_LOCAL, TRIALS_OWNER_SUBMENU);
    }
    if (action->kind != MWUI_ACT_ACTIVATE) {
        return MOTECH_OK;
    }
    TrialsSeats seats;
    const int read = G_TrialsSeats(&seats);
    if (read != MOTECH_OK) {
        return read;
    }
    const int humans = Headcount_Chosen(&seats.limits, action);
    if (humans < 0) {
        return MOTECH_ERR_NOT_FOUND;
    }
    UI_SelectStateGet()->trial.count = Headcount_Start(&seats.limits, humans);
    return trials_go(TRIALS_OWNER_LOCAL, TRIALS_OWNER_PLAYERS);
}

/**
 * Answers the humans and the bots of a Trial: two rows turn them, and Start Game leads on.
 * @param action Solved menu action.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int trials_players(const MwuiAction *action) {
    if (trials_leaves(action, HEADCOUNT_ID_BACK)) {
        return trials_go(TRIALS_OWNER_PLAYERS, TRIALS_OWNER_LOCAL);
    }
    TrialsSeats seats;
    const int read = G_TrialsSeats(&seats);
    if (read != MOTECH_OK) {
        return read;
    }
    if (Headcount_Act(&seats.limits, &seats.count, action)) {
        UI_SelectStateGet()->trial.count = seats.count;
        return UI_ScreenRefresh(TRIALS_OWNER_PLAYERS);
    }
    if (action->kind != MWUI_ACT_ACTIVATE) {
        return MOTECH_OK;
    }
    return action->id == HEADCOUNT_ID_START ? trials_begin(action->seat) : MOTECH_ERR_NOT_FOUND;
}

int G_TrialsList(bool again, TrialsList *list) {
    if (!list) {
        return MOTECH_ERR_INVALID;
    }
    const int status = again ? TrialsCampaign_Read() : MOTECH_OK;
    if (trials_place >= TrialsCampaign_Count()) {
        trials_place = 0; /* its pack is gone */
    }
    *list = (TrialsList){.count = TrialsCampaign_Count(), .place = trials_place};
    return status;
}

int G_TrialsSeats(TrialsSeats *seats) {
    if (!seats) {
        return MOTECH_ERR_INVALID;
    }
    const TrialsCampaign *campaign = trials_chosen();
    if (campaign == nullptr) {
        return MOTECH_ERR_NOMEM;
    }
    *seats = (TrialsSeats){.title = campaign->title, .limits = Headcount_TrialLimits(campaign->seats),
                           .count = trials_count(campaign)};
    return MOTECH_OK;
}

const char *G_TrialsListTitle(int place) {
    const TrialsCampaign *campaign = TrialsCampaign_At(place);
    return campaign != nullptr ? campaign->title : nullptr;
}

TrialsNotice G_TrialsNotice(void) {
    const UI_SelectTrial *trial = &UI_SelectStateGet()->trial;
    switch (trial->notice) {
    case UI_TRIAL_NOTICE_PACK:
        return (TrialsNotice){trial->campaign.title, "NEEDS ITS GAME PACK"};
    case UI_TRIAL_NOTICE_MAP:
        return (TrialsNotice){trial->campaign.title, "IS NOT IN THIS VERSION YET"};
    default:
        return (TrialsNotice){RomText(ROM_TEXT_PLAYER_2), RomText(ROM_TEXT_NO_CONTROLLER)};
    }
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
 * Answers the Badges screen: the cursor moves its brackets and the words under the grid to another medal, the strap steps
 * through the four players and back leaves for the main menu. A medal has nothing more to open.
 * @param action Solved menu action.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int trials_badges(const MwuiAction *action) {
    if (action->kind == MWUI_ACT_BACK) {
        return trials_go(BADGES_OWNER, TRIALS_NEXT_MAIN);
    }
    if (action->id == BADGES_ID_PLAYER && action->kind == MWUI_ACT_ACTIVATE) {
        badges_player = (badges_player + 1) % BADGES_PLAYERS;
        return UI_ScreenRefresh(BADGES_OWNER);
    }
    if (action->id >= BADGES_ID_MEDAL_FIRST && action->id < BADGES_ID_MEDAL_FIRST + BADGES_MEDAL_TOTAL) {
        return action->kind == MWUI_ACT_FOCUS ? UI_ScreenRefresh(BADGES_OWNER) : MOTECH_OK;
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
        return trials_list(action);
    case TRIALS_OWNER_NOTICE:
        return trials_notice(action);
    case TRIALS_OWNER_QUIT:
        return trials_quit(action);
    case TRIALS_OWNER_LOCAL:
        return trials_local(action);
    case TRIALS_OWNER_PLAYERS:
        return trials_players(action);
    case BADGES_OWNER:
        return trials_badges(action);
    case UI_SELECT_OWNER_BAG:
        return TrialsFlow_BagAction(action);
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
    trials_kept = TRIALS_NOT_KEPT;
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
    if (g_gameSettings.controllerMode == PLAY_MODE_TRIALS_GRAPH) {
        return TrialsFlow_Heading();
    }
    heading[0] = '\0';
    if (g_gameSettings.controllerMode == TRIALS_MODE_ONE_PLAYER) {
        const s32 row = Key_FindKeyIndex(g_gameSettings.playerSettings[g_trialCatalogue.player].character);
        (void)snprintf(heading, sizeof heading, "TRIAL OF %s", *(const char *const *)g_resultCharacterHeadings[row].name);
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
        const Preset *preset = Results_TrialPreset(g_trialCatalogue.selection);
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
