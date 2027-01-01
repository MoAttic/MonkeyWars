/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The overlays of a match. See match_overlay.h.
 */
#include "ui/screens/match_overlay.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

#include "ui/screens/notice_page.h"
#include "ui/ui_scene.h"

/** The nodes an overlay has at most: its tint, its first line and two rows. */
enum { OVERLAY_NODES = 4 };

/** The cells of a line in a view as large as the target, and of the space between two lines. */
static const float k_row = 12.0f, k_gap = 2.0f;
/** The cells a line keeps clear on each side of its view. */
static const float k_side = 8.0f;
/** The cells of an answer across: as wide as its bar. */
static const float k_answer = 96.0f;
/** The words keep their size on the target down to a view this share as large, and shrink with the view from there. */
static const float k_same_size = 0.5f;

/** What one view shows. Its scene reads it until the view is set again. */
typedef struct OverlayTree {
    char line[MATCH_OVERLAY_LINE + 1]; /* the mark of literal words, and the words */
    MwuiNode nodes[OVERLAY_NODES];
    MwuiNode root;
} OverlayTree;

static OverlayTree s_tree[UI_SCENE_VIEWS];

/** Every word of an overlay is literal, so no key is ever asked for. */
static const char *no_words(void *user, const char *key) {
    (void)user;
    (void)key;
    return nullptr;
}

/**
 * Finds how many times larger than the menus the words of a view are in it. A view half as large as the target has the words of the
 * whole target, and a smaller one has them as much smaller as it is itself.
 * @param view The view.
 * @return 1 for a view as large as the target, 2 at most.
 */
static float letters_in(const MatchOverlayView *view) {
    const float across = view->box.x1 - view->box.x0, down = view->box.y1 - view->box.y0;
    const float fit = fminf(across / 4.0f, down / 3.0f) / fminf(view->target_w / 4.0f, view->target_h / 3.0f);
    return fminf(1.0f / fit, 1.0f / k_same_size);
}

/**
 * Makes a line of an overlay.
 * @param kind MWUI_LABEL for words, MWUI_BUTTON for a row.
 * @param id Its id.
 * @param key Its words, as a literal key.
 * @param y The cell row it starts at.
 * @param letters How many times larger its words are than those of the menus.
 * @return The node, as wide as its view.
 */
static MwuiNode line_of(MwuiKind kind, int id, const char *key, float y, float letters) {
    return (MwuiNode){.kind = kind,
                      .id = id,
                      .text_key = key,
                      .bare = 1,
                      .fits = 1,
                      .align = MWUI_ALIGN_CENTRE,
                      .letters = letters,
                      .cells = {k_side, y, (float)MWUI_PAGE_COLUMNS - 2.0f * k_side, k_row * letters}};
}

/**
 * Makes an answer: a row the cursor lights with the yellow background of every menu.
 * @param id Its id.
 * @param key Its words, as a literal key.
 * @param y The cell row it starts at.
 * @param letters How many times larger its words are than those of the menus.
 * @return The node, in the middle of its view.
 */
static MwuiNode answer_of(int id, const char *key, float y, float letters) {
    MwuiNode row = line_of(MWUI_BUTTON, id, key, y, letters);
    row.bar = MWUI_BAR_CURSOR;
    row.cells.w = k_answer * letters;
    row.cells.x = ((float)MWUI_PAGE_COLUMNS - row.cells.w) * 0.5f;
    return row;
}

/**
 * Keeps the line of a death in the tree of its view.
 * @param tree The tree.
 * @param line The line.
 * @return False for no line, an empty one or one the tree has no room for.
 */
static bool keep_line(OverlayTree *tree, const char *line) {
    const size_t length = line ? strlen(line) : 0;
    if (length == 0 || length >= MATCH_OVERLAY_LINE)
        return false;
    tree->line[0] = MWUI_LITERAL_PREFIX;
    memcpy(&tree->line[1], line, length + 1);
    return true;
}

/**
 * Builds the tree of an overlay. Its first line stands over the middle of the view and its rows under it.
 * @param tree The tree of the view, whose line is set for a death.
 * @param overlay The overlay.
 * @param letters How many times larger its words are than those of the menus.
 * @return The id of the chosen row, 0 for none.
 */
