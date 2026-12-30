/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The places of the ready made touch list of MoTech: the stick, the drag that turns the view, then
 * the buttons. */
#ifndef TOUCH_ZONES_H
#define TOUCH_ZONES_H

#include "motech/touch.h"

/** The place of the stick. */
static inline MoTechViewportRect Touch_Stick(const MoTechTouchLayout *layout) {
    return layout->zones[0].rect;
}

/** The place of the drag that turns the view. */
static inline MoTechViewportRect Touch_Look(const MoTechTouchLayout *layout) {
    return layout->zones[1].rect;
}

/** The place of one of the MOTECH_TOUCH_BUTTONS buttons. */
static inline MoTechViewportRect Touch_Button(const MoTechTouchLayout *layout, uint32_t button) {
    return layout->zones[2 + button].rect;
}

#endif
