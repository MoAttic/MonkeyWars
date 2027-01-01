/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_map_graph.c
 * @brief A map draws its lines from edge to edge with corners that meet, clears behind its pane and refuses what it cannot hold.
 */
#include <math.h>
#include <string.h>

#include "test_check.h"
#include "ui/screens/map_graph.h"
#include "ui/ui_shade.h"

enum { ROOM = 64 };
static MwuiNode s_nodes[ROOM];
static MwuiNode s_pages[MAP_PAGES];

/** Builds a map of the test. */
static bool build(const MapGraph *map) {
    return MapGraph_Build(map, s_nodes, ROOM, s_pages);
}

/** Gives a piece of the links. */
static MwuiCells line(int index) {
    Test_Check(index < s_pages[MAP_PAGE_LINKS].child_count, "the link has the piece");
    return s_pages[MAP_PAGE_LINKS].children[index].cells;
}

/** Tells whether two numbers are the same to a hundredth of a cell. */
static bool near(float a, float b) {
    return fabsf(a - b) < 0.01f;
}

/** A straight line starts and ends at the edge of its places, whatever way it leans. */
static void check_straight(void) {
    const MapPlace places[] = {{.at = {50, 50}, .look = MAP_LOOK_RING, .alpha = MAP_ALPHA_DONE, .row = 1},
                               {.at = {100, 50}, .look = MAP_LOOK_WIDE_RING, .alpha = MAP_ALPHA_SHUT, .row = 2},
                               {.at = {50, 100}, .look = MAP_LOOK_PORTRAIT, .portrait = "0055", .alpha = MAP_ALPHA_DONE, .done = true},
                               {.at = {130, 90}, .look = MAP_LOOK_RING, .alpha = MAP_ALPHA_DONE}};
    static const MapLink links[] = {{.from = 0, .to = 1}, {.from = 2, .to = 0}, {.from = 1, .to = 3}};
    Test_Check(build(&(MapGraph){.place = places, .places = 4, .link = links, .links = 3}), "the map builds");
    Test_Check(s_pages[MAP_PAGE_LINKS].child_count == 3, "a straight way is one piece");
    Test_Check(near(line(0).x, 54) && near(line(0).x + line(0).w, 92) && near(line(0).y + 0.5f * line(0).h, 50), "a level one runs from edge to edge");
    Test_Check(near(line(1).y, 54) && near(line(1).y + line(1).h, 84.5f) && near(line(1).x + 0.5f * line(1).w, 50), "and so does an upright one");
    Test_Check(line(2).x > 100 && line(2).x + line(2).w < 130 && line(2).y > 50 && line(2).y + line(2).h < 90 &&
                   s_pages[MAP_PAGE_LINKS].children[2].part.w > 0.0f,
               "a slope is a part of a wire between its two places");
    Test_Check(s_pages[MAP_PAGE_LINKS].children[0].alpha == MAP_ALPHA_SHUT, "a way is as dim as the dimmer end");
    Test_Check(s_pages[MAP_PAGE_PLACES].child_count == 1 + 2 + 5 + 1, "a ring, two halves, a portrait in its frame and a ring");
    Test_Check(s_pages[MAP_PAGE_ROWS].child_count == 2 && s_pages[MAP_PAGE_ROWS].children[1].id == 2 &&
                   s_pages[MAP_PAGE_ROWS].children[1].press == MWUI_PRESS_PICKS,
               "the places with a row take the cursor");
    Test_Check(s_pages[MAP_PAGE_MARKS].child_count == 2 && s_pages[MAP_PAGE_MARKS].children[1].mark == MWUI_MARK_RING,
               "the two rings with a row have a mark and a portrait has none");
}

/** A map that glides moves every node by as much, and one the pointer moves through hands the first press on a place to its page. */
static void check_glides(void) {
    const MapPlace places[] = {{.at = {150, 50}, .look = MAP_LOOK_RING, .alpha = MAP_ALPHA_DONE, .row = 1},
                               {.at = {200, 90}, .look = MAP_LOOK_PORTRAIT, .portrait = "0055", .alpha = MAP_ALPHA_DONE, .row = 2}};
    static const MapLink links[] = {{.from = 0, .to = 1}};
    static float stood[64];
    MapGraph map = {.place = places, .places = 2, .link = links, .links = 1};
    for (int glides = 0; glides < 2; glides++) {
        map.left = glides ? 37.5f : 0.0f;
        map.hovers = glides != 0;
        Test_Check(build(&map), "the map builds");
        int seen = 0;
        for (int page = 0; page < MAP_PAGES; page++) {
            for (int i = 0; i < s_pages[page].child_count; i++, seen++) {
                Test_Check(seen < 64, "the test has room for the nodes");
                const float x = s_pages[page].children[i].cells.x;
                Test_Check(!glides || near(x, stood[seen] - 37.5f), "every line, picture, row and mark glides alike");
                stood[seen] = x;
            }
        }
        Test_Check(seen > 6 && s_pages[MAP_PAGE_ROWS].children[0].press == (glides ? MWUI_PRESS_FOCUSES : MWUI_PRESS_PICKS), "and the pointer moves its cursor");
        map.marks = true;
        Test_Check(build(&map) && s_pages[MAP_PAGE_ROWS].children[0].press == MWUI_PRESS_KEEPS, "but a map whose cursor is somewhere else, where it only marks a place");
        map.marks = false;
    }
}

