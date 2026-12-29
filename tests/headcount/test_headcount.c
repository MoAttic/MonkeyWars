/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Who plays a match: the turns of both rows over every count of several limits, the edges by name, the way a number of fighters is
 * shared out, and the rows, the words and the places of Screen 1 and Screen 2 as they were approved. */
#include <stdio.h>
#include <string.h>

#include "input/in_players.h"
#include "motech/status.h"
#include "qcommon/com_seat.h"
#include "test_check.h"
#include "test_text.h"
#include "ui/archive_art.h"
#include "ui/mwui_theme.h"
#include "ui/screens/headcount.h"
#include "ui/ui_screen.h"

/** Eight fighters at most. */
static const HeadcountLimits k_eight = {.max_humans = 8, .max_bots = 8, .min_total = 2, .max_total = 8};
/** More fighters than bots have places, so some humans are always there. */
static const HeadcountLimits k_few_bots = {.min_humans = 1, .max_humans = 6, .max_bots = 2, .min_total = 1, .max_total = 8};

/** The two screens as they register. */
static UI_ScreenDef s_total, s_split;

int UI_ScreenRegister(const UI_ScreenDef *def) {
    Test_Check(def->owner == HEADCOUNT_SCREEN_TOTAL || def->owner == HEADCOUNT_SCREEN_SPLIT, "no third screen registers");
    *(def->owner == HEADCOUNT_SCREEN_TOTAL ? &s_total : &s_split) = *def;
    return MOTECH_OK;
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
    Test_Check(changed == (from.humans != to.humans), "and tells whether it changed it");
}

