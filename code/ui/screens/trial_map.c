/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The map of a Trials run. See trial_map.h.
 */
#include "ui/screens/trial_map.h"

#include <math.h>
#include <stdio.h>

#include "motech/status.h"
#include "qcommon/com_curves.h"
#include "qcommon/com_format.h"
#include "ui/portrait_key.h"
#include "ui/screens/map_graph.h"
#include "ui/screens/trial_drawer.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"
#include "ui/ui_shade.h"
#include "ui/ui_text.h"

/** The cells of the strip: the middle of column 0, one column to the next, how far the camera floor lies
 * over the foot of the pane and one floor to the next. */
static constexpr float COLUMN_X = 117.0f, COLUMN_STEP = 22.5f, FLOOR_UP = 15.0f, FLOOR_STEP = 30.0f;
/** The two ends of the pane of glass the strip stands on and the rows each end clears in. The fog clears over as many. */
static constexpr float PANE_TOP = 19.0f, PANE_FOOT = 201.0f, PANE_SOFT = 14.0f;
/** The floors over the frontier that show, and how far over the last of them the edge of the fog lies. */
static constexpr float SIGHT_FLOORS = 2.0f, FOG_EDGE = 0.75f;
/** The floors the camera shows under the room it follows. */
static constexpr float FLOORS_UNDER = 1.0f;
/** The ends of the glass at 4:3, which grows at both sides with the window. */
static constexpr float GLASS_LEFT = 90.0f, GLASS_RIGHT = 270.0f, GLASS_TOP = 18.0f, GLASS_FOOT = 202.0f;
/** How far the warm light reaches round the open rooms, and its alpha. */
static constexpr float WARM_REACH = 92.0f;
enum { WARM_ALPHA = 70 };
/** The cells from the middle of the light up to which a room keeps its own light and from which it has the least, and that least. */
static constexpr float LIGHT_NEAR = 62.0f, LIGHT_FAR = 120.0f, LIGHT_LEAST = 0.5f;
/** How far a room stands off its place, in cells. A boss stands on it, since its frame fills the room. */
enum { OFF_X = 2, OFF_Y = 4 };
/** The rows of a peek up and down, which stand for no room, and the bytes of the key of a portrait. */
enum { PEEK_ROWS = 2, KEY_BYTES = 16 };

/** Where the camera and the edge of the fog stand and where they glide to, in floors. */
static struct {
    uint64_t climb;
    bool stands; /* a strip was built since the start of the game */
    bool holds;  /* the camera stays while the cursor moves */
    MapGlide camera, fog;
    MapGlide column, floor; /* the middle of the light, among the highest open rooms */
    float follow, low, high; /* the floor the camera has under the cursor, and the lowest and the highest one of a peek */
    int peek;
} s_view;

/** Holds a number between two others. */
static float held(float value, float low, float high) {
    return fminf(fmaxf(value, low), high);
}

/** Finds the row of cells of a floor as the camera stands. */
static float floor_y(float floor) {
    return PANE_FOOT - FLOOR_UP - FLOOR_STEP * (floor - s_view.camera.at);
}

/** Finds the middle of the light as the camera stands. */
static MapPoint light_middle(void) {
    return (MapPoint){COLUMN_X + COLUMN_STEP * s_view.column.at, floor_y(s_view.floor.at)};
}

/**
 * Dims a light away from the open rooms. One of a room that takes the cursor stays whole.
 * @param alpha The light.
 * @param at Where it is.
 * @return What is left of it.
 */
static int dim_far(int alpha, MapPoint at) {
    const MapPoint middle = light_middle();
    const float far = held((Com_Diagonal(at.x - middle.x, at.y - middle.y) - LIGHT_NEAR) / (LIGHT_FAR - LIGHT_NEAR), 0.0f, 1.0f);
    return (int)lroundf((float)alpha * (1.0f - (1.0f - LIGHT_LEAST) * far));
}