/** The pieces of a way round a corner meet, with no gap and no step, in every direction it may turn. */
static void check_corners(void) {
    for (int turn = 0; turn < 4; turn++) {
        const float x = turn % 2 ? 100.0f : 20.0f, y = turn / 2 ? 100.0f : 20.0f;
        const MapPlace places[] = {{.at = {60, 60}, .look = MAP_LOOK_RING, .alpha = MAP_ALPHA_OPEN}, {.at = {x, y}, .look = MAP_LOOK_RING, .alpha = MAP_ALPHA_OPEN}};
        const MapLink link = {0, 1, 1, {{x, 60}}};
        Test_Check(build(&(MapGraph){.place = places, .places = 2, .link = &link, .links = 1}) && s_pages[MAP_PAGE_LINKS].child_count == 2,
                   "a corner parts a way in two");
        const MwuiCells level = line(0), upright = line(1);
        const float left = fminf(level.x, upright.x), right = fmaxf(level.x + level.w, upright.x + upright.w);
        Test_Check(near(level.h, upright.w), "both are as wide as each other");
        Test_Check(x < 60 ? near(level.x, upright.x + 1) && near(left, x - 0.5f * upright.w) : near(level.x + level.w, upright.x + upright.w) && near(right, x + 0.5f * upright.w),
                   "the level one fills the corner to its outer edge, past the clear column of the upright");
        Test_Check(y < 60 ? near(upright.y + upright.h, 60) : near(upright.y, 60), "and the upright one starts in it");
    }
}

/** Tells whether a node is the soft light behind the one place of the map, which reaches past it on every side and shows as it says. */
static bool glows(const MwuiNode *light, int row, MwuiLights lights) {
    const MwuiNode *place = &s_pages[MAP_PAGE_ROWS].children[0];
    return light->kind == MWUI_FILL && light->glow > 0.0f && light->id == row && light->lights == lights &&
           near(light->cells.x, place->cells.x - (float)UI_SHADE_GLOW_REACH) &&
           near(light->cells.h, place->cells.h + 2.0f * (float)UI_SHADE_GLOW_REACH);
}

/** Tells whether the soft light is the first thing of a map whose one place lights up, and no mark is drawn over it. */
static bool lit_from_behind(int row) {
    return s_pages[MAP_PAGE_MARKS].child_count == 0 && glows(&s_pages[MAP_PAGE_PLACES].children[0], row, MWUI_LIGHTS_CHOSEN);
}

/** Each picture of the places is followed by its own light: the same picture in its own colours, there under the pointer alone. */
static void check_lights(int row) {
    const MwuiNode *pieces = s_pages[MAP_PAGE_PLACES].children;
    for (int i = 1; i + 1 < s_pages[MAP_PAGE_PLACES].child_count; i += 2) {
        const MwuiNode *rest = &pieces[i], *light = &pieces[i + 1];
        Test_Check(rest->id == row && rest->lights == MWUI_LIGHTS_NONE && light->id == row && light->lights == MWUI_LIGHTS_POINTED,
                   "the picture is a part of its row and its light is that of the pointer");
        Test_Check(strcmp(rest->text_key, light->text_key) == 0 && light->rgb == 0 && near(rest->cells.x, light->cells.x) &&
                       near(rest->cells.w, light->cells.w),
                   "and the light is the same picture, not a colour of its own");
    }
}

