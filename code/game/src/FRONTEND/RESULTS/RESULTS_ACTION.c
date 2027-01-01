/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Game side of the declarative match results (17) and trial results (18) screens: the snapshots of the finished
 * match and trial, the row actions and the sweep over the match that opens either screen.
 */
#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "PORT/ARENA_ROTATION.H"
#include "PORT/MENU_SOUND.H"
#include "PORT/RESULTS_AWARDS.H"
#include "PORT/FIGHTER_SEAT.H"
#include "PORT/MATCH_ROLES.H"
#include "PORT/MENU_SEAM.H"
#include "PORT/PLAYER_STORE.H"
#include "PORT/TRIAL_PARTNER.H"
#include "../MATCH/MATCH_INTERNAL.h"
#include "RESULTS_ACTION.h"
#include "TRIALS/TRIALS_MATCH.H"

#include "ACHIEVE/ACHIEVE_OPENRESULTSFRONTEND.H"
#include "ACHIEVE/ACHIEVE_RECORDTRIAL.H"
#include "ACHIEVE/MATCH_GETRESULTTEXT.H"
#include "COMMON/LEVEL_GOAL.H"
#include "COMMON/MENULISTSCREEN.H"
#include "COMMON/MENU_OPTIONS_AND_RESULTS.H"
#include "COMMON/REQUESTRECAT10.H"
#include "COMMON/RESULTS_HEADING_CHARACTER.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SETTINGSRECAT24.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "FRONTEND/FRONTEND_ACCUMULATEPLAYERSTATISTICS.H"
#include "FRONTEND/RESULTS_SCREEN_TEXT.H"
#include "PORT/SCREEN_SWITCH.H"
#include "PORT/GAME_FAIL.H"
#include "TYPES.H"
#include "modes/modes.h"
#include "motech/status.h"
#include "qcommon/com_format.h"
#include "qcommon/com_pakname.h"
#include "ui/screens/cover_screens.h"
#include "ui/screens/match_ids.h"
#include "ui/screens/pause_ids.h"
#include "ui/screens/results_screens.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"

extern char *Match_UpdateRankText(s32 index);
extern void Match_UpdateMatchCounters(s32 playerIndex, s32 counterIndex);
extern int g_resultAchievementBadgeImages[];
extern struct ResultsHeadingCharacter g_resultCharacterHeadings[];
extern s32 g_selectedLevelId;

/** The map of the Trials of two players. */
enum { RESULTS_SCREEN_TRIALS = 15 };

/** The play modes of a match and of a Trial of two players, whose results open on screen 17. */
enum { RESULTS_MODE_MATCH = 0, RESULTS_MODE_TWO_PLAYERS = 2 };

/** The rank of a player without a team. */
enum { RESULTS_RANK_NONE = 0xFF };

/** Bytes of the level name the pack holds, less the terminator. */
enum { RESULTS_LEVEL_BYTES = 63 };

/** The difficulties of a bot. */
enum { RESULTS_DIFFICULTIES = 3 };

/** The mark of a medal place that stays empty. */
enum { RESULTS_NO_MEDAL = -1 };

/** The medals a player earned in the last recorded match, in the order the match gave them. */
#define NO_MEDALS {RESULTS_NO_MEDAL, RESULTS_NO_MEDAL}
static s32 s_new_medals[][RESULTS_MAX_MEDALS] = {NO_MEDALS, NO_MEDALS, NO_MEDALS, NO_MEDALS,
                                                 NO_MEDALS, NO_MEDALS, NO_MEDALS, NO_MEDALS};
static_assert(sizeof s_new_medals / sizeof s_new_medals[0] == IN_PLAYERS && RESULTS_MAX_MEDALS == 2,
              "every local profile starts with no medal");

bool G_ResultsNewMedal(int player, int medal) {
    for (int i = 0; player >= 0 && player < IN_PLAYERS && i < RESULTS_MAX_MEDALS; i++) {
        if (s_new_medals[player][i] == medal) {
            return true;
        }
    }
    return false;
}

