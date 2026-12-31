/* SPDX-License-Identifier: GPL-3.0-or-later */
/* For a program that runs the menu models or the router with no mod pack showcase open. */
#include "motech/status.h"
#include "ui/screens/pack_screen.h"

bool PackScreen_Shown(PackScreenShown *out) {
    (void)out;
    return false;
}

bool PackScreen_PlanStands(uint32_t level, bool stands) {
    (void)level;
    (void)stands;
    return false;
}

int PackScreen_WeaponPicture(float target_w, float target_h, MwuiRect *out) {
    (void)target_w;
    (void)target_h;
    (void)out;
    return MOTECH_ERR_INVALID;
}

int PackScreen_Action(const MwuiAction *action) {
    (void)action;
    return MOTECH_OK;
}
