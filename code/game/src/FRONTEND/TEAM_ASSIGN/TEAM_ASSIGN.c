/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The team of each fighter of the next match, and the TEAMS page that changes it. See PORT/TEAM_ASSIGN.H.
 */
#include <stddef.h>
#include <string.h>

#include "../MATCH/MATCH_INTERNAL.h"
#include "COMMON/REQUESTRECAT10.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "PORT/FIGHTER_SEAT.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/RUNNER_MATCH.H"
#include "PORT/TEAM_ASSIGN.H"
#include "motech/status.h"
#include "ui/screens/team_select.h"
#include "ui/ui_screen.h"

/** The seats of the game, and those a person can take. The id of a person is its seat, that of bot n is TEAM_SEATS + n. */
enum { TEAM_SEATS = sizeof g_gameSettings.playerSettings / sizeof g_gameSettings.playerSettings[0], TEAM_PEOPLE = 4 };

static TeamFighter s_fighters[TEAM_SEATS];
static TeamAssign s_teams = {.fighters = s_fighters, .capacity = TEAM_SEATS};

/* ---- the choice --------------------------------------------------------------------------------------------------- */

/**
 * Finds the team with the fewest fighters, the first one on a tie. A place of fighters with no team counts for none.
 * @param assign The choice, with teams on.
 * @return The team.
 */
static uint32_t smallest_team(const TeamAssign *assign) {
    uint32_t best = 0, fewest = UINT32_MAX;

    for (uint32_t team = 0; team < assign->teams; team++) {
        uint32_t size = 0;
        for (uint32_t i = 0; i < assign->count; i++) {
            size += assign->fighters[i].team == team;
        }
        if (size < fewest) {
            best = team;
            fewest = size;
        }
    }
    return best;
}

/** Turns a value by one below a count, around both ends. */
static uint32_t turned(uint32_t value, int delta, uint32_t count) {
    if (delta < 0) {
        return value == 0 ? count - 1 : value - 1;
    }
    return value + 1 >= count ? 0 : value + 1;
}

uint32_t TeamAssign_Find(const TeamAssign *assign, uint32_t id) {
    for (uint32_t i = 0; i < assign->count; i++) {
        if (assign->fighters[i].id == id) {
            return assign->fighters[i].team;
        }
    }
    return TEAM_ASSIGN_NONE;
}

int TeamAssign_Follow(TeamAssign *assign, const uint32_t *ids, uint32_t count) {
    if (count > assign->capacity) {
        return MOTECH_ERR_FULL;
    }
    /* Place i takes the fighter ids[i]. The ones not placed yet stand behind it, so nobody is lost while they move up. */
    uint32_t held = assign->count;
    for (uint32_t i = 0; i < count; i++) {
        uint32_t from = i;
        while (from < held && assign->fighters[from].id != ids[i]) {
            from++;
        }
        TeamFighter next = {ids[i], TEAM_ASSIGN_NONE};
        if (from < held) {
            next = assign->fighters[from];
        } else if (held < assign->capacity) {
            held++;
        } else {
            /* The array is full, so one behind this place leaves. Prefer one that is not in the match any more. */
            from = held - 1;
            for (uint32_t at = i; at < held; at++) {
                bool stays = false;
                for (uint32_t k = i; k < count; k++) {
                    stays = stays || assign->fighters[at].id == ids[k];
                }
                if (!stays) {
                    from = at;
                    break;
                }
            }
        }
        memmove(&assign->fighters[i + 1], &assign->fighters[i], (from - i) * sizeof assign->fighters[0]);
        assign->fighters[i] = next;
    }
    assign->count = count;
    if (assign->teams > count) {
        assign->teams = count < 2 ? 0 : count;
    }
    /* First take the teams that are gone, so the fighters without one join by the sizes that are left. */
    for (uint32_t i = 0; i < count; i++) {
        if (assign->teams == 0 || assign->fighters[i].team >= assign->teams) {
            assign->fighters[i].team = TEAM_ASSIGN_NONE;
        }
    }
    for (uint32_t i = 0; assign->teams > 0 && i < count; i++) {
        if (assign->fighters[i].team == TEAM_ASSIGN_NONE) {
            assign->fighters[i].team = smallest_team(assign);
        }
    }
    return MOTECH_OK;
}