/** The new awards of each profile, beside the medals of the cartridge. */
static struct NewAwards {
    int count;
    char key[RESULTS_MAX_MEDALS][RESULTS_AWARD_CAPACITY];
} s_new_awards[IN_PLAYERS];
static_assert((int)RESULTS_AWARD_CAPACITY == (int)HONORS_KEY_BYTES, "a seat holds the key of a badge");

void G_ResultsSetAwards(int player, int count, char keys[][HONORS_KEY_BYTES]) {
    if (player < 0 || player >= IN_PLAYERS) {
        return;
    }
    struct NewAwards *held = &s_new_awards[player];
    held->count = count < RESULTS_MAX_MEDALS ? count : RESULTS_MAX_MEDALS;
    for (int i = 0; i < held->count; i++) {
        Com_Text(held->key[i], sizeof held->key[i], "%s", keys[i]);
    }
}

/**
 * Puts the new awards of a player into the room its medals leave.
 * @param slot The settings slot of the player.
 * @param seat The seat, whose medals are in it already.
 */
static void add_awards(int slot, ResultsSeat *seat) {
    const struct NewAwards *held = slot < IN_PLAYERS ? &s_new_awards[slot] : nullptr;
    seat->awards = 0;
    for (int i = 0; held != nullptr && i < held->count && seat->medals + seat->awards < RESULTS_MAX_MEDALS; i++) {
        memcpy(seat->award[seat->awards++], held->key[i], sizeof held->key[i]);
    }
}

/**
 * The goal the table shows. A mode past the four match types of the cartridge scores by points, for teams when the match has
 * them.
 * @return The goal.
 */
static ResultsGoal results_goal(void) {
    if (g_currentResultMode.kind < RESULTS_GOAL_COUNT) {
        return (ResultsGoal)g_currentResultMode.kind;
    }
    return g_gameSettings.counters.teams != 0 ? RESULTS_GOAL_TEAM_FRAGS : RESULTS_GOAL_DEATHMATCH;
}

/**
 * Tells whether the match is scored by teams.
 * @return true for capture the flag and team frags.
 */
static bool results_by_team(void) {
    return results_goal() == RESULTS_GOAL_FLAGS || results_goal() == RESULTS_GOAL_TEAM_FRAGS;
}

/**
 * The total of a player's team: captures in capture the flag, else points.
 * @param record The player.
 * @return The total, or -1 for a player of no team.
 */
static int results_team_total(const Shared_PlayerSettingsRecord *record) {
    const CGameStatus *status = &g_gameSettings.counters;
    if (record->rank >= RESULTS_TEAM_COUNT) {
        /* A mode has more teams than the table of totals, and gives each player the score of its team. */
        return record->rank == RESULTS_RANK_NONE ? -1 : record->score;
    }
    const bool flags = Modes_GoalOf(g_currentResultMode.kind) == MODES_GOAL_FLAGS;
    return flags ? status->counts[record->rank] : status->scores[record->rank];
}

/**
 * What the match ranks its players by: the limit that ended it, or the goal when no score limit did.
 * @return MATCH_END_SCORE_LIMIT for frags, MATCH_END_TAG_LIMIT for tags or MATCH_END_POINT_TARGET for flags.
 */
static int results_ranking(void) {
    const int reason = Frontend_GetMatchEndReason();
    if (reason != MATCH_END_TIME_UP) {
        return reason;
    }
    return G_ResultsGoalReason();
}

/**
 * Orders two players by their own score, then by their frags.
 * @param a The first player.
 * @param b The second player.
 * @param ranking What the match ranks by.
 * @return Above zero when b stands before a, below zero when a stands before b, 0 for a tie.
 */
static int results_compare_scores(const Shared_PlayerSettingsRecord *a, const Shared_PlayerSettingsRecord *b, int ranking) {
    int lead = 0;
    if (ranking == MATCH_END_TAG_LIMIT) {
        lead = b->resultScore - a->resultScore;
    } else if (ranking == MATCH_END_POINT_TARGET) {
        lead = b->resultAlternate - a->resultAlternate;
    }
    return lead != 0 ? lead : b->score - a->score;
}

