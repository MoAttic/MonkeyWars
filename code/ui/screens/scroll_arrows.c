/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The place and the nodes of the tabs beside a grid that scrolls sideways. See scroll_arrows.h.
 */
#include "ui/screens/scroll_arrows.h"

#include <math.h>

#include "ui/ui_shade.h"

/** The cells of a tab that lie behind the steel, and the row its middle stands on. */
static constexpr float TUCKED = 3.0f, MIDDLE = 110.0f;
/** The cells of either tab that are seen, and their height. */
static constexpr float SEEN = (float)UI_SHADE_TAB_WIDE - TUCKED, SEEN_NARROW = (float)UI_SHADE_TAB_NARROW - TUCKED,
                       HIGH = (float)UI_SHADE_TAB_HIGH;

int ScrollArrows_Upright(const ScrollUpright *upright, MwuiNode nodes[SCROLL_UPRIGHT_NODES]) {
    static constexpr float TALL = HIGH + 2.0f * (float)UI_SHADE_TAB_FADE;
    static constexpr float WIDE = (float)(UI_SHADE_TAB_WIDE + UI_SHADE_TAB_FADE);
    MwuiNode tab = {.kind = MWUI_IMAGE, .text_key = upright->up ? UI_SHADE_TAB_UP : UI_SHADE_TAB_DOWN, .fit = MWUI_FIT_STRETCH,
                    .hold = MWUI_HOLD_RIGHT,
                    .cells = {upright->steel + TUCKED - WIDE, upright->middle - 0.5f * TALL, WIDE, TALL}};
    MwuiNode light = tab;
    light.text_key = upright->up ? UI_SHADE_TAB_LIT_UP : UI_SHADE_TAB_LIT_DOWN;
    light.id = upright->id;
    light.lights = MWUI_LIGHTS_POINTED;
    nodes[0] = tab;
    nodes[1] = light;
    nodes[2] = (MwuiNode){.kind = MWUI_BUTTON, .id = upright->id, .bare = 1, .wheels = 1, .press = MWUI_PRESS_KEEPS,
                          .say = MWUI_SAY_SHIFT, .hold = MWUI_HOLD_RIGHT,
                          .cells = {upright->steel - SEEN, upright->middle - 0.5f * HIGH, SEEN, HIGH}};
    return SCROLL_UPRIGHT_NODES;
}

/**
 * Builds the tabs.
 * @param arrows What the page says.
 * @param nodes Receives SCROLL_ARROWS_NODES nodes.
 * @return How many there are.
 */
int ScrollArrows_Build(const ScrollArrows *arrows, MwuiNode nodes[SCROLL_ARROWS_NODES]) {
    static const char *const tabs[][SCROLL_ARROW_COUNT] = {{UI_SHADE_TAB_LEFT, UI_SHADE_TAB_RIGHT},
                                                           {UI_SHADE_TAB_NARROW_LEFT, UI_SHADE_TAB_NARROW_RIGHT}};
    static const char *const lights[][SCROLL_ARROW_COUNT] = {{UI_SHADE_TAB_LIT_LEFT, UI_SHADE_TAB_LIT_RIGHT},
                                                             {UI_SHADE_TAB_NARROW_LIT_LEFT, UI_SHADE_TAB_NARROW_LIT_RIGHT}};
    static constexpr float TALL = HIGH + 2.0f * (float)UI_SHADE_TAB_FADE;
    /* The narrow tab ends where the first picture begins. In a window slimmer than 4:3 it slips farther under the steel. */
    const bool narrow = arrows->room < SCROLL_ARROWS_ROOM;
    const float seen = narrow ? fminf(arrows->room, SEEN_NARROW) : SEEN;
    const float wide = (float)(narrow ? UI_SHADE_TAB_NARROW : UI_SHADE_TAB_WIDE + UI_SHADE_TAB_FADE);
    const float tucked = narrow ? wide - seen : TUCKED, pressed = fmaxf(seen, 0.0f);
    int count = 0;
    for (int i = 0; i < SCROLL_ARROW_COUNT; i++) {
        const bool right = i == SCROLL_ARROW_RIGHT;
        const float steel = arrows->steel[i];
        const float picture = right ? steel + tucked - wide : steel - tucked;
        const float button = right ? steel - pressed : steel;
        /* The picture has the shadow of the tab around it. */
        MwuiNode tab = {.kind = MWUI_IMAGE, .text_key = tabs[narrow][i], .fit = MWUI_FIT_STRETCH, .grow = arrows->grow[i],
                        .hold = right ? MWUI_HOLD_RIGHT : MWUI_HOLD_LEFT,
                        .cells = {picture, MIDDLE - 0.5f * TALL, wide, TALL}};
        MwuiNode light = tab;
        light.text_key = lights[narrow][i];
        light.id = arrows->id[i];
        light.lights = arrows->calls[i] ? MWUI_LIGHTS_ALWAYS : MWUI_LIGHTS_POINTED;
        nodes[count++] = tab;
        nodes[count++] = light;
        nodes[count++] = (MwuiNode){.kind = MWUI_BUTTON, .id = arrows->id[i], .bare = 1, .wheels = 1, .press = MWUI_PRESS_KEEPS,
                                    .turns_back = arrows->id[SCROLL_ARROW_LEFT], .say = arrows->say, .hold = tab.hold, .grow = tab.grow,
                                    .cells = {button, MIDDLE - 0.5f * HIGH, pressed, HIGH}};
    }
    return count;
}