void TeamAssign_Deal(TeamAssign *assign) {
    for (uint32_t i = 0; i < assign->count; i++) {
        assign->fighters[i].team = assign->teams == 0 ? TEAM_ASSIGN_NONE : i % assign->teams;
    }
}

void TeamAssign_TurnTeams(TeamAssign *assign, int delta) {
    if (assign->count < 2) {
        assign->teams = 0;
    } else { /* the choices are off, 2 to count, so choice n above 0 is n + 1 teams */
        const uint32_t choice = turned(assign->teams == 0 ? 0 : assign->teams - 1, delta, assign->count);
        assign->teams = choice == 0 ? 0 : choice + 1;
    }
    TeamAssign_Deal(assign);
}

int TeamAssign_TurnFighter(TeamAssign *assign, uint32_t place, int delta) {
    if (place >= assign->count || assign->teams == 0) {
        return MOTECH_ERR_INVALID;
    }
    assign->fighters[place].team = turned(assign->fighters[place].team, delta, assign->teams);
    return MOTECH_OK;
}

bool TeamAssign_OneHoldsAll(const TeamAssign *assign) {
    for (uint32_t i = 1; i < assign->count; i++) {
        if (assign->fighters[i].team != assign->fighters[0].team) {
            return false;
        }
    }
    return assign->teams > 0;
}

/* ---- the match being set up --------------------------------------------------------------------------------------- */

TeamAssign *G_Teams(void) {
    return &s_teams;
}

void G_TeamsFollow(void) {
    uint32_t ids[TEAM_PEOPLE + JOIN_REQUESTS];
    uint32_t count = 0;

    for (uint32_t seat = 0; seat < TEAM_PEOPLE; seat++) {
        const Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[seat];
        if (record->enabled == 1 && !record->locked) {
            ids[count++] = seat;
        }
    }
    const uint32_t bots = (uint32_t)Join_CountUsedSlots();
    for (uint32_t bot = 0; bot < bots; bot++) {
        ids[count++] = TEAM_SEATS + bot;
    }
    const int status = TeamAssign_Follow(&s_teams, ids, count);
    if (status != MOTECH_OK) {
        G_Fatal("teams: %u fighters do not fit %u seats", count, s_teams.capacity);
    }
}

uint32_t G_TeamsCount(void) {
    return s_teams.teams;
}

uint32_t G_TeamOfSeat(uint32_t seat) {
    if (seat >= TEAM_SEATS || g_gameSettings.playerSettings[seat].enabled != 1) {
        return TEAM_ASSIGN_NONE;
    }
    if (!g_gameSettings.playerSettings[seat].locked) {
        return TeamAssign_Find(&s_teams, seat);
    }
    /* Join_SeatJoinRequests seats the bots in the join order. */
    uint32_t bot = 0;
    for (int order = 0; Runner_JoinSlot(order) != (int)seat; order++) {
        const Shared_PlayerSettingsRecord *before = &g_gameSettings.playerSettings[Runner_JoinSlot(order)];
        bot += before->enabled == 1 && before->locked;
    }
    return TeamAssign_Find(&s_teams, TEAM_SEATS + bot);
}

/* ---- the TEAMS page ----------------------------------------------------------------------------------------------- */

/** What the page keeps while it is open. */
static struct {
    uint32_t cursor, first;
    char mode[TEAM_SELECT_MODE_BYTES];
} s_page;

/** Moves the cursor to a fighter and scrolls just as far as it takes to show it. */
static void page_to(uint32_t place) {
    s_page.cursor = place;
    if (place < s_page.first) {
        s_page.first = place;
    } else if (place - s_page.first >= TEAM_SELECT_ROWS) {
        s_page.first = place - TEAM_SELECT_ROWS + 1;
    }
}