/** Tells whether a room is a boss. */
static bool is_boss(const TrialMapRoom *room) {
    return room->look == TRIAL_MAP_BOSS || room->look == TRIAL_MAP_MINI_BOSS;
}

/** Finds the middle of a room. A room that is no boss stands a little off its place, always by the same. */
static MapPoint middle_of(const TrialMapRoom *room) {
    MapPoint at = {COLUMN_X + COLUMN_STEP * (float)room->column, floor_y((float)room->floor)};
    if (!is_boss(room)) {
        /* A multiplicative hash: the high bits of the product scatter numbers that follow each other. */
        const uint32_t hash = ((uint32_t)room->number + 1U) * UINT32_C(2654435761);
        at.x += (float)((int)(hash >> 24U) % (2 * OFF_X + 1) - OFF_X);
        at.y += (float)((int)(hash >> 16U & 0xFFU) % (2 * OFF_Y + 1) - OFF_Y);
    }
    return at;
}

/** Gives the pane of the strip, whose upper end is the edge of the fog once that comes into view. */
static MwuiSoft pane(void) {
    const float edge = floor_y(s_view.fog.at + FOG_EDGE);
    return (MwuiSoft){held(edge, PANE_TOP, PANE_FOOT - 2.0f * PANE_SOFT), PANE_FOOT, PANE_SOFT};
}

/** Finds the row id of a room, 0 for none. */
static int row_of(int32_t number) {
    return number >= 0 ? TRIALS_ID_ROOM_FIRST + number : 0;
}

/**
 * Names where the directions lead from a room. Up with no open room that way peeks, and during a peek it always does. Down brings a
 * camera that peeks up back. Right and down with no open room that way go to the list in the drawer, which is there while the drawer is out.
 * @param room The room.
 * @return The steps.
 */
static MwuiStep step_of(const TrialMapRoom *room) {
    MwuiStep step = {.right = TRIALS_ID_INVENTORY, .left = row_of(room->next[1]), .up = TRIALS_ID_PEEK_UP, .down = TRIALS_ID_INVENTORY};
    if (room->next[0] >= 0) {
        step.right = row_of(room->next[0]);
    }
    if (s_view.peek == 0 && room->next[2] >= 0) {
        step.up = row_of(room->next[2]);
    }
    if (s_view.peek > 0) {
        step.down = TRIALS_ID_PEEK_DOWN;
    } else if (room->next[3] >= 0) {
        step.down = row_of(room->next[3]);
    }
    return step;
}

/**
 * Gives a room as a place of the map. One in the fog has no picture, and a link that leads to it is dim and ends in the fog.
 * @param room The room.
 * @param key Room for the key of its portrait.
 * @param step Receives its steps.
 * @return The place.
 */
static MapPlace place_of(const TrialMapRoom *room, char key[KEY_BYTES], MwuiStep *step) {
    static const MapLook looks[] = {[TRIAL_MAP_ROOM] = MAP_LOOK_WIDE_RING, [TRIAL_MAP_SIDE_ROOM] = MAP_LOOK_RING,
                                    [TRIAL_MAP_BOSS] = MAP_LOOK_PORTRAIT, [TRIAL_MAP_MINI_BOSS] = MAP_LOOK_SMALL_PORTRAIT};
    static const int lights[] = {[TRIAL_STAGE_HIDDEN] = MAP_ALPHA_SHUT, [TRIAL_STAGE_LOST] = MAP_ALPHA_SHUT, [TRIAL_STAGE_SHUT] = MAP_ALPHA_SHUT,
                                 [TRIAL_STAGE_PENDING] = MAP_ALPHA_OPEN, [TRIAL_STAGE_FINISHED] = MAP_ALPHA_DONE};
    MapPlace place = {.at = middle_of(room), .alpha = lights[room->stage], .done = room->stage == TRIAL_STAGE_FINISHED};
    if (room->stage != TRIAL_STAGE_HIDDEN) {
        place.look = looks[room->look];
    }
    if (room->stage != TRIAL_STAGE_PENDING) {
        place.alpha = dim_far(place.alpha, place.at);
    }
    if (is_boss(room)) {
        UI_PortraitKey(room->portrait, key);
        place.portrait = key;
    }
    if (room->stage == TRIAL_STAGE_PENDING) {
        *step = step_of(room);
        place.row = row_of(room->number);
        place.step = step;
    }
    return place;
}

