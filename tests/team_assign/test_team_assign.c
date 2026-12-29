/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_team_assign.c
 * @brief The team of each fighter: a team of people against bots from the menu to the seats of the match, the deal, fighters
 *        that join and leave, one team for everyone, the actions of the TEAMS page and a match of a thousand fighters.
 */
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "COMMON/REQUESTRECAT10.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "PORT/FIGHTER_SEAT.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/TEAM_ASSIGN.H"
#include "audio/s_events.h"
#include "motech/status.h"
#include "test_check.h"
#include "ui/mwui_input.h"
#include "ui/screens/team_select.h"

/* ---- the game and the menu around the unit ------------------------------------------------------------------------ */

struct Shared_Game g_gameSettings;
struct PlayerJoinRequestEntry g_joinRequestEntries[JOIN_REQUESTS];
static int s_opened, s_closed, s_refreshed, s_cues;
static uint32_t s_held;

int UI_ScreenOpen(int owner);
int UI_ScreenClose(int owner);
int UI_ScreenRefresh(int owner);

int TeamSelect_HoldPage(const TeamSelectView *view) {
    s_held = view->fighters;
    return MOTECH_OK;
}
int S_EventsPreload(void) {
    return MOTECH_OK;
}

int S_EventPlay(uint32_t cue, const S_EventSource *source, uint32_t *voice) {
    (void)source;
    (void)voice;
    (void)cue;
    s_cues++;
    return MOTECH_OK;
}
int UI_ScreenOpen(int owner) {
    s_opened += owner == TEAM_SELECT_OWNER;
    return MOTECH_OK;
}
int UI_ScreenClose(int owner) {
    s_closed += owner == TEAM_SELECT_OWNER;
    return MOTECH_OK;
}
int UI_ScreenRefresh(int owner) {
    s_refreshed += owner == TEAM_SELECT_OWNER;
    return MOTECH_OK;
}
void G_Fatal(const char *format, ...) {
    va_list args;
    va_start(args, format);
    (void)vfprintf(stderr, format, args);
    va_end(args);
    exit(EXIT_FAILURE);
}
s32 Join_CountUsedSlots(void) {
    s32 count = 0;
    for (int i = 0; i < JOIN_REQUESTS; i++)
        count += g_joinRequestEntries[i].id >= 0;
    return count;
}
void Fighter_Seat(Shared_PlayerSettingsRecord *record, int number) {
    record->character = (s8)number;
}
int Fighter_Portrait(const Shared_PlayerSettingsRecord *record) {
    return 100 + record->character;
}

/** Sets the match up: people in the first seats and bots that wait for theirs. */
static void set_up(int people, int bots) {
    memset(g_gameSettings.playerSettings, 0, sizeof g_gameSettings.playerSettings);
    for (int i = 0; i < people; i++) {
        g_gameSettings.playerSettings[i].enabled = 1;
        g_gameSettings.playerSettings[i].character = (s8)(i + 1);
    }
    for (int i = 0; i < JOIN_REQUESTS; i++)
        g_joinRequestEntries[i].id = i < bots ? 10 + i : -1;
    G_TeamsFollow();
}

/** Seats the bots as Join_SeatJoinRequests does: the first one in the highest seat. */
static void seat_bots(int bots) {
    for (int i = 0; i < bots; i++) {
        g_gameSettings.playerSettings[7 - i].enabled = 1;
        g_gameSettings.playerSettings[7 - i].locked = 1;
    }
}

static void press(int kind, int id, int delta) {
    const MwuiAction action = {.kind = (MwuiActionKind)kind, .id = id, .delta = delta};
    Test_Check(G_TeamSelectAction(&action) == MOTECH_OK, "the page takes the action");
}

/** Checks the teams of the fighters in the order of the deal. */
static void check_teams(const TeamAssign *assign, const uint32_t *teams, uint32_t count, const char *what) {
    bool same = assign->count == count;
    for (uint32_t i = 0; same && i < count; i++)
        same = assign->fighters[i].team == teams[i];
    Test_Check(same, what);
}
#define CHECK_TEAMS(assign, what, ...)                                                                                  \
    check_teams(assign, (const uint32_t[]){__VA_ARGS__}, sizeof(uint32_t[]){__VA_ARGS__} / sizeof(uint32_t), what)

