/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The humans and bots of a match: the turns of both rows over every count of several limits, the edges by name, the count a
 * number of local players opens on, and the rows and words of both pages. */
#include <stdio.h>
#include <string.h>

#include "input/in_players.h"
#include "qcommon/com_seat.h"
#include "test_check.h"
#include "test_text.h"
#include "ui/screens/headcount.h"
#include "ui/screens/rom_text.h"

/** The limits of the first design, eight fighters at most, whose example is three humans and five bots. */
static const HeadcountLimits k_eight = {.max_humans = 8, .max_bots = 8, .min_total = 2, .max_total = 8, .fill = 4};
/** Two seats that are always both taken. */
static const HeadcountLimits k_pair = {.min_humans = 1, .max_humans = 2, .max_bots = 1, .min_total = 2, .max_total = 2, .fill = 2};

static int absolute(int value) {
    return value < 0 ? -value : value;
}

/** Turns a row and checks what it leaves. */
static void turns(const HeadcountLimits *limits, Headcount from, HeadcountRow row, int delta, Headcount to) {
    Headcount count = from;
    const bool changed = Headcount_Turn(limits, &count, row, delta);
    if (count.humans != to.humans || count.bots != to.bots) {
        (void)fprintf(stderr, "%d+%d row %d by %d gives %d+%d and not %d+%d\n", from.humans, from.bots, (int)row, delta,
                      count.humans, count.bots, to.humans, to.bots);
    }
    Test_Check(count.humans == to.humans && count.bots == to.bots, "the turn leaves the count");
    Test_Check(changed == (from.humans != to.humans || from.bots != to.bots), "and tells whether it changed it");
}

/** Checks one turn of one count: inside the limits, one step of its own row, and the other row moved no further than it had to. */
static void check_turn(const HeadcountLimits *limits, Headcount from, HeadcountRow row, int delta) {
    Headcount next = from;
    const bool changed = Headcount_Turn(limits, &next, row, delta);
    Test_Check(Headcount_Fits(limits, next), "a turn never leaves the limits");
    if (!changed) {
        Test_Check(next.humans == from.humans && next.bots == from.bots, "a turn with no room changes nothing");
        return;
    }
    const bool humans = row == HEADCOUNT_HUMANS;
    const int own = humans ? next.humans - from.humans : next.bots - from.bots;
    const int other = humans ? next.bots - from.bots : next.humans - from.humans;
    const int kept = from.humans + from.bots + own;
    if (delta != 0) {
        Test_Check(own == (delta > 0 ? 1 : -1), "a row turns by one, whatever the step");
        Test_Check(other == 0 || other == -own, "the other row gives or takes one at most");
    }
    Test_Check((other == 0) == (kept >= limits->min_total && kept <= limits->max_total), "it moves only when the sum would leave");
    Test_Check(other == 0 || next.humans + next.bots == (kept > limits->max_total ? limits->max_total : limits->min_total),
               "and stops at the limit it met");
}

/** Every count of the limits, both rows, up, down and accept. */
static void check_every_turn(const HeadcountLimits *limits) {
    static const int deltas[] = {-1, 1, 0, -40, 40};
    int counts = 0;
    for (int humans = limits->min_humans; humans <= limits->max_humans; humans++) {
        for (int bots = 0; bots <= limits->max_bots; bots++) {
            const Headcount from = {humans, bots};
            if (!Headcount_Fits(limits, from)) {
                continue;
            }
            counts++;
            for (size_t i = 0; i < sizeof deltas / sizeof deltas[0]; i++) {
                check_turn(limits, from, HEADCOUNT_HUMANS, deltas[i]);
                check_turn(limits, from, HEADCOUNT_BOTS, deltas[i]);
            }
        }
    }
    Test_Check(counts > 0, "the limits allow a count");
}

