/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The map of a Trials run. See trial_map.h.
 */
#include "ui/screens/trial_map.h"

#include <math.h>

#include "motech/status.h"
#include "ui/archive_art.h"
#include "ui/portrait_key.h"
#include "ui/screens/trial_tree.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"

/** The cells of the strip: the middle of column 0, one column to the next, how far the camera floor lies
 * over the foot of the pane and one floor to the next. */
static constexpr float COLUMN_X = 117.0f, COLUMN_STEP = 22.5f, FLOOR_UP = 15.0f, FLOOR_STEP = 30.0f;
/** The pane of glass the strip stands on, alone and under the bar of two fighters, and the rows its two ends clear in. The fog
 * clears over as many. Both end over the steel bar of the buttons. */
static const struct Pane {
    float top, foot;
} k_panes[2] = {{19.0f, 201.0f}, {(float)CONSOLE_BAR_GLASS_TOP + 1.0f, 201.0f}};
static constexpr float PANE_SOFT = 14.0f;
/** The floors over the frontier that show, and how far over the last of them the edge of the fog lies. */
static constexpr float SIGHT_FLOORS = 2.0f, FOG_EDGE = 0.75f;
/** The floors the camera shows under the room it follows. */
static constexpr float FLOORS_UNDER = 1.0f;
/** The share of the way the camera goes in a menu tick, and how near it has to come to stand. */
static constexpr float GLIDE = 5.2306f, STANDS = 0.004f;
/** How far a room stands off its place, in cells. A boss stands on it, since its frame fills the room. */
enum { OFF_X = 2, OFF_Y = 4 };
/** The nodes of a boss: the picture and the four sides of its frame. */
enum { BOSS_PIECES = 5, SIDES = 2 };

/** The half size of each look in cells. */
static const struct {
    float w, h;
} k_half[] = {[TRIAL_MAP_ROOM] = {8.0f, 6.0f}, [TRIAL_MAP_SIDE_ROOM] = {4.0f, 4.0f}, [TRIAL_MAP_BOSS] = {10.5f, 15.0f},
              [TRIAL_MAP_MINI_BOSS] = {8.0f, 11.0f}};

/** The sloped wires of the archive, each from corner to corner of its picture: those that fall to the right, then those that rise. */
static const struct Slope {
    const char *key;
    float w, h;
    bool rises;
} k_slopes[] = {{"0040", 35, 32, false}, {"0064", 34, 17, false}, {"0066", 35, 15, false}, {"0017", 35, 72, true},
                {"0018", 35, 58, true},  {"0039", 35, 42, true},  {"0050", 34, 30, true},  {"0065", 35, 17, true},
                {"0076", 35, 14, true}};

/** Where the camera and the edge of the fog stand and where they glide to, in floors. */
static struct {
    uint64_t climb;
    struct Pane pane;
    bool stands; /* a strip was built since the start of the game */
    float camera, fog;
    float camera_aim, fog_aim;
    float follow, low, high; /* the floor the camera has under the cursor, and the lowest and the highest one of a peek */
    int peek;
} s_view = {.pane = {19.0f, 201.0f}};

/** A place on the page. */
typedef struct Point {
    float x, y;
} Point;

/**
 * Holds a number between two others.
 * @param value The number.
 * @param low The least it may be.
 * @param high The most it may be.
 * @return The number between them.
 */
static float held(float value, float low, float high) {
    return fminf(fmaxf(value, low), high);
}

/**
 * Finds the row of cells of a floor as the camera stands.
 * @param floor The floor.
 * @return The row of cells.
 */
static float floor_y(float floor) {
    return s_view.pane.foot - FLOOR_UP - FLOOR_STEP * (floor - s_view.camera);
}

/**
 * Finds the middle of a room. A room that is no boss stands a little off its place, always by the same.
 * @param room The room.
 * @return The place.
 */
