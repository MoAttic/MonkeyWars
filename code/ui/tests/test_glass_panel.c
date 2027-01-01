/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_glass_panel.c
 * @brief The floating glass panel of character select: how it opens, steps and folds, where it stands and what is on it.
 */
#include <math.h>
#include <string.h>

#include "../../../tests/test_check.h"
#include "../glass_shade.h"
#include "../menu_transition.h"
#include "../screens/glass_panel.h"
#include "../ui_text.h"

/** A tick of the menus, the ticks of each motion, and the ids of the choice and of the button over the fighter. */
static constexpr double TICK = 1.0 / 60.0;
enum { TICKS = 10, ROW = 141, TAKE = 151 };
/** A bay as wide as those of character select, which widens with the window. */
static const BayView k_bay = {.cells = {232.0f, 128.0f, 70.0f, 79.0f}, .grow = {.x = -1.0f, .w = 1.0f}, .hold = MWUI_HOLD_RIGHT};
static const GlassPanelRow k_skin = {.heading = "head.skin", .value = "=2 OF 3"}, k_level = {.heading = "head.level", .value = "=HARD"};

/** Moves a panel by some ticks and counts those that moved it. */
static int run(GlassPanel *panel, int ticks) {
    int moved = 0;
    for (int i = 0; i < ticks; i++) {
        moved += GlassPanel_Step(panel, TICK);
    }
    return moved;
}

/** It opens, stands, steps to the next row and folds in ten ticks each, and takes no press on the way. */
static void check_motion(void) {
    GlassPanel panel = {0};
    GlassPanel_Fold(&panel);
    Test_Check(panel.phase == GLASS_PANEL_SHUT && run(&panel, 1) == 0 && !GlassPanel_IsOpen(&panel), "a shut panel stays shut");
    GlassPanel_Show(&panel, 1, true);
    Test_Check(GlassPanel_IsOpen(&panel) && GlassPanel_Moves(&panel) && panel.large, "it opens where it was asked for");
    GlassPanel_Show(&panel, 1, true);
    Test_Check(run(&panel, TICKS - 1) == TICKS - 1 && GlassPanel_Moves(&panel), "for nine ticks it is on its way");
    Test_Check(run(&panel, TICKS) == 1 && panel.phase == GLASS_PANEL_STANDS && !GlassPanel_Moves(&panel), "and stands on the tenth");
    GlassPanel_Show(&panel, 2, true);
    Test_Check(panel.phase == GLASS_PANEL_STEPS && panel.row == 2 && panel.before == 1 && run(&panel, 2 * TICKS) == TICKS &&
                   panel.phase == GLASS_PANEL_STANDS,
               "the next row takes ten more");
    GlassPanel_Fold(&panel);
    Test_Check(!GlassPanel_IsOpen(&panel) && GlassPanel_Moves(&panel) && panel.row == 2, "it folds with its last row on it");
    Test_Check(run(&panel, 2 * TICKS) == TICKS && panel.phase == GLASS_PANEL_SHUT, "and is shut after ten");
}

/** A panel in a bay stays there, and one in the middle gives the middle up. */
static void check_places(void) {
    GlassPanel panel = {0};
    GlassPanel_Show(&panel, 1, false);
    (void)run(&panel, TICKS);
    GlassPanel_Show(&panel, 1, true);
    Test_Check(!panel.large && panel.phase == GLASS_PANEL_STANDS, "nobody else choosing any more moves no panel out of its bay");
    const MwuiCells small = GlassPanel_Cells(&panel, &k_bay);
    Test_Check(small.x > k_bay.cells.x && small.x + small.w < k_bay.cells.x + k_bay.cells.w && small.y > k_bay.cells.y &&
                   fabsf(small.y + small.h + 1.0f - k_bay.cells.y - k_bay.cells.h) < 1e-3f,
               "it stands inside the bay, one cell over its foot");
    GlassPanel_Fold(&panel);
    (void)run(&panel, TICKS);
    GlassPanel_Show(&panel, 1, true);
    (void)run(&panel, TICKS);
    const MwuiCells large = GlassPanel_Cells(&panel, &k_bay);
    Test_Check(fabsf(large.x + 0.5f * large.w - 142.0f) < 1e-3f && fabsf(large.y + 0.5f * large.h - 110.0f) < 1e-3f, "the large one stands in the middle");
    GlassPanel_Show(&panel, 1, false);
    Test_Check(!panel.large && panel.phase == GLASS_PANEL_OPENS, "once somebody else chooses it opens again in the bay");
}

