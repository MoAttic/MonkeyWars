/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The stage under the cursor of a map of the Trials in the lower window of the left console: the flight through its arena, and under
 * it its name in white and its mode and its goal in gold. It follows the cursor and the pointer, and nothing has to be opened for it.
 */
#ifndef UI_SCREENS_TRIAL_PREVIEW_H
#define UI_SCREENS_TRIAL_PREVIEW_H

#include "ui/mwui_menu.h"

#ifdef __cplusplus
extern "C" {
#endif

/** What the preview says. The mode and the goal may be empty. */
typedef struct TrialPreviewWords {
    const char *name, *mode, *goal;
} TrialPreviewWords;

/**
 * Builds the preview.
 * @param words What it says. No word is kept.
 * @return Its page, whose nodes are valid until the next build. The window on the arena floats, so what comes before it is cut out of it.
 */
MwuiNode TrialPreview_Build(const TrialPreviewWords *words);

#ifdef __cplusplus
}
#endif

#endif