/* ---- the checks --------------------------------------------------------------------------------------------------- */

/** Two people choose one team and the two bots the other, and the seats of the match have those teams. */
static void check_people_against_bots(void) {
    set_up(2, 2);
    Test_Check(G_TeamsCount() == 0 && G_TeamOfSeat(0) == TEAM_ASSIGN_NONE, "a match opens with teams off");
    Test_Check(G_TeamSelectOpen("LAST STAND") == MOTECH_ERR_INVALID && s_opened == 0, "and the page does not open then");
    TeamAssign_TurnTeams(G_Teams(), 1);
    CHECK_TEAMS(G_Teams(), "two teams are dealt in turn, people first", 0, 1, 0, 1);
    Test_Check(G_TeamSelectOpen(nullptr) == MOTECH_ERR_INVALID &&
                   G_TeamSelectOpen("A MODE WITH A NAME OF FORTY LETTERS OR SO") == MOTECH_ERR_INVALID && s_opened == 0,
               "a mode with no name or one that does not fit opens no page");
    Test_Check(G_TeamSelectOpen("LAST STAND") == MOTECH_OK && s_opened == 1, "with teams on the page opens");
    press(MWUI_ACT_ADJUST, TEAM_SELECT_ID_ROW + 1, -1);
    press(MWUI_ACT_ADJUST, TEAM_SELECT_ID_ROW + 2, 1);
    CHECK_TEAMS(G_Teams(), "the people stand together against the bots", 0, 0, 1, 1);
    Test_Check(s_cues == 0 && s_refreshed == 2 && s_held == 4, "each change shows at once, with its pictures, and the page sounds it");

    TeamSelectView view;
    G_TeamSelectSnapshot(&view);
    Test_Check(view.fighters == 4 && view.teams == 2 && view.cursor == 2 && !view.one_holds_all &&
                   strcmp(view.mode, "LAST STAND") == 0,
               "the page shows the match");
    Test_Check(!view.row[1].bot && view.row[1].number == 2 && view.row[1].portrait == 102 && view.row[1].team == 0 &&
                   view.row[2].bot && view.row[2].number == 1 && view.row[2].portrait == 110 && view.row[2].team == 1,
               "each row has its fighter and its team");

    press(MWUI_ACT_ACTIVATE, TEAM_SELECT_ID_ROW + 2, 0);
    Test_Check(s_closed == 1, "a press returns to the match options");
    seat_bots(2);
    Test_Check(G_TeamsCount() == 2 && G_TeamOfSeat(0) == 0 && G_TeamOfSeat(1) == 0 && G_TeamOfSeat(7) == 1 &&
                   G_TeamOfSeat(6) == 1,
               "the seats of the match have the chosen teams");
    Test_Check(G_TeamOfSeat(2) == TEAM_ASSIGN_NONE && G_TeamOfSeat(8) == TEAM_ASSIGN_NONE &&
                   G_TeamOfSeat(UINT32_MAX) == TEAM_ASSIGN_NONE,
               "an empty seat and a seat past the last have none");
}

/** Bots of different teams find their own team by where they sit, also beside four seats of people. */
static void check_bot_seats(void) {
    set_up(1, 3);
    while (G_TeamsCount() != 4)
        TeamAssign_TurnTeams(G_Teams(), 1);
    seat_bots(3);
    Test_Check(G_TeamOfSeat(0) == 0 && G_TeamOfSeat(7) == 1 && G_TeamOfSeat(6) == 2 && G_TeamOfSeat(5) == 3,
               "the first bot sits highest");
    /* Past the eighth seat the bots sit upward. */
    set_up(4, 6);
    while (G_TeamsCount() != 10)
        TeamAssign_TurnTeams(G_Teams(), 1);
    static const uint32_t seats[] = {7, 6, 5, 4, 8, 9};
    for (uint32_t i = 0; i < 6; i++) {
        g_gameSettings.playerSettings[seats[i]].enabled = g_gameSettings.playerSettings[seats[i]].locked = 1;
    }
    for (uint32_t i = 0; i < 6; i++)
        Test_Check(G_TeamOfSeat(seats[i]) == 4 + i, "each bot has its own team in the join order");
    /* The people of a later match may leave a gap. Player 3 keeps the number of the seat. */
    set_up(0, 1);
    g_gameSettings.playerSettings[2].enabled = 1;
    G_TeamsFollow();
    TeamSelectView view;
    G_TeamSelectSnapshot(&view);
    Test_Check(view.fighters == 2 && view.row[0].number == 3 && !view.row[0].bot, "a person is named by the seat");
}