/**
 * Shows the page as it is now, with the pictures it names.
 * @param show UI_ScreenOpen or UI_ScreenRefresh.
 * @return MOTECH_OK or the refusal of a picture or of the page.
 */
static int show_page(int (*show)(int owner)) {
    TeamSelectView view;
    G_TeamSelectSnapshot(&view);
    const int held = TeamSelect_HoldPage(&view);
    return held != MOTECH_OK ? held : show(TEAM_SELECT_OWNER);
}

int G_TeamSelectOpen(const char *mode) {
    G_TeamsFollow();
    const size_t length = mode ? strlen(mode) : sizeof s_page.mode;
    if (s_teams.teams == 0 || length >= sizeof s_page.mode) {
        return MOTECH_ERR_INVALID;
    }
    s_page.cursor = 0;
    s_page.first = 0;
    memcpy(s_page.mode, mode, length + 1);
    return show_page(UI_ScreenOpen);
}

/** Tells the portrait of a fighter. A bot has no seat before the match starts, so its request stands in for one. */
static int portrait_of(uint32_t id) {
    if (id < TEAM_SEATS) {
        return Fighter_Portrait(&g_gameSettings.playerSettings[id]);
    }
    Shared_PlayerSettingsRecord bot = {0};
    Fighter_Seat(&bot, g_joinRequestEntries[id - TEAM_SEATS].id);
    return Fighter_Portrait(&bot);
}

void G_TeamSelectSnapshot(TeamSelectView *view) {
    *view = (TeamSelectView){.fighters = s_teams.count,
                             .teams = s_teams.teams,
                             .cursor = s_page.cursor,
                             .first = s_page.first,
                             .one_holds_all = TeamAssign_OneHoldsAll(&s_teams)};
    memcpy(view->mode, s_page.mode, sizeof view->mode);
    for (uint32_t at = 0; at < TEAM_SELECT_ROWS && view->first + at < s_teams.count; at++) {
        const TeamFighter *fighter = &s_teams.fighters[view->first + at];
        const bool bot = fighter->id >= TEAM_SEATS;
        view->row[at] = (TeamSelectRow){.bot = bot,
                                        .number = (bot ? fighter->id - TEAM_SEATS : fighter->id) + 1,
                                        .portrait = portrait_of(fighter->id),
                                        .team = fighter->team};
    }
}

int G_TeamSelectAction(const MwuiAction *action) {
    if (!action) {
        return MOTECH_ERR_INVALID;
    }
    if (action->kind == MWUI_ACT_BACK) {
        return UI_ScreenClose(TEAM_SELECT_OWNER);
    }
    if (action->id == TEAM_SELECT_ID_DEAL) {
        if (action->kind != MWUI_ACT_ACTIVATE) {
            return MOTECH_OK;
        }
        TeamAssign_Deal(&s_teams);
    } else {
        if (action->id < TEAM_SELECT_ID_ROW || (uint32_t)(action->id - TEAM_SELECT_ID_ROW) >= s_teams.count) {
            return MOTECH_ERR_NOT_FOUND;
        }
        const uint32_t place = (uint32_t)(action->id - TEAM_SELECT_ID_ROW);
        const bool shown = place >= s_page.first && place - s_page.first < TEAM_SELECT_ROWS;
        page_to(place);
        if (action->kind == MWUI_ACT_ACTIVATE) {
            return UI_ScreenClose(TEAM_SELECT_OWNER);
        }
        /* The scene plays the cue of a cursor move itself. A press on a scroll mark names a fighter off the page: it scrolls to
         * that fighter and leaves the team alone. */
        if (action->kind != MWUI_ACT_ADJUST || !shown) {
            return show_page(UI_ScreenRefresh);
        }
        const int team_status = TeamAssign_TurnFighter(&s_teams, s_page.cursor, action->delta);
        if (team_status != MOTECH_OK) {
            return team_status;
        }
    }
    return show_page(UI_ScreenRefresh);
}