/** Walks one row from one end to the other and back: every value comes up and the ends hold. */
static void check_walk(const HeadcountLimits *limits, HeadcountRow row) {
    const bool humans = row == HEADCOUNT_HUMANS;
    const int low = humans ? limits->min_humans : 0;
    const int high = humans ? limits->max_humans : limits->max_bots;
    Headcount count = Headcount_Start(limits, limits->max_humans);
    for (int i = 0; i <= high; i++) {
        (void)Headcount_Turn(limits, &count, row, -1);
    }
    Test_Check((humans ? count.humans : count.bots) == low, "a row turns down to its least");
    for (int value = low + 1; value <= high; value++) {
        Test_Check(Headcount_Turn(limits, &count, row, 1) && (humans ? count.humans : count.bots) == value, "each value comes up");
    }
    Test_Check(!Headcount_Turn(limits, &count, row, 1), "the most holds");
    Test_Check(Headcount_Turn(limits, &count, row, 0) && (humans ? count.humans : count.bots) == low, "an accept wraps to the least");
}

static void check_named_edges(void) {
    /* Eight fighters at most. */
    turns(&k_eight, (Headcount){3, 5}, HEADCOUNT_HUMANS, 1, (Headcount){4, 4});
    turns(&k_eight, (Headcount){4, 4}, HEADCOUNT_BOTS, 1, (Headcount){3, 5});
    turns(&k_eight, (Headcount){0, 8}, HEADCOUNT_HUMANS, 1, (Headcount){1, 7});
    turns(&k_eight, (Headcount){8, 0}, HEADCOUNT_BOTS, 1, (Headcount){7, 1});
    turns(&k_eight, (Headcount){3, 5}, HEADCOUNT_HUMANS, -1, (Headcount){2, 5});

    /* Quickmatch and Match Setup: sixteen at most and two at least. */
    const HeadcountLimits match = Headcount_MatchLimits();
    Test_Check(match.min_humans == 0 && match.max_humans == 8 && match.max_bots == 16 && match.min_total == 2 &&
                   match.max_total == 16,
               "a match has 0 to 8 humans and 0 to 16 bots, 2 to 16 together");
    turns(&match, (Headcount){3, 5}, HEADCOUNT_HUMANS, 1, (Headcount){4, 5});
    turns(&match, (Headcount){3, 13}, HEADCOUNT_HUMANS, 1, (Headcount){4, 12});
    turns(&match, (Headcount){8, 8}, HEADCOUNT_BOTS, 1, (Headcount){7, 9});
    turns(&match, (Headcount){0, 16}, HEADCOUNT_HUMANS, 1, (Headcount){1, 15});
    turns(&match, (Headcount){1, 15}, HEADCOUNT_BOTS, 1, (Headcount){0, 16});
    turns(&match, (Headcount){0, 16}, HEADCOUNT_BOTS, 1, (Headcount){0, 16});
    turns(&match, (Headcount){8, 0}, HEADCOUNT_HUMANS, 1, (Headcount){8, 0});
    turns(&match, (Headcount){1, 1}, HEADCOUNT_HUMANS, -1, (Headcount){0, 2});
    turns(&match, (Headcount){1, 1}, HEADCOUNT_BOTS, -1, (Headcount){2, 0});
    turns(&match, (Headcount){2, 0}, HEADCOUNT_HUMANS, -1, (Headcount){1, 1});
    turns(&match, (Headcount){0, 2}, HEADCOUNT_BOTS, -1, (Headcount){1, 1});
    turns(&match, (Headcount){0, 2}, HEADCOUNT_HUMANS, -1, (Headcount){0, 2});
    turns(&match, (Headcount){8, 0}, HEADCOUNT_HUMANS, 0, (Headcount){0, 2});
    turns(&match, (Headcount){0, 16}, HEADCOUNT_BOTS, 0, (Headcount){2, 0});

    /* A Trial: one or two, and never without a human. */
    const HeadcountLimits trial = Headcount_TrialLimits(2);
    turns(&trial, (Headcount){1, 0}, HEADCOUNT_BOTS, 1, (Headcount){1, 1});
    turns(&trial, (Headcount){1, 1}, HEADCOUNT_HUMANS, 1, (Headcount){2, 0});
    turns(&trial, (Headcount){2, 0}, HEADCOUNT_BOTS, 1, (Headcount){1, 1});
    turns(&trial, (Headcount){1, 1}, HEADCOUNT_BOTS, 1, (Headcount){1, 1});
    turns(&trial, (Headcount){1, 0}, HEADCOUNT_HUMANS, -1, (Headcount){1, 0});
    turns(&trial, (Headcount){2, 0}, HEADCOUNT_HUMANS, -1, (Headcount){1, 0});
    turns(&trial, (Headcount){2, 0}, HEADCOUNT_HUMANS, 1, (Headcount){2, 0});
    const HeadcountLimits alone = Headcount_TrialLimits(1);
    turns(&alone, (Headcount){1, 0}, HEADCOUNT_HUMANS, 1, (Headcount){1, 0});
    turns(&alone, (Headcount){1, 0}, HEADCOUNT_BOTS, 1, (Headcount){1, 0});

    /* Two seats that are always taken trade one for the other. */
    turns(&k_pair, (Headcount){1, 1}, HEADCOUNT_HUMANS, 1, (Headcount){2, 0});
    turns(&k_pair, (Headcount){2, 0}, HEADCOUNT_HUMANS, -1, (Headcount){1, 1});
    turns(&k_pair, (Headcount){1, 1}, HEADCOUNT_BOTS, -1, (Headcount){2, 0});
    turns(&k_pair, (Headcount){1, 1}, HEADCOUNT_HUMANS, -1, (Headcount){1, 1});

    /* A turn the other row has no room for is none. */
    const HeadcountLimits tight = {.min_humans = 2, .max_humans = 2, .max_bots = 4, .min_total = 2, .max_total = 4, .fill = 2};
    turns(&tight, (Headcount){2, 2}, HEADCOUNT_BOTS, 1, (Headcount){2, 2});
}