/**
 * Orders two players by the total of their teams alone. Teams of one total tie, whatever their numbers are.
 * @param a The first player.
 * @param b The second player.
 * @param ranking Unused, a team total does not depend on it.
 * @return Above zero when b stands before a, below zero when a stands before b, 0 for a tie.
 */
static int results_compare_totals(const Shared_PlayerSettingsRecord *a, const Shared_PlayerSettingsRecord *b, int ranking) {
    (void)ranking;
    return results_team_total(b) - results_team_total(a);
}

/**
 * Orders two players of one team by score. Players of two teams, and players of no team, keep their places.
 * @param a The first player.
 * @param b The second player.
 * @param ranking What the match ranks by.
 * @return Above zero when b stands before a, below zero when a stands before b, 0 to leave both.
 */
static int results_compare_mates(const Shared_PlayerSettingsRecord *a, const Shared_PlayerSettingsRecord *b, int ranking) {
    return a->rank == b->rank && a->rank != RESULTS_RANK_NONE ? results_compare_scores(a, b, ranking) : 0;
}

/**
 * Moves each player up past the neighbours it stands before. Players that tie keep their order.
 * @param slots The settings slots, sorted in place.
 * @param seats How many there are.
 * @param ranking What the match ranks by.
 * @param compare Orders two neighbours, above zero when the second stands before the first.
 */
static void results_sort(int *slots, int seats, int ranking,
                         int (*compare)(const Shared_PlayerSettingsRecord *, const Shared_PlayerSettingsRecord *, int)) {
    const Shared_PlayerSettingsRecord *records = g_gameSettings.playerSettings;
    for (int i = 1; i < seats; i++) {
        const int slot = slots[i];
        int at = i;
        for (; at > 0 && compare(&records[slots[at - 1]], &records[slot], ranking) > 0; at--) {
            slots[at] = slots[at - 1];
        }
        slots[at] = slot;
    }
}

/**
 * Lists the players of the match in the order of the table, best first, as ScenarioSetup_SortResultsPlayers does. A team game
 * sorts by team total, then by score between neighbours of one team, so teams of one total stay mixed in slot order.
 * @param slots Receives the settings slots.
 * @param ranking What the match ranks by.
 * @return How many players there are.
 */
static int results_order(int slots[RESULTS_MAX_SEATS], int ranking) {
    int seats = 0;
    for (int slot = 0; slot < RESULTS_MAX_SEATS; slot++) {
        if (g_gameSettings.playerSettings[slot].enabled == 1) {
            slots[seats++] = slot;
        }
    }
    if (results_by_team()) {
        results_sort(slots, seats, ranking, results_compare_totals);
        results_sort(slots, seats, ranking, results_compare_mates);
    } else {
        results_sort(slots, seats, ranking, results_compare_scores);
    }
    return seats;
}

/**
 * Tells whether a settings slot holds a bot. Only the slots with a local profile can hold a human.
 * @param slot The settings slot.
 * @return true for every slot past the profiles and for a locked slot.
 */
static bool results_bot(int slot) {
    return slot >= IN_PLAYERS || g_gameSettings.playerSettings[slot].locked != 0;
}

/**
 * Copies one player of the finished match, as ScenarioSetup_FillResultRows shows it.
 * @param slot The settings slot of the player.
 * @param seat Receives the player.
 * @return true, or false for a bot of no known difficulty.
 */
