/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The mission tree of the Trials as a map of map_graph.h: where its stages stand on page 10 of the menu resource archive, in cells
 * of the menu grid, and the corners of the 64 ways between them.
 */
#include "ui/screens/trial_tree.h"

#include <stddef.h>
#include <stdio.h>

#include "ui/screens/map_graph.h"

/** A stage: its middle and its look. */
typedef struct TreeStage {
    float x, y;
    MapLook look;
    const char *portrait; /* of a boss */
} TreeStage;

#define WIDE(x, y) {(x), (y), MAP_LOOK_WIDE_RING, nullptr}
#define RING(x, y) {(x), (y), MAP_LOOK_RING, nullptr}
#define BOSS(x, y, key) {(x), (y), MAP_LOOK_PORTRAIT, (key)}

static const TreeStage k_stages[TRIALS_LEVEL_COUNT] = {
    WIDE(205, 192),   RING(227, 185),         WIDE(205, 178),   RING(184, 171),         BOSS(204.5f, 152.5f, "0055"), WIDE(227, 136),
    WIDE(227, 122),   WIDE(227, 108),         RING(227, 89),    BOSS(204.5f, 71.5f, "0056"), WIDE(184, 108),          WIDE(184, 122),
    WIDE(184, 136),   RING(205, 129),         RING(205, 116),   WIDE(249, 78),          WIDE(249, 64),                RING(227, 64),
    RING(227, 43),    WIDE(249, 50),          WIDE(249, 36),    RING(227, 25),          BOSS(204.5f, 37.5f, "0054"),  WIDE(161, 55),
    RING(184, 43),    RING(184, 64),          WIDE(161, 69),    RING(184, 89),          RING(161, 122),               WIDE(161, 155),
    RING(123, 155),   WIDE(123, 122),         WIDE(123, 97),    WIDE(123, 83),          WIDE(123, 69),                BOSS(122.5f, 38.5f, "0057"),
};

/** A straight way. */
#define WAY(a, b) {.from = (a), .to = (b)}

/** The ways, each straight or round its corners. */
static const MapLink k_links[] = {
    WAY(0, 1),
    WAY(0, 2),
    WAY(1, 2),
    WAY(2, 3),
    WAY(2, 4),
    {3, 4, 2, {{184, 160.5f}, {192.5f, 160.5f}}},
    {4, 29, 1, {{192.5f, 155}}},
    WAY(4, 13),
    {4, 5, 1, {{227, 148.5f}}},
    WAY(5, 13),
    WAY(5, 6),
    WAY(6, 14),
    WAY(6, 7),
    {7, 9, 1, {{209, 97.5f}}},
    WAY(7, 8),
    {8, 9, 1, {{216.5f, 89}}},
    {9, 27, 1, {{192.5f, 89}}},
    {9, 15, 1, {{216.5f, 78}}},
    {10, 28, 2, {{165, 114.5f}, {161, 114.5f}}},
    WAY(10, 27),
    {10, 9, 1, {{200, 97.5f}}},
    WAY(11, 28),
    WAY(11, 10),
    WAY(11, 14),
    {12, 28, 2, {{166, 129}, {161, 129}}},
    WAY(12, 11),
    WAY(12, 13),
    WAY(13, 11),
    WAY(13, 14),
    WAY(13, 6),
    WAY(14, 10),
    WAY(14, 9),
    WAY(14, 7),
    {15, 17, 2, {{231, 70.5f}, {227, 70.5f}}},
    WAY(15, 16),
    WAY(16, 17),
    WAY(16, 19),
    {17, 18, 2, {{219.5f, 64}, {219.5f, 43}}},
    {17, 19, 2, {{227, 56.5f}, {231, 56.5f}}},
    WAY(18, 20),
    WAY(19, 18),
    WAY(19, 20),
    {20, 21, 1, {{249, 25}}},
    {20, 22, 1, {{216.5f, 36}}},
    {21, 22, 1, {{216.5f, 25}}},
    {22, 23, 1, {{161, 25}}},
    {22, 24, 1, {{184, 34.5f}}},
    WAY(23, 26),
    WAY(23, 25),
    {24, 23, 2, {{184, 49}, {180, 49}}},
    {24, 25, 2, {{189.5f, 43}, {189.5f, 64}}},
    WAY(25, 26),
    WAY(25, 27),
    {26, 27, 2, {{161, 79.5f}, {170, 79.5f}}},
    {27, 28, 3, {{169, 96.5f}, {146.5f, 96.5f}, {146.5f, 113}}},
    {27, 31, 2, {{142.5f, 89}, {142.5f, 113}}},
    WAY(28, 31),
    WAY(29, 30),
    {29, 31, 3, {{161, 136.5f}, {149, 129.5f}, {141, 129.5f}}},
    WAY(30, 31),
    WAY(31, 32),
    WAY(32, 33),
    WAY(33, 34),
    WAY(34, 35),
};
enum { LINKS = sizeof k_links / sizeof k_links[0] };