static void check_starts(void) {
    const HeadcountLimits match = Headcount_MatchLimits();
    static const int bots[HEADCOUNT_LOCAL_MAX + 1] = {4, 3, 2, 1, 0, 0, 0, 0, 0};
    for (int humans = 0; humans <= HEADCOUNT_LOCAL_MAX; humans++) {
        const Headcount count = Headcount_Start(&match, humans);
        Test_Check(count.humans == humans && count.bots == bots[humans] && Headcount_Fits(&match, count),
                   "bots fill a match up to four fighters");
    }
    static const int outside[] = {-7, 9, 400};
    for (size_t i = 0; i < sizeof outside / sizeof outside[0]; i++) {
        Test_Check(Headcount_Fits(&match, Headcount_Start(&match, outside[i])), "a number outside the page still gives a match");
    }
    const HeadcountLimits trial = Headcount_TrialLimits(2);
    for (int humans = 1; humans <= 2; humans++) {
        const Headcount count = Headcount_Start(&trial, humans);
        Test_Check(count.humans == humans && count.bots == 0, "a Trial starts with no bot");
    }
    Test_Check(!Headcount_Fits(&match, (Headcount){0, 0}) && !Headcount_Fits(&match, (Headcount){1, 0}) &&
                   !Headcount_Fits(&match, (Headcount){8, 9}) && !Headcount_Fits(&match, (Headcount){9, 0}) &&
                   !Headcount_Fits(&match, (Headcount){-1, 4}) && !Headcount_Fits(&match, (Headcount){4, -1}) &&
                   !Headcount_Fits(&trial, (Headcount){0, 1}) && !Headcount_Fits(&trial, (Headcount){2, 1}),
               "a count past a limit does not fit");
}

/** The words of a node: its own after the literal mark, else those of its key. */
static const char *words(const MwuiNode *node, Headcount count) {
    return node->text_key[0] == MWUI_LITERAL_PREFIX ? node->text_key + 1 : Headcount_Text(count, node->text_key);
}

