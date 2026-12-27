/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Quickmatch player count page: the real tree and words of the match screens, and the real game
 * action of each row. The screen registry, the cartridge text, the screen stack and the match start
 * are faked. */
#include <stdio.h>
#include <string.h>

#include "game/include/PORT/MENU_SEAM.H"
#include "motech/status.h"
#include "test_check.h"
#include "ui/screens/match_ids.h"
#include "ui/screens/rom_text.h"
#include "ui/ui_screen.h"

enum { ENTRIES = 5, ROWS = ENTRIES + 1, NONE = -100 };

static UI_ScreenDef s_page;
static int s_closes, s_starts, s_humans = NONE;

int UI_ScreenRegister(const UI_ScreenDef *def) {
    if (def->owner == MATCH_SCREEN_QUICKMATCH) {
        s_page = *def;
    }
    return MOTECH_OK;
}

int UI_ScreenClose(int owner) {
    Test_Check(owner == MATCH_SCREEN_QUICKMATCH, "only the Quickmatch page closes");
    s_closes++;
    return MOTECH_OK;
}

const char *RomText(int id) {
    static char words[ROWS][16];
    static int next;
    char *out = words[next++ % ROWS];
    const int wrote = snprintf(out, sizeof words[0], "rom %d", id);
    Test_Check(wrote > 0 && (size_t)wrote < sizeof words[0], "the words of a row fit");
    return out;
}

void Frontend_StartQuickmatchPlayers(int humans);
void Frontend_StartQuickmatchPlayers(int humans) {
    s_starts++;
    s_humans = humans;
}

/* The rows from the top, their words and the humans each starts. */
static const struct {
    int id;
    int rom; /* the cartridge string, or 0 for a port label */
    const char *port;
    int humans;
} k_rows[ROWS] = {
    {MATCH_ROW_HUMANS_1, ROM_TEXT_PLAYER_1, nullptr, 1},
    {MATCH_ROW_HUMANS_2, ROM_TEXT_PLAYER_2, nullptr, 2},
    {MATCH_ROW_HUMANS_3, ROM_TEXT_PLAYER_3, nullptr, 3},
    {MATCH_ROW_HUMANS_4, ROM_TEXT_PLAYER_4, nullptr, 4},
    {MATCH_ROW_FOUR_BOTS, 0, "Four Bots", 0},
    {MATCH_ROW_BACK, ROM_TEXT_GO_BACK, nullptr, NONE},
};

static void rows_in_order(void) {
    int focus = 0;
    const MwuiNode *root = s_page.build(s_page.state, &focus);
    Test_Check(root != nullptr && root->child_count == ROWS,
               "four player counts, Four Bots and back");
    Test_Check(focus == MATCH_ROW_HUMANS_1, "the page opens on one player");
    for (int i = 0; i < ROWS; i++) {
        const MwuiNode *row = &root->children[i];
        Test_Check(row->kind == MWUI_BUTTON && row->id == k_rows[i].id, "the rows stand in order");
        char expected[16];
        const int wrote = snprintf(expected, sizeof expected, "rom %d", k_rows[i].rom);
        Test_Check(wrote > 0 && (size_t)wrote < sizeof expected, "the expected words fit");
        const char *words = s_page.text(s_page.state, row->text_key);
        Test_Check(words != nullptr &&
                       strcmp(words, k_rows[i].rom ? expected : k_rows[i].port) == 0,
                   "each row has its words");
    }
}

static void each_row_starts_its_match(void) {
    for (int i = 0; i < ENTRIES; i++) {
        const MwuiAction action = {.kind = MWUI_ACT_ACTIVATE, .id = k_rows[i].id};
        s_closes = s_starts = 0;
        s_humans = NONE;
        Test_Check(G_MenuMatchAction(MATCH_SCREEN_QUICKMATCH, &action) == MOTECH_OK,
                   "the row is taken");
        Test_Check(s_closes == 1 && s_starts == 1 && s_humans == k_rows[i].humans,
                   "the page closes and one match starts with the row's humans");
    }
}

static void other_actions_start_nothing(void) {
    const MwuiAction back = {.kind = MWUI_ACT_ACTIVATE, .id = MATCH_ROW_BACK};
    const MwuiAction focus = {.kind = MWUI_ACT_FOCUS, .id = MATCH_ROW_FOUR_BOTS};
    const MwuiAction stranger = {.kind = MWUI_ACT_ACTIVATE, .id = MATCH_ROW_FOUR_BOTS + 1};
    s_closes = s_starts = 0;
    Test_Check(G_MenuMatchAction(MATCH_SCREEN_QUICKMATCH, &focus) == MOTECH_OK && s_closes == 0,
               "the cursor alone starts nothing");
    Test_Check(G_MenuMatchAction(MATCH_SCREEN_QUICKMATCH, &stranger) == MOTECH_ERR_NOT_FOUND &&
                   s_closes == 0,
               "a row the page lacks is refused");
    Test_Check(G_MenuMatchAction(MATCH_SCREEN_QUICKMATCH, &back) == MOTECH_OK && s_closes == 1,
               "back closes the page");
    Test_Check(s_starts == 0, "no match started");
}

int main(void) {
    UI_ScreensMatch();
    Test_Check(s_page.build != nullptr && s_page.text != nullptr, "the Quickmatch page registers");
    rows_in_order();
    each_row_starts_its_match();
    other_actions_start_nothing();
    return 0;
}
