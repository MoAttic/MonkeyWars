/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Who plays a match: the turns of both rows over every count of several limits, the steps between them, and the rows, the words, the
 * slots and the places of the screen. */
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
#include "ui/ui_screen.h"

/** More fighters than bots have places. */
static const HeadcountLimits k_few_bots = {.min_humans = 1, .max_humans = 4, .max_bots = 2, .min_total = 1, .max_total = 8, .start_bots = 1};

/** The most people one machine seats, in a full match. */
static const HeadcountLimits k_most_humans = {
    .max_humans = COM_SEAT_LOCAL_MAX, .max_bots = 16, .min_total = 2, .max_total = 16, .start_bots = 1};

/** The screen as it registers. */
static UI_ScreenDef s_def;

int UI_ScreenRegister(const UI_ScreenDef *def) {
    Test_Check(def->owner == HEADCOUNT_SCREEN && !s_def.build, "one screen registers");
    s_def = *def;
    return MOTECH_OK;
}

/** Turns the row in force and checks that it moves by one warrior where the limits leave room, whatever the step. */
static void check_turn(HeadcountChoice from, int delta, int least, int most) {
    const bool bots = from.step == HEADCOUNT_STEP_BOTS;
    const int way = delta < 0 ? -1 : 1, value = bots ? from.count.bots : from.count.humans;
    const bool room = value + way >= least && value + way <= most;
    const MwuiAction action = {.kind = MWUI_ACT_ADJUST, .id = bots ? HEADCOUNT_ID_BOTS : HEADCOUNT_ID_HUMANS, .delta = delta};
    HeadcountChoice next = from;
    Test_Check(Headcount_Turns(&from, delta) == room && Headcount_Act(&next, &action), "a turn finds room inside the limits");
    Test_Check((bots ? next.count.bots : next.count.humans) == value + (room ? way : 0), "and moves by one warrior");
    Test_Check((bots ? next.count.humans == from.count.humans : next.count.bots == from.count.bots) && next.step == from.step,
               "and leaves the other row");
}