/** What a built panel holds. */
typedef struct Found {
    const MwuiNode *choice, *take, *glass, *line, *bar, *bar_lit, *back, *on, *heading, *value;
    int arrows, lit, labels, boxes;
} Found;

/** Sorts a node of a panel. */
static void sort_node(const MwuiNode *node, Found *found) {
    const char *key = node->kind == MWUI_IMAGE ? node->text_key : "";
    found->boxes++;
    found->choice = node->kind == MWUI_CHOICE ? node : found->choice;
    found->take = node->kind == MWUI_BUTTON ? node : found->take;
    found->glass = node->kind == MWUI_FILL && node->glass > 0.0f ? node : found->glass;
    found->line = strcmp(key, GLASS_SHADE_LINE) == 0 || strcmp(key, GLASS_SHADE_LINE_SMALL) == 0 ? node : found->line;
    found->bar = strcmp(key, GLASS_SHADE_BAR) == 0 ? node : found->bar;
    found->bar_lit = strcmp(key, GLASS_SHADE_BAR_LIT) == 0 ? node : found->bar_lit;
    found->back = node->kind == MWUI_SPACER && node->turns_back == ROW ? node : found->back;
    found->on = node->kind == MWUI_SPACER && node->turns_on == ROW ? node : found->on;
    found->arrows += strcmp(key, GLASS_SHADE_ARROW_LEFT) == 0 || strcmp(key, GLASS_SHADE_ARROW_RIGHT) == 0;
    found->lit += strcmp(key, GLASS_SHADE_ARROW_LIT_LEFT) == 0 || strcmp(key, GLASS_SHADE_ARROW_LIT_RIGHT) == 0;
    if (node->kind == MWUI_LABEL) {
        found->heading = found->labels == 0 ? node : found->heading;
        found->value = found->labels == 1 ? node : found->value;
        found->labels++;
    }
}

/** Sorts what a page holds. */
static Found find_all(const MwuiNode *page) {
    Found found = {0};
    for (int i = 0; i < page->child_count; i++) {
        const MwuiNode *part = &page->children[i];
        sort_node(part, &found);
        for (int k = 0; k < part->child_count; k++) {
            sort_node(&part->children[k], &found);
        }
    }
    return found;
}

/** Checks a panel that stands: one name over one value, two arrows, a line with cut corners and no box of a colour. */
static void check_standing(bool large, bool hand) {
    static GlassPanelPage nodes;
    GlassPanel panel = {0};
    GlassPanel_Show(&panel, 1, large);
    (void)run(&panel, TICKS);
    const GlassPanelPlace place = {.bay = &k_bay, .window = &k_bay, .row = ROW, .take = TAKE, .hand = hand};
    const MwuiNode page = GlassPanel_Build(&panel, &place, &k_skin, &k_skin, &nodes);
    const Found found = find_all(&page);
    const MwuiCells at = GlassPanel_Cells(&panel, &k_bay);
    Test_Check(page.kind == MWUI_PAGE && page.holds == hand && page.hold == (large ? MWUI_HOLD_CENTRE : MWUI_HOLD_RIGHT),
               "it holds the pointer of its player alone and keeps to its place");
    Test_Check(found.labels == 2 && strcmp(found.heading->text_key, k_skin.heading) == 0 && strcmp(found.value->text_key, k_skin.value) == 0 &&
                   found.heading->cells.y + 0.5f * found.heading->cells.h < found.value->cells.y + 0.5f * found.value->cells.h,
               "the name of the choice stands over its value");
    Test_Check(found.glass->cells.w == at.w && found.glass->glass == (large ? 6.0f : 4.0f) && found.line->cells.w == at.w && found.line->cells.h == at.h,
               "the line runs round glass with the same cut corners");
    Test_Check(found.choice->id == ROW && found.choice->picks && found.choice->quiet && found.glass->graphic_of == ROW,
               "a press on the glass takes the value, and no outline comes");
    Test_Check((found.take != nullptr) == large && (!large || (found.take->id == TAKE && found.take->turns_back == ROW)),
               "the fighter takes a press of its own while the panel stands apart from it");
    Test_Check(found.arrows == 2 && found.lit == (hand ? 2 : 0) && (found.bar_lit != nullptr) == hand, "the lights are those of the player with the pointer");
    const MwuiCells bar = found.bar->cells, back = found.back->cells, on = found.on->cells;
    Test_Check(bar.x > at.x && bar.x + bar.w < at.x + at.w && bar.y + bar.h < at.y + at.h, "the bar lies inside the line");
    Test_Check(back.x == bar.x && fabsf(on.x + on.w - bar.x - bar.w) < 1e-3f && back.x + back.w <= found.value->cells.x + 1e-3f &&
                   found.value->cells.x + found.value->cells.w <= on.x + 1e-3f,
               "each end of it takes a press on its arrow and the value stands between them");
}

