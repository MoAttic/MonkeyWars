/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The mission tree of the Trials. Every box is in cells of the menu grid, read from page 10 of the menu resource
 * archive, and every link from the cartridge's table of linked stages.
 */
#include "ui/screens/trial_tree.h"

#include <stddef.h>
#include <stdint.h>

#include "ui/archive_art.h"

/** One picture of a stage or of a link: the archive record and its box. */
typedef struct TreePiece {
    uint8_t art;
    int16_t x, y, w, h;
} TreePiece;

/** A stage: the box that takes the cursor and its pictures. */
typedef struct TreeStage {
    MwuiCells box;
    int16_t first, count;
} TreeStage;

/** A link: the two stages it joins and its pictures. */
typedef struct TreeLink {
    uint8_t from, to;
    int16_t first, count;
} TreeLink;

/** The records of the pictures. A link's two bends each come in a pair, one for each way they lean. */
enum {
    ART_BOSS_LAST = 57,
    ART_BOSS_TOP = 54,
    ART_BOSS_LOW = 55,
    ART_BOSS_MIDDLE = 56,
    ART_BEND_DOWN = 188,
    ART_CHAIN_LEFT = 189,
    ART_BEND_UP = 191,
    ART_CHAIN_RIGHT = 192,
    ART_RING = 197,
    ART_UPRIGHT = 198,
    ART_BAR = 200
};