/** Every number of humans turns, leads to its bots, and those turn through every number that fits. */
static void check_every_count(const HeadcountLimits *limits) {
    static const int deltas[] = {-1, 1, -40, 40};
    for (int humans = limits->min_humans; humans <= limits->max_humans; humans++) {
        const HeadcountChoice asked = {.limits = *limits, .count = {humans, 0}, .step = HEADCOUNT_STEP_HUMANS};
        int least = COM_SEAT_MAX, most = 0;
        for (int bots = 0; bots <= COM_SEAT_MAX; bots++) {
            if (Headcount_Fits(limits, (Headcount){humans, bots})) {
                least = bots < least ? bots : least;
                most = bots > most ? bots : most;
            }
        }
        HeadcountChoice led = asked;
        const bool leads = Headcount_AcceptHumans(&led);
        Test_Check(leads == (most > 0) && led.count.humans == humans && Headcount_Fits(limits, led.count), "an accept keeps the humans");
        Test_Check(led.step == (leads ? HEADCOUNT_STEP_BOTS : HEADCOUNT_STEP_HUMANS), "and asks for bots while there is a place for one");
        Test_Check(!leads || led.count.bots == (least > limits->start_bots ? least : limits->start_bots),
                   "which start at the start value or at as many as the match needs");
        for (size_t i = 0; i < sizeof deltas / sizeof deltas[0]; i++) {
            check_turn(asked, deltas[i], limits->min_humans, limits->max_humans);
            for (int bots = least; leads && bots <= most; bots++) {
                check_turn((HeadcountChoice){.limits = *limits, .count = {humans, bots}, .step = HEADCOUNT_STEP_BOTS}, deltas[i], least, most);
            }
        }
        Headcount_FoldBots(&led);
        Test_Check(led.step == HEADCOUNT_STEP_HUMANS && led.count.humans == humans && led.count.bots == 0, "a fold keeps the humans alone");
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
    HeadcountChoice choice = {.limits = match, .count = {3, 1}, .step = HEADCOUNT_STEP_BOTS};
    Headcount_Start(&choice);
    Test_Check(choice.count.humans == 1 && choice.count.bots == 0 && choice.step == HEADCOUNT_STEP_HUMANS, "a start has one human");
    static const MwuiAction others[] = {{.kind = MWUI_ACT_ACTIVATE, .id = HEADCOUNT_ID_HUMANS},
                                        {.kind = MWUI_ACT_FOCUS, .id = HEADCOUNT_ID_HUMANS},
                                        {.kind = MWUI_ACT_ADJUST, .id = HEADCOUNT_ID_BOTS, .delta = 1},
                                        {.kind = MWUI_ACT_ADJUST, .id = HEADCOUNT_ID_CONTINUE, .delta = 1}};
    for (size_t i = 0; i < sizeof others / sizeof others[0]; i++) {
        Test_Check(!Headcount_Act(&choice, &others[i]) && choice.count.humans == 1 && choice.count.bots == 0,
                   "a press, a hover and a row that is not in force turn nothing");
    }
    Test_Check(!Headcount_Turns(&choice, 0), "no way is no turn");
}

/** The rules of a match and of a Trial by name: what each number of humans leads to and how few bots it lets stand. */
static void check_rules(void) {
    static const struct {
        int humans;
        int starts, least; /* the bots it starts with and the fewest left takes them down to */
        bool trial, asks;  /* a Trial and not a match, and whether it asks for bots */
    } rules[] = {{0, 2, 2, false, true}, {1, 1, 1, false, true}, {2, 1, 0, false, true}, {3, 1, 0, false, true},
                 {4, 0, 0, false, false}, {1, 0, 0, true, true}, {2, 0, 0, true, false}};
    const MwuiAction left = {.kind = MWUI_ACT_ADJUST, .id = HEADCOUNT_ID_HUMANS, .delta = -1};
    const MwuiAction right = {.kind = MWUI_ACT_ADJUST, .id = HEADCOUNT_ID_HUMANS, .delta = 1};
    const MwuiAction fewer = {.kind = MWUI_ACT_ADJUST, .id = HEADCOUNT_ID_BOTS, .delta = -1};
    for (size_t i = 0; i < sizeof rules / sizeof rules[0]; i++) {
        HeadcountChoice choice = {.limits = rules[i].trial ? Headcount_TrialLimits(2) : Headcount_MatchLimits(4)};
        Headcount_Start(&choice);
        Test_Check(choice.count.humans == 1, "every mode starts on one human");
        while (choice.count.humans != rules[i].humans) {
            Test_Check(Headcount_Act(&choice, choice.count.humans < rules[i].humans ? &right : &left), "the humans turn to the rule");
        }
        Test_Check(Headcount_AcceptHumans(&choice) == rules[i].asks && choice.count.bots == rules[i].starts, "the bots start as ruled");
        for (int press = 0; press < 20; press++) {
            Test_Check(Headcount_Act(&choice, &fewer) == rules[i].asks, "left turns the bots while they are asked for");
        }
        Test_Check(choice.count.bots == rules[i].least && choice.count.humans == rules[i].humans, "and stops at the fewest allowed");
    }
    HeadcountChoice match = {.limits = Headcount_MatchLimits(4)}, trial = {.limits = Headcount_TrialLimits(2)};
    Headcount_Start(&match);
    Headcount_Start(&trial);
    Test_Check(Headcount_Turns(&match, -1) && !Headcount_Turns(&trial, -1), "a match goes down to no human and a Trial never does");
}

/* ---- the screen -------------------------------------------------------------------------------------------------- */

static MwuiBox s_boxes[MWUI_HIT_MAX_BOXES];
static int s_box_count;

/** Builds the screen and solves it in a window of 1080 lines. */
static void show_in(int *focus, float width) {
    const MwuiRect window = {0.0f, 0.0f, width, 1080.0f};
    const MwuiNode *root = s_def.build(s_def.state, focus);
    Test_Check(root && root->kind == MWUI_PAGE && root->square && root->chrome != 0, "the screen stands on steel that slides");
    s_box_count = mwui_layout(root, mwui_theme_shared(), window, 4.5f, s_boxes, sizeof s_boxes / sizeof s_boxes[0]);
    Test_Check(s_box_count > 0, "and solves");
}

/** Shows a count as an open does and gives the row the cursor starts on. */
static int open_on(const HeadcountLimits *limits, Headcount count, HeadcountStep step) {
    int focus = 0;
    *Headcount_Choice() = (HeadcountChoice){.limits = *limits, .count = count, .step = step};
    show_in(&focus, 1920.0f);
    return focus;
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

/** Tells whether an arrow lights up with the row in force, which it does while it has something to do. */
static bool lit(const char *key, int row) {
    const MwuiBox *arrow = picture(key, 0);
    Test_Check(arrow && pictures(key) == 1, "the row in force has one arrow at each side, and the other row none");
    return arrow->node->id == row;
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

/** The row that turns, CONTINUE and GO BACK have the highlight and nothing else has. The box of the row, which takes the pointer and
 * the highlight, holds all its slots, both arrows and its count, ends at the foot of that count, and stands clear of the other rows.
 * The count stands a small gap under the slots of its row and lights up with it. */
static void check_rows(int row, const char *symbol, const MwuiBox *count) {
    int lights = 0;
    for (int i = 0; i < s_box_count; i++) {
        const MwuiNode *node = s_boxes[i].node;
        const bool turns = node->kind == MWUI_BUTTON || node->kind == MWUI_CHOICE;
        Test_Check(node->bar == (turns ? MWUI_BAR_CURSOR : MWUI_BAR_NONE), "a row has a highlight, and words and pictures have none");
        lights += node->bar != MWUI_BAR_NONE;
    }
    Test_Check(lights == 3 && row_of(HEADCOUNT_ID_CONTINUE) && row_of(HEADCOUNT_ID_BACK), "three rows take the cursor");
    const MwuiRect whole = row_of(row)->rect;
    for (int i = 0; i < s_box_count; i++) {
        const MwuiNode *node = s_boxes[i].node;
        const bool part = node->kind == MWUI_IMAGE && (strcmp(node->text_key, symbol) == 0 || strcmp(node->text_key, UI_ART_ARROW_LEFT) == 0 ||
                                                       strcmp(node->text_key, UI_ART_ARROW_RIGHT) == 0);
        Test_Check(!part || holds(whole, s_boxes[i].rect), "the row holds every warrior of it and both arrows");
    }
    Test_Check(holds(whole, count->rect), "and its count");
    Test_Check(fabsf(whole.y1 - count->rect.y1) <= 1.0f, "the box ends at the foot of its count, so one highlight takes both");
    Test_Check(count->node->id == row && gapped_under(whole, count->rect), "the count lights up with the row and stands a small gap under it");
    Test_Check(whole.y1 <= row_of(HEADCOUNT_ID_CONTINUE)->rect.y0 &&
                   row_of(HEADCOUNT_ID_CONTINUE)->rect.y1 <= row_of(HEADCOUNT_ID_BACK)->rect.y0 + 1.0f,
               "no row lies over another");
}

/** Sends one event of the pointer to the page and gives what it answers. */
static MwuiAction point(MwuiNav *nav, MoTechPointerEventKind kind, float x, float y) {
    static uint64_t serial;
    const MoTechPointerEvent event = {.serial = ++serial, .kind = kind, .point = {x, y}};
    MwuiAction action;
    Test_Check(mwui_nav_pointer(nav, s_boxes, s_box_count, mwui_theme_shared(), 4.5f, &event, &action) == MOTECH_OK, "the event is read");
    return action;
}

/** What a left click on a place of the row does beside turning it by minus one or one. */
enum { NOTHING = 0, ACCEPTS = 2 };

/** A click on the row in force, on either step. A left click on an arrow turns the way it points, on the slots and on every edge of the
 * count it accepts the row, and on the bare steel beside the slots it does nothing. A right click takes a warrior away wherever it lands
 * but on the right arrow, where it does nothing. A hover anywhere on the row lights it. Past the reach of the row, and in the middle of
 * the count of the humans while the bots turn, the pointer finds no row. */
static void check_clicks(HeadcountStep step) {
    const HeadcountLimits limits = Headcount_MatchLimits(8);
    const bool bots = step == HEADCOUNT_STEP_BOTS;
    const Headcount start = bots ? (Headcount){2, 3} : (Headcount){2, 0};
    const int row = open_on(&limits, start, step);
    const MwuiRect whole = row_of(row)->rect, left = picture(UI_ART_ARROW_LEFT, 0)->rect, right = picture(UI_ART_ARROW_RIGHT, 0)->rect;
    const MwuiRect slot = picture(bots ? UI_ART_SKULL : UI_ART_FIGURE, 0)->rect, words = count_of(bots ? 3 : 2, bots ? "BOT" : "HUMAN")->rect;
    const struct {
        float x, y;
        int left_click;
    } places[] = {{0.5f * (left.x0 + left.x1), 0.5f * (left.y0 + left.y1), -1},
                  {0.5f * (right.x0 + right.x1), 0.5f * (right.y0 + right.y1), 1},
                  {0.5f * (slot.x0 + slot.x1), 0.5f * (slot.y0 + slot.y1), ACCEPTS},
                  {960.0f, 0.5f * (words.y0 + words.y1), ACCEPTS},
                  {960.0f, words.y0 + 2.0f, ACCEPTS},
                  {960.0f, words.y1 - 2.0f, ACCEPTS},
                  {words.x0 + 4.0f, 0.5f * (words.y0 + words.y1), ACCEPTS},
                  {whole.x0 + 4.0f, whole.y0 + 4.0f, NOTHING},
                  {whole.x1 - 4.0f, whole.y0 + 4.0f, NOTHING},
                  {0.5f * (left.x0 + left.x1), whole.y1 - 4.0f, ACCEPTS}};
    for (size_t i = 0; i < sizeof places / sizeof places[0]; i++) {
        MwuiNav nav;
        mwui_nav_init(&nav, s_boxes, s_box_count);
        nav.focus = HEADCOUNT_ID_BACK;
        MwuiAction action = point(&nav, MOTECH_POINTER_MOVE, places[i].x, places[i].y);
        Test_Check(action.kind == MWUI_ACT_FOCUS && action.id == row && nav.focus == row, "a hover anywhere on the row lights it");
        static const MoTechPointerEventKind clicks[] = {MOTECH_POINTER_PRESS, MOTECH_POINTER_BACK};
        for (size_t click = 0; click < sizeof clicks / sizeof clicks[0]; click++) {
            HeadcountChoice choice = {.limits = limits, .count = start, .step = step};
            const bool on_right = places[i].left_click == 1;
            const int right_click = on_right ? NOTHING : -1;
            const int want = clicks[click] == MOTECH_POINTER_PRESS ? places[i].left_click : right_click;
            action = point(&nav, clicks[click], places[i].x, places[i].y);
            if (want == NOTHING || want == ACCEPTS) {
                Test_Check(action.kind == (want == ACCEPTS ? MWUI_ACT_ACTIVATE : MWUI_ACT_NONE) && action.id == (on_right ? 0 : row),
                           "a click on the slots or the count accepts the row, and one beside them turns nothing");
                continue;
            }
            Test_Check(Headcount_Act(&choice, &action), "a click on an arrow and a right click turn it");
            const int turned = bots ? choice.count.bots - start.bots : choice.count.humans - start.humans;
            Test_Check(turned == want, "right takes one away and an arrow goes its own way");
        }
    }
    const MwuiRect humans = count_of(2, "HUMAN")->rect;
    const float past = MWUI_POINTER_REACH * 4.5f + 1.0f;
    const float misses[][2] = {{960.0f, words.y1 + past}, {960.0f, bots ? 0.5f * (humans.y0 + humans.y1) : whole.y0 - past}};
    for (size_t i = 0; i < sizeof misses / sizeof misses[0]; i++) {
        MwuiNav nav;
        mwui_nav_init(&nav, s_boxes, s_box_count);
        nav.focus = HEADCOUNT_ID_BACK;
        const MwuiAction hover = point(&nav, MOTECH_POINTER_MOVE, misses[i][0], misses[i][1]);
        const MwuiAction press = point(&nav, MOTECH_POINTER_PRESS, misses[i][0], misses[i][1]);
        Test_Check(hover.kind == MWUI_ACT_NONE && press.kind == MWUI_ACT_NONE && nav.focus == HEADCOUNT_ID_BACK,
                   "the pointer past the box of the row finds nothing");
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
        (void)open_on(&k_most_humans, (Headcount){count, 0}, HEADCOUNT_STEP_HUMANS);
        check_width(0, count);
        (void)open_on(&k_most_humans, (Headcount){1, count}, HEADCOUNT_STEP_BOTS);
        check_width(1, count);
    }
}

/** Every count of a full match on both steps: its symbols, its words and its arrows. */
static void check_every_picture(const HeadcountLimits *limits) {
    for (int humans = limits->min_humans; humans <= limits->max_humans; humans++) {
        Test_Check(open_on(limits, (Headcount){humans, 0}, HEADCOUNT_STEP_HUMANS) == HEADCOUNT_ID_HUMANS, "an open starts on the humans");
        Test_Check(check_slots(humans, 0) == humans && pictures(UI_ART_FIGURE) == humans && pictures(UI_ART_SKULL) == 0,
                   "only the humans are drawn, and no free place");
        Test_Check(count_of(humans, "HUMAN") && !count_of(0, "BOT") && !row_of(HEADCOUNT_ID_BOTS), "and nothing speaks of bots yet");
        Test_Check(lit(UI_ART_ARROW_LEFT, HEADCOUNT_ID_HUMANS) == (humans > limits->min_humans) &&
                       lit(UI_ART_ARROW_RIGHT, HEADCOUNT_ID_HUMANS) == (humans < limits->max_humans),
                   "an arrow is dark when it has nothing more to do");
        check_rows(HEADCOUNT_ID_HUMANS, UI_ART_FIGURE, count_of(humans, "HUMAN"));
        const float top = picture(UI_ART_SCANLINE, 0)->rect.y0;
        for (int bots = 0; bots <= limits->max_bots; bots++) {
            const Headcount count = {humans, bots};
            if (!Headcount_Fits(limits, count)) {
                continue;
            }
            Test_Check(open_on(limits, count, HEADCOUNT_STEP_BOTS) == HEADCOUNT_ID_BOTS && !row_of(HEADCOUNT_ID_HUMANS),
                       "the bots take the cursor from the humans");
            Test_Check(check_slots(humans, bots) == humans + bots && pictures(UI_ART_FIGURE) == humans && pictures(UI_ART_SKULL) == bots,
                       "each warrior has the symbol of its kind");
            const MwuiBox *upper = count_of(humans, "HUMAN"), *under = count_of(bots, "BOT");
            Test_Check(upper && under && centred(upper->rect) && centred(under->rect) && under->rect.y0 > upper->rect.y0 &&
                           upper->node->align == MWUI_ALIGN_CENTRE && under->node->align == MWUI_ALIGN_CENTRE,
                       "the bots are counted in the middle under the humans");
            Test_Check(upper->node->id == 0 && upper->rect.y1 <= row_of(HEADCOUNT_ID_BOTS)->rect.y0 &&
                           gapped_under((MwuiRect){0.0f, 0.0f, 1920.0f, upper->rect.y1}, upper->rect),
                       "the humans keep their count under them, outside the box and the light of the bots");
            check_rows(HEADCOUNT_ID_BOTS, UI_ART_SKULL, under);
            Test_Check(lit(UI_ART_ARROW_LEFT, HEADCOUNT_ID_BOTS) == Headcount_Turns(Headcount_Choice(), -1) &&
                           lit(UI_ART_ARROW_RIGHT, HEADCOUNT_ID_BOTS) == Headcount_Turns(Headcount_Choice(), 1),
                       "and the arrows stand around the bots");
            Test_Check(picture(UI_ART_SCANLINE, 0)->rect.y0 == top, "while the page behind stands still");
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
            Test_Check(open_on(&limits, (Headcount){humans, bots}, HEADCOUNT_STEP_BOTS) == HEADCOUNT_ID_BOTS, "a full match opens");
            Test_Check(check_slots(humans, bots) == totals[i] && pictures(UI_ART_SKULL) == bots && pictures(UI_ART_FIGURE) == humans,
                       "every warrior of a full match has a slot");
            Test_Check(count_of(bots, "BOT") && !lit(UI_ART_ARROW_RIGHT, HEADCOUNT_ID_BOTS), "and there is no place for one more");
            check_rows(HEADCOUNT_ID_BOTS, UI_ART_SKULL, count_of(bots, "BOT"));
        }
    }
}

/** What stands does not move when the bots appear, the humans turn dimmer, and CONTINUE stands over GO BACK apart from the counts. */
static void check_steps(void) {
    const HeadcountLimits limits = Headcount_MatchLimits(4);
    (void)open_on(&limits, (Headcount){2, 0}, HEADCOUNT_STEP_HUMANS);
    const MwuiRect human = picture(UI_ART_FIGURE, 0)->rect, words = line_of("2 HUMANS")->rect, on = line_of("CONTINUE")->rect,
                   back = line_of("GO BACK")->rect, head = line_of("WARRIORS")->rect;
    const uint32_t bright = picture(UI_ART_FIGURE, 0)->node->rgb;
    Test_Check(centred(on) && centred(back) && centred(head) && head.y1 <= human.y0 + 8.0f, "every line stands in the middle");
    (void)open_on(&limits, (Headcount){2, 1}, HEADCOUNT_STEP_BOTS);
    const MwuiRect bots = line_of("1 BOT")->rect;
    Test_Check(same(human, picture(UI_ART_FIGURE, 0)->rect) && same(words, line_of("2 HUMANS")->rect) &&
                   same(on, line_of("CONTINUE")->rect) && same(back, line_of("GO BACK")->rect),
               "nothing that stands moves when the bots appear");
    Test_Check(picture(UI_ART_FIGURE, 0)->node->rgb < bright, "the humans turn dimmer");
    Test_Check(back.y0 > on.y0 && on.y0 - bots.y0 > 1.4f * (back.y0 - on.y0) && back.y1 < 995.0f,
               "CONTINUE stands over GO BACK, the two together and apart from the counts");

    const struct {
        MwuiRect rect;
        float middle;
    } heights[] = {{head, 262.0f}, {human, 379.5f}, {picture(UI_ART_SKULL, 0)->rect, 593.5f}, {picture(UI_ART_ARROW_LEFT, 0)->rect, 593.5f},
                   {words, 485.2f}, {bots, 699.3f}, {on, 876.0f}, {back, 930.0f}};
    for (size_t i = 0; i < sizeof heights / sizeof heights[0]; i++) {
        const float middle = 0.5f * (heights[i].rect.y0 + heights[i].rect.y1);
        Test_Check(fabsf(middle - heights[i].middle) < 4.0f, "every part stands at the height that was approved");
    }

    int focus = mwui_focus_step(s_boxes, s_box_count, HEADCOUNT_ID_BOTS, MWUI_DIR_DOWN);
    Test_Check(focus == HEADCOUNT_ID_CONTINUE && mwui_focus_step(s_boxes, s_box_count, focus, MWUI_DIR_DOWN) == HEADCOUNT_ID_BACK &&
                   mwui_focus_step(s_boxes, s_box_count, focus, MWUI_DIR_UP) == HEADCOUNT_ID_BOTS &&
                   mwui_focus_step(s_boxes, s_box_count, HEADCOUNT_ID_BACK, MWUI_DIR_UP) == HEADCOUNT_ID_CONTINUE,
               "down leads over CONTINUE to GO BACK and up leads back");
    show_in(&focus, 1920.0f);
    Test_Check(focus == HEADCOUNT_ID_CONTINUE && row_of(HEADCOUNT_ID_BOTS)->node->say == MWUI_SAY_PRESS,
               "a rebuild keeps the cursor, and an accept on the bots sounds no turn");
    Headcount_FoldBots(Headcount_Choice());
    show_in(&focus, 1920.0f);
    Test_Check(focus == HEADCOUNT_ID_HUMANS, "another step moves the cursor to its row");
}

/** Shows a count of the screen Quickmatch enters its match from and gives the row the cursor starts on. */
static int open_entry(const HeadcountLimits *limits, Headcount count, HeadcountStep step) {
    int focus = 0;
    *Headcount_Choice() = (HeadcountChoice){.limits = *limits, .count = count, .step = step, .enters = true};
    show_in(&focus, 1920.0f);
    return focus;
}

/** Counts the rows that take the cursor. */
static int rows_lit(void) {
    int lights = 0;
    for (int i = 0; i < s_box_count; i++) {
        lights += s_boxes[i].node->bar != MWUI_BAR_NONE;
    }
    return lights;
}

/** Quickmatch has GO BACK alone under the row that turns, and ENTER MATCH over it once both rows are locked. */
static void check_entry(void) {
    const HeadcountLimits limits = Headcount_MatchLimits(4);
    (void)open_on(&limits, (Headcount){2, 1}, HEADCOUNT_STEP_BOTS);
    const MwuiRect on = line_of("CONTINUE")->rect, back = line_of("GO BACK")->rect, human = picture(UI_ART_FIGURE, 0)->rect,
                   bot = picture(UI_ART_SKULL, 0)->rect;
    const uint32_t dim = picture(UI_ART_FIGURE, 0)->node->rgb, lit_bot = picture(UI_ART_SKULL, 0)->node->rgb;

    static const struct {
        Headcount count;
        HeadcountStep step;
        int row;
    } turning[] = {{{2, 0}, HEADCOUNT_STEP_HUMANS, HEADCOUNT_ID_HUMANS}, {{2, 1}, HEADCOUNT_STEP_BOTS, HEADCOUNT_ID_BOTS}};
    for (size_t i = 0; i < sizeof turning / sizeof turning[0]; i++) {
        const int row = turning[i].row;
        Test_Check(open_entry(&limits, turning[i].count, turning[i].step) == row && Headcount_Row(Headcount_Choice()) == row,
                   "the cursor starts on the row that turns");
        Test_Check(!line_of("CONTINUE") && !line_of("ENTER MATCH") && !row_of(HEADCOUNT_ID_CONTINUE) && !row_of(HEADCOUNT_ID_ENTER) &&
                       rows_lit() == 2,
                   "only GO BACK stands under it");
        Test_Check(same(line_of("GO BACK")->rect, back), "where it stands under CONTINUE");
        Test_Check(mwui_focus_step(s_boxes, s_box_count, row, MWUI_DIR_DOWN) == HEADCOUNT_ID_BACK &&
                       mwui_focus_step(s_boxes, s_box_count, HEADCOUNT_ID_BACK, MWUI_DIR_UP) == row,
                   "down leads to it and up leads back");
    }
    Test_Check(picture(UI_ART_SKULL, 0)->node->rgb == lit_bot, "the bots are lit while they turn");

    Test_Check(open_entry(&limits, (Headcount){2, 1}, HEADCOUNT_STEP_READY) == HEADCOUNT_ID_ENTER, "the cursor starts on ENTER MATCH");
    Test_Check(same(line_of("ENTER MATCH")->rect, on) && same(line_of("GO BACK")->rect, back) && rows_lit() == 2,
               "which stands over GO BACK in the place of CONTINUE");
    Test_Check(!row_of(HEADCOUNT_ID_HUMANS) && !row_of(HEADCOUNT_ID_BOTS) && !picture(UI_ART_ARROW_LEFT, 0) && !picture(UI_ART_ARROW_RIGHT, 0),
               "no row turns any more");
    Test_Check(same(picture(UI_ART_FIGURE, 0)->rect, human) && same(picture(UI_ART_SKULL, 0)->rect, bot) &&
                   picture(UI_ART_FIGURE, 0)->node->rgb == dim && picture(UI_ART_SKULL, 0)->node->rgb < lit_bot,
               "both rows stand where they stood, dim");
    Test_Check(count_of(2, "HUMAN")->node->id == 0 && count_of(1, "BOT")->node->id == 0, "and so do their counts");
    Test_Check(mwui_focus_step(s_boxes, s_box_count, HEADCOUNT_ID_ENTER, MWUI_DIR_DOWN) == HEADCOUNT_ID_BACK &&
                   mwui_focus_step(s_boxes, s_box_count, HEADCOUNT_ID_BACK, MWUI_DIR_UP) == HEADCOUNT_ID_ENTER,
               "down leads to GO BACK and up leads back");

    /* A ready count turns nothing, and it opens again on the row that was chosen last. */
    HeadcountChoice *choice = Headcount_Choice();
    static const int ids[] = {HEADCOUNT_ID_HUMANS, HEADCOUNT_ID_BOTS, HEADCOUNT_ID_ENTER};
    for (size_t i = 0; i < sizeof ids / sizeof ids[0]; i++) {
        const MwuiAction turn = {.kind = MWUI_ACT_ADJUST, .id = ids[i], .delta = 1};
        Test_Check(!Headcount_Act(choice, &turn) && choice->count.humans == 2 && choice->count.bots == 1, "a locked row does not turn");
    }
    Test_Check(!Headcount_Turns(choice, 1) && !Headcount_Turns(choice, -1), "and has no room");
    Headcount_Reopen(choice);
    Test_Check(choice->step == HEADCOUNT_STEP_BOTS && choice->count.bots == 1, "the bots open again as they were");
    (void)open_entry(&limits, (Headcount){4, 0}, HEADCOUNT_STEP_READY);
    Test_Check(count_of(4, "HUMAN") && !count_of(0, "BOT") && !Headcount_ShowsBots(choice), "humans that fill the match have no row of bots");
    Headcount_Reopen(choice);
    Test_Check(choice->step == HEADCOUNT_STEP_HUMANS && choice->count.humans == 4, "and open again themselves");
    (void)open_entry(&limits, (Headcount){2, 0}, HEADCOUNT_STEP_READY);
    Test_Check(count_of(0, "BOT") && Headcount_ShowsBots(choice), "no bot where one had a place is a choice, and it is shown");
}

/** A count the screen cannot show is refused. */
static void check_refusals(void) {
    const HeadcountLimits match = Headcount_MatchLimits(4);
    const HeadcountChoice bad[] = {{match, {5, 0}, HEADCOUNT_STEP_HUMANS, false},
                                   {match, {-1, 0}, HEADCOUNT_STEP_HUMANS, false},
                                   {match, {1, 0}, HEADCOUNT_STEP_BOTS, false},
                                   {match, {3, 9}, HEADCOUNT_STEP_BOTS, false},
                                   {match, {1, 0}, HEADCOUNT_STEP_READY, true},
                                   {match, {1, 3}, HEADCOUNT_STEP_READY, false}, /* a screen that leads on is never ready */
                                   {{.max_humans = 9, .max_bots = 90, .max_total = 90}, {9, 0}, HEADCOUNT_STEP_HUMANS, false},
                                   {{.max_humans = 4, .max_bots = 90, .max_total = 90}, {1, COM_SEAT_MAX}, HEADCOUNT_STEP_BOTS, false}};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        int focus = 0;
        *Headcount_Choice() = bad[i];
        Test_Check(s_def.build(s_def.state, &focus) == nullptr, "a count outside its limits or the slots is refused");
    }
    Test_Check(s_def.text(s_def.state, "headcount") == nullptr, "no word of the screen has a key");
}

int main(void) {
    const HeadcountLimits modes[] = {Headcount_MatchLimits(4), Headcount_MatchLimits(2), Headcount_MatchLimits(16),
                                     Headcount_TrialLimits(1), Headcount_TrialLimits(2), k_few_bots, k_most_humans};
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
    check_clicks(HEADCOUNT_STEP_HUMANS);
    check_clicks(HEADCOUNT_STEP_BOTS);
    for (size_t i = 0; i < sizeof modes / sizeof modes[0]; i++) {
        check_every_count(&modes[i]);
        check_every_picture(&modes[i]);
    }
    check_crowds();
    check_steps();
    check_entry();
    check_refusals();
    return 0;
}
