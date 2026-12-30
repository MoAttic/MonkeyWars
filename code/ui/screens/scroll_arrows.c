/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The look of the arrows beside a grid that scrolls sideways. See scroll_arrows.h.
 */
#include "ui/screens/scroll_arrows.h"

#include <math.h>

#include "ui/archive_art.h"
#include "ui/screens/console_page.h"

/** The picture of an arrow, how far inside the glass it stands, and how far past it a press counts. */
static constexpr float WIDE = 4.0f, HIGH = 10.0f, EDGE = 3.0f, REACH = 3.0f;
/** The light behind an arrow that calls: its side, one pulse, and its alpha at the dim and at the bright end. */
static constexpr float LIGHT = 26.0f, PULSE_SECONDS = 1.0f, DIM = 70.0f, BRIGHT = 255.0f, WHOLE_TURN = 6.2831853f;

/**
 * Builds the arrows.
 * @param arrows What the page says.
 * @param nodes Receives the nodes.
 * @return How many there are.
 */
int ScrollArrows_Build(const ScrollArrows *arrows, MwuiNode nodes[SCROLL_ARROWS_NODES]) {
    static const char *const keys[SCROLL_ARROW_COUNT] = {UI_ART_ARROW_LEFT, UI_ART_ARROW_RIGHT};
    const float at[SCROLL_ARROW_COUNT] = {arrows->left + EDGE, arrows->right - EDGE - WIDE};
    const float turn = (float)fmod(arrows->seconds, PULSE_SECONDS) / PULSE_SECONDS;
    const float alpha = DIM + (BRIGHT - DIM) * 0.5f * (1.0f + cosf(WHOLE_TURN * turn));
    const float top = arrows->middle - 0.5f * HIGH;
    int count = 0;
    for (int i = 0; i < SCROLL_ARROW_COUNT; i++) {
        const float middle = at[i] + 0.5f * WIDE;
        if (arrows->calls[i]) {
            nodes[count++] = (MwuiNode){.kind = MWUI_IMAGE, .text_key = arrows->light, .fit = MWUI_FIT_STRETCH, .alpha = (int)alpha,
                                        .cells = {middle - 0.5f * LIGHT, arrows->middle - 0.5f * LIGHT, LIGHT, LIGHT}};
        }
        nodes[count++] = (MwuiNode)PAGE_PICTURE(keys[i], at[i], top, WIDE, HIGH);
        nodes[count++] = (MwuiNode){.kind = MWUI_BUTTON, .id = arrows->id[i], .bare = 1, .wheels = 1, .press = MWUI_PRESS_KEEPS,
                                    .cells = {at[i] - REACH, top - REACH, WIDE + 2.0f * REACH, HIGH + 2.0f * REACH}};
    }
    return count;
}