/** Checks one turn of one count: as many fighters as before, inside the limits, and one step of its row unless it wraps. */
static void check_turn(const HeadcountLimits *limits, Headcount from, HeadcountRow row, int delta) {
    Headcount next = from;
    const bool changed = Headcount_Turn(limits, &next, row, delta);
    const int own = row == HEADCOUNT_HUMANS ? next.humans - from.humans : next.bots - from.bots;
    Test_Check(Headcount_Fits(limits, next), "a turn never leaves the limits");
    Test_Check(next.humans + next.bots == from.humans + from.bots, "and never changes how many play");
    Test_Check(changed == (own != 0), "a turn with no room changes nothing");
    Test_Check(!changed || delta == 0 || own == (delta > 0 ? 1 : -1), "a row turns by one, whatever the step");
    Test_Check(changed || delta != 0 || !Headcount_Turns(limits, from), "an accept always turns a row that can");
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

/** Every number of fighters is shared out inside the limits, and HUMANS walks through every way to do it. */
static void check_every_split(const HeadcountLimits *limits) {
    for (int total = limits->min_total; total <= limits->max_total; total++) {
        for (int wanted = -3; wanted <= limits->max_total + 3; wanted++) {
            const Headcount count = Headcount_Split(limits, total, wanted);
            Test_Check(Headcount_Fits(limits, count) && count.humans + count.bots == total, "a number is shared out whole");
        }
        Headcount count = Headcount_Split(limits, total, 0);
        const Headcount most = Headcount_Split(limits, total, limits->max_total);
        Test_Check(Headcount_Turns(limits, count) == (count.humans != most.humans), "a row turns when there are two ways");
        while (count.humans < most.humans) {
            const int before = count.humans;
            Test_Check(Headcount_Turn(limits, &count, HEADCOUNT_HUMANS, 1) && count.humans == before + 1, "each value comes up");
        }
        Test_Check(!Headcount_Turn(limits, &count, HEADCOUNT_HUMANS, 1) && !Headcount_Turn(limits, &count, HEADCOUNT_BOTS, -1),
                   "the most humans hold");
    }
    static const int outside[] = {-7, 0, 40, 400};
    for (size_t i = 0; i < sizeof outside / sizeof outside[0]; i++) {
        Test_Check(Headcount_Fits(limits, Headcount_Split(limits, outside[i], 1)), "a number outside the page still gives a match");
    }
}

static void check_named_edges(void) {
    /* Quickmatch and Create Match: sixteen at most and two at least. */
    const HeadcountLimits match = Headcount_MatchLimits();
    Test_Check(match.min_humans == 0 && match.max_humans == 8 && match.max_bots == 16 && match.min_total == 2 &&
                   match.max_total == 16,
               "a match has 0 to 8 humans and 0 to 16 bots, 2 to 16 together");
    turns(&match, (Headcount){2, 6}, HEADCOUNT_HUMANS, 1, (Headcount){3, 5});
    turns(&match, (Headcount){2, 6}, HEADCOUNT_BOTS, 1, (Headcount){1, 7});
    turns(&match, (Headcount){2, 6}, HEADCOUNT_BOTS, -1, (Headcount){3, 5});
    turns(&match, (Headcount){0, 8}, HEADCOUNT_HUMANS, -1, (Headcount){0, 8});
    turns(&match, (Headcount){0, 8}, HEADCOUNT_BOTS, 1, (Headcount){0, 8});
    turns(&match, (Headcount){8, 0}, HEADCOUNT_HUMANS, 1, (Headcount){8, 0});
    turns(&match, (Headcount){8, 0}, HEADCOUNT_HUMANS, 0, (Headcount){0, 8});
    turns(&match, (Headcount){0, 8}, HEADCOUNT_BOTS, 0, (Headcount){8, 0});
    turns(&match, (Headcount){8, 8}, HEADCOUNT_HUMANS, 1, (Headcount){8, 8});
    turns(&match, (Headcount){8, 8}, HEADCOUNT_BOTS, -1, (Headcount){8, 8});
    turns(&match, (Headcount){0, 16}, HEADCOUNT_HUMANS, 1, (Headcount){1, 15});
    turns(&match, (Headcount){1, 1}, HEADCOUNT_HUMANS, 1, (Headcount){2, 0});

    /* A Trial: one or two, and never without a human. */
    const HeadcountLimits trial = Headcount_TrialLimits(2), alone = Headcount_TrialLimits(1);
    turns(&trial, (Headcount){1, 1}, HEADCOUNT_HUMANS, 1, (Headcount){2, 0});
    turns(&trial, (Headcount){1, 1}, HEADCOUNT_HUMANS, -1, (Headcount){1, 1});
    turns(&trial, (Headcount){2, 0}, HEADCOUNT_BOTS, 1, (Headcount){1, 1});
    turns(&trial, (Headcount){1, 0}, HEADCOUNT_BOTS, 1, (Headcount){1, 0});
    turns(&alone, (Headcount){1, 0}, HEADCOUNT_HUMANS, 0, (Headcount){1, 0});
    Test_Check(!Headcount_Fits(&match, (Headcount){0, 0}) && !Headcount_Fits(&match, (Headcount){1, 0}) &&
                   !Headcount_Fits(&match, (Headcount){8, 9}) && !Headcount_Fits(&match, (Headcount){9, 0}) &&
                   !Headcount_Fits(&match, (Headcount){-1, 4}) && !Headcount_Fits(&match, (Headcount){4, -1}) &&
                   !Headcount_Fits(&trial, (Headcount){0, 1}) && !Headcount_Fits(&trial, (Headcount){2, 1}),
               "a count past a limit does not fit");
}

/* ---- the screens ------------------------------------------------------------------------------------------------- */

static MwuiBox s_boxes[64];
static int s_box_count;

/** Builds a screen and solves it in a 1920 by 1080 window. */
static void show(const UI_ScreenDef *def, int *focus) {
    const MwuiRect window = {0.0f, 0.0f, 1920.0f, 1080.0f};
    const MwuiNode *root = def->build(def->state, focus);
    Test_Check(root && root->kind == MWUI_PAGE && root->square, "the screen stands on the steel page");
    s_box_count = mwui_layout(root, mwui_theme_shared(), window, 4.5f, s_boxes, sizeof s_boxes / sizeof s_boxes[0]);
    Test_Check(s_box_count > 0, "and solves");
}

/** Finds the row with an id, or nullptr. */
static const MwuiBox *row_of(int id) {
    for (int i = 0; i < s_box_count; i++) {
        if (s_boxes[i].node->id == id && (s_boxes[i].node->kind == MWUI_BUTTON || s_boxes[i].node->kind == MWUI_CHOICE)) {
            return &s_boxes[i];
        }
    }
    return nullptr;
}

/** Finds the line that reads these words, or nullptr. */
static const MwuiBox *line_of(const char *words) {
    for (int i = 0; i < s_box_count; i++) {
        const MwuiNode *node = s_boxes[i].node;
        if (node->kind == MWUI_LABEL && node->text_key[0] == MWUI_LITERAL_PREFIX && strcmp(node->text_key + 1, words) == 0) {
            return &s_boxes[i];
        }
    }
    return nullptr;
}

/** Tells whether the middle of a box is at a place of the 1280 by 720 picture that was approved. */
static bool stands_at(const MwuiBox *box, float x, float y) {
    if (!box) {
        return false;
    }
    const float at_x = (box->rect.x0 + box->rect.x1) / 3.0f, at_y = (box->rect.y0 + box->rect.y1) / 3.0f;
    return at_x > x - 6.0f && at_x < x + 6.0f && at_y > y - 6.0f && at_y < y + 6.0f;
}

/** Counts the pictures of an arrow. */
static int arrows(const char *key, int alpha) {
    int found = 0;
    for (int i = 0; i < s_box_count; i++) {
        const MwuiNode *node = s_boxes[i].node;
        found += node->kind == MWUI_IMAGE && strcmp(node->text_key, key) == 0 && node->alpha == alpha;
    }
    return found;
}

/** Screen 1 of a mode walks from its first number to its last with the cursor, and the next number is always in sight. */
static void check_total_screen(const HeadcountLimits *limits) {
    const int first = limits->min_total, last = limits->max_total;
    *Headcount_Choice() = (HeadcountChoice){.limits = *limits, .count = Headcount_Split(limits, last, 0)};
    int focus = 0;
    show(&s_total, &focus);
    Test_Check(focus == HEADCOUNT_ID_TOTAL + last, "an open starts on the number played last");
    Headcount_Choice()->count = Headcount_Split(limits, first, 0);
    focus = 0;
    show(&s_total, &focus);
    Test_Check(focus == HEADCOUNT_ID_TOTAL + first && stands_at(line_of("HOW MANY PLAYERS"), 640.0f, 171.0f) &&
                   stands_at(line_of("BACK"), 640.0f, 603.0f) && row_of(HEADCOUNT_ID_BACK),
               "the heading and BACK stand where they were approved");
    for (int total = first; total <= last; total++) {
        char words[24];
        const MwuiAction press = {.kind = MWUI_ACT_ACTIVATE, .id = HEADCOUNT_ID_TOTAL + total};
        const MwuiAction hover = {.kind = MWUI_ACT_FOCUS, .id = HEADCOUNT_ID_TOTAL + total};
        focus = HEADCOUNT_ID_TOTAL + total;
        show(&s_total, &focus);
        Test_Text(words, sizeof words, "%d PLAYER%s", total, total == 1 ? "" : "S");
        const MwuiBox *line = line_of(words);
        Test_Check(focus == HEADCOUNT_ID_TOTAL + total && row_of(focus) && line && line->node->id == focus, "the row under the cursor shows");
        Test_Check(total == first || row_of(HEADCOUNT_ID_TOTAL + total - 1), "and the one before it");
        Test_Check(total == last || row_of(HEADCOUNT_ID_TOTAL + total + 1), "and the one after it");
        Test_Check(Headcount_Chosen(limits, &press) == total && Headcount_Chosen(limits, &hover) == -1, "and a press chooses it");
        const int shown = last - first + 1 < HEADCOUNT_ROWS_SHOWN ? last - first + 1 : HEADCOUNT_ROWS_SHOWN;
        int rows = 0;
        for (int i = 0; i < s_box_count; i++) {
            rows += s_boxes[i].node->kind == MWUI_BUTTON && s_boxes[i].node->id != HEADCOUNT_ID_BACK;
        }
        Test_Check(rows == shown, "four rows show at once, or all of them");
        const bool above = !row_of(HEADCOUNT_ID_TOTAL + first), below = !row_of(HEADCOUNT_ID_TOTAL + last);
        const int bright = arrows(UI_ART_ARROWS_UPRIGHT, 200), dim = arrows(UI_ART_ARROWS_UPRIGHT, 100);
        Test_Check(shown < last - first + 1 ? bright == above + below && bright + dim == 2 : bright + dim == 0,
                   "an arrow is bright where the list goes on, and a list that fits has none");
    }
    const MwuiBox *under = line_of("BACK");
    focus = HEADCOUNT_ID_BACK;
    show(&s_total, &focus);
    Test_Check(under && focus == HEADCOUNT_ID_BACK && row_of(HEADCOUNT_ID_TOTAL + last), "BACK leaves the list where it is");
    const int strangers[] = {HEADCOUNT_ID_TOTAL + first - 1, HEADCOUNT_ID_TOTAL + last + 1, HEADCOUNT_ID_CONTINUE, 9999, -5};
    for (size_t i = 0; i < sizeof strangers / sizeof strangers[0]; i++) {
        const MwuiAction press = {.kind = MWUI_ACT_ACTIVATE, .id = strangers[i]};
        focus = strangers[i];
        show(&s_total, &focus);
        Test_Check(focus == HEADCOUNT_ID_TOTAL + first && Headcount_Chosen(limits, &press) == -1, "a row the page lacks is none");
    }
}

/** The list of a match opens as it was approved: four rows, the first at the top. */
static void check_total_places(void) {
    *Headcount_Choice() = (HeadcountChoice){.limits = Headcount_MatchLimits(), .count = {1, 1}};
    int focus = 0;
    show(&s_total, &focus);
    Test_Check(stands_at(line_of("2 PLAYERS"), 640.0f, 293.0f) && stands_at(line_of("5 PLAYERS"), 640.0f, 435.0f) &&
                   !line_of("6 PLAYERS") && !line_of("1 PLAYER"),
               "the four rows stand where they were approved");
}

static void check_split_screen(void) {
    const HeadcountLimits match = Headcount_MatchLimits();
    for (int humans = 0; humans <= HEADCOUNT_LOCAL_MAX; humans++) {
        const bool seated = humans <= IN_PLAYERS;
        *Headcount_Choice() = (HeadcountChoice){.limits = match, .count = {humans, COM_SEAT_MAX - humans}};
        int focus = 0;
        show(&s_split, &focus);
        char number[12];
        Test_Text(number, sizeof number, "%d", humans);
        const MwuiBox *value = line_of(number);
        Test_Check(focus == HEADCOUNT_ID_HUMANS && value && line_of("PLAYERS AND BOTS"), "the screen opens on HUMANS");
        Test_Text(number, sizeof number, "%d", COM_SEAT_MAX - humans);
        Test_Check(line_of(number), "and shows both counts");
        Test_Check(Headcount_Seated(Headcount_Choice()->count) == seated && row_of(HEADCOUNT_ID_CONTINUE)->node->disabled == !seated &&
                       (line_of("4 CONTROLLERS AT MOST") != nullptr) == !seated,
                   "CONTINUE is dim for more humans than pads, and a line says why");
        focus = HEADCOUNT_ID_CONTINUE;
        show(&s_split, &focus);
        Test_Check(focus == (seated ? HEADCOUNT_ID_CONTINUE : HEADCOUNT_ID_HUMANS), "a dim CONTINUE takes no cursor");
        focus = HEADCOUNT_ID_BOTS;
        show(&s_split, &focus);
        Test_Check(focus == HEADCOUNT_ID_BOTS, "a rebuild keeps the cursor");
    }

    /* The picture that was approved: two humans and six bots. */
    Headcount_Choice()->count = (Headcount){2, 6};
    int focus = 0;
    show(&s_split, &focus);
    Test_Check(stands_at(line_of("PLAYERS AND BOTS"), 640.0f, 171.0f) && stands_at(line_of("2"), 785.0f, 318.0f) &&
                   stands_at(line_of("6"), 785.0f, 365.0f) && stands_at(line_of("BACK"), 513.0f, 603.0f) &&
                   stands_at(line_of("CONTINUE"), 752.0f, 603.0f) && arrows(UI_ART_ARROW_LEFT, 100) == 2 &&
                   arrows(UI_ART_ARROW_RIGHT, 100) == 2,
               "every line stands where it was approved, with an arrow on each side of a value");
    const int way[] = {HEADCOUNT_ID_BOTS, HEADCOUNT_ID_CONTINUE};
    for (size_t i = 0; i < sizeof way / sizeof way[0]; i++) {
        focus = mwui_focus_step(s_boxes, s_box_count, focus, MWUI_DIR_DOWN);
        Test_Check(focus == way[i], "down leads over BOTS to CONTINUE");
    }
    focus = mwui_focus_step(s_boxes, s_box_count, focus, MWUI_DIR_LEFT);
    Test_Check(focus == HEADCOUNT_ID_BACK && mwui_focus_step(s_boxes, s_box_count, focus, MWUI_DIR_UP) == HEADCOUNT_ID_BOTS &&
                   mwui_focus_step(s_boxes, s_box_count, focus, MWUI_DIR_RIGHT) == HEADCOUNT_ID_CONTINUE,
               "BACK stands left of it");

    /* One player of a Trial can be nothing but a human, so the rows only tell it. */
    *Headcount_Choice() = (HeadcountChoice){.limits = Headcount_TrialLimits(2), .count = {1, 0}};
    focus = 0;
    show(&s_split, &focus);
    Test_Check(focus == HEADCOUNT_ID_CONTINUE && row_of(HEADCOUNT_ID_HUMANS)->node->disabled && row_of(HEADCOUNT_ID_BOTS)->node->disabled &&
                   arrows(UI_ART_ARROW_LEFT, 100) == 0 && line_of("HUMANS") && line_of("BOTS"),
               "with one way to share the players out the cursor is on CONTINUE");
    Headcount_Choice()->count = (Headcount){3, 9};
    Test_Check(s_split.build(s_split.state, &focus) == nullptr, "a count outside its limits is refused");
    Headcount_Choice()->limits = (HeadcountLimits){.max_total = -4};
    Test_Check(s_total.build(s_total.state, &focus) == nullptr, "and so are limits with no number");
    Test_Check(s_split.text(s_split.state, "headcount") == nullptr, "no word of the screens has a key");
}

static void check_actions(void) {
    const HeadcountLimits limits = Headcount_MatchLimits();
    Headcount count = {3, 13};
    const MwuiAction up = {.kind = MWUI_ACT_ADJUST, .id = HEADCOUNT_ID_HUMANS, .delta = 1};
    const MwuiAction down = {.kind = MWUI_ACT_ADJUST, .id = HEADCOUNT_ID_BOTS, .delta = -1};
    const MwuiAction accept = {.kind = MWUI_ACT_ACTIVATE, .id = HEADCOUNT_ID_BOTS};
    const MwuiAction hover = {.kind = MWUI_ACT_FOCUS, .id = HEADCOUNT_ID_BOTS};
    const MwuiAction go = {.kind = MWUI_ACT_ACTIVATE, .id = HEADCOUNT_ID_CONTINUE};
    Test_Check(Headcount_Act(&limits, &count, &up) && count.humans == 4 && count.bots == 12, "right turns HUMANS up and BOTS down");
    Test_Check(Headcount_Act(&limits, &count, &down) && count.humans == 5 && count.bots == 11, "left turns BOTS down and HUMANS up");
    Test_Check(Headcount_Act(&limits, &count, &accept) && count.humans == 4 && count.bots == 12, "an accept turns up");
    Test_Check(!Headcount_Act(&limits, &count, &hover) && !Headcount_Act(&limits, &count, &go) && count.bots == 12,
               "a hover and CONTINUE turn nothing");
}

int main(void) {
    const HeadcountLimits modes[] = {Headcount_MatchLimits(), Headcount_TrialLimits(1), Headcount_TrialLimits(2), k_eight, k_few_bots};
    const HeadcountChoice *fresh = Headcount_Choice();
    Test_Check(fresh->count.humans == 1 && fresh->count.bots == 3 && Headcount_Fits(&fresh->limits, fresh->count),
               "a fresh match has one human and three bots");
    for (size_t i = 0; i < sizeof modes / sizeof modes[0]; i++) {
        check_every_turn(&modes[i]);
        check_every_split(&modes[i]);
    }
    check_named_edges();
    UI_ScreensHeadcount();
    Test_Check(s_total.build && s_split.build, "both screens register");
    for (size_t i = 0; i < sizeof modes / sizeof modes[0]; i++) {
        check_total_screen(&modes[i]);
    }
    check_total_places();
    check_split_screen();
    check_actions();
    return 0;
}