/** One team may hold everyone on the page, and the match is told to refuse the start. */
static void check_one_holds_all(void) {
    set_up(2, 1);
    while (G_TeamsCount() != 2)
        TeamAssign_TurnTeams(G_Teams(), 1);
    CHECK_TEAMS(G_Teams(), "three fighters in two teams", 0, 1, 0);
    Test_Check(!TeamAssign_OneHoldsAll(G_Teams()), "uneven teams may play");
    press(MWUI_ACT_ADJUST, TEAM_SELECT_ID_ROW + 1, 1);
    Test_Check(TeamAssign_OneHoldsAll(G_Teams()), "one team holds everyone");
    press(MWUI_ACT_ACTIVATE, TEAM_SELECT_ID_DEAL, 0);
    CHECK_TEAMS(G_Teams(), "the strap deals everyone out again", 0, 1, 0);
    Test_Check(!TeamAssign_OneHoldsAll(G_Teams()), "and the match may start");
    TeamAssign_TurnTeams(G_Teams(), -1);
    Test_Check(G_TeamsCount() == 0 && !TeamAssign_OneHoldsAll(G_Teams()), "a match without teams may start");
}

/** What the page refuses. */
static void check_refusals(void) {
    const MwuiAction past = {.kind = MWUI_ACT_ADJUST, .id = TEAM_SELECT_ID_ROW + 3, .delta = 1};
    const MwuiAction none = {.kind = MWUI_ACT_ACTIVATE, .id = 5};
    set_up(2, 1);
    Test_Check(G_TeamSelectAction(nullptr) == MOTECH_ERR_INVALID, "no action");
    Test_Check(G_TeamSelectAction(&past) == MOTECH_ERR_NOT_FOUND && G_TeamSelectAction(&none) == MOTECH_ERR_NOT_FOUND,
               "a row that is not there");
    Test_Check(TeamAssign_TurnFighter(G_Teams(), 0, 1) == MOTECH_ERR_INVALID, "a fighter has no team to turn while teams are off");
}

/** Fighters that come and go. */
static void check_follow(void) {
    TeamFighter room[5];
    TeamAssign assign = {.fighters = room, .capacity = 5};
    Test_Check(TeamAssign_Follow(&assign, (const uint32_t[]){1, 2, 3, 4}, 4) == MOTECH_OK, "four fighters come");
    CHECK_TEAMS(&assign, "without teams nobody has one", TEAM_ASSIGN_NONE, TEAM_ASSIGN_NONE, TEAM_ASSIGN_NONE, TEAM_ASSIGN_NONE);
    TeamAssign_TurnTeams(&assign, 1);
    TeamAssign_TurnTeams(&assign, 1);
    CHECK_TEAMS(&assign, "three teams dealt in turn", 0, 1, 2, 0);
    Test_Check(TeamAssign_TurnFighter(&assign, 0, -1) == MOTECH_OK, "the first fighter turns back around the end");
    CHECK_TEAMS(&assign, "to the last team", 2, 1, 2, 0);
    Test_Check(TeamAssign_Follow(&assign, (const uint32_t[]){1, 2, 9, 3, 4}, 5) == MOTECH_OK, "one joins among them");
    CHECK_TEAMS(&assign, "it goes to the smallest team, the first on a tie, and the others stay", 2, 1, 0, 2, 0);
    Test_Check(TeamAssign_Follow(&assign, (const uint32_t[]){1, 2, 8, 3, 4}, 5) == MOTECH_OK, "a full match swaps one fighter");
    CHECK_TEAMS(&assign, "and nobody else moves", 2, 1, 0, 2, 0);
    Test_Check(assign.fighters[2].id == 8 && TeamAssign_Find(&assign, 9) == TEAM_ASSIGN_NONE, "the one that left is gone");
    Test_Check(TeamAssign_Follow(&assign, (const uint32_t[]){1, 2, 3, 4, 5, 6}, 6) == MOTECH_ERR_FULL && assign.count == 5,
               "more fighters than the room holds are refused with nothing changed");
    Test_Check(TeamAssign_Follow(&assign, (const uint32_t[]){1, 2}, 2) == MOTECH_OK && assign.teams == 2, "teams fall with the fighters");
    CHECK_TEAMS(&assign, "the fighter whose team is gone joins the smallest one left", 0, 1);
    Test_Check(TeamAssign_Follow(&assign, (const uint32_t[]){2}, 1) == MOTECH_OK && assign.teams == 0, "one fighter has no teams");
    TeamAssign_TurnTeams(&assign, 1);
    Test_Check(assign.teams == 0 && TeamAssign_Follow(&assign, nullptr, 0) == MOTECH_OK && assign.count == 0, "nor has nobody");
}