/** Aims the camera at the cursor and the peek. */
static void aim(void) {
    s_view.camera.aim = held(s_view.follow + (float)s_view.peek, s_view.low, s_view.high);
}

/**
 * Aims the light at the middle of the open rooms on the frontier and on the floor under it. With none open it stays where it is.
 * @param map The strip.
 */
static void aim_light(const TrialMap *map) {
    float column = 0.0f, floor = 0.0f;
    int open = 0;
    for (int i = 0; i < map->rooms; i++) {
        const TrialMapRoom *room = &map->room[i];
        if (room->stage == TRIAL_STAGE_PENDING && room->floor >= map->frontier - 1) {
            column += (float)room->column;
            floor += (float)room->floor;
            open++;
        }
    }
    if (open > 0) {
        s_view.column.aim = column / (float)open;
        s_view.floor.aim = floor / (float)open;
    }
}

/**
 * Takes the strip that is built: where the cursor and the frontier stand. Another run stands at once.
 * @param map The strip.
 */
static void take_strip(const TrialMap *map) {
    float focus = (float)map->bottom;
    for (int i = 0; i < map->rooms; i++) {
        focus = map->room[i].number == map->focus ? (float)map->room[i].floor : focus;
    }
    const bool other = !s_view.stands || s_view.climb != map->climb;
    s_view.low = (float)map->bottom;
    s_view.high = fmaxf((float)map->frontier, s_view.low);
    s_view.holds = s_view.holds && !other;
    s_view.follow = held(s_view.holds ? s_view.follow : focus - FLOORS_UNDER, s_view.low, s_view.high);
    s_view.fog.aim = (float)map->frontier + SIGHT_FLOORS;
    aim_light(map);
    if (other) {
        s_view.stands = true;
        s_view.climb = map->climb;
        s_view.peek = 0;
        s_view.camera.at = s_view.follow;
        s_view.fog.at = s_view.fog.aim;
        s_view.column.at = s_view.column.aim;
        s_view.floor.at = s_view.floor.aim;
    }
    aim();
}

/** Tells how the way between two rooms grows. */
static VineForm form_of(const TrialMapRoom *from, const TrialMapRoom *to) {
    if (from->stage == TRIAL_STAGE_LOST || to->stage == TRIAL_STAGE_LOST) {
        return VINE_TORN;
    }
    return to->stage == TRIAL_STAGE_HIDDEN ? VINE_LOOSE : VINE_WHOLE;
}

/** Gives the seed of the way between two rooms, which is the same in every picture of a run. */
static uint32_t seed_of(const TrialMap *map, const TrialMapRoom *from, const TrialMapRoom *to) {
    return (uint32_t)(map->climb ^ map->climb >> 32U) ^ ((uint32_t)from->number << 16U) ^ (uint32_t)to->number;
}

