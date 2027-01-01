/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Who plays a match: the turns of both rows over every count of several limits, and the rows, the words, the slots and the places of the
 * screen, where both rows turn from the first frame. */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "input/in_players.h"
#include "motech/status.h"
#include "qcommon/com_seat.h"
#include "test_check.h"
#include "test_text.h"
#include "ui/archive_art.h"
#include "ui/mwui_input.h"
#include "ui/mwui_theme.h"
#include "ui/screens/headcount.h"
#include "ui/screens/steel_square.h"
#include "ui/ui_screen.h"

/** More fighters than bots have places. */
static const HeadcountLimits k_few_bots = {.min_humans = 1, .max_humans = 4, .max_bots = 2, .min_total = 1, .max_total = 8, .start_bots = 1};

/** The most people one machine seats, in a full match. */
static const HeadcountLimits k_most_humans = {
    .max_humans = COM_SEAT_LOCAL_MAX, .max_bots = 16, .min_total = 2, .max_total = 16, .start_bots = 1};

/** Any count up to the slots of a screen, with no least. */
static const HeadcountLimits k_any = {.max_humans = COM_SEAT_LOCAL_MAX, .max_bots = 16, .max_total = 16};

/** The screen as it registers. */
static UI_ScreenDef s_def;

int UI_ScreenRegister(const UI_ScreenDef *def) {
    Test_Check(def->owner == HEADCOUNT_SCREEN && !s_def.build, "one screen registers");
    s_def = *def;
    return MOTECH_OK;
}

static int apart(int a, int b) {
    return a < b ? b - a : a - b;
}

/** Finds the count a turn has to lead to, from the limits alone: the row moves by one where the limits leave room, and only a turn of the
 * humans moves the bots, to the nearest number that fits beside them. */
static Headcount turned(const HeadcountLimits *limits, Headcount from, int id, int way) {
    if (id == HEADCOUNT_ID_BOTS) {
        const Headcount next = {from.humans, from.bots + way};
        return Headcount_Fits(limits, next) ? next : from;
    }
    const int humans = from.humans + way;
    Headcount best = from;
    for (int bots = 0; bots <= COM_SEAT_MAX; bots++) {
        const bool nearer = best.humans != humans || apart(bots, from.bots) < apart(best.bots, from.bots);
        if (nearer && Headcount_Fits(limits, (Headcount){humans, bots})) {
            best = (Headcount){humans, bots};
        }
    }
    return best;
}

/** Turns one row of a count and checks where it leads, whatever the size of the turn. */
static void check_turn(const HeadcountLimits *limits, Headcount from, const MwuiAction *action, int way) {
    HeadcountChoice choice = {.limits = *limits, .count = from};
    const Headcount want = turned(limits, from, action->id, way);
    Test_Check(Headcount_Act(&choice, action), "both rows answer a turn and a press");
    Test_Check(choice.count.humans == want.humans && choice.count.bots == want.bots, "the row moves by one where there is room");
    Test_Check(Headcount_Fits(limits, choice.count), "and the count stays inside the limits");
}

/** Every count that fits turns both ways on both rows, and a press adds one as a turn to the right does. */
static void check_every_count(const HeadcountLimits *limits) {
    static const int deltas[] = {-1, 1, -40, 40};
    static const int rows[] = {HEADCOUNT_ID_HUMANS, HEADCOUNT_ID_BOTS};
    for (int humans = 0; humans <= COM_SEAT_LOCAL_MAX; humans++) {
        for (int bots = 0; bots <= COM_SEAT_MAX; bots++) {
            const Headcount count = {humans, bots};
            for (size_t row = 0; Headcount_Fits(limits, count) && row < sizeof rows / sizeof rows[0]; row++) {
                for (size_t i = 0; i < sizeof deltas / sizeof deltas[0]; i++) {
                    const MwuiAction turn = {.kind = MWUI_ACT_ADJUST, .id = rows[row], .delta = deltas[i]};
                    check_turn(limits, count, &turn, deltas[i] < 0 ? -1 : 1);
                }
                const MwuiAction press = {.kind = MWUI_ACT_ACTIVATE, .id = rows[row]};
                check_turn(limits, count, &press, 1);
            }
        }
    }
    for (int humans = -3; humans <= COM_SEAT_MAX + 3; humans++) {
        for (int bots = -3; bots <= COM_SEAT_MAX + 3; bots++) {
            const Headcount kept = Headcount_Keep(limits, (Headcount){humans, bots});
            Test_Check(Headcount_Fits(limits, kept), "a count from anywhere is brought inside the limits");
        }
    }
}