/** On a map with lights a ring lights up itself over a soft light and has no mark. On any other the mark draws its ring. */
static void check_lit_rings(void) {
    const MapPlace place = {.at = {50, 50}, .look = MAP_LOOK_RING, .alpha = MAP_ALPHA_REST, .row = 4};
    Test_Check(build(&(MapGraph){.place = &place, .places = 1, .lights = true}) && s_pages[MAP_PAGE_PLACES].child_count == 3 &&
                   lit_from_behind(4),
               "a ring with its light over the soft one");
    check_lights(4);
    Test_Check(build(&(MapGraph){.place = &place, .places = 1}) && s_pages[MAP_PAGE_PLACES].child_count == 1 &&
                   s_pages[MAP_PAGE_MARKS].children[0].kind == MWUI_MARK && s_pages[MAP_PAGE_MARKS].children[0].mark == MWUI_MARK_RING,
               "a ring alone and a mark with a ring");
}

/** A portrait has a soft light behind it under the cursor and one under the pointer, and neither a frame nor a mark over it. */
static void check_lit_portrait(void) {
    const MapPlace place = {.at = {50, 50}, .look = MAP_LOOK_PORTRAIT, .portrait = "0055", .alpha = MAP_ALPHA_OPEN, .row = 6};
    Test_Check(build(&(MapGraph){.place = &place, .places = 1}) && s_pages[MAP_PAGE_MARKS].child_count == 0, "a portrait has no mark");
    const MwuiNode *pieces = s_pages[MAP_PAGE_PLACES].children;
    Test_Check(s_pages[MAP_PAGE_PLACES].child_count == 2 + 5 && glows(&pieces[0], 6, MWUI_LIGHTS_CHOSEN) && glows(&pieces[1], 6, MWUI_LIGHTS_POINTED) &&
                   strcmp(pieces[2].text_key, "0055") == 0,
               "its two lights lie behind its picture");
}

/** A short slope is a bend of the cartridge, and a way that turns to a portrait ends in a cap on its edge. */
static void check_tree_art(void) {
    const MapPlace places[] = {{.at = {50, 50}, .look = MAP_LOOK_RING, .alpha = MAP_ALPHA_OPEN},
                               {.at = {66, 57}, .look = MAP_LOOK_RING, .alpha = MAP_ALPHA_OPEN},
                               {.at = {66, 43}, .look = MAP_LOOK_RING, .alpha = MAP_ALPHA_OPEN},
                               {.at = {90, 90}, .look = MAP_LOOK_PORTRAIT, .portrait = "0055", .alpha = MAP_ALPHA_OPEN}};
    static const MapLink links[] = {{.from = 0, .to = 1}, {.from = 0, .to = 2}, {.from = 0, .to = 3, .corners = 1, .corner = {{50, 90}}}};
    Test_Check(build(&(MapGraph){.place = places, .places = 4, .link = links, .links = 3}) && s_pages[MAP_PAGE_LINKS].child_count == 2 + 2 + 1,
               "two bends, a way of two lines and its cap");
    const MwuiNode *pieces = s_pages[MAP_PAGE_LINKS].children;
    Test_Check(strcmp(pieces[0].text_key, "0188") == 0 && strcmp(pieces[1].text_key, "0191") == 0, "one bend leans down and one up");
    const MapPlace arches = {.at = {50, 50}, .look = MAP_LOOK_ARCHES, .portrait = "mark", .alpha = MAP_ALPHA_OPEN, .row = 3};
    const MwuiCells cap = line(4);
    Test_Check(near(cap.x + cap.w, 79.5f) && near(cap.y + 0.5f * cap.h, 90) && cap.h > line(3).h, "the cap lies on the edge of the portrait, across the way");
    Test_Check(build(&(MapGraph){.place = &arches, .places = 1}) && s_pages[MAP_PAGE_PLACES].child_count == 7 &&
                   lit_from_behind(3),
               "two arches and the picture in them, each with its light, over the soft one");
    check_lights(3);
    const MwuiCells top = s_pages[MAP_PAGE_PLACES].children[1].cells, foot = s_pages[MAP_PAGE_PLACES].children[3].cells;
    Test_Check(near(top.y + top.h, foot.y) && near(top.x, foot.x) && near(top.y + top.h, 50), "the arches meet in the middle");
}

