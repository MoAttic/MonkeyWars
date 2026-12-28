/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A match whose pickups all keep the look of the game, for tests that run one unit beside them. */
#include "PORT/PICKUP_LOOK.H"

s32 Pickup_Return(s32 item, CVector3 position) {
    (void)item;
    (void)position;
    return PACK_PICKUP_GAME_RETURN;
}

PickupPose Pickup_PoseOf(s32 item, f32 clock) {
    (void)item;
    return (PickupPose){.yaw = clock, .scale = 1.0f};
}

bool Pickup_DrawDressed(struct StaticObject *object) {
    (void)object;
    return false;
}

void Pickup_LoadTheme(void) {}