static bool results_seat(int slot, ResultsSeat *seat) {
    const Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[slot];
    if (!results_bot(slot)) {
        const Profile *profile = &g_localPlayerProfiles[slot];
        static_assert(sizeof seat->name >= COM_PAKNAME_TEXT, "a seat holds every name of a pak");
        (void)Com_PakNameDecode(profile->name, seat->name); /* a damaged name reads as none */
        Com_Text(seat->title, sizeof seat->title, "%s", Match_UpdateRankText(slot));
        for (int i = 0; i < RESULTS_MAX_MEDALS; i++) {
            if (s_new_medals[slot][i] != RESULTS_NO_MEDAL) {
                seat->medal[seat->medals++] = g_resultAchievementBadgeImages[s_new_medals[slot][i]];
            }
        }
    } else {
        if (record->team >= RESULTS_DIFFICULTIES) {
            (void)fprintf(stderr, "results: bot in slot %d has difficulty %d\n", slot, record->team);
            return false;
        }
        /* The record name may fill its bytes with no terminator. A pack title and the name of a boss end. */
        const char *label = Fighter_Label(record);
        const size_t room = label == (const char *)record->name ? sizeof record->name : sizeof seat->name - 1;
        Com_Text(seat->name, sizeof seat->name, "%.*s", (int)room, label);
        for (char *at = seat->name; *at != '\0'; at++) {
            *at = (char)toupper((unsigned char)*at);
        }
        Com_Text(seat->title, sizeof seat->title, "%s", resultsRankText(record->team));
    }
    seat->portrait = Fighter_Portrait(record);
    seat->team = record->rank < RESULTS_TEAM_COUNT ? record->rank : RESULTS_TEAM_NONE;
    seat->frags = record->score;
    seat->deaths = record->unknown02 + record->total;
    seat->hit_percent = g_playerCountedShots[slot] > 0 ? g_playerHitCounts[slot] * 100 / g_playerCountedShots[slot] : 0;
    const ModesGoal goal = Modes_GoalOf(g_currentResultMode.kind);
    if (goal == MODES_GOAL_FLAGS) {
        seat->objective = record->resultAlternate;
    } else if (goal == MODES_GOAL_TAGS) {
        seat->objective = record->resultScore;
    } else {
        seat->objective = 0;
    }
    return true;
}

/**
 * Lists the buttons of the finished match from left to right. Each leads to a place of its own, save those of a Trial of two players,
 * which both open their map as on the cartridge. A Gauntlet past its last arena has no next match, and a run of The Netherscape is
 * kept after every room, so its map alone follows.
 * @param row Receives the RESULTS_ROW_ ids.
 * @return How many there are, 1 to RESULTS_MAX_ROWS.
 */
static int results_rows(int row[RESULTS_MAX_ROWS]) {
    int rows = 0;
    if (g_gameSettings.controllerMode == PLAY_MODE_TRIALS_GRAPH) {
        row[rows++] = RESULTS_ROW_CONTINUE;
        return rows;
    }
    if (g_gameSettings.controllerMode != RESULTS_MODE_MATCH) {
        row[rows++] = RESULTS_ROW_CONTINUE;
    } else if (Menu_IsQuickmatchMatch()) {
        row[rows++] = RESULTS_ROW_NEXT;
    } else {
        if (!Rotation_Runs()) {
            row[rows++] = RESULTS_ROW_REMATCH;
        } else if (Rotation_Leads()) {
            row[rows++] = RESULTS_ROW_NEXT;
        }
        row[rows++] = RESULTS_ROW_ARENAS;
    }
    row[rows++] = RESULTS_ROW_QUIT;
    return rows;
}

/**
 * Copies what both results pages show beside their players: the buttons, how the save of the players went and the level name.
 * @param view Receives them.
 */
static void results_lines(ResultsView *view) {
    view->rows = results_rows(view->row);
    Com_Text(view->save, sizeof view->save, "%s", Achieve_SaveText());
    /* The buffer Scene_LoadLevelResources filled with Scene_CopyLevelName when the level loaded. */
    memcpy(view->level, g_world.resources.levelNameBuffer, RESULTS_LEVEL_BYTES);
    view->level[RESULTS_LEVEL_BYTES] = '\0';
}

/**
 * Copies the finished match: every player, humans and bots, best first, the buttons, the level name and how the save of the players
 * went. A lost Trial of two players says so.
 * A player the table cannot show leaves no seat, and the page refuses a view without seats.
 * @param view Receives the snapshot.
 */
