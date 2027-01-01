/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module What the cursor of a map stands on, in the lower window of a console: the picture of its arena, and under it its name in white and its
 * mode and its goal in gold. The maps of the Trials of one fighter and the map page of Create Match show it in the left console, where it
 * follows the cursor and the pointer and nothing has to be opened for it. On a map of two fighters that window has the second of them, and
 * the drawer shows the preview of a stage that was chosen (trial_drawer_page.h).
 */
#ifndef UI_SCREENS_MAP_PREVIEW_H
#define UI_SCREENS_MAP_PREVIEW_H

#include "ui/mwui_menu.h"
#include "ui/screens/side_window.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The window on the flight through the arena, over the words: in the left console, and in the drawer. */
enum { MAP_PREVIEW_VIEW = 2013, MAP_PREVIEW_DRAWER_VIEW = 2014 };

/** What stands over the words. */
typedef enum MapPreviewPicture {
    MAP_PREVIEW_FLIGHT, /* the flight the game draws under the page */
    MAP_PREVIEW_PLAN,   /* the drawn plan of a pack arena */
    MAP_PREVIEW_SHUTTER /* four dots, until a plan is drawn */
} MapPreviewPicture;

/** What the preview shows. The mode and the goal may be empty. */
typedef struct MapPreview {
    const char *name, *mode, *goal;
    MapPreviewPicture picture;
    const char *plan; /* the picture key of MAP_PREVIEW_PLAN, else nullptr */
} MapPreview;

/**
 * Adds the preview to a page.
 * @param page The page of the lower window of either console, with what is behind the preview on it.
 * @param preview What it shows, as in MapPreview_Build.
 */
void MapPreview_Add(SideWindowPage *page, const MapPreview *preview);

/**
 * Builds the preview in the left console.
 * @param preview What it shows. No word is kept, and the key of a plan has to outlive the page.
 * @return Its page, whose nodes are valid until the next build. The window on the flight floats, so what comes before it is cut out of it.
 */
MwuiNode MapPreview_Build(const MapPreview *preview);

#ifdef __cplusplus
}
#endif

#endif