static Point middle_of(const TrialMapRoom *room) {
    Point at = {COLUMN_X + COLUMN_STEP * (float)room->column, floor_y((float)room->floor)};
    if (room->look == TRIAL_MAP_ROOM || room->look == TRIAL_MAP_SIDE_ROOM) {
        /* A multiplicative hash: the high bits of the product scatter numbers that follow each other. */
        const uint32_t hash = ((uint32_t)room->number + 1U) * UINT32_C(2654435761);
        at.x += (float)((int)(hash >> 24U) % (2 * OFF_X + 1) - OFF_X);
        at.y += (float)((int)(hash >> 16U & 0xFFU) % (2 * OFF_Y + 1) - OFF_Y);
    }
    return at;
}

/**
 * The pane of the strip, whose upper end is the edge of the fog once that comes into view.
 * @return The pane.
 */
static MwuiSoft pane(void) {
    const float edge = floor_y(s_view.fog + FOG_EDGE);
    return (MwuiSoft){held(edge, s_view.pane.top, s_view.pane.foot - 2.0f * PANE_SOFT), s_view.pane.foot, PANE_SOFT};
}

/**
 * Tells whether a box shows between the ends of the pane.
 * @param top The upper end of the box.
 * @param bottom The lower end of the box.
 * @return True when it is so.
 */
static bool in_view(float top, float bottom) {
    const MwuiSoft ends = pane();
    return bottom > ends.top && top < ends.bottom;
}

/**
 * Finds the alpha a room rests at.
 * @param stage How far the room is.
 * @return The alpha.
 */
static int alpha_of(TrialStage stage) {
    if (stage == TRIAL_STAGE_PENDING) {
        return TRIAL_MAP_ALPHA_OPEN;
    }
    return stage == TRIAL_STAGE_FINISHED ? TRIAL_MAP_ALPHA_CLEARED : TRIAL_MAP_ALPHA_DIM;
}

/**
 * Finds the row id of a room, 0 for none.
 * @param number The number of the room, below 0 for none.
 * @return The id.
 */
static int row_of(int32_t number) {
    return number >= 0 ? TRIALS_ID_ROOM_FIRST + number : 0;
}

/**
 * Builds a picture of the strip.
 * @param key The key of the picture.
 * @param cells Its box.
 * @param alpha Its alpha.
 * @return The node.
 */
static MwuiNode picture(const char *key, MwuiCells cells, int alpha) {
    return (MwuiNode){.kind = MWUI_IMAGE, .text_key = key, .fit = MWUI_FIT_STRETCH, .alpha = alpha, .cells = cells,
                      .soft = pane()};
}

/**
 * Goes from the middle of a room towards another place to the edge of the room.
 * @param room The room.
 * @param from Its middle.
 * @param to The other place.
 * @return The place on the edge.
 */
static Point edge_of(const TrialMapRoom *room, Point from, Point to) {
    const float dx = to.x - from.x, dy = to.y - from.y;
    const float w = k_half[room->look].w, h = k_half[room->look].h;
    float share = 1.0f;
    if (room->look == TRIAL_MAP_ROOM || room->look == TRIAL_MAP_SIDE_ROOM) {
        const float reach = sqrtf(dx * dx / (w * w) + dy * dy / (h * h));
        share = reach > 0.0f ? 1.0f / reach : 0.0f;
    } else {
        const float across = dx != 0.0f ? w / fabsf(dx) : 1.0f;
        const float up = dy != 0.0f ? h / fabsf(dy) : 1.0f;
        share = fminf(across, up);
    }
    share = fminf(share, 0.5f);
    return (Point){from.x + dx * share, from.y + dy * share};
}

/**
 * Draws a line as one picture of the archive: a bar, an upright or the sloped wire that leans most like it. The wire is cut to the
 * length of the line, so it keeps its width.
 * @param a One end.
 * @param b The other end.
 * @param alpha The draw alpha.
 * @return The node.
 */