int TrialMap_Build(const TrialMap *map, MwuiNode pages[TRIAL_MAP_PAGES]) {
    static_assert((int)TRIAL_MAP_PAGES == (int)MAP_PAGES, "the strip has the pages of a map");
    static MwuiNode nodes[(TRIAL_MAP_ROOMS + PEEK_ROWS) * MAP_PLACE_NODES + TRIAL_MAP_LINKS * MAP_LINK_NODES];
    static char keys[TRIAL_MAP_ROOMS][KEY_BYTES];
    static MwuiStep steps[TRIAL_MAP_ROOMS];
    static MapVine vines[TRIAL_MAP_LINKS];
    MapPlace places[TRIAL_MAP_ROOMS + PEEK_ROWS];
    MapLink links[TRIAL_MAP_LINKS];
    int count = 0;

    take_strip(map);
    for (int i = 0; i < map->rooms; i++) {
        places[i] = place_of(&map->room[i], keys[i], &steps[i]);
    }
    places[map->rooms] = (MapPlace){.at = {COLUMN_X, PANE_TOP}, .row = TRIALS_ID_PEEK_UP};
    places[map->rooms + 1] = (MapPlace){.at = {COLUMN_X, PANE_FOOT}, .row = TRIALS_ID_PEEK_DOWN};
    for (int i = 0; i < map->links; i++) {
        const TrialMapRoom *from = &map->room[map->link[i].from], *to = &map->room[map->link[i].to];
        if (from->stage != TRIAL_STAGE_HIDDEN) { /* no way starts in the fog */
            vines[count].seed = seed_of(map, from, to);
            vines[count].form = form_of(from, to);
            links[count++] = (MapLink){.from = map->link[i].from, .to = map->link[i].to};
        }
    }
    const MapGraph graph = {.place = places, .places = map->rooms + PEEK_ROWS, .link = links, .vine = vines, .links = count, .pane = pane(), .wheels = true,
                            .hovers = true, .marks = TrialDrawer_Asks(), .left = TrialDrawer_Glide()};
    if (!MapGraph_Build(&graph, nodes, sizeof nodes / sizeof nodes[0], pages)) {
        (void)fprintf(stderr, "trials: the map of the run does not fit its nodes\n");
    }
    return row_of(map->focus);
}

/**
 * Builds a round picture about the middle of the light, cut to the glass.
 * @param key The picture, a square.
 * @param side Its side in texels.
 * @param reach How far it reaches from the middle in cells.
 * @return The node. One that misses the glass has no area.
 */
static MwuiNode round_picture(const char *key, int side, float reach) {
    const MapPoint middle = light_middle();
    const float left = middle.x - TrialDrawer_Glide() - reach, top = middle.y - reach, texels = (float)side / (2.0f * reach);
    const float wider = 0.5f * (TrialDrawer_Columns() - (float)MWUI_PAGE_COLUMNS); /* what the glass gains at each side */
    const float x0 = fmaxf(left, GLASS_LEFT - wider), x1 = fminf(left + 2.0f * reach, GLASS_RIGHT + wider);
    const float y0 = fmaxf(top, GLASS_TOP), y1 = fminf(top + 2.0f * reach, GLASS_FOOT);
    MwuiNode node = {.kind = MWUI_IMAGE, .text_key = key, .fit = MWUI_FIT_STRETCH, .pane = 1};
    if (x1 > x0 && y1 > y0) {
        node.cells = (MwuiCells){x0, y0, x1 - x0, y1 - y0};
        node.part.x = (x0 - left) * texels;
        node.part.y = (y0 - top) * texels;
        /* The renderer refuses a part that passes the picture by the last bit of a float. */
        node.part.w = fminf((x1 - x0) * texels, nextafterf((float)side - node.part.x, 0.0f));
        node.part.h = fminf((y1 - y0) * texels, nextafterf((float)side - node.part.y, 0.0f));
    }
    return node;
}

MwuiNode TrialMap_Fog(void) {
    static MwuiNode nodes[2];
    int count = 0;
    nodes[count] = round_picture(UI_SHADE_GLOW_ROUND, UI_SHADE_ROUND_SIDE, WARM_REACH);
    nodes[count].alpha = WARM_ALPHA;
    count += nodes[count].cells.w > 0.0f;
    nodes[count] = round_picture(UI_SHADE_FOG, UI_SHADE_FOG_SIDE, UI_SHADE_FOG_REACH);
    count += nodes[count].cells.w > 0.0f;
    return (MwuiNode){.kind = MWUI_PAGE, .children = nodes, .child_count = count};
}

