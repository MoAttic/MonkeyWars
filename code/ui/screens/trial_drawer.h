/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The right console of a map of the Trials, a drawer of steel that slides out over the map: what it holds, how far it is out, and how far
 * the map glides to keep the chosen stage clear of it.
 *
 * On a map of two fighters a tap on a stage slides it out with the match of that stage: ENTER MATCH and GO BACK over the preview. Steps and the
 * pointer leave it away. On the map of a run the strap of the left console slides it out with the list of the run, and in. Back slides it in
 * whatever it holds. The mission tree of one fighter has the edge it leaves and no drawer.
 *
 * The map keeps its full size under it. While the drawer is out, the map glides to the left as far as the chosen stage needs to stand
 * clear, and it glides back once the drawer is in. The edge the drawer leaves at the right is wider than the bar of other pages, so in a
 * window of 4:3 or slimmer a chosen stage of the last column keeps clear of that edge in the same way.
 *
 * This holds the state alone, with no screen and no node. trial_drawer_page.h draws it. All lengths are in cells of the menu grid.
 */
#ifndef UI_SCREENS_TRIAL_DRAWER_H
#define UI_SCREENS_TRIAL_DRAWER_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/** The left edge of the drawer at 4:3 where it stands, held to the right, and the cells it slides, which take all of it off the page. */
constexpr float TRIAL_DRAWER_LEFT = 182.0f, TRIAL_DRAWER_TRAVEL = 102.0f;
/** The cells between the chosen stage and the drawer. */
constexpr float TRIAL_DRAWER_CLEAR = 5.0f;
/** The left end of the edge the drawer leaves while it is away, at 4:3 and held to the right (ConsoleSteel_Rest). */
constexpr int TRIAL_DRAWER_REST = 257;

/** What the drawer holds: the list of a run, or the match of the stage that was chosen on a map of two fighters. */
typedef enum TrialDrawerHolds { TRIAL_DRAWER_LIST, TRIAL_DRAWER_MATCH } TrialDrawerHolds;

/** What a step of the drawer did. */
typedef struct TrialDrawerStep {
    bool moved;  /* the page has to be built again */
    bool leaves; /* a slide began */
    bool lands;  /* a slide came to its end */
} TrialDrawerStep;

/**
 * Slides the drawer out. A slide the other way turns round where it is, and one that is out takes the other content where it stands.
 * @param holds What it holds from now on, also on its way in.
 */
void TrialDrawer_Show(TrialDrawerHolds holds);

/** Slides the drawer in. A slide the other way turns round where it is. */
void TrialDrawer_Hide(void);

/** Puts the drawer away at once and the map in its place, for a map that is left. */
void TrialDrawer_Shut(void);

/** Tells whether the drawer is out or on its way out, so its rows take the cursor and back slides it in. */
[[nodiscard]] bool TrialDrawer_IsOut(void);

/** Tells what the drawer holds, or held last. */
[[nodiscard]] TrialDrawerHolds TrialDrawer_Holds(void);

/** Tells whether the drawer asks about a match, so the cursor is in it and the pointer over another stage only marks that. */
[[nodiscard]] bool TrialDrawer_Asks(void);

/** Tells whether the drawer stands in its place with a match, so the arena can show in its window. */
[[nodiscard]] bool TrialDrawer_ShowsArena(void);

/** Tells whether a part of the drawer is on the page. */
[[nodiscard]] bool TrialDrawer_Shows(void);

/** Gives how far the drawer is to the right of its place, from TRIAL_DRAWER_TRAVEL down to 0. */
[[nodiscard]] float TrialDrawer_Shift(void);

/** Gives how far the map stands to the left of its place. */
[[nodiscard]] float TrialDrawer_Glide(void);

/** Gives the columns of the page, which are those of the window up to 16:9. */
[[nodiscard]] float TrialDrawer_Columns(void);

/** Tells whether the window is wider than the page, so what slides off the page would still be seen. */
[[nodiscard]] bool TrialDrawer_Spills(void);

/**
 * Tells the drawer which stage to keep clear of it.
 * @param right The right edge of the chosen stage at 4:3 with the map in its place, held to the middle.
 */
void TrialDrawer_Clear(float right);

/**
 * Moves the drawer and the map on by a time.
 * @param seconds The time.
 * @param columns The columns of cells the window has room for.
 * @return What happened. A window of another width moves the page too, since parts of it are as wide as the drawer leaves them.
 */
[[nodiscard]] TrialDrawerStep TrialDrawer_Step(double seconds, float columns);

#ifdef __cplusplus
}
#endif

#endif