static void check_local_page(const HeadcountLimits *limits) {
    int focus = 0;
    const MwuiNode *root = Headcount_LocalPage(limits, &focus);
    const int numbers = limits->max_humans - limits->min_humans + 1;
    Test_Check(root->child_count == numbers + 2 && focus == HEADCOUNT_ID_LOCAL + 1, "a heading, the numbers and Go Back, on one player");
    Test_Check(root->children[0].kind == MWUI_LABEL && strcmp(words(&root->children[0], (Headcount){0}), "LOCAL PLAYERS") == 0,
               "the page says what it asks for");
    for (int i = 0; i < numbers; i++) {
        const MwuiNode *row = &root->children[1 + i];
        const int humans = limits->min_humans + i;
        char number[12];
        Test_Text(number, sizeof number, "%d", humans);
        const MwuiAction press = {.kind = MWUI_ACT_ACTIVATE, .id = row->id};
        const MwuiAction hover = {.kind = MWUI_ACT_FOCUS, .id = row->id};
        Test_Check(row->kind == MWUI_BUTTON && strcmp(words(row, (Headcount){0}), number) == 0, "a row is its number");
        Test_Check(Headcount_Chosen(limits, &press) == humans && Headcount_Chosen(limits, &hover) == -1, "and a press chooses it");
    }
    Test_Check(root->children[numbers + 1].id == HEADCOUNT_ID_BACK &&
                   strcmp(words(&root->children[numbers + 1], (Headcount){0}), RomText(ROM_TEXT_GO_BACK)) == 0,
               "Go Back is last");
    const int strangers[] = {HEADCOUNT_ID_BACK, HEADCOUNT_ID_LOCAL + limits->max_humans + 1, HEADCOUNT_ID_LOCAL + limits->min_humans - 1};
    for (size_t i = 0; i < sizeof strangers / sizeof strangers[0]; i++) {
        const MwuiAction press = {.kind = MWUI_ACT_ACTIVATE, .id = strangers[i]};
        Test_Check(Headcount_Chosen(limits, &press) == -1, "no other row is a number");
    }
    focus = HEADCOUNT_ID_BACK;
    (void)Headcount_LocalPage(limits, &focus);
    Test_Check(focus == HEADCOUNT_ID_BACK, "a rebuild keeps the row under the cursor");
    focus = HEADCOUNT_ID_LOCAL + limits->max_humans + 1;
    (void)Headcount_LocalPage(limits, &focus);
    Test_Check(focus == HEADCOUNT_ID_LOCAL + 1, "a row the page does not hold gives the first cursor");
}

static const MwuiNode *row_of(const MwuiNode *root, int id) {
    for (int i = 0; i < root->child_count; i++) {
        if (root->children[i].id == id) {
            return &root->children[i];
        }
    }
    return nullptr;
}