void G_ResultsSnapshot(ResultsView *view) {
    int slots[RESULTS_MAX_SEATS];
    const int ranking = results_ranking();
    const int seats = results_order(slots, ranking);

    memset(view, 0, sizeof *view);
    view->goal = results_goal();
    results_lines(view);
    if (g_gameSettings.controllerMode == RESULTS_MODE_TWO_PLAYERS && Achieve_TrialOutcome()->failed) {
        view->notice = RESULTS_NOTICE_FAILED;
    }

    for (int i = 0; i < seats; i++) {
        if (!results_seat(slots[i], &view->seat[i])) {
            return;
        }
        view->person[i] = !results_bot(slots[i]);
        if (view->person[i]) {
            add_awards(slots[i], &view->seat[i]);
        }
    }
    view->seats = seats;
}

/**
 * Picks the middle line of a trial result and names the character it speaks of.
 * @param outcome What the trial gave.
 * @param view Receives the line.
 */
static void results_notice(const TrialOutcome *outcome, ResultsView *view) {
    if (outcome->failed) {
        view->notice = RESULTS_NOTICE_FAILED;
    } else if (outcome->unlocked >= 0) {
        const struct ResultsHeadingCharacter *heading = &g_resultCharacterHeadings[Fighter_RosterRow(outcome->unlocked)];
        view->notice = RESULTS_NOTICE_UNLOCKED;
        Com_Text(view->unlocked, sizeof view->unlocked, "%s", *(const char *const *)heading->name);
        for (char *at = view->unlocked; *at != '\0'; at++) {
            *at = (char)toupper((unsigned char)*at);
        }
    } else if (outcome->campaign_done) {
        view->notice = RESULTS_NOTICE_FRAG_FEST_DONE;
    } else if (outcome->ladder_done) {
        view->notice = RESULTS_NOTICE_TIME_TRIAL_DONE;
    }
}

/**
 * Copies the player of the finished trial and what the trial gave, as Achieve_CreateResultsScreen fills the page. The badge
 * of a boss trial stands among the medals. In a run the frags and the tags are those of all who count together.
 * @param view Receives the snapshot.
 */
void G_ResultsTrialSnapshot(ResultsView *view) {
    const TrialOutcome *outcome = Achieve_TrialOutcome();

    memset(view, 0, sizeof *view);
    view->goal = RESULTS_GOAL_FRAG_TAG;
    view->trial_flags = Modes_GoalOf(g_currentResultMode.kind) == MODES_GOAL_FLAGS;
    results_lines(view);
    ResultsSeat *seat = &view->seat[0];
    if (!results_seat(outcome->player, seat)) {
        return;
    }
    const Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[outcome->player];
    seat->frags = Seat_SideFrags(record);
    if (Modes_GoalOf(g_currentResultMode.kind) == MODES_GOAL_TAGS) {
        seat->objective = Seat_SideTags(record);
    }
    view->seats = 1;
    seat->team = RESULTS_TEAM_NONE;
    seat->medals = 0;
    if (outcome->badge >= 0) {
        seat->medal[seat->medals++] = g_resultAchievementBadgeImages[outcome->badge];
    }
    add_awards(outcome->player, seat);
    results_notice(outcome, view);
    view->repeated = outcome->repeated;
    const char *reward = outcome->words;
    if (reward == nullptr && outcome->reward >= 0) {
        reward = Match_GetResultText(outcome->reward);
    }
    Com_Text(view->reward, sizeof view->reward, "%s", reward != nullptr ? reward : "");
}

int G_ResultsWinner(void) {
    int slots[RESULTS_MAX_SEATS];
    const int seats = results_order(slots, results_ranking());
    return seats > 0 && !results_bot(slots[0]) ? slots[0] : -1;
}

/**
 * Records the finished match in the profiles of its humans, as ScenarioSetup_OpenResultsScreen does: the kills and deaths of
 * every match, then for a match that is no trial the win of the first row and the medals. A bot in the first row takes no win.
 * The table shows the medals of this match until the next one is recorded. A match that does not count for the record of a
 * player counts in the save file of that player instead. A Quickmatch is written nowhere.
 */