static void check_named_edges(void) {
    const HeadcountLimits match = Headcount_MatchLimits(4), two = Headcount_MatchLimits(2), full = Headcount_MatchLimits(COM_SEAT_MAX);
    Test_Check(match.min_humans == 0 && match.max_humans == 4 && match.max_bots == 4 && match.min_total == 2 &&
                   match.max_total == 4,
               "a match of four has up to four humans or bots, two together at least");
    Test_Check(two.max_humans == 2 && full.max_humans == IN_PLAYERS && full.max_total == COM_SEAT_MAX, "the limit rules the match");
    const HeadcountLimits trial = Headcount_TrialLimits(2);
    static const Headcount outside[] = {{0, 1}, {1, 0}, {2, 3}, {5, 0}, {-1, 4}, {4, -1}};
    for (size_t i = 0; i < sizeof outside / sizeof outside[0]; i++) {
        Test_Check(!Headcount_Fits(&match, outside[i]), "a count past a limit does not fit");
    }
    Test_Check(!Headcount_Fits(&trial, (Headcount){0, 1}) && !Headcount_Fits(&trial, (Headcount){2, 1}) &&
                   Headcount_Fits(&trial, (Headcount){1, 0}) && Headcount_Fits(&trial, (Headcount){1, 1}),
               "a Trial has a human and at most one more");
    HeadcountChoice choice = {.limits = match, .count = {3, 1}};
    static const MwuiAction others[] = {{.kind = MWUI_ACT_FOCUS, .id = HEADCOUNT_ID_HUMANS},
                                        {.kind = MWUI_ACT_ADJUST, .id = HEADCOUNT_ID_HUMANS},
                                        {.kind = MWUI_ACT_BACK, .id = HEADCOUNT_ID_BOTS},
                                        {.kind = MWUI_ACT_ACTIVATE, .id = HEADCOUNT_ID_CONTINUE},
                                        {.kind = MWUI_ACT_ADJUST, .id = HEADCOUNT_ID_ENTER, .delta = 1},
                                        {.kind = MWUI_ACT_ADJUST, .id = HEADCOUNT_ID_BACK, .delta = 1}};
    for (size_t i = 0; i < sizeof others / sizeof others[0]; i++) {
        Test_Check(!Headcount_Act(&choice, &others[i]) && choice.count.humans == 3 && choice.count.bots == 1,
                   "a hover, a turn of no way, back and any other row turn nothing");
    }
}

/** What each mode starts on, and how the bots answer a run of turns. Each letter is one input: H and h add a human and take one away, B
 * and b do so for the bots, and P and p are presses on the two rows. */
static void check_rules(void) {
    static const struct {
        const char *inputs;
        int most; /* the most warriors of a match, or 0 for a Trial of two */
        Headcount leads;
    } runs[] = {{"", 4, {1, 1}},        {"", 16, {1, 1}},       {"", 0, {1, 0}},
                {"BB", 4, {1, 3}},      {"BBB", 4, {1, 3}},     /* a full match takes no bot more */
                {"BBH", 4, {2, 2}},     {"BBHH", 4, {3, 1}},    {"BBHHH", 4, {4, 0}}, /* the bots make room one by one */
                {"BBHHHH", 4, {4, 0}},  {"BBHhB", 4, {1, 3}},   {"HB", 4, {2, 2}},
                {"HBB", 4, {2, 2}},     /* and never push a human out */
                {"h", 4, {0, 2}},       {"hh", 4, {0, 2}},      {"hb", 4, {0, 2}}, /* two warriors at least */
                {"b", 4, {1, 1}},       {"Hb", 4, {2, 0}},      {"Hbh", 4, {1, 1}},
                {"BBBBBHH", 16, {3, 6}}, /* with room for all a turn of the humans leaves the bots */
                {"PpP", 4, {3, 1}},     {"pppp", 4, {1, 3}},
                {"h", 0, {1, 0}},       {"B", 0, {1, 1}},       {"BH", 0, {2, 0}},     {"HB", 0, {2, 0}},
                {"p", 0, {1, 1}},       {"Pp", 0, {2, 0}},      {"Bb", 0, {1, 0}}};
    for (size_t i = 0; i < sizeof runs / sizeof runs[0]; i++) {
        HeadcountChoice choice = {.limits = runs[i].most > 0 ? Headcount_MatchLimits(runs[i].most) : Headcount_TrialLimits(2)};
        Headcount_Start(&choice);
        for (const char *input = runs[i].inputs; *input; input++) {
            const bool humans = *input == 'H' || *input == 'h' || *input == 'P', presses = *input == 'P' || *input == 'p';
            const bool adds = *input == 'H' || *input == 'B';
            const MwuiAction action = {.kind = presses ? MWUI_ACT_ACTIVATE : MWUI_ACT_ADJUST,
                                       .id = humans ? HEADCOUNT_ID_HUMANS : HEADCOUNT_ID_BOTS, .delta = adds ? 1 : -1};
            Test_Check(Headcount_Act(&choice, &action), "each input is a turn");
        }
        if (choice.count.humans != runs[i].leads.humans || choice.count.bots != runs[i].leads.bots) {
            (void)fprintf(stderr, "run \"%s\" of %d leads to %d and %d\n", runs[i].inputs, runs[i].most, choice.count.humans,
                          choice.count.bots);
        }
        Test_Check(choice.count.humans == runs[i].leads.humans && choice.count.bots == runs[i].leads.bots, "the run leads to its count");
    }
}

/* ---- the screen -------------------------------------------------------------------------------------------------- */

static MwuiBox s_boxes[MWUI_HIT_MAX_BOXES];
static int s_box_count;

/** Builds the screen and solves it in a window of 1080 lines. */
static void show_at(int *focus, float width, float height) {
    const MwuiRect window = {0.0f, 0.0f, width, height};
    const MwuiNode *root = s_def.build(s_def.state, focus);
    Test_Check(root && root->kind == MWUI_PAGE && root->square && root->chrome != 0, "the screen stands on steel that slides");
    s_box_count = mwui_layout(root, mwui_theme_shared(), window, height / 240.0f, s_boxes, sizeof s_boxes / sizeof s_boxes[0]);
    Test_Check(s_box_count > 0, "and solves");
}