static int build(OverlayTree *tree, const MatchOverlay *overlay, float letters) {
    const float middle = (float)MWUI_PAGE_ROWS * 0.5f, high = k_row * letters, step = high + k_gap;
    int count = 0, focus = 0;
    tree->nodes[count++] = (MwuiNode){.kind = MWUI_FILL,
                                      .id = MATCH_OVERLAY_ID_TINT,
                                      .alpha = MATCH_OVERLAY_TINT,
                                      .cells = {0.0f, 0.0f, (float)MWUI_PAGE_COLUMNS, (float)MWUI_PAGE_ROWS}};
    switch (overlay->kind) {
    case MATCH_OVERLAY_KILLED:
        tree->nodes[count++] = line_of(MWUI_LABEL, 0, tree->line, middle - step, letters);
        if (overlay->prompt) {
            tree->nodes[count++] = line_of(MWUI_BUTTON, MATCH_OVERLAY_ID_PROMPT, NOTICE_PRESS_KEY, middle, letters);
            focus = MATCH_OVERLAY_ID_PROMPT;
        }
        break;
    case MATCH_OVERLAY_CONTINUE:
        tree->nodes[count++] = line_of(MWUI_LABEL, 0, "=CONTINUE ?", middle - 1.5f * step, letters);
        tree->nodes[count++] = answer_of(MATCH_OVERLAY_ID_YES, "=YES", middle - 0.5f * step, letters);
        tree->nodes[count++] = answer_of(MATCH_OVERLAY_ID_NO, "=NO", middle + 0.5f * step, letters);
        focus = overlay->no ? MATCH_OVERLAY_ID_NO : MATCH_OVERLAY_ID_YES;
        break;
    case MATCH_OVERLAY_GAME_OVER:
    default:
        tree->nodes[count++] = line_of(MWUI_LABEL, 0, "=GAME OVER", middle - 0.5f * high, letters);
        break;
    }
    tree->root = (MwuiNode){.kind = MWUI_PAGE, .children = tree->nodes, .child_count = count};
    return focus;
}

/**
 * Tells whether a view can hold an overlay.
 * @param view The view.
 * @return True for a view in range with an area on a target with one.
 */
static bool view_known(const MatchOverlayView *view) {
    if (!view || view->view < 0 || view->view >= UI_SCENE_VIEWS)
        return false;
    const bool target = view->target_w > 0.0f && view->target_h > 0.0f;
    return target && view->box.x1 > view->box.x0 && view->box.y1 > view->box.y0;
}

/**
 * Finds the part of the target a view has.
 * @param view The view.
 * @return Its box as shares of the target, cut at the edges of the target.
 */
static MwuiRect share_of(const MatchOverlayView *view) {
    const MwuiRect box = view->box;
    return (MwuiRect){fmaxf(box.x0 / view->target_w, 0.0f), fmaxf(box.y0 / view->target_h, 0.0f),
                      fminf(box.x1 / view->target_w, 1.0f), fminf(box.y1 / view->target_h, 1.0f)};
}

bool MatchOverlay_Show(const MatchOverlay *overlay, const MatchOverlayView *view) {
    if (!overlay || !view_known(view))
        return false;
    if (overlay->kind < MATCH_OVERLAY_KILLED || overlay->kind > MATCH_OVERLAY_GAME_OVER)
        return false;
    OverlayTree *const tree = &s_tree[view->view];
    if (overlay->kind == MATCH_OVERLAY_KILLED && !keep_line(tree, overlay->line))
        return false;
    const int focus = build(tree, overlay, letters_in(view));
    const MwuiTheme *const theme = mwui_theme_shared();
    const UI_Scene scene = {.root = &tree->root,
                            .theme = theme,
                            .design_w = theme->design_w,
                            .design_h = theme->design_h,
                            .focus_id = focus,
                            .backdrop = UI_BACKDROP_CLEAR,
                            .text = no_words,
                            .type = &UI_SCREEN_OVERLAY};
    const UI_ViewPlace place = {.box = share_of(view), .share = overlay->share};
    return UI_SceneViewSet(view->view, &scene, &place);
}

void MatchOverlay_Clear(void) {
    UI_SceneViewsClear();
}