void G_ResultsRecordMatch(void) {
    int slots[RESULTS_MAX_SEATS];

    for (int player = 0; player < IN_PLAYERS; player++) {
        for (int i = 0; i < RESULTS_MAX_MEDALS; i++) {
            s_new_medals[player][i] = RESULTS_NO_MEDAL;
        }
    }
    Frontend_AccumulatePlayerStatistics();
    if (g_gameSettings.controllerMode != 0) {
        return;
    }
    if (results_order(slots, results_ranking()) == 0) {
        (void)fprintf(stderr, "results: the finished match has no player\n");
        return;
    }
    /* The win counters are kept per profile, so a bot has none to count in. */
    if (!results_bot(slots[0]) && PlayerStore_KeepsRecord(slots[0])) {
        Match_UpdateMatchCounters(slots[0], g_selectedLevelId);
    }
    Frontend_AwardResultAchievements(s_new_medals);
    if (!Menu_IsQuickmatchMatch()) {
        PlayerStore_CountMatch(slots[0]);
    }
}

/** Goes on to the map of the Trials of two players behind the black of the sweep. */
static int arrive_trials(void) {
    G_PauseReleaseMatch();
    Frontend_OpenControllerModeResults();
    return MOTECH_OK;
}

/** Starts the same match again behind the black of the sweep. */
static int arrive_rematch(void) {
    G_PauseReleaseMatch();
    Frontend_ReplayMatch();
    return MOTECH_OK;
}

/** Starts the next arena of the rotation or the next Quickmatch behind the black of the sweep. */
static int arrive_match(void) {
    G_PauseReleaseMatch();
    Frontend_StartNextMatch();
    return MOTECH_OK;
}

/** Opens the map page of Create Match behind the black of the sweep. A rotation ends there. */
static int arrive_arenas(void) {
    G_RolesEnd();
    Rotation_End();
    G_PauseReleaseMatch();
    G_ScreenSwitch(MATCH_SCREEN_MAPS);
    return MOTECH_OK;
}

/**
 * Goes on to the map page with the mode and the arena that were played.
 * @return The refusal of the setup, which leaves the results as they stand, or the status of the sweep.
 */
static int results_arenas(void) {
    const int ready = Setup_Return(g_currentResultMode.kind, g_selectedLevelId);
    return ready != MOTECH_OK ? ready : G_PauseSweep(MENU_SWEEP_MATCH, arrive_arenas);
}

/**
 * Leaves the match results at once: a match for the main menu, where a rotation and a Quickmatch end, and a Trial of two players for
 * its map.
 * @return MOTECH_OK.
 */
static int results_quit(void) {
    const bool match = g_gameSettings.controllerMode == RESULTS_MODE_MATCH;
    G_RolesEnd();
    Rotation_End();
    G_PauseReleaseMatch();
    if (match && Menu_IsQuickmatchMatch()) {
        (void)Menu_ResolveMatchExitScreen(PAUSE_EXIT_MULTIPLAYER_SETUP); /* forgets that Quickmatch started the match */
    }
    G_ScreenSwitch(match ? PAUSE_EXIT_MAIN_MENU : RESULTS_SCREEN_TRIALS);
    return MOTECH_OK;
}

/**
 * Leaves the trial results for the main menu.
 * @return MOTECH_OK.
 */
static int preview_quit(void) {
    G_RolesEnd();
    G_PauseReleaseMatch();
    G_ScreenSwitch(PAUSE_EXIT_MAIN_MENU);
    return MOTECH_OK;
}

/**
 * Leaves the trial results: ends the match under them and opens the screen that follows, the trial map.
 * @return MOTECH_OK.
 */
static int preview_leave(void) {
    G_PauseReleaseMatch();
    Achieve_SelectPostResultScreen();
    return MOTECH_OK;
}

/**
 * Handles one pressed button of a results page.
 * @param owner Screen owner id, 17 or 18.
 * @param id Row id from results_screens.h.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for a button the page does not show, or the refusal of what it leads to.
 */