static void show_in(int *focus, float width) {
    show_at(focus, width, 1080.0f);
}

/** Shows a count as an open does and gives the row the cursor starts on. */
static int open_choice(const HeadcountLimits *limits, Headcount count, bool enters) {
    int focus = 0;
    *Headcount_Choice() = (HeadcountChoice){.limits = *limits, .count = count, .enters = enters};
    show_in(&focus, 1920.0f);
    return focus;
}

/** Shows a count of a mode that leads on with CONTINUE. */
static int open_on(const HeadcountLimits *limits, Headcount count) {
    return open_choice(limits, count, false);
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

/** Finds the line of a count, as 1 HUMAN or 6 BOTS, or nullptr. */
static const MwuiBox *count_of(int count, const char *kind) {
    char words[24];
    Test_Text(words, sizeof words, "%d %s%s", count, kind, count == 1 ? "" : "S");
    return line_of(words);
}

/** Finds a picture by its key, the one after so many others, or nullptr. */
static const MwuiBox *picture(const char *key, int after) {
    for (int i = 0; i < s_box_count; i++) {
        const MwuiNode *node = s_boxes[i].node;
        if (node->kind == MWUI_IMAGE && strcmp(node->text_key, key) == 0 && after-- == 0) {
            return &s_boxes[i];
        }
    }
    return nullptr;
}

static int pictures(const char *key) {
    int found = 0;
    while (picture(key, found)) {
        found++;
    }
    return found;
}

/** The rows that turn, from the top. */
static const int k_turning[] = {HEADCOUNT_ID_HUMANS, HEADCOUNT_ID_BOTS};
enum { TURNING = sizeof k_turning / sizeof k_turning[0] };

/** Checks that each row has an arrow at each side, which lights up with the row and turns it. */
static void check_arrows(void) {
    Test_Check(pictures(UI_ART_ARROW_LEFT) == TURNING && pictures(UI_ART_ARROW_RIGHT) == TURNING, "each row has two arrows");
    for (int i = 0; i < TURNING; i++) {
        const MwuiNode *left = picture(UI_ART_ARROW_LEFT, i)->node, *right = picture(UI_ART_ARROW_RIGHT, i)->node;
        Test_Check(left->id == k_turning[i] && left->turns_back == k_turning[i] && right->id == k_turning[i] &&
                       right->turns_on == k_turning[i] && left->alpha == right->alpha && left->alpha > 0,
                   "which light up with it and turn it");
    }
}

static bool centred(MwuiRect rect) {
    return fabsf(0.5f * (rect.x0 + rect.x1) - 960.0f) <= 1.0f;
}

/** Tells whether two boxes are at one place. */
static bool same(MwuiRect a, MwuiRect b) {
    return a.x0 == b.x0 && a.y0 == b.y0 && a.x1 == b.x1 && a.y1 == b.y1;
}

/** The steel is as wide as it was approved in every window, and its halves name the doors they slide with. */
static void check_steel(void) {
    static const float widths[] = {1440.0f, 1920.0f, 2560.0f};
    for (size_t w = 0; w < sizeof widths / sizeof widths[0]; w++) {
        int focus = 0;
        show_in(&focus, widths[w]);
        float left = widths[w], right = 0.0f;
        for (int i = 0; i < s_box_count; i++) {
            const MwuiNode *node = s_boxes[i].node;
            const MwuiRect at = s_boxes[i].rect;
            if (node->kind != MWUI_IMAGE || node->hold != MWUI_HOLD_CENTRE || node->door == MWUI_DOOR_NONE) {
                continue;
            }
            const float middle = 0.5f * widths[w];
            Test_Check(node->stays && (node->door == MWUI_DOOR_LEFT ? at.x1 <= middle + 1.0f : at.x0 >= middle - 1.0f),
                       "each half stands on the side of its door");
            left = at.x0 < left ? at.x0 : left;
            right = at.x1 > right ? at.x1 : right;
        }
        Test_Check(right - left > 1380.0f && right - left < 1384.0f, "the steel is 1382 pixels wide");
    }
}

/** The width of a slot and of its row by the number of warriors of one kind, from 1 to 8, in pixels of the reference window. A longer
 * row has the slots of a row of 8. */
static const struct {
    float slot, row;
} k_widths[] = {{234.75f, 234.75f}, {234.75f, 484.5f}, {234.75f, 734.25f}, {234.75f, 984.0f},
                {184.8f, 984.0f},   {151.5f, 984.0f},  {127.714f, 984.0f}, {109.875f, 984.0f}};

/** The width of a slot in a row of any length. Two lines hold more than 16, with slots and gaps that get slimmer alike. */
static float slot_width(int in_row) {
    const int line = (in_row + 1) / 2;
    const float gap = 120.0f / (float)line;
    return line > 8 ? (984.0f + gap) / (float)line - gap : k_widths[(in_row < 8 ? in_row : 8) - 1].slot;
}

/** Tells whether a box is so wide. The layout puts each edge on a whole pixel, so a width is off by less than one. */
static bool wide(float x0, float x1, float want) {
    return fabsf(x1 - x0 - want) <= 1.0f;
}

/** Checks the slots on show, the humans and then the bots: one for each warrior, as wide as its row asks, none over another, and each
 * line of them in the middle. Gives how many there are. */
static int check_slots(int humans, int bots) {
    MwuiRect before = {0};
    float from = 0.0f;
    int slots = 0;
    for (int i = 0; i < s_box_count; i++) {
        const MwuiNode *node = s_boxes[i].node;
        const MwuiRect at = s_boxes[i].rect;
        if (node->kind != MWUI_FILL || node->stays || node->fade_down) {
            continue;
        }
        Test_Check(at.x0 >= 466.0f && at.x1 <= 1454.0f && at.y0 > 300.0f && at.y1 < 720.0f, "a slot stands between the arrows");
        const int in_row = slots < humans ? humans : bots;
        Test_Check(in_row > 0 && wide(at.x0, at.x1, slot_width(in_row)), "a slot is as wide as its row asks");
        const bool same_line = slots > 0 && at.y0 == before.y0;
        Test_Check(slots == 0 || (same_line ? at.x0 > before.x1 : at.y0 > before.y1), "and beside or under the one before");
        Test_Check(slots == 0 || same_line || centred((MwuiRect){from, 0.0f, before.x1, 0.0f}), "a line of slots stands in the middle");
        from = same_line ? from : at.x0;
        before = at;
        slots++;
    }
    Test_Check(slots == 0 || centred((MwuiRect){from, 0.0f, before.x1, 0.0f}), "and so does the last");
    return slots;
}

/** Tells whether a box lies inside another. */
static bool holds(MwuiRect outer, MwuiRect inner) {
    return inner.x0 >= outer.x0 && inner.x1 <= outer.x1 && inner.y0 >= outer.y0 - 0.5f && inner.y1 <= outer.y1 + 0.5f;
}

/** Finds the foot of the lowest slot that stands inside a box and over a line, or -1 when no slot does. */
static float slot_foot(MwuiRect within, MwuiRect line) {
    float foot = -1.0f;
    for (int i = 0; i < s_box_count; i++) {
        const MwuiNode *node = s_boxes[i].node;
        const MwuiRect at = s_boxes[i].rect;
        if (node->kind == MWUI_FILL && !node->stays && !node->fade_down && at.y0 >= within.y0 - 0.5f && at.y1 <= line.y0 + 1.0f) {
            foot = fmaxf(foot, at.y1);
        }
    }
    return foot;
}

/** Tells whether a count stands a small gap of 10 to 12 pixels under the last line of slots over it. A row with no warrior passes. */
static bool gapped_under(MwuiRect within, MwuiRect line) {
    const float foot = slot_foot(within, line);
    return foot < 0.0f || (line.y0 - foot >= 10.0f && line.y0 - foot <= 12.0f);
}

/** Counts the rows that take the cursor. */
static int rows_lit(void) {
    int lights = 0;
    for (int i = 0; i < s_box_count; i++) {
        const MwuiNode *node = s_boxes[i].node;
        const bool turns = node->kind == MWUI_BUTTON || node->kind == MWUI_CHOICE;
        Test_Check(node->bar == (turns ? MWUI_BAR_CURSOR : MWUI_BAR_NONE), "a row has a highlight, and words and pictures have none");
        lights += node->bar != MWUI_BAR_NONE;
    }
    return lights;
}

/** Checks the box of a row, which takes the pointer and the highlight: it holds all its slots, both arrows and its count, ends at the foot
 * of that count, and stands clear of the row under it. The count stands a small gap under the slots and lights up with the row. */
static void check_row(int id, const char *symbol, const MwuiBox *count, int under) {
    const MwuiRect whole = row_of(id)->rect;
    for (int i = 0; i < s_box_count; i++) {
        const MwuiNode *node = s_boxes[i].node;
        const bool arrow = node->turns_back == id || node->turns_on == id;
        const bool part = node->kind == MWUI_IMAGE && (strcmp(node->text_key, symbol) == 0 || arrow);
        Test_Check(!part || holds(whole, s_boxes[i].rect), "the row holds every warrior of it and both arrows");
    }
    Test_Check(holds(whole, count->rect), "and its count");
    Test_Check(fabsf(whole.y1 - count->rect.y1) <= 1.0f, "the box ends at the foot of its count, so one highlight takes both");
    Test_Check(count->node->id == id && gapped_under(whole, count->rect), "the count lights up with the row and stands a small gap under it");
    Test_Check(whole.y1 <= row_of(under)->rect.y0, "no row lies over another");
}

/** Checks the four rows of the screen on show. */
static void check_rows(Headcount count, int on) {
    Test_Check(rows_lit() == 4 && row_of(on) && row_of(HEADCOUNT_ID_BACK), "four rows take the cursor");
    check_row(HEADCOUNT_ID_HUMANS, UI_ART_FIGURE, count_of(count.humans, "HUMAN"), HEADCOUNT_ID_BOTS);
    check_row(HEADCOUNT_ID_BOTS, UI_ART_SKULL, count_of(count.bots, "BOT"), on);
    Test_Check(row_of(on)->rect.y1 <= row_of(HEADCOUNT_ID_BACK)->rect.y0 + 1.0f, "and GO BACK stands under the way on");
    check_arrows();
}

/** Sends one event of the pointer to the page and gives what it answers. */
static MwuiAction point(MwuiNav *nav, MoTechPointerEventKind kind, float x, float y) {
    static uint64_t serial;
    const MoTechPointerEvent event = {.serial = ++serial, .kind = kind, .point = {x, y}};
    MwuiAction action;
    Test_Check(mwui_nav_pointer(nav, s_boxes, s_box_count, mwui_theme_shared(), 4.5f, &event, &action) == MOTECH_OK, "the event is read");
    return action;
}

/** A click on a row. A left click on the left arrow takes a warrior away, and one anywhere else on the row adds one, on the slots, the count
 * and the steel beside them alike. A right click takes one away wherever it lands but on the right arrow, where it does nothing. A hover
 * anywhere on the row lights it. No click leads on. */
static void check_clicks(int id, bool enters) {
    const HeadcountLimits limits = Headcount_MatchLimits(8);
    const bool bots = id == HEADCOUNT_ID_BOTS;
    const Headcount start = {2, 3};
    (void)open_choice(&limits, start, enters);
    const MwuiRect whole = row_of(id)->rect, left = picture(UI_ART_ARROW_LEFT, bots)->rect, right = picture(UI_ART_ARROW_RIGHT, bots)->rect;
    const MwuiRect slot = picture(bots ? UI_ART_SKULL : UI_ART_FIGURE, 0)->rect, words = count_of(bots ? 3 : 2, bots ? "BOT" : "HUMAN")->rect;
    const struct {
        float x, y;
        int left_click;
    } places[] = {{0.5f * (left.x0 + left.x1), 0.5f * (left.y0 + left.y1), -1},
                  {0.5f * (right.x0 + right.x1), 0.5f * (right.y0 + right.y1), 1},
                  {0.5f * (slot.x0 + slot.x1), 0.5f * (slot.y0 + slot.y1), 1},
                  {960.0f, 0.5f * (words.y0 + words.y1), 1},
                  {960.0f, words.y0 + 2.0f, 1},
                  {960.0f, words.y1 - 2.0f, 1},
                  {words.x0 + 4.0f, 0.5f * (words.y0 + words.y1), 1},
                  {whole.x0 + 4.0f, whole.y0 + 4.0f, 1},
                  {whole.x1 - 4.0f, whole.y0 + 4.0f, 1}};
    for (size_t i = 0; i < sizeof places / sizeof places[0]; i++) {
        MwuiNav nav;
        mwui_nav_init(&nav, s_boxes, s_box_count);
        nav.focus = HEADCOUNT_ID_BACK;
        MwuiAction action = point(&nav, MOTECH_POINTER_MOVE, places[i].x, places[i].y);
        Test_Check(action.kind == MWUI_ACT_FOCUS && action.id == id && nav.focus == id, "a hover anywhere on the row lights it");
        static const MoTechPointerEventKind clicks[] = {MOTECH_POINTER_PRESS, MOTECH_POINTER_BACK};
        for (size_t click = 0; click < sizeof clicks / sizeof clicks[0]; click++) {
            HeadcountChoice choice = {.limits = limits, .count = start};
            const bool secondary = clicks[click] == MOTECH_POINTER_BACK;
            action = point(&nav, clicks[click], places[i].x, places[i].y);
            if (secondary && i == 1) {
                Test_Check(action.kind == MWUI_ACT_NONE, "a right click on the right arrow does nothing");
                continue;
            }
            Test_Check(action.id == id && Headcount_Act(&choice, &action), "every other click turns the row");
            const int moved = bots ? choice.count.bots - start.bots : choice.count.humans - start.humans;
            const int still = bots ? choice.count.humans - start.humans : choice.count.bots - start.bots;
            Test_Check(moved == (secondary ? -1 : places[i].left_click) && still == 0, "by one, and leaves the other row");
        }
    }
    const float past = MWUI_POINTER_REACH * 4.5f + 1.0f, miss = bots ? words.y1 + past : whole.y0 - past;
    MwuiNav nav;
    mwui_nav_init(&nav, s_boxes, s_box_count);
    nav.focus = HEADCOUNT_ID_BACK;
    const MwuiAction hover = point(&nav, MOTECH_POINTER_MOVE, 960.0f, miss), press = point(&nav, MOTECH_POINTER_PRESS, 960.0f, miss);
    Test_Check(hover.kind == MWUI_ACT_NONE && press.kind == MWUI_ACT_NONE && nav.focus == HEADCOUNT_ID_BACK,
               "the pointer past the rows finds nothing");
}

/** Plays one input of a pad on the screen as it stands. A turn or a press on a row changes the count and builds the screen again. */
static MwuiAction play(MwuiNav *nav, MwuiInput input) {
    const MwuiAction action = mwui_nav_input(nav, s_boxes, s_box_count, input, 0.0f, 0.0f);
    if (Headcount_Act(Headcount_Choice(), &action)) {
        int focus = nav->focus;
        show_in(&focus, 1920.0f);
        Test_Check(focus == nav->focus, "a turn leaves the cursor on its row");
    }
    return action;
}

static bool counts(int humans, int bots) {
    const Headcount count = Headcount_Choice()->count;
    return count.humans == humans && count.bots == bots && count_of(humans, "HUMAN") && count_of(bots, "BOT");
}

/** A pad walks the four rows of each mode freely from the first frame and turns either one at any time. */
static void check_pad(void) {
    static const struct {
        bool trial, enters;
    } modes[] = {{false, true}, {false, false}, {true, false}};
    for (size_t i = 0; i < sizeof modes / sizeof modes[0]; i++) {
        const HeadcountLimits limits = modes[i].trial ? Headcount_TrialLimits(2) : Headcount_MatchLimits(4);
        const int on = modes[i].enters ? HEADCOUNT_ID_ENTER : HEADCOUNT_ID_CONTINUE, bots = modes[i].trial ? 0 : 1;
        HeadcountChoice fresh = {.limits = limits, .enters = modes[i].enters};
        Headcount_Start(&fresh);
        MwuiNav nav;
        const int first = open_choice(&limits, fresh.count, fresh.enters);
        mwui_nav_init(&nav, s_boxes, s_box_count);
        nav.focus = first;
        Test_Check(first == HEADCOUNT_ID_HUMANS && counts(1, bots), "the screen opens on its first count with the cursor on the humans");

        const int down[] = {HEADCOUNT_ID_BOTS, on, HEADCOUNT_ID_BACK, HEADCOUNT_ID_BACK};
        const int up[] = {on, HEADCOUNT_ID_BOTS, HEADCOUNT_ID_HUMANS, HEADCOUNT_ID_HUMANS};
        for (size_t k = 0; k < sizeof down / sizeof down[0]; k++) {
            (void)play(&nav, MWUI_IN_DOWN);
            Test_Check(nav.focus == down[k], "down leads through every row to GO BACK");
        }
        for (size_t k = 0; k < sizeof up / sizeof up[0]; k++) {
            (void)play(&nav, MWUI_IN_UP);
            Test_Check(nav.focus == up[k], "and up leads back to the humans");
        }
        Test_Check(counts(1, bots), "and the way turns nothing");

        (void)play(&nav, MWUI_IN_DOWN);
        (void)play(&nav, MWUI_IN_RIGHT);
        Test_Check(counts(1, bots + 1), "right adds a bot");
        (void)play(&nav, MWUI_IN_LEFT);
        Test_Check(counts(1, bots), "left takes it away");
        (void)play(&nav, MWUI_IN_ACCEPT);
        Test_Check(counts(1, bots + 1) && nav.focus == HEADCOUNT_ID_BOTS, "a press adds one and leads nowhere");
        (void)play(&nav, MWUI_IN_UP);
        (void)play(&nav, MWUI_IN_ACCEPT);
        Test_Check(counts(2, modes[i].trial ? 0 : 2) && nav.focus == HEADCOUNT_ID_HUMANS, "the humans still turn after the bots");
        (void)play(&nav, MWUI_IN_LEFT);
        Test_Check(counts(1, modes[i].trial ? 0 : 2), "both ways");
        (void)play(&nav, MWUI_IN_DOWN);
        (void)play(&nav, MWUI_IN_DOWN);
        const MwuiAction leads = play(&nav, MWUI_IN_ACCEPT);
        Test_Check(leads.kind == MWUI_ACT_ACTIVATE && leads.id == on, "the way on is pressed");
        (void)play(&nav, MWUI_IN_DOWN);
        const MwuiAction back = play(&nav, MWUI_IN_ACCEPT);
        Test_Check(back.kind == MWUI_ACT_ACTIVATE && back.id == HEADCOUNT_ID_BACK, "and so is GO BACK");
    }
}

/** Checks the width of one row and of each of its slots. Its slots are those after so many others. */
static void check_width(int after, int count) {
    float x0 = 1920.0f, x1 = 0.0f;
    int slots = 0;
    for (int i = 0; i < s_box_count; i++) {
        const MwuiNode *node = s_boxes[i].node;
        const MwuiRect at = s_boxes[i].rect;
        if (node->kind != MWUI_FILL || node->stays || node->fade_down || after-- > 0 || slots == count) {
            continue;
        }
        Test_Check(wide(at.x0, at.x1, k_widths[count - 1].slot), "up to 4 the slots keep one width, and up to 8 they get slimmer");
        x0 = fminf(x0, at.x0);
        x1 = fmaxf(x1, at.x1);
        slots++;
    }
    Test_Check(slots == count && wide(x0, x1, k_widths[count - 1].row), "a row grows up to 4 and holds the whole width up to 8");
}

/** The rows of humans and of bots from 1 to 8. */
static void check_widths(void) {
    for (int count = 1; count <= 8; count++) {
        (void)open_on(&k_any, (Headcount){count, 0});
        check_width(0, count);
        (void)open_on(&k_any, (Headcount){1, count});
        check_width(1, count);
    }
}

/** Every count a mode allows: its symbols, its words, its arrows and its rows, all lit. */
static void check_every_picture(const HeadcountLimits *limits) {
    float top = -1.0f;
    for (int humans = limits->min_humans; humans <= limits->max_humans; humans++) {
        for (int bots = 0; bots <= limits->max_bots; bots++) {
            const Headcount count = {humans, bots};
            if (!Headcount_Fits(limits, count)) {
                continue;
            }
            Test_Check(open_on(limits, count) == HEADCOUNT_ID_HUMANS, "an open starts on the humans");
            Test_Check(check_slots(humans, bots) == humans + bots && pictures(UI_ART_FIGURE) == humans && pictures(UI_ART_SKULL) == bots,
                       "each warrior has the symbol of its kind, and no free place is drawn");
            const MwuiBox *figure = picture(UI_ART_FIGURE, 0), *skull = picture(UI_ART_SKULL, 0);
            Test_Check((!figure || figure->node->rgb == STEEL_SLOT_HUMAN.ink) && (!skull || skull->node->rgb == STEEL_SLOT_BOT.ink),
                       "both rows are lit");
            const MwuiBox *upper = count_of(humans, "HUMAN"), *under = count_of(bots, "BOT");
            Test_Check(upper && under && centred(upper->rect) && centred(under->rect) && under->rect.y0 > upper->rect.y0 &&
                           upper->node->align == MWUI_ALIGN_CENTRE && under->node->align == MWUI_ALIGN_CENTRE,
                       "the bots are counted in the middle under the humans");
            check_rows(count, HEADCOUNT_ID_CONTINUE);
            const float line = picture(UI_ART_SCANLINE, 0)->rect.y0;
            Test_Check(top < 0.0f || line == top, "while the page behind stands still");
            top = line;
        }
    }
}

/** A match past 16: every bot has a slot between the arrows, on two lines at the heights of a match of 16. */
static void check_crowds(void) {
    static const int totals[] = {16, 17, 32, 33, 48, COM_SEAT_MAX};
    for (size_t i = 0; i < sizeof totals / sizeof totals[0]; i++) {
        const HeadcountLimits limits = Headcount_MatchLimits(totals[i]);
        for (int humans = 0; humans <= limits.max_humans; humans += limits.max_humans) {
            const int bots = totals[i] - humans;
            (void)open_on(&limits, (Headcount){humans, bots});
            Test_Check(check_slots(humans, bots) == totals[i] && pictures(UI_ART_SKULL) == bots && pictures(UI_ART_FIGURE) == humans,
                       "every warrior of a full match has a slot");
            check_rows((Headcount){humans, bots}, HEADCOUNT_ID_CONTINUE);
        }
    }
}

/** Every part stands where it was approved, a turn moves nothing that stands, and the cursor keeps its row. */
static void check_places(void) {
    const HeadcountLimits limits = Headcount_MatchLimits(4);
    (void)open_on(&limits, (Headcount){2, 0});
    const MwuiRect human = picture(UI_ART_FIGURE, 0)->rect, words = line_of("2 HUMANS")->rect, on = line_of("CONTINUE")->rect,
                   back = line_of("GO BACK")->rect, head = line_of("WARRIORS")->rect, none = line_of("0 BOTS")->rect;
    Test_Check(centred(on) && centred(back) && centred(head) && head.y1 <= human.y0 + 8.0f, "every line stands in the middle");
    (void)open_on(&limits, (Headcount){2, 1});
    const MwuiRect bots = line_of("1 BOT")->rect;
    Test_Check(same(human, picture(UI_ART_FIGURE, 0)->rect) && same(words, line_of("2 HUMANS")->rect) && bots.y0 == none.y0 &&
                   same(on, line_of("CONTINUE")->rect) && same(back, line_of("GO BACK")->rect),
               "nothing that stands moves when a bot joins");
    Test_Check(back.y0 > on.y0 && on.y0 - bots.y0 > 1.4f * (back.y0 - on.y0) && back.y1 < 995.0f,
               "CONTINUE stands over GO BACK, the two together and apart from the counts");

    const struct {
        MwuiRect rect;
        float middle;
    } heights[] = {{head, 262.0f}, {human, 379.5f}, {picture(UI_ART_ARROW_LEFT, 0)->rect, 416.5f}, {picture(UI_ART_SKULL, 0)->rect, 593.5f},
                   {picture(UI_ART_ARROW_LEFT, 1)->rect, 630.5f}, {words, 485.2f}, {bots, 699.3f}, {on, 876.0f}, {back, 930.0f}};
    for (size_t i = 0; i < sizeof heights / sizeof heights[0]; i++) {
        const float middle = 0.5f * (heights[i].rect.y0 + heights[i].rect.y1);
        Test_Check(fabsf(middle - heights[i].middle) < 4.0f, "every part stands at the height that was approved");
    }

    static const int rows[] = {HEADCOUNT_ID_HUMANS, HEADCOUNT_ID_BOTS, HEADCOUNT_ID_CONTINUE, HEADCOUNT_ID_BACK};
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; i++) {
        int focus = rows[i];
        show_in(&focus, 1920.0f);
        Test_Check(focus == rows[i], "a rebuild keeps the cursor");
    }
    int focus = HEADCOUNT_ID_ENTER;
    show_in(&focus, 1920.0f);
    Test_Check(focus == HEADCOUNT_ID_HUMANS, "and a row of another mode gives the humans");

    /* In a wide window the arrows stay on the steel with their rows. */
    show_in(&focus, 2560.0f);
    for (int i = 0; i < TURNING; i++) {
        const MwuiRect whole = row_of(k_turning[i])->rect;
        Test_Check(whole.x0 > 640.0f && whole.x1 < 1920.0f && holds(whole, picture(UI_ART_ARROW_LEFT, i)->rect) &&
                       holds(whole, picture(UI_ART_ARROW_RIGHT, i)->rect),
                   "a row is no wider in a wide window");
    }
}