static MwuiNode line(Point a, Point b, int alpha) {
    const float x = fminf(a.x, b.x), y = fminf(a.y, b.y), w = fabsf(a.x - b.x), h = fabsf(a.y - b.y);
    constexpr float WIDTH = 3.0f;
    if (h < WIDTH) {
        return picture(UI_ART_LINK_BAR, (MwuiCells){x, y + 0.5f * (h - WIDTH), fmaxf(w, 1.0f), WIDTH}, alpha);
    }
    if (w < WIDTH) {
        return picture(UI_ART_LINK_UPRIGHT, (MwuiCells){x + 0.5f * (w - WIDTH), y, WIDTH, h}, alpha);
    }
    const bool rises = (b.x - a.x) * (b.y - a.y) < 0.0f;
    const struct Slope *best = nullptr;
    float off = 0.0f;
    for (size_t i = 0; i < sizeof k_slopes / sizeof k_slopes[0]; i++) {
        const float turn = fabsf(logf(h / w) - logf(k_slopes[i].h / k_slopes[i].w));
        const bool nearer = best == nullptr || turn < off;
        if (nearer && k_slopes[i].rises == rises) {
            best = &k_slopes[i];
            off = turn;
        }
    }
    const float lean = best->h / best->w;
    const float part_w = fminf(best->w, sqrtf(w * h / lean)), part_h = part_w * lean;
    MwuiNode node = picture(best->key, (MwuiCells){x, y, w, h}, alpha);
    /* A wire that rises runs through the lower left corner of its picture, one that falls through the upper left. */
    node.part = (MwuiCells){0.0f, best->rises ? best->h - part_h : 0.0f, part_w, part_h};
    return node;
}

/**
 * Draws the links between rooms out of the fog. One that leads into it ends at its edge.
 * @param map The strip.
 * @return The page.
 */
static MwuiNode build_links(const TrialMap *map) {
    static MwuiNode nodes[TRIAL_MAP_LINKS];
    int count = 0;
    for (int i = 0; i < map->links; i++) {
        const TrialMapRoom *from = &map->room[map->link[i].from], *to = &map->room[map->link[i].to];
        if (from->stage == TRIAL_STAGE_HIDDEN) {
            continue;
        }
        const Point a = middle_of(from), b = middle_of(to);
        const Point start = edge_of(from, a, b), end = edge_of(to, b, a);
        if (in_view(fminf(start.y, end.y) - 2.0f, fmaxf(start.y, end.y) + 2.0f)) {
            const int one = alpha_of(from->stage), other = alpha_of(to->stage);
            nodes[count++] = line(start, end, one < other ? one : other);
        }
    }
    return (MwuiNode){.kind = MWUI_PAGE, .children = nodes, .child_count = count};
}

/**
 * Draws the portrait of a boss in its frame.
 * @param out Receives BOSS_PIECES nodes.
 * @param room The room.
 * @param key The picture of the portrait, which outlives the nodes.
 */
static void add_boss(MwuiNode out[BOSS_PIECES], const TrialMapRoom *room, const char *key) {
    constexpr float RIM = 2.0f;
    const Point at = middle_of(room);
    const float w = k_half[room->look].w, h = k_half[room->look].h;
    const int alpha = alpha_of(room->stage);

    out[0] = picture(key, (MwuiCells){at.x - w + RIM, at.y - h + RIM, 2.0f * (w - RIM), 2.0f * (h - RIM)}, alpha);
    out[0].fit = MWUI_FIT_COVER;
    for (int i = 0; i < SIDES; i++) {
        const float x = i == 0 ? at.x - w : at.x + w - RIM;
        const float y = i == 0 ? at.y - h : at.y + h - RIM;
        out[1 + i] = picture(UI_ART_LINK_BAR, (MwuiCells){at.x - w, y, 2.0f * w, RIM}, alpha);
        out[3 + i] = picture(UI_ART_LINK_UPRIGHT, (MwuiCells){x, at.y - h + RIM, RIM, 2.0f * (h - RIM)}, alpha);
    }
}

/**
 * Draws the rooms out of the fog.
 * @param map The strip.
 * @return The page.
 */