/** On its way a panel is one node of glass that scales and a row that scales with its words, or two rows of which one fades. */
static void check_way(void) {
    static GlassPanelPage nodes;
    GlassPanel panel = {0};
    const GlassPanelPlace place = {.bay = &k_bay, .window = &k_bay, .row = ROW, .take = TAKE, .hand = true};
    Test_Check(GlassPanel_Build(&panel, &place, &k_skin, &k_skin, &nodes).child_count == 0, "a shut panel is nothing");
    GlassPanel_Show(&panel, 1, true);
    (void)GlassPanel_Build(&panel, &place, &k_skin, &k_skin, &nodes);
    Test_Check(nodes.glass_lift.x == 0.0f, "it opens from nothing");
    (void)run(&panel, 4);
    (void)GlassPanel_Build(&panel, &place, &k_skin, &k_skin, &nodes);
    Test_Check(nodes.glass_lift.x == 1.0f && nodes.glass_lift.y > 0.3f && nodes.glass_lift.y < 0.5f && nodes.now_lift.y == nodes.glass_lift.y,
               "through a line");
    (void)run(&panel, 4);
    (void)GlassPanel_Build(&panel, &place, &k_skin, &k_skin, &nodes);
    Test_Check(nodes.now_lift.y > 1.1f && nodes.glass_lift.y == 1.0f, "its words spring past their size and the glass does not");
    (void)run(&panel, TICKS);
    GlassPanel_Show(&panel, 2, true);
    (void)run(&panel, TICKS / 2);
    const MwuiNode page = GlassPanel_Build(&panel, &place, &k_level, &k_skin, &nodes);
    Test_Check(find_all(&page).labels == 4 && nodes.before_lift.down < 0.0f && nodes.now_lift.down > 0.0f && nodes.before_lift.share < nodes.now_lift.share &&
                   nodes.glass_lift.y == 1.0f,
               "one row leaves upward and fades while the next one rises, on glass that stands");
    (void)run(&panel, TICKS);
    GlassPanel_Fold(&panel);
    (void)run(&panel, 2);
    const MwuiNode folds = GlassPanel_Build(&panel, &place, &k_level, &k_level, &nodes);
    const Found found = find_all(&folds);
    Test_Check(!folds.holds && found.choice == nullptr && found.take == nullptr && found.back == nullptr && found.bar_lit == nullptr && nodes.glass_lift.y < 0.5f,
               "one that folds takes no press and lets the pointer go");
}

/** A picture stands in place of a value, in the middle of the bar. */
static void check_sign(void) {
    static GlassPanelPage nodes;
    for (int large = 0; large < 2; large++) {
        GlassPanel panel = {0};
        GlassPanel_Show(&panel, 1, large != 0);
        const MwuiCells at = GlassPanel_Cells(&panel, &k_bay), sign = GlassPanel_Sign(&panel, &k_bay);
        Test_Check(sign.w == sign.h && fabsf(sign.x + 0.5f * sign.w - at.x - 0.5f * at.w) < 1e-3f && sign.y > at.y && sign.y + sign.h < at.y + at.h,
                   "it is a square in the middle");
        GlassPanelRow team = {.heading = "head.team", .signs = 1};
        team.sign[0] = (MwuiNode){.kind = MWUI_FILL, .rgb = 0xFF0000, .cells = sign};
        const GlassPanelPlace place = {.bay = &k_bay, .window = &k_bay, .row = ROW, .take = TAKE};
        const MwuiNode page = GlassPanel_Build(&panel, &place, &team, &team, &nodes);
        const Found found = find_all(&page);
        Test_Check(found.labels == 1 && nodes.now[2].rgb == 0xFF0000, "and the only word is the name of the choice");
    }
}

int main(void) {
    check_motion();
    check_places();
    for (int i = 0; i < 4; i++) {
        check_standing(i % 2 != 0, i / 2 != 0);
    }
    check_way();
    check_sign();
    return 0;
}