/** The arrows of the humans and of the bots stand in the middle of the height of their rows, with one line of bots or two, in
 * windows of several sizes. The layout puts every edge on a whole pixel, so twice a middle is right to two pixels. */
static void check_centring(void) {
    static const struct {
        float w, h;
    } windows[] = {{640.0f, 480.0f}, {1280.0f, 720.0f}, {1920.0f, 1080.0f}, {2560.0f, 1440.0f}, {3440.0f, 1440.0f}, {3840.0f, 2160.0f}};
    const HeadcountLimits limits = Headcount_MatchLimits(COM_SEAT_MAX);
    static const Headcount shown[] = {{1, 3}, {4, 20}};
    for (size_t c = 0; c < sizeof shown / sizeof shown[0]; c++) {
        (void)open_on(&limits, shown[c]);
        for (size_t w = 0; w < sizeof windows / sizeof windows[0]; w++) {
            int focus = 0;
            show_at(&focus, windows[w].w, windows[w].h);
            for (int i = 0; i < TURNING; i++) {
                const MwuiRect whole = row_of(k_turning[i])->rect, left = picture(UI_ART_ARROW_LEFT, i)->rect,
                               right = picture(UI_ART_ARROW_RIGHT, i)->rect;
                const float middle = whole.y0 + whole.y1;
                Test_Check(fabsf(left.y0 + left.y1 - middle) <= 2.0f && fabsf(right.y0 + right.y1 - middle) <= 2.0f,
                           "an arrow stands in the middle of the height of its row");
            }
        }
    }
}