/** The ways round a boss of the tree stand as in the cartridge: none runs into its frame, a low slope leans and a cap holds the frame. */
static void check_boss_ways(void) {
    const MapPlace places[] = {{.at = {204.5f, 71.5f}, .look = MAP_LOOK_PORTRAIT, .portrait = "0056", .alpha = MAP_ALPHA_OPEN},
                               {.at = {205, 95}, .look = MAP_LOOK_RING, .alpha = MAP_ALPHA_OPEN},
                               {.at = {184, 89}, .look = MAP_LOOK_RING, .alpha = MAP_ALPHA_OPEN},
                               {.at = {161, 84}, .look = MAP_LOOK_WIDE_RING, .alpha = MAP_ALPHA_OPEN},
                               {.at = {161, 90}, .look = MAP_LOOK_WIDE_RING, .alpha = MAP_ALPHA_OPEN}};
    static const MapLink links[] = {{.from = 0, .to = 1}, {.from = 3, .to = 2}, {.from = 3, .to = 4}, {.from = 2, .to = 0, .corners = 1, .corner = {{192.5f, 89}}}};
    Test_Check(build(&(MapGraph){.place = places, .places = 5, .link = links, .links = 4}) && s_pages[MAP_PAGE_LINKS].child_count == 1 + 1 + 0 + 3,
               "an upright, a bend, nothing between places that touch, and two lines with a cap");
    const MwuiNode *pieces = s_pages[MAP_PAGE_LINKS].children, *face = s_pages[MAP_PAGE_PLACES].children;
    Test_Check(near(line(0).y, 87) && near(line(0).y + line(0).h, 91), "a straight way starts at the frame, however near the next place is");
    Test_Check(strcmp(pieces[1].text_key, "0188") == 0 && line(1).h > 7.0f && line(1).h < 9.0f, "a slope lower than a line is wide is a bend as high as in the archive");
    Test_Check(near(line(4).x + line(4).w, 194) && near(line(4).y, 85) && near(line(4).y + line(4).h, 91), "the cap under the foot of the frame reaches up beside it");
    Test_Check(near(line(3).y, line(2).y), "and the way to it stays level");
    Test_Check(near(face[0].cells.w, 16) && near(face[0].cells.h, 26) && near(face[2].cells.h, 26), "the picture and the sides of the frame reach its bars");
}

/** A way that is shorter than a line is wide still runs its own way, as wide as every other. */
static void check_stub(void) {
    const MapPlace places[] = {{.at = {50, 50}, .look = MAP_LOOK_RING, .alpha = MAP_ALPHA_OPEN}, {.at = {80, 56}, .look = MAP_LOOK_RING, .alpha = MAP_ALPHA_OPEN}};
    static const MapLink link = {.from = 0, .to = 1, .corners = 1, .corner = {{50, 56}}};
    Test_Check(build(&(MapGraph){.place = places, .places = 2, .link = &link, .links = 1}) && s_pages[MAP_PAGE_LINKS].child_count == 2, "the way has two lines");
    Test_Check(near(line(0).h, 2) && near(line(0).w, 3) && near(line(0).y, 54), "the short one leads down from the ring in full width");
}

/** A place with no light is not drawn and no way leads to it. */
static void check_dark(void) {
    const MapPlace places[] = {{.at = {50, 50}, .look = MAP_LOOK_RING, .alpha = MAP_ALPHA_OPEN, .row = 1}, {.at = {90, 50}, .look = MAP_LOOK_RING}};
    static const MapLink link = {.from = 0, .to = 1};
    Test_Check(build(&(MapGraph){.place = places, .places = 2, .link = &link, .links = 1}), "the map builds");
    Test_Check(s_pages[MAP_PAGE_LINKS].child_count == 0 && s_pages[MAP_PAGE_PLACES].child_count == 1, "the dark place is left out with its way");
}

/** What lies behind an end of the pane is left out, and its row stays with no area. */
static void check_pane(void) {
    const MapPlace places[] = {{.at = {50, 10}, .look = MAP_LOOK_RING, .alpha = MAP_ALPHA_OPEN, .row = 1},
                               {.at = {50, 60}, .look = MAP_LOOK_RING, .alpha = MAP_ALPHA_OPEN, .row = 2}};
    Test_Check(build(&(MapGraph){.place = places, .places = 2, .pane = {.top = 30, .bottom = 90, .rows = 8}, .wheels = true}), "the map builds");
    const MwuiNode *rows = s_pages[MAP_PAGE_ROWS].children;
    Test_Check(s_pages[MAP_PAGE_PLACES].child_count == 1 && s_pages[MAP_PAGE_ROWS].child_count == 2, "one place shows and both take the cursor");
    Test_Check(!(rows[0].cells.w > 0.0f) && near(rows[0].cells.y, 30) && rows[1].cells.w > 0.0f && rows[1].wheels, "the one behind the end has no area");
}

/** The ways of a climb wind in place of the lines of the cartridge, one node each, in the light of both their ends. A way between two places
 * that touch is none, and a corner is refused. */