/** The number of teams goes from off over 2 to one team each and around, in both directions. */
static void check_turn_teams(void) {
    static const uint32_t k_forward[] = {2, 3, 4, 0, 2}, k_back[] = {0, 4, 3, 2, 0};
    TeamFighter room[4];
    TeamAssign assign = {.fighters = room, .capacity = 4};
    Test_Check(TeamAssign_Follow(&assign, (const uint32_t[]){0, 1, 2, 3}, 4) == MOTECH_OK, "four fighters");
    for (size_t i = 0; i < sizeof k_forward / sizeof k_forward[0]; i++) {
        TeamAssign_TurnTeams(&assign, 1);
        Test_Check(assign.teams == k_forward[i], "off, 2, 3, 4 and around");
    }
    for (size_t i = 0; i < sizeof k_back / sizeof k_back[0]; i++) {
        TeamAssign_TurnTeams(&assign, -1);
        Test_Check(assign.teams == k_back[i], "and back around");
    }
}

/** No limit but the memory of the caller: a thousand fighters, each a team alone, and a page that scrolls through them. */
static void check_many(void) {
    enum { MANY = 1000 };
    static TeamFighter room[MANY];
    static uint32_t ids[MANY];
    TeamAssign assign = {.fighters = room, .capacity = MANY};
    for (uint32_t i = 0; i < MANY; i++)
        ids[i] = i;
    Test_Check(TeamAssign_Follow(&assign, ids, MANY) == MOTECH_OK, "a thousand fighters come");
    TeamAssign_TurnTeams(&assign, -1);
    Test_Check(assign.teams == MANY && room[MANY - 1].team == MANY - 1 && !TeamAssign_OneHoldsAll(&assign), "each is a team alone");

    TeamAssign *teams = G_Teams();
    const TeamAssign kept = *teams;
    set_up(1, 0);
    for (uint32_t i = 0; i < MANY; i++)
        room[i].id = i % 8; /* the seats there are, for their portraits */
    *teams = assign;
    TeamSelectView view;
    for (int place = 0; place < 12; place++)
        press(MWUI_ACT_FOCUS, TEAM_SELECT_ID_ROW + place, 0);
    G_TeamSelectSnapshot(&view);
    Test_Check(view.cursor == 11 && view.first == 4 && view.row[7].team == 11, "the list scrolls by one row to keep the cursor");
    press(MWUI_ACT_FOCUS, TEAM_SELECT_ID_ROW + 4, 0);
    G_TeamSelectSnapshot(&view);
    Test_Check(view.cursor == 4 && view.first == 4, "and stays while the cursor is in view");
    press(MWUI_ACT_FOCUS, TEAM_SELECT_ID_ROW + 3, 0);
    G_TeamSelectSnapshot(&view);
    Test_Check(view.first == 3, "and scrolls back by one");
    const uint32_t before = room[2].team, shown = room[3].team;
    press(MWUI_ACT_ADJUST, TEAM_SELECT_ID_ROW + 2, 1);
    G_TeamSelectSnapshot(&view);
    Test_Check(view.first == 2 && view.cursor == 2 && room[2].team == before, "a press on the scroll mark scrolls and turns no team");
    press(MWUI_ACT_ADJUST, TEAM_SELECT_ID_ROW + 3, 1);
    Test_Check(room[3].team != shown, "a press on a row on show turns its team");
    *teams = kept;
}

/** Runs the checks. */
int main(void) {
    check_people_against_bots();
    check_bot_seats();
    check_one_holds_all();
    check_refusals();
    check_follow();
    check_turn_teams();
    check_many();
    return 0;
}
