/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module What a match says over the view of one player: who it was killed by, whether it goes on, and that its game is over.
 *
 * Each is a tree of its own view, a dark tint over the whole view and its lines about the middle. The views of a split screen
 * never share a tree or a word. The game decides when an overlay is there and how far it is in, and reads the buttons itself.
 */
#ifndef UI_SCREENS_MATCH_OVERLAY_H
#define UI_SCREENS_MATCH_OVERLAY_H

#include <stdbool.h>

#include "ui/mwui_menu.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The overlays. */
typedef enum MatchOverlayKind {
    MATCH_OVERLAY_KILLED = 0, /* who it was, and the prompt that brings a person back */
    MATCH_OVERLAY_CONTINUE,   /* YES or NO */
    MATCH_OVERLAY_GAME_OVER
} MatchOverlayKind;

/** The rows an overlay lists, for the cursor and for a test. */
enum {
    MATCH_OVERLAY_ID_TINT = 1,
    MATCH_OVERLAY_ID_PROMPT,
    MATCH_OVERLAY_ID_YES,
    MATCH_OVERLAY_ID_NO
};

/** The opacity of the tint over a view once its overlay is in, out of 255. The match stays in sight behind it. */
enum { MATCH_OVERLAY_TINT = 128 };

/** The bytes of the longest line, with its NUL. A longer one is refused. */
enum { MATCH_OVERLAY_LINE = 64 };

/** One overlay as it stands now. */
typedef struct MatchOverlay {
    MatchOverlayKind kind;
    const char *line; /* KILLED: how the player died. Not read for another kind */
    bool prompt;      /* KILLED: whether a button brings the player back */
    bool no;          /* CONTINUE: whether the cursor is on NO */
    float share;      /* how far the overlay is in, 0 to 1 */
} MatchOverlay;

/** The view of a player in pixels of the target. */
typedef struct MatchOverlayView {
    int view; /* which view it is, 0 to UI_SCENE_VIEWS - 1 */
    MwuiRect box;
    float target_w, target_h;
} MatchOverlayView;

/**
 * Shows an overlay in a view for the next pictures, in place of the one the view had.
 * @param overlay the overlay
 * @param view where it stands. What of it lies past the target is cut off
 * @return false for a kind, a line or a view that cannot be shown
 */
bool MatchOverlay_Show(const MatchOverlay *overlay, const MatchOverlayView *view);

/** Takes the overlay of every view down. */
void MatchOverlay_Clear(void);

#ifdef __cplusplus
}
#endif

#endif