static const TreePiece k_pieces[] = {
    /* the stages */
    {189, 197, 186, 7, 12}, {192, 206, 186, 7, 12}, {200, 204, 195, 2, 3}, {197, 223, 181, 8, 8}, {189, 197, 172, 7, 12},
    {192, 206, 172, 7, 12}, {197, 180, 167, 8, 8}, {55, 197, 140, 16, 26}, {200, 195, 137, 20, 3}, {200, 195, 165, 20, 3},
    {198, 194, 140, 3, 26}, {198, 212, 140, 3, 26}, {189, 219, 130, 7, 12}, {192, 228, 130, 7, 12}, {189, 219, 116, 7, 12},
    {192, 228, 116, 7, 12}, {189, 219, 102, 7, 12}, {192, 228, 102, 7, 12}, {197, 223, 85, 8, 8}, {56, 197, 59, 16, 26},
    {200, 195, 56, 20, 3}, {200, 195, 84, 20, 3}, {198, 194, 59, 3, 26}, {198, 212, 59, 3, 26}, {189, 176, 102, 7, 12},
    {192, 185, 102, 7, 12}, {189, 176, 116, 7, 12}, {192, 185, 116, 7, 12}, {189, 176, 130, 7, 12}, {192, 185, 130, 7, 12},
    {198, 182, 140, 3, 2}, {197, 201, 125, 8, 8}, {197, 201, 112, 8, 8}, {198, 247, 82, 3, 2}, {189, 241, 72, 7, 12},
    {192, 250, 72, 7, 12}, {189, 241, 58, 7, 12}, {192, 250, 58, 7, 12}, {197, 223, 60, 8, 8}, {197, 223, 39, 8, 8},
    {189, 241, 44, 7, 12}, {192, 250, 44, 7, 12}, {189, 241, 30, 7, 12}, {192, 250, 30, 7, 12}, {197, 223, 21, 8, 8},
    {54, 197, 25, 16, 26}, {200, 195, 22, 20, 3}, {200, 195, 50, 20, 3}, {198, 194, 25, 3, 26}, {198, 212, 25, 3, 26},
    {189, 153, 49, 7, 12}, {192, 162, 49, 7, 12}, {197, 180, 39, 8, 8}, {197, 180, 60, 8, 8}, {189, 153, 63, 7, 12},
    {192, 162, 63, 7, 12}, {197, 180, 85, 8, 8}, {197, 157, 118, 8, 8}, {189, 153, 149, 7, 12}, {192, 162, 149, 7, 12},
    {200, 160, 158, 2, 3}, {197, 119, 151, 8, 8}, {189, 115, 116, 7, 12}, {192, 124, 116, 7, 12}, {189, 115, 91, 7, 12},
    {192, 124, 91, 7, 12}, {189, 115, 77, 7, 12}, {192, 124, 77, 7, 12}, {189, 115, 63, 7, 12}, {192, 124, 63, 7, 12},
    {200, 113, 23, 20, 3}, {200, 113, 51, 20, 3}, {198, 112, 26, 3, 26}, {198, 130, 26, 3, 26}, {57, 115, 26, 16, 26},
    /* the links */
    {191, 212, 185, 12, 8}, {198, 203, 182, 3, 6}, {188, 212, 177, 12, 8}, {188, 187, 171, 12, 8}, {198, 203, 169, 3, 5},
    {198, 182, 162, 3, 5}, {200, 183, 159, 9, 3}, {198, 191, 159, 3, 4}, {200, 169, 153, 23, 3}, {198, 191, 153, 3, 4},
    {198, 203, 133, 3, 4}, {198, 225, 140, 3, 8}, {200, 218, 147, 10, 3}, {198, 215, 147, 3, 4}, {188, 209, 129, 12, 8},
    {198, 225, 126, 3, 6}, {188, 208, 115, 12, 8}, {198, 225, 112, 3, 6}, {188, 209, 97, 12, 8}, {198, 205, 90, 4, 9},
    {200, 207, 87, 4, 3}, {198, 225, 93, 3, 11}, {200, 218, 87, 5, 3}, {198, 215, 85, 3, 5}, {200, 188, 87, 4, 3},
    {198, 191, 85, 3, 5}, {200, 218, 76, 23, 3}, {198, 215, 76, 3, 4}, {191, 165, 108, 12, 8}, {198, 159, 114, 3, 4},
    {200, 162, 113, 3, 3}, {198, 182, 93, 3, 11}, {191, 189, 97, 12, 8}, {198, 200, 90, 3, 9}, {200, 199, 87, 4, 3},
    {200, 165, 120, 11, 3}, {198, 182, 112, 3, 6}, {191, 190, 115, 12, 8}, {188, 166, 128, 12, 8}, {198, 159, 125, 3, 5},
    {200, 162, 127, 4, 3}, {198, 182, 126, 3, 6}, {191, 190, 129, 12, 8}, {188, 190, 122, 12, 8}, {198, 203, 120, 3, 5},
    {191, 208, 121, 12, 8}, {188, 190, 107, 12, 8}, {198, 203, 88, 3, 24}, {191, 208, 107, 12, 8}, {188, 231, 70, 12, 8},
    {198, 225, 67, 3, 5}, {200, 228, 69, 3, 3}, {198, 247, 68, 3, 6}, {200, 231, 62, 10, 3}, {198, 247, 54, 3, 6},
    {198, 218, 42, 3, 23}, {200, 221, 62, 2, 3}, {200, 221, 41, 2, 3}, {191, 230, 50, 12, 8}, {198, 225, 56, 3, 4},
    {200, 228, 55, 2, 3}, {191, 229, 36, 12, 8}, {188, 230, 43, 12, 8}, {198, 247, 40, 3, 6}, {198, 247, 26, 3, 6},
    {200, 231, 23, 19, 3}, {200, 218, 33, 24, 3}, {198, 215, 33, 3, 4}, {200, 218, 23, 6, 3}, {198, 215, 23, 3, 4},
    {198, 159, 24, 3, 27}, {200, 162, 23, 30, 3}, {198, 191, 23, 3, 4}, {200, 183, 33, 9, 3}, {198, 182, 36, 3, 3},
    {198, 191, 33, 3, 4}, {198, 159, 59, 3, 6}, {188, 168, 55, 12, 8}, {191, 168, 48, 12, 8}, {200, 180, 47, 5, 3},
    {198, 182, 47, 3, 3}, {200, 187, 41, 2, 3}, {198, 188, 42, 3, 23}, {200, 187, 62, 2, 3}, {191, 168, 63, 12, 8},
    {198, 182, 68, 3, 17}, {198, 159, 73, 3, 8}, {200, 162, 78, 8, 3}, {188, 170, 79, 12, 8}, {188, 148, 112, 12, 8},
    {200, 146, 95, 23, 3}, {198, 145, 98, 3, 16}, {191, 169, 90, 12, 8}, {191, 130, 112, 12, 8}, {200, 144, 87, 36, 3},
    {198, 141, 88, 3, 26}, {200, 131, 120, 26, 3}, {200, 127, 153, 27, 3}, {188, 129, 123, 12, 8}, {200, 141, 128, 8, 3},
    {188, 149, 129, 12, 8}, {198, 159, 136, 3, 15}, {198, 121, 126, 3, 25}, {198, 121, 101, 3, 17}, {198, 121, 87, 3, 6},
    {198, 121, 73, 3, 6}, {198, 121, 55, 3, 10},
};
enum { PIECE_COUNT = sizeof k_pieces / sizeof k_pieces[0], STAGE_PIECES = 75, LINK_PIECES = PIECE_COUNT - STAGE_PIECES };