static void check_vines(void) {
    const MapPlace places[] = {{.at = {50, 50}, .look = MAP_LOOK_RING, .alpha = MAP_ALPHA_DONE},
                               {.at = {100, 90}, .look = MAP_LOOK_WIDE_RING, .alpha = MAP_ALPHA_SHUT},
                               {.at = {56, 50}, .look = MAP_LOOK_RING, .alpha = MAP_ALPHA_DONE},
                               {.at = {50, 120}, .look = MAP_LOOK_RING, .alpha = 0}};
    static const MapLink links[] = {{.from = 0, .to = 1}, {.from = 0, .to = 2}, {.from = 0, .to = 3}, {.from = 1, .to = 0}};
    static MapVine vines[4] = {{.seed = 1}, {.seed = 2}, {.seed = 3}, {.seed = 4, .form = VINE_TORN}};
    const MwuiSoft pane = {.top = 10, .bottom = 190, .rows = 8};
    Test_Check(build(&(MapGraph){.place = places, .places = 4, .link = links, .vine = vines, .links = 4, .pane = pane, .left = 5.0f}), "the map builds");
    Test_Check(s_pages[MAP_PAGE_LINKS].child_count == 2, "each way is one node, and none leads to a dark or a touching place");
    for (int i = 0; i < 2; i++) {
        const MwuiNode *way = &s_pages[MAP_PAGE_LINKS].children[i];
        Test_Check(way->kind == MWUI_FILL && way->trail == &vines[i == 0 ? 0 : 3].grown.trail && way->rgb != 0 && way->soft.rows == 8.0f,
                   "it winds and clears with the pane");
        Test_Check(way->cells.x < 53 - 5 && way->cells.x + way->cells.w > 92 - 5 && way->cells.w < 60, "between the edges of its places, as far to the left as the map");
    }
    const MwuiTrail *whole = s_pages[MAP_PAGE_LINKS].children[0].trail, *torn = s_pages[MAP_PAGE_LINKS].children[1].trail;
    Test_Check(whole->point[0].light > whole->point[whole->points - 1].light && torn->point[0].light < torn->point[torn->points - 1].light,
               "its light is that of the place it is at");
    static const MapLink bent = {.from = 0, .to = 1, .corners = 1, .corner = {{50, 90}}};
    Test_Check(!build(&(MapGraph){.place = places, .places = 2, .link = &bent, .vine = vines, .links = 1}), "a way that winds has no corner");
    Test_Check(build(&(MapGraph){.place = places, .places = 2, .link = &bent, .links = 1}) && s_pages[MAP_PAGE_LINKS].children[0].trail == nullptr,
               "and a line of the cartridge stays a picture of it");
}

/** A map past its room and a way to a place it does not have give empty pages. */
static void check_refusals(void) {
    const MapPlace place = {.at = {50, 50}, .look = MAP_LOOK_RING, .alpha = MAP_ALPHA_OPEN, .row = 1};
    static const MapLink wild[] = {{.to = 1}, {.from = -1}, {.corners = MAP_CORNERS + 1}, {.corners = -1}};
    for (size_t i = 0; i < sizeof wild / sizeof wild[0]; i++) {
        Test_Check(!build(&(MapGraph){.place = &place, .places = 1, .link = &wild[i], .links = 1}), "a way that leads nowhere is refused");
        for (int page = 0; page < MAP_PAGES; page++) {
            Test_Check(s_pages[page].child_count == 0, "with nothing drawn");
        }
    }
    const MapGraph map = {.place = &place, .places = 1};
    Test_Check(!MapGraph_Build(&map, s_nodes, 2, s_pages) && s_pages[MAP_PAGE_PLACES].child_count == 0, "a map past its room is refused");
    Test_Check(MapGraph_Build(&map, s_nodes, 3, s_pages), "and one that just fits is not");
}

/** A glide gets to its aim without passing it, and then stands. */
static void check_glide(void) {
    MapGlide glide = {.at = 0.0f, .aim = 3.0f};
    int steps = 0;
    for (float before = glide.at; MapGlide_Step(&glide, 1.0 / 60.0); before = glide.at, steps++) {
        Test_Check(glide.at > before && glide.at <= glide.aim && steps < 600, "each step goes on");
    }
    Test_Check(glide.at == glide.aim && steps > 10, "in many small steps to the aim");
}

/**
 * Runs the checks.
 * @return 0 when every check passed
 */
int main(void) {
    check_straight();
    check_glides();
    check_corners();
    check_tree_art();
    check_lit_rings();
    check_lit_portrait();
    check_boss_ways();
    check_stub();
    check_dark();
    check_pane();
    check_vines();
    check_refusals();
    check_glide();
    return 0;
}