/** Quickmatch has ENTER MATCH in the place of CONTINUE from the first frame, over the same rows. */
static void check_entry(void) {
    const HeadcountLimits limits = Headcount_MatchLimits(4);
    static const Headcount shown[] = {{1, 1}, {2, 1}, {0, 4}, {4, 0}};
    for (size_t i = 0; i < sizeof shown / sizeof shown[0]; i++) {
        (void)open_choice(&limits, shown[i], false);
        const MwuiRect on = line_of("CONTINUE")->rect, back = line_of("GO BACK")->rect;
        Test_Check(!line_of("ENTER MATCH") && !row_of(HEADCOUNT_ID_ENTER), "a mode that leads on has no ENTER MATCH");
        Test_Check(open_choice(&limits, shown[i], true) == HEADCOUNT_ID_HUMANS, "the cursor starts on the humans");
        Test_Check(!line_of("CONTINUE") && !row_of(HEADCOUNT_ID_CONTINUE) && same(line_of("ENTER MATCH")->rect, on) &&
                       same(line_of("GO BACK")->rect, back),
                   "ENTER MATCH stands over GO BACK in the place of CONTINUE");
        check_rows(shown[i], HEADCOUNT_ID_ENTER);
    }
}

/** A count the screen cannot show is refused. */
static void check_refusals(void) {
    const HeadcountLimits match = Headcount_MatchLimits(4);
    const HeadcountChoice bad[] = {
        {.limits = match, .count = {5, 0}},
        {.limits = match, .count = {-1, 3}},
        {.limits = match, .count = {1, 0}},
        {.limits = match, .count = {1, 0}, .enters = true},
        {.limits = match, .count = {3, 9}},
        {.limits = {.max_humans = 9, .max_bots = 90, .max_total = 90}, .count = {9, 0}},
        {.limits = {.max_humans = 4, .max_bots = 90, .max_total = 90}, .count = {1, COM_SEAT_MAX}}};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        int focus = 0;
        *Headcount_Choice() = bad[i];
        Test_Check(s_def.build(s_def.state, &focus) == nullptr, "a count outside its limits or the slots is refused");
    }
    Test_Check(s_def.text(s_def.state, "headcount") == nullptr, "no word of the screen has a key");
}

