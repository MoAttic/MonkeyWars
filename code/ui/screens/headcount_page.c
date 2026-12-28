/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The two pages that ask for the humans and the bots of a match, and their words. See headcount.h.
 */
#include "ui/screens/headcount.h"

#include <stddef.h>
#include <string.h>

#include "input/in_players.h"
#include "qcommon/com_format.h"
#include "ui/screens/rom_text.h"

/**
 * Keeps the cursor on its row while the page holds it and it is not dim.
 * @param root The page.
 * @param focus_id Holds the row under the cursor or 0, and receives the row to focus.
 * @param opening The row an open starts on.
 */
static void keep_focus(const MwuiNode *root, int *focus_id, int opening) {
    for (int i = 0; i < root->child_count; i++) {
        const MwuiNode *row = &root->children[i];
        if (row->id != 0 && row->id == *focus_id && !row->disabled) {
            return;
        }
    }
    *focus_id = opening;
}

/**
 * Builds the first page: LOCAL PLAYERS and one row for each number the limits allow.
 * @param limits The limits.
 * @param focus_id Holds the row under the cursor or 0, and receives the row to focus: an open starts on one player.
 * @return The root, which stays until the next build.
 */
const MwuiNode *Headcount_LocalPage(const HeadcountLimits *limits, int *focus_id) {
    /* A row for each number from none on, between the heading and Go Back. */
    enum { NUMBERS = HEADCOUNT_LOCAL_MAX + 1 };
    static char keys[NUMBERS][4];
    static MwuiNode rows[NUMBERS + 2];
    static MwuiNode root;
    int count = 0;

    rows[count++] = (MwuiNode){.kind = MWUI_LABEL, .text_key = "headcount.local"};
    for (int humans = limits->min_humans; humans <= limits->max_humans && humans < NUMBERS; humans++) {
        Com_Text(keys[humans], sizeof keys[humans], "%c%d", MWUI_LITERAL_PREFIX, humans);
        rows[count++] = (MwuiNode){.kind = MWUI_BUTTON, .id = HEADCOUNT_ID_LOCAL + humans, .text_key = keys[humans]};
    }
    rows[count++] = (MwuiNode){.kind = MWUI_BUTTON, .id = HEADCOUNT_ID_BACK, .text_key = "headcount.back"};
    root = (MwuiNode){.kind = MWUI_PANEL, .children = rows, .child_count = count};
    keep_focus(&root, focus_id, HEADCOUNT_ID_LOCAL + 1);
    return &root;
}

/**
 * Builds the second page: HUMANS, BOTS, Start Game and Go Back. With more humans than pads a line says so and Start Game is dim.
 * @param title_key The text key of a line above the rows, or nullptr for none.
 * @param count The count.
 * @param focus_id Holds the row under the cursor or 0, and receives the row to focus: an open starts on Start Game.
 * @return The root, which stays until the next build.
 */
const MwuiNode *Headcount_SetupPage(const char *title_key, Headcount count, int *focus_id) {
    enum { ROWS = 6 };
    static MwuiNode rows[ROWS];
    static MwuiNode root;
    const bool seated = Headcount_Seated(count);
    int used = 0;

    if (title_key) {
        rows[used++] = (MwuiNode){.kind = MWUI_LABEL, .text_key = title_key};
    }
    rows[used++] = (MwuiNode){.kind = MWUI_CHOICE, .id = HEADCOUNT_ID_HUMANS, .text_key = "headcount.humans",
                              .value_key = "headcount.humans.value"};
    rows[used++] = (MwuiNode){.kind = MWUI_CHOICE, .id = HEADCOUNT_ID_BOTS, .text_key = "headcount.bots",
                              .value_key = "headcount.bots.value"};
    if (!seated) {
        rows[used++] = (MwuiNode){.kind = MWUI_LABEL, .text_key = "headcount.pads"};
    }
    rows[used++] = (MwuiNode){.kind = MWUI_BUTTON, .id = HEADCOUNT_ID_START, .text_key = "headcount.start", .disabled = !seated};
    rows[used++] = (MwuiNode){.kind = MWUI_BUTTON, .id = HEADCOUNT_ID_BACK, .text_key = "headcount.back"};
    root = (MwuiNode){.kind = MWUI_PANEL, .children = rows, .child_count = used};
    keep_focus(&root, focus_id, seated ? HEADCOUNT_ID_START : HEADCOUNT_ID_HUMANS);
    return &root;
}

/**
 * Answers the words of both pages.
 * @param count The count.
 * @param key Text key of a node.
 * @return The words, or nullptr for a key of another page.
 */
const char *Headcount_Text(Headcount count, const char *key) {
    /* Port words: the cartridge counts players and never tells the humans from the bots. */
    static const struct {
        const char *key, *words;
    } fixed[] = {{"headcount.local", "LOCAL PLAYERS"}, {"headcount.humans", "HUMANS"}, {"headcount.bots", "BOTS"}};
    static char humans[12];
    static char bots[12];
    static char pads[32];

    for (size_t i = 0; i < sizeof fixed / sizeof fixed[0]; i++) {
        if (strcmp(key, fixed[i].key) == 0) {
            return fixed[i].words;
        }
    }
    if (strcmp(key, "headcount.humans.value") == 0) {
        Com_Text(humans, sizeof humans, "%d", count.humans);
        return humans;
    }
    if (strcmp(key, "headcount.bots.value") == 0) {
        Com_Text(bots, sizeof bots, "%d", count.bots);
        return bots;
    }
    if (strcmp(key, "headcount.pads") == 0) {
        Com_Text(pads, sizeof pads, "%d CONTROLLERS AT MOST", (int)IN_PLAYERS);
        return pads;
    }
    if (strcmp(key, "headcount.start") == 0) {
        return RomText(ROM_TEXT_START_GAME);
    }
    return strcmp(key, "headcount.back") == 0 ? RomText(ROM_TEXT_GO_BACK) : nullptr;
}
