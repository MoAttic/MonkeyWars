/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The right console of a Trials map, a drawer of steel that slides out over the map: how far it is out, and how far the map
 * glides to keep the chosen stage clear of it.
 *
 * It is one drawer for the mission tree and for the map of a run, for one fighter and for two. Steps and the pointer move through the
 * map and leave it alone. A tap on a stage slides it out, a second tap goes on to the match, and back slides it in. On the map of a run the
 * strap of the left console slides it out and in too.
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
constexpr float TRIAL_DRAWER_REST = 255.0f;

/** What a step of the drawer did. */
typedef struct TrialDrawerStep {
    bool moved;  /* the page has to be built again */
    bool leaves; /* a slide began */
    bool lands;  /* a slide came to its end */
} TrialDrawerStep;

/** Slides the drawer out. A slide the other way turns round where it is. */
void TrialDrawer_Show(void);

/** Slides the drawer in. A slide the other way turns round where it is. */
void TrialDrawer_Hide(void);

/** Puts the drawer away at once and the map in its place, for a map that is left. */
void TrialDrawer_Shut(void);

/** Tells whether the drawer is out or on its way out, so it shows the chosen stage and the next tap on that goes on. */
[[nodiscard]] bool TrialDrawer_IsOut(void);

/** Tells whether a part of the drawer is on the page. */
[[nodiscard]] bool TrialDrawer_Shows(void);

/** Tells whether the drawer stands in its place, so the arena can show in its window. */
[[nodiscard]] bool TrialDrawer_Stands(void);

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