MwuiNode TrialMap_Heading(const TrialMapTally *tally, int fighters) {
    enum { WORDS = 3, WORD_BYTES = 24 };
    /* The cells of the heading at 4:3. The lives end where the map ends beside the edge of the drawer. */
    static constexpr float TOP = 8.0f, HIGH = 9.0f, LIVES_END = 256.0f, LIVES_WIDE = 38.0f, TEAM_WIDE = 62.0f, BEST_WIDE = 42.0f, GAP = 5.0f;
    static char text[WORDS][WORD_BYTES];
    static MwuiNode words[WORDS];
    const bool team = fighters > 1;
    const float lives_wide = team ? TEAM_WIDE : LIVES_WIDE;
    int count = 0;
    Com_Text(text[0], WORD_BYTES, "=FLOOR %d", tally->floor);
    Com_Text(text[1], WORD_BYTES, team ? "=TEAM LIVES %d" : "=LIVES %d", tally->lives);
    Com_Text(text[2], WORD_BYTES, "=BEST %d", tally->best);
    words[count++] = (MwuiNode){.kind = MWUI_LABEL, .text_key = text[0], .bare = 1, .thin = 1, .bank = UI_FONT_STYLE_THIN_WHITE,
                                .align = MWUI_ALIGN_LEFT, .fits = 1, .hold = MWUI_HOLD_LEFT, .cells = {106, TOP, 46, HIGH}};
    if (!TrialDrawer_Shows()) {
        words[count++] = (MwuiNode){.kind = MWUI_LABEL, .text_key = text[1], .bare = 1, .thin = 1, .bank = UI_FONT_STYLE_THIN_WHITE,
                                    .align = MWUI_ALIGN_RIGHT, .fits = 1, .hold = MWUI_HOLD_RIGHT,
                                    .cells = {LIVES_END - lives_wide, TOP, lives_wide, HIGH}};
        if (tally->best > 0) {
            words[count++] = (MwuiNode){.kind = MWUI_LABEL, .text_key = text[2], .bare = 1, .thin = 1, .bank = UI_FONT_STYLE_THIN_GOLD,
                                        .align = MWUI_ALIGN_RIGHT, .fits = 1, .hold = MWUI_HOLD_RIGHT,
                                        .cells = {LIVES_END - lives_wide - GAP - BEST_WIDE, TOP, BEST_WIDE, HIGH}};
        }
    }
    return (MwuiNode){.kind = MWUI_PAGE, .children = words, .child_count = count};
}

void TrialMap_Peek(int floors) {
    const int before = s_view.peek;
    s_view.peek += floors;
    const float asked = s_view.follow + (float)s_view.peek;
    if (asked < s_view.low || asked > s_view.high) {
        s_view.peek = before; /* the end of the strip, or the fog */
    }
    aim();
}

void TrialMap_EndPeek(void) {
    s_view.peek = 0;
    aim();
}

void TrialMap_Hold(bool holds) {
    s_view.holds = holds;
}

int TrialMap_Step(double seconds) {
    const int top = UI_ScreenTop(UI_LAYER_MENU);
    if (!s_view.stands || top != TRIALS_OWNER_CATALOG || !UI_SceneSettled(UI_LAYER_MENU)) {
        return MOTECH_OK; /* the strip moves once the doors of the page have shut */
    }
    const bool camera = MapGlide_Step(&s_view.camera, seconds), fog = MapGlide_Step(&s_view.fog, seconds);
    const bool column = MapGlide_Step(&s_view.column, seconds), floor = MapGlide_Step(&s_view.floor, seconds);
    const bool strip = camera || fog, light = column || floor;
    return strip || light ? UI_ScreenRefresh(top) : MOTECH_OK;
}