static int results_press(int owner, int id) {
    const bool match = owner == RESULTS_OWNER_RESULTS;
    int row[RESULTS_MAX_ROWS];
    bool shown = false;
    for (int i = results_rows(row) - 1; i >= 0; i--) {
        shown = shown || row[i] == id;
    }
    if (!shown) {
        return MOTECH_ERR_NOT_FOUND;
    }
    switch (id) {
    case RESULTS_ROW_CONTINUE:
        return match ? G_PauseSweep(MENU_SWEEP_MATCH, arrive_trials) : preview_leave();
    case RESULTS_ROW_REMATCH:
        return G_PauseSweep(MENU_SWEEP_MATCH, arrive_rematch);
    case RESULTS_ROW_NEXT:
        return G_PauseSweep(MENU_SWEEP_MATCH, arrive_match);
    case RESULTS_ROW_ARENAS:
        return results_arenas();
    case RESULTS_ROW_QUIT:
        return match ? results_quit() : preview_quit();
    default:
        return MOTECH_ERR_NOT_FOUND;
    }
}

/**
 * Presses the last button of a results page for the back button: QUIT, or CONTINUE where a run of The Netherscape has it alone.
 * @param owner Screen owner id, 17 or 18.
 * @return The answer of the button.
 */
static int results_back(int owner) {
    int row[RESULTS_MAX_ROWS];
    const int rows = results_rows(row);
    return results_press(owner, row[rows - 1]);
}

/**
 * Routes one solved menu action of screens 17 and 18.
 * @param owner Screen owner id, 17 or 18.
 * @param action Solved action from UI_ScreenInput.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for no action, or MOTECH_ERR_NOT_FOUND for an unknown owner or row.
 */
int G_MenuResultsAction(int owner, const MwuiAction *action) {
    if (!action) {
        return MOTECH_ERR_INVALID;
    }
    if (owner != RESULTS_OWNER_RESULTS && owner != RESULTS_OWNER_PREVIEW) {
        return MOTECH_ERR_NOT_FOUND;
    }
    switch (action->kind) {
    case MWUI_ACT_NONE:
    case MWUI_ACT_FOCUS:
    case MWUI_ACT_ADJUST:
        return MOTECH_OK;
    case MWUI_ACT_BACK:
        return results_back(owner);
    case MWUI_ACT_ACTIVATE:
        return results_press(owner, action->id);
    case MWUI_ACT_LEVEL: /* neither page holds a slider or a grid that scrolls */
    case MWUI_ACT_PAGE:
        break;
    }
    return MOTECH_ERR_INVALID;
}

/** The results screen the running sweep opens. */
static int s_swept_screen;

/**
 * Sounds the menu whoosh and sweeps the finished match to black, as the cartridge does while its results page is hidden.
 * The page opens once the sweep ends.
 * @param owner RESULTS_OWNER_RESULTS or RESULTS_OWNER_PREVIEW.
 */
void G_ResultsOpen(int owner) {
    const int played = G_MenuWhoosh(nullptr);
    if (played != MOTECH_OK) {
        G_Fatal("the results whoosh was refused: status %d", played);
    }
    s_swept_screen = owner;
    menu_sweep_reset(MENU_COVER_RESULTS);
    (void)menu_sweep_start(MENU_COVER_RESULTS, MENU_SWEEP_MATCH);
    const int cut = UI_ScreenCut(COVER_OWNER_RESULTS, UI_CUT_SETTLED);
    if (cut != MOTECH_OK) {
        G_Fatal("the results wipe could not open: status %d", cut);
    }
}

void G_ResultsFrameTick(double seconds) {
    if (menu_sweep_step(MENU_COVER_RESULTS, seconds) != MENU_SWEEP_OVER) {
        return;
    }
    menu_sweep_reset(MENU_COVER_RESULTS);
    G_ScreenSwitch(s_swept_screen);
    const int status = UI_ScreenClose(COVER_OWNER_RESULTS);
    if (status != MOTECH_OK) {
        G_Fatal("the results wipe failed: status %d", status);
    }
}