/**
 * Places a point of the tree of two fighters, which is smaller and stands between their bar and the foot of the glass.
 * @param at The point on the tree of one.
 * @return The point.
 */
static MapPoint under_bar(MapPoint at) {
    /* The middle and the top of the tree of one, and where they come to stand. */
    static constexpr float MIDDLE = 184.5f, TOP = 22.0f, TO_MIDDLE = 183.0f, TO_TOP = 66.5f;
    return (MapPoint){TO_MIDDLE + (at.x - MIDDLE) * TRIAL_TREE_PAIR_SIZE, TO_TOP + (at.y - TOP) * TRIAL_TREE_PAIR_SIZE};
}

/** Finds the light of a stage, 0 for a hidden one. */
static int light_of(TrialStage stage) {
    static const int lights[] = {[TRIAL_STAGE_HIDDEN] = 0, [TRIAL_STAGE_SHUT] = MAP_ALPHA_SHUT, [TRIAL_STAGE_PENDING] = MAP_ALPHA_OPEN,
                                 [TRIAL_STAGE_FINISHED] = MAP_ALPHA_DONE};
    return lights[stage];
}

/** Names the row of a neighbour, 0 for none. */
static int row_of(int trial) {
    return trial >= 0 && trial < TRIALS_LEVEL_COUNT ? TRIALS_ID_LEVEL_FIRST + trial : 0;
}

void TrialTree_Build(const TrialsCatalog *catalog, MwuiNode pages[TRIAL_TREE_PAGES]) {
    static_assert((int)TRIAL_TREE_PAGES == (int)MAP_PAGES, "the tree has the pages of a map");
    static MwuiNode nodes[TRIALS_LEVEL_COUNT * MAP_PLACE_NODES + LINKS * MAP_LINK_NODES];
    static MwuiStep steps[TRIALS_LEVEL_COUNT];
    MapPlace places[TRIALS_LEVEL_COUNT];
    MapLink links[LINKS];
    const bool pair = catalog->fighters == TRIALS_FIGHTERS;

    for (int i = 0; i < TRIALS_LEVEL_COUNT; i++) {
        const TrialNeighbours *next = &catalog->next[i];
        const MapPoint alone = {k_stages[i].x, k_stages[i].y};
        const MapPoint at = pair ? under_bar(alone) : alone;
        const bool open = catalog->stage[i] >= TRIAL_STAGE_PENDING;
        steps[i] = (MwuiStep){row_of(next->right), row_of(next->left), row_of(next->up), row_of(next->down)};
        places[i] = (MapPlace){.at = at, .look = k_stages[i].look, .portrait = k_stages[i].portrait,
                               .alpha = light_of(catalog->stage[i]), .row = open ? row_of(i) : 0,
                               .done = catalog->stage[i] == TRIAL_STAGE_FINISHED, .step = &steps[i]};
    }
    for (int i = 0; i < LINKS; i++) {
        links[i] = k_links[i];
        for (int k = 0; pair && k < links[i].corners; k++) {
            links[i].corner[k] = under_bar(links[i].corner[k]);
        }
    }
    const MapGraph map = {.place = places, .places = TRIALS_LEVEL_COUNT, .link = links, .links = LINKS, .size = pair ? TRIAL_TREE_PAIR_SIZE : 1.0f};
    if (!MapGraph_Build(&map, nodes, sizeof nodes / sizeof nodes[0], pages)) {
        (void)fprintf(stderr, "trials: the mission tree does not fit its nodes\n");
    }
}