static MwuiNode build_rooms(const TrialMap *map) {
    static MwuiNode nodes[TRIAL_MAP_ROOMS * BOSS_PIECES];
    static char keys[TRIAL_MAP_ROOMS][16];
    int count = 0;
    for (int i = 0; i < map->rooms; i++) {
        const TrialMapRoom *room = &map->room[i];
        const Point at = middle_of(room);
        const float w = k_half[room->look].w, h = k_half[room->look].h;
        const int alpha = alpha_of(room->stage);
        if (room->stage == TRIAL_STAGE_HIDDEN || !in_view(at.y - h, at.y + h)) {
            continue;
        }
        if (room->look == TRIAL_MAP_BOSS || room->look == TRIAL_MAP_MINI_BOSS) {
            UI_PortraitKey(room->portrait, keys[i]);
            add_boss(&nodes[count], room, keys[i]);
            count += BOSS_PIECES;
        } else if (room->look == TRIAL_MAP_SIDE_ROOM) {
            nodes[count++] = picture(UI_ART_LINK_RING, (MwuiCells){at.x - w, at.y - h, 2.0f * w, 2.0f * h}, alpha);
        } else {
            nodes[count++] = picture(UI_ART_LINK_LEFT, (MwuiCells){at.x - w, at.y - h, w, 2.0f * h}, alpha);
            nodes[count++] = picture(UI_ART_LINK_RIGHT, (MwuiCells){at.x, at.y - h, w, 2.0f * h}, alpha);
        }
    }
    return (MwuiNode){.kind = MWUI_PAGE, .children = nodes, .child_count = count};
}

/**
 * Finds the shape of the mark of a room.
 * @param room The room.
 * @return MWUI_MARK_FRAME for a portrait, else MWUI_MARK_RING.
 */
static MwuiMark mark_of(const TrialMapRoom *room) {
    return room->look == TRIAL_MAP_BOSS || room->look == TRIAL_MAP_MINI_BOSS ? MWUI_MARK_FRAME : MWUI_MARK_RING;
}

/**
 * Lays a mark over every room in view that is open or cleared. An open one has the id of its row.
 * @param map The strip.
 * @return The page.
 */
static MwuiNode build_marks(const TrialMap *map) {
    static MwuiNode nodes[TRIAL_MAP_ROOMS];
    int count = 0;
    for (int i = 0; i < map->rooms; i++) {
        const TrialMapRoom *room = &map->room[i];
        const Point at = middle_of(room);
        const float w = k_half[room->look].w, h = k_half[room->look].h;
        const bool cleared = room->stage == TRIAL_STAGE_FINISHED, open = room->stage == TRIAL_STAGE_PENDING;
        const bool marked = cleared || open;
        if (marked && in_view(at.y - h, at.y + h)) {
            nodes[count++] = (MwuiNode){.kind = MWUI_MARK, .id = open ? row_of(room->number) : 0, .mark = mark_of(room), .done = cleared,
                                        .cells = {at.x - w, at.y - h, 2.0f * w, 2.0f * h}, .soft = pane()};
        }
    }
    return (MwuiNode){.kind = MWUI_PAGE, .children = nodes, .child_count = count};
}

/**
 * Gives every open room a row. One out of view keeps a row with no area, so the cursor can go to it. Up with no open room that way
 * peeks, and during a peek it always does. Down brings a camera that peeks up back, and with no open room that way it goes to the
 * steel bar under the map.
 * @param map The strip.
 * @return The page.
 */
static MwuiNode build_rows(const TrialMap *map) {
    static MwuiNode nodes[TRIAL_MAP_ROOMS + 2];
    static MwuiStep steps[TRIAL_MAP_ROOMS];
    const MwuiSoft ends = pane();
    int count = 0;
    for (int i = 0; i < map->rooms; i++) {
        const TrialMapRoom *room = &map->room[i];
        if (room->stage != TRIAL_STAGE_PENDING) {
            continue;
        }
        const Point at = middle_of(room);
        const float w = k_half[room->look].w, h = k_half[room->look].h;
        const bool shown = at.y > ends.top && at.y < ends.bottom;
        steps[i] = (MwuiStep){.right = row_of(room->next[0]), .left = row_of(room->next[1]), .up = TRIALS_ID_PEEK_UP,
                              .down = TRIALS_ID_LOADOUT};
        if (s_view.peek == 0 && room->next[2] >= 0) {
            steps[i].up = row_of(room->next[2]);
        }
        if (s_view.peek > 0) {
            steps[i].down = TRIALS_ID_PEEK_DOWN;
        } else if (room->next[3] >= 0) {
            steps[i].down = row_of(room->next[3]);
        }
        nodes[count++] = (MwuiNode){.kind = MWUI_BUTTON, .id = row_of(room->number), .bare = 1, .wheels = 1,
                                    .press = MWUI_PRESS_PICKS, .snap = TRIAL_SNAP, .step = &steps[i],
                                    .cells = shown ? (MwuiCells){at.x - w, at.y - h, 2.0f * w, 2.0f * h}
                                                   : (MwuiCells){at.x, held(at.y, ends.top, ends.bottom), 0.0f, 0.0f}};
    }
    nodes[count++] = (MwuiNode){.kind = MWUI_BUTTON, .id = TRIALS_ID_PEEK_UP, .bare = 1, .cells = {COLUMN_X, s_view.pane.top, 0.0f, 0.0f}};
    nodes[count++] =
        (MwuiNode){.kind = MWUI_BUTTON, .id = TRIALS_ID_PEEK_DOWN, .bare = 1, .cells = {COLUMN_X, s_view.pane.foot, 0.0f, 0.0f}};
    return (MwuiNode){.kind = MWUI_PAGE, .children = nodes, .child_count = count};
}