static const TreeStage k_stages[TRIALS_LEVEL_COUNT] = {
    {{197, 186, 16, 12}, 0, 3},  {{223, 181, 8, 8}, 3, 1},    {{197, 172, 16, 12}, 4, 2},  {{180, 167, 8, 8}, 6, 1},
    {{194, 137, 21, 31}, 7, 5},  {{219, 130, 16, 12}, 12, 2}, {{219, 116, 16, 12}, 14, 2}, {{219, 102, 16, 12}, 16, 2},
    {{223, 85, 8, 8}, 18, 1},    {{194, 56, 21, 31}, 19, 5},  {{176, 102, 16, 12}, 24, 2}, {{176, 116, 16, 12}, 26, 2},
    {{176, 130, 16, 12}, 28, 3}, {{201, 125, 8, 8}, 31, 1},   {{201, 112, 8, 8}, 32, 1},   {{241, 72, 16, 12}, 33, 3},
    {{241, 58, 16, 12}, 36, 2},  {{223, 60, 8, 8}, 38, 1},    {{223, 39, 8, 8}, 39, 1},    {{241, 44, 16, 12}, 40, 2},
    {{241, 30, 16, 12}, 42, 2},  {{223, 21, 8, 8}, 44, 1},    {{194, 22, 21, 31}, 45, 5},  {{153, 49, 16, 12}, 50, 2},
    {{180, 39, 8, 8}, 52, 1},    {{180, 60, 8, 8}, 53, 1},    {{153, 63, 16, 12}, 54, 2},  {{180, 85, 8, 8}, 56, 1},
    {{157, 118, 8, 8}, 57, 1},   {{153, 149, 16, 12}, 58, 3}, {{119, 151, 8, 8}, 61, 1},   {{115, 116, 16, 12}, 62, 2},
    {{115, 91, 16, 12}, 64, 2},  {{115, 77, 16, 12}, 66, 2},  {{115, 63, 16, 12}, 68, 2},  {{112, 23, 21, 31}, 70, 5},
};