static void check_setup_page(void) {
    for (int humans = 0; humans <= HEADCOUNT_LOCAL_MAX; humans++) {
        const Headcount count = {humans, COM_SEAT_MAX - humans};
        const bool seated = humans <= IN_PLAYERS;
        int focus = 0;
        const MwuiNode *root = Headcount_SetupPage(nullptr, count, &focus);
        const MwuiNode *people = row_of(root, HEADCOUNT_ID_HUMANS), *bots = row_of(root, HEADCOUNT_ID_BOTS);
        char number[12];
        Test_Check(root->child_count == (seated ? 4 : 5) && people == &root->children[0] && bots == &root->children[1],
                   "HUMANS and BOTS are one row each");
        Test_Check(strcmp(words(people, count), "HUMANS") == 0 && strcmp(words(bots, count), "BOTS") == 0, "with their words");
        Test_Text(number, sizeof number, "%d", count.humans);
        Test_Check(strcmp(Headcount_Text(count, people->value_key), number) == 0, "HUMANS shows the humans");
        Test_Text(number, sizeof number, "%d", count.bots);
        Test_Check(strcmp(Headcount_Text(count, bots->value_key), number) == 0, "BOTS shows the bots");
        Test_Check(Headcount_Seated(count) == seated && row_of(root, HEADCOUNT_ID_START)->disabled == !seated &&
                       focus == (seated ? HEADCOUNT_ID_START : HEADCOUNT_ID_HUMANS),
                   "the page opens on Start Game, which is dim for more humans than pads");
        if (!seated) {
            Test_Check(root->children[2].kind == MWUI_LABEL && strstr(words(&root->children[2], count), "CONTROLLERS AT MOST"),
                       "and a line says why");
        }
    }
    int focus = HEADCOUNT_ID_BOTS;
    const MwuiNode *root = Headcount_SetupPage("trials.chosen", (Headcount){1, 1}, &focus);
    Test_Check(root->child_count == 5 && strcmp(root->children[0].text_key, "trials.chosen") == 0 && focus == HEADCOUNT_ID_BOTS,
               "a title stands above the rows and a rebuild keeps the cursor");
    focus = HEADCOUNT_ID_START;
    (void)Headcount_SetupPage(nullptr, (Headcount){IN_PLAYERS + 1, 0}, &focus);
    Test_Check(focus == HEADCOUNT_ID_HUMANS, "a cursor on a Start Game that went dim goes to the humans");
    static const char *const keys[] = {"headcount.local", "headcount.humans", "headcount.bots", "headcount.pads", "headcount.start",
                                       "headcount.back"};
    for (size_t i = 0; i < sizeof keys / sizeof keys[0]; i++) {
        const char *said = Headcount_Text((Headcount){0}, keys[i]);
        Test_Check(said && said[0] != '\0' && !strstr(said, "SEAT"), "every line has words, and none of them is a word of the code");
    }
    Test_Check(Headcount_Text((Headcount){0}, "headcount.nothing") == nullptr && Headcount_Text((Headcount){0}, "") == nullptr,
               "a stranger has no words");
}

static void check_actions(void) {
    const HeadcountLimits limits = Headcount_MatchLimits();
    Headcount count = {3, 13};
    const MwuiAction up = {.kind = MWUI_ACT_ADJUST, .id = HEADCOUNT_ID_HUMANS, .delta = 1};
    const MwuiAction down = {.kind = MWUI_ACT_ADJUST, .id = HEADCOUNT_ID_BOTS, .delta = -1};
    const MwuiAction accept = {.kind = MWUI_ACT_ACTIVATE, .id = HEADCOUNT_ID_BOTS};
    const MwuiAction hover = {.kind = MWUI_ACT_FOCUS, .id = HEADCOUNT_ID_BOTS};
    const MwuiAction start = {.kind = MWUI_ACT_ACTIVATE, .id = HEADCOUNT_ID_START};
    Test_Check(Headcount_Act(&limits, &count, &up) && count.humans == 4 && count.bots == 12, "right turns HUMANS up and BOTS gives way");
    Test_Check(Headcount_Act(&limits, &count, &down) && count.humans == 4 && count.bots == 11, "left turns BOTS down");
    Test_Check(Headcount_Act(&limits, &count, &accept) && count.humans == 4 && count.bots == 12, "an accept turns up");
    Test_Check(!Headcount_Act(&limits, &count, &hover) && !Headcount_Act(&limits, &count, &start) && absolute(count.bots) == 12,
               "a hover and Start Game turn nothing");
}

int main(void) {
    const HeadcountLimits modes[] = {Headcount_MatchLimits(), Headcount_TrialLimits(1), Headcount_TrialLimits(2), k_eight, k_pair};
    for (size_t i = 0; i < sizeof modes / sizeof modes[0]; i++) {
        check_every_turn(&modes[i]);
    }
    check_walk(&modes[0], HEADCOUNT_HUMANS);
    check_walk(&modes[0], HEADCOUNT_BOTS);
    check_walk(&k_eight, HEADCOUNT_HUMANS);
    check_walk(&k_eight, HEADCOUNT_BOTS);
    check_named_edges();
    check_starts();
    check_local_page(&modes[0]);
    check_local_page(&modes[1]);
    check_local_page(&modes[2]);
    check_setup_page();
    check_actions();
    return 0;
}
