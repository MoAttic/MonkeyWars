/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The place and the nodes of the tabs beside a grid that scrolls sideways. See scroll_arrows.h.
 */
#include "ui/screens/scroll_arrows.h"

#include "ui/ui_shade.h"

/** The cells of a tab that lie behind the steel, and the row its middle stands on. */
static constexpr float TUCKED = 3.0f, MIDDLE = 110.0f;

/**
 * Builds the tabs.
 * @param arrows What the page says.
 * @param nodes Receives SCROLL_ARROWS_NODES nodes.
 * @return How many there are.
 */
int ScrollArrows_Build(const ScrollArrows *arrows, MwuiNode nodes[SCROLL_ARROWS_NODES]) {
    static const char *const tabs[SCROLL_ARROW_COUNT] = {UI_SHADE_TAB_LEFT, UI_SHADE_TAB_RIGHT};
    static const char *const lights[SCROLL_ARROW_COUNT] = {UI_SHADE_TAB_LIT_LEFT, UI_SHADE_TAB_LIT_RIGHT};
    static constexpr float SEEN = (float)UI_SHADE_TAB_WIDE - TUCKED, HIGH = (float)UI_SHADE_TAB_HIGH;
    static constexpr float WIDE = (float)(UI_SHADE_TAB_WIDE + UI_SHADE_TAB_FADE), TALL = HIGH + 2.0f * (float)UI_SHADE_TAB_FADE;
    int count = 0;
    for (int i = 0; i < SCROLL_ARROW_COUNT; i++) {
        const bool right = i == SCROLL_ARROW_RIGHT;
        const float steel = arrows->steel[i];
        const float picture = right ? steel + TUCKED - WIDE : steel - TUCKED;
        const float button = right ? steel - SEEN : steel;
        /* The picture has the shadow of the tab around it. */
        MwuiNode tab = {.kind = MWUI_IMAGE, .text_key = tabs[i], .fit = MWUI_FIT_STRETCH, .grow = arrows->grow[i],
                        .hold = right ? MWUI_HOLD_RIGHT : MWUI_HOLD_LEFT,
                        .cells = {picture, MIDDLE - 0.5f * TALL, WIDE, TALL}};
        MwuiNode light = tab;
        light.text_key = lights[i];
        light.id = arrows->id[i];
        light.lights = arrows->calls[i] ? MWUI_LIGHTS_ALWAYS : MWUI_LIGHTS_POINTED;
        nodes[count++] = tab;
        nodes[count++] = light;
        nodes[count++] = (MwuiNode){.kind = MWUI_BUTTON, .id = arrows->id[i], .bare = 1, .wheels = 1, .press = MWUI_PRESS_KEEPS,
                                    .say = arrows->say, .hold = tab.hold, .grow = tab.grow,
                                    .cells = {button, MIDDLE - 0.5f * HIGH, SEEN, HIGH}};
    }
    return count;
}