static const TreeLink k_links[] = {
    {0, 1, 75, 1},    {0, 2, 76, 1},    {1, 2, 77, 1},    {2, 3, 78, 1},    {2, 4, 79, 1},    {3, 4, 80, 3},
    {4, 29, 83, 2},   {4, 13, 85, 1},   {4, 5, 86, 3},    {5, 13, 89, 1},   {5, 6, 90, 1},    {6, 14, 91, 1},
    {6, 7, 92, 1},    {7, 9, 93, 3},    {7, 8, 96, 1},    {8, 9, 97, 2},    {9, 27, 99, 2},   {9, 15, 101, 2},
    {10, 28, 103, 3}, {10, 27, 106, 1}, {10, 9, 107, 3},  {11, 28, 110, 1}, {11, 10, 111, 1}, {11, 14, 112, 1},
    {12, 28, 113, 3}, {12, 11, 116, 1}, {12, 13, 117, 1}, {13, 11, 118, 1}, {13, 14, 119, 1}, {13, 6, 120, 1},
    {14, 10, 121, 1}, {14, 9, 122, 1},  {14, 7, 123, 1},  {15, 17, 124, 3}, {15, 16, 127, 1}, {16, 17, 128, 1},
    {16, 19, 129, 1}, {17, 18, 130, 3}, {17, 19, 133, 3}, {18, 20, 136, 1}, {19, 18, 137, 1}, {19, 20, 138, 1},
    {20, 21, 139, 2}, {20, 22, 141, 2}, {21, 22, 143, 2}, {22, 23, 145, 3}, {22, 24, 148, 3}, {23, 26, 151, 1},
    {23, 25, 152, 1}, {24, 23, 153, 3}, {24, 25, 156, 3}, {25, 26, 159, 1}, {25, 27, 160, 1}, {26, 27, 161, 3},
    {27, 28, 164, 4}, {27, 31, 168, 3}, {28, 31, 171, 1}, {29, 30, 172, 1}, {29, 31, 173, 4}, {30, 31, 177, 1},
    {31, 32, 178, 1}, {32, 33, 179, 1}, {33, 34, 180, 1}, {34, 35, 181, 1},
};

/**
 * Names the picture of an archive record the tree draws.
 * @param art The record.
 * @return The image key, or nullptr for a record the tree does not use, which the scene reports as a missing picture.
 */
static const char *art_key(int art) {
    switch (art) {
    case ART_BOSS_TOP: return "0054";
    case ART_BOSS_LOW: return "0055";
    case ART_BOSS_MIDDLE: return "0056";
    case ART_BOSS_LAST: return "0057";
    case ART_BEND_DOWN: return "0188";
    case ART_CHAIN_LEFT: return UI_ART_LINK_LEFT;
    case ART_BEND_UP: return "0191";
    case ART_CHAIN_RIGHT: return UI_ART_LINK_RIGHT;
    case ART_RING: return UI_ART_LINK_RING;
    case ART_UPRIGHT: return UI_ART_LINK_UPRIGHT;
    case ART_BAR: return UI_ART_LINK_BAR;
    default: return nullptr;
    }
}

/**
 * Tells whether a stage is a boss, which one of its pictures shows as a portrait.
 * @param stage The stage.
 * @return True for a stage with a portrait.
 */
static bool has_portrait(const TreeStage *stage) {
    for (int i = stage->first; i < stage->first + stage->count; i++) {
        if (k_pieces[i].art >= ART_BOSS_TOP && k_pieces[i].art <= ART_BOSS_LAST) {
            return true;
        }
    }
    return false;
}

/**
 * Finds the alpha a stage rests at.
 * @param stage The stage, not a hidden one.
 * @return The alpha.
 */
static int alpha_of(TrialStage stage) {
    if (stage == TRIAL_STAGE_FINISHED)
        return TRIAL_TREE_ALPHA_FINISHED;
    return stage == TRIAL_STAGE_PENDING ? TRIAL_TREE_ALPHA_PENDING : TRIAL_TREE_ALPHA_SHUT;
}

/**
 * Places a box of the tree of two fighters, which is smaller and stands between their bar and the foot of the glass.
 * @param cells The box on the tree of one.
 * @return The box.
 */
static MwuiCells under_bar(MwuiCells cells) {
    /* The middle and the top of the tree of one, where they come to stand, and the share of its size. */
    static constexpr float MIDDLE = 184.5f, TOP = 22.0f, TO_MIDDLE = 183.0f, TO_TOP = 66.5f, SIZE = 0.815f;
    return (MwuiCells){TO_MIDDLE + (cells.x - MIDDLE) * SIZE, TO_TOP + (cells.y - TOP) * SIZE, cells.w * SIZE, cells.h * SIZE};
}