int main(void) {
    const HeadcountLimits modes[] = {Headcount_MatchLimits(4), Headcount_MatchLimits(2), Headcount_MatchLimits(16),
                                     Headcount_TrialLimits(1), Headcount_TrialLimits(2), k_few_bots, k_most_humans, k_any};
    const HeadcountChoice *fresh = Headcount_Choice();
    Test_Check(fresh->count.humans == 1 && fresh->count.bots == 3 && Headcount_Fits(&fresh->limits, fresh->count) &&
                   fresh->limits.max_total == HEADCOUNT_MOST_DEFAULT,
               "a fresh match has one human and three bots, which fill it");
    check_named_edges();
    check_rules();
    UI_ScreensHeadcount();
    Test_Check(s_def.build && s_def.type == &UI_SCREEN_CONSOLE, "the screen has the doors and the sounds of a steel console");
    check_steel();
    check_widths();
    for (int i = 0; i < TURNING; i++) {
        check_clicks(k_turning[i], false);
        check_clicks(k_turning[i], true);
    }
    check_pad();
    for (size_t i = 0; i < sizeof modes / sizeof modes[0]; i++) {
        check_every_count(&modes[i]);
        check_every_picture(&modes[i]);
    }
    check_crowds();
    check_places();
    check_centring();
    check_entry();
    check_refusals();
    return 0;
}