/** Aims the camera at the cursor and the peek. */
static void aim(void) {
    s_view.camera_aim = held(s_view.follow + (float)s_view.peek, s_view.low, s_view.high);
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
    s_view.low = (float)map->bottom;
    s_view.high = fmaxf((float)map->frontier, s_view.low);
    s_view.follow = held(focus - FLOORS_UNDER, s_view.low, s_view.high);
    s_view.fog_aim = (float)map->frontier + SIGHT_FLOORS;
    if (!s_view.stands || s_view.climb != map->climb) {
        s_view.stands = true;
        s_view.climb = map->climb;
        s_view.peek = 0;
        s_view.camera = s_view.follow;
        s_view.fog = s_view.fog_aim;
    }
    aim();
}

/**
 * Builds the strip as the camera sees it now and aims the camera at the room under the cursor.
 * @param map The rooms and links.
 * @param pages Receives the pages, whose nodes are valid until the next build.
 * @return The id of the row to focus.
 */
int TrialMap_Build(const TrialMap *map, MwuiNode pages[TRIAL_MAP_PAGES]) {
    s_view.pane = k_panes[map->barred];
    take_strip(map);
    pages[0] = build_links(map);
    pages[1] = build_rooms(map);
    pages[2] = build_rows(map);
    pages[3] = build_marks(map);
    return row_of(map->focus);
}

/**
 * Moves the camera off the room under the cursor by floors. It stays between the bottom of the strip and the fog.
 * @param floors How many, below zero for down.
 */
void TrialMap_Peek(int floors) {
    const int before = s_view.peek;
    s_view.peek += floors;
    const float asked = s_view.follow + (float)s_view.peek;
    if (asked < s_view.low || asked > s_view.high) {
        s_view.peek = before; /* the end of the strip, or the fog */
    }
    aim();
}

/** Brings the camera back to the room under the cursor. */
void TrialMap_EndPeek(void) {
    s_view.peek = 0;
    aim();
}

/**
 * Glides a number towards where it is aimed.
 * @param at The number.
 * @param to Where it goes.
 * @param share The part of the way left that this step takes.
 * @return True when it moved.
 */
static bool glide(float *at, float to, float share) {
    if (*at == to) {
        return false;
    }
    *at += (to - *at) * share;
    if (fabsf(to - *at) < STANDS) {
        *at = to;
    }
    return true;
}

/**
 * Moves the camera and the fog by a time and builds the map again while they move.
 * @param seconds Length of the step.
 * @return MOTECH_OK, or the refusal of the refresh.
 */
int TrialMap_Step(double seconds) {
    const int top = UI_ScreenTop(UI_LAYER_MENU);
    if (!s_view.stands || top != TRIALS_OWNER_CATALOG || !UI_SceneSettled(UI_LAYER_MENU)) {
        return MOTECH_OK; /* the strip moves once the doors of the page have shut */
    }
    const float share = 1.0f - expf(-GLIDE * (float)seconds);
    const bool camera = glide(&s_view.camera, s_view.camera_aim, share), fog = glide(&s_view.fog, s_view.fog_aim, share);
    return camera || fog ? UI_ScreenRefresh(top) : MOTECH_OK;
}