/**
 * Adds the pictures of a stage or a link.
 * @param out The page.
 * @param count How many nodes the page holds.
 * @param first The first picture.
 * @param pieces The pictures.
 * @param alpha The draw alpha.
 * @param pair True for the tree of two fighters.
 * @return The new count.
 */
static int add_pieces(MwuiNode *out, int count, int first, int pieces, int alpha, bool pair) {
    for (int i = first; i < first + pieces; i++) {
        const TreePiece *piece = &k_pieces[i];
        const MwuiCells cells = {piece->x, piece->y, piece->w, piece->h};
        out[count++] = (MwuiNode){.kind = MWUI_IMAGE, .text_key = art_key(piece->art), .fit = MWUI_FIT_STRETCH, .alpha = alpha,
                                  .cells = pair ? under_bar(cells) : cells};
    }
    return count;
}

/**
 * Names the row of a neighbour.
 * @param trial The trial, negative for none.
 * @return The row id, or 0.
 */
static int row_of(int trial) {
    return trial >= 0 && trial < TRIALS_LEVEL_COUNT ? TRIALS_ID_LEVEL_FIRST + trial : 0;
}

void TrialTree_Build(const TrialsCatalog *catalog, MwuiNode pages[TRIAL_TREE_PAGES]) {
    static MwuiNode links[LINK_PIECES], stages[STAGE_PIECES], rows[TRIALS_LEVEL_COUNT], marks[TRIALS_LEVEL_COUNT];
    static MwuiStep steps[TRIALS_LEVEL_COUNT];
    const bool pair = catalog->fighters == TRIALS_FIGHTERS;
    int link_count = 0, stage_count = 0, row_count = 0;

    for (size_t i = 0; i < sizeof k_links / sizeof k_links[0]; i++) {
        const TrialStage from = catalog->stage[k_links[i].from], to = catalog->stage[k_links[i].to];
        if (from != TRIAL_STAGE_HIDDEN && to != TRIAL_STAGE_HIDDEN) {
            const int near_end = alpha_of(from), far_end = alpha_of(to);
            link_count = add_pieces(links, link_count, k_links[i].first, k_links[i].count,
                                    near_end < far_end ? near_end : far_end, pair);
        }
    }
    for (int i = 0; i < TRIALS_LEVEL_COUNT; i++) {
        const TrialStage stage = catalog->stage[i];
        if (stage == TRIAL_STAGE_HIDDEN) {
            continue;
        }
        stage_count = add_pieces(stages, stage_count, k_stages[i].first, k_stages[i].count, alpha_of(stage), pair);
        if (stage >= TRIAL_STAGE_PENDING) {
            const MwuiCells box = pair ? under_bar(k_stages[i].box) : k_stages[i].box;
            const TrialNeighbours *next = &catalog->next[i];
            steps[i] = (MwuiStep){row_of(next->right), row_of(next->left), row_of(next->up), row_of(next->down)};
            marks[row_count] = (MwuiNode){.kind = MWUI_MARK, .id = row_of(i), .mark = has_portrait(&k_stages[i]) ? MWUI_MARK_FRAME : MWUI_MARK_RING,
                                          .done = stage == TRIAL_STAGE_FINISHED, .cells = box};
            rows[row_count++] = (MwuiNode){.kind = MWUI_BUTTON, .id = row_of(i), .bare = 1, .press = MWUI_PRESS_PICKS,
                                           .snap = TRIAL_SNAP, .step = &steps[i], .cells = box};
        }
    }
    pages[0] = (MwuiNode){.kind = MWUI_PAGE, .children = links, .child_count = link_count};
    pages[1] = (MwuiNode){.kind = MWUI_PAGE, .children = stages, .child_count = stage_count};
    pages[2] = (MwuiNode){.kind = MWUI_PAGE, .children = rows, .child_count = row_count};
    pages[3] = (MwuiNode){.kind = MWUI_PAGE, .children = marks, .child_count = row_count};
}
