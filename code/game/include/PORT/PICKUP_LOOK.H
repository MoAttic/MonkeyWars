/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef PORT_PICKUP_LOOK_H
#define PORT_PICKUP_LOOK_H
/**
 * @module How the pickups of the match in play look, move and sound, over the registry of assets/pack_pickup.h.
 *
 * The theme is a pack id. In a room of a Trials map it is the one that Pickup_FloorThemeSet was given, and in any other match,
 * or for a room without one, the pack of the arena. The mode follows the play mode. No caller asks which game a pack is from.
 */
#include <stdbool.h>
#include <stdint.h>

#include "COMMON/VECTOR3.H"
#include "TYPES.H"
#include "assets/pack_pickup.h"

struct StaticObject;

/** Where a pickup stands in this frame, against its place in the level. */
typedef struct PickupPose {
    f32 yaw;   /* radians */
    f32 lift;  /* game units over its place */
    f32 scale; /* a factor on the scale of the object */
} PickupPose;

/**
 * Names the pack that dresses the room of a Trials map. The start of the match of a room calls it.
 * @param pack The pack id, empty for the look of the game or of the arena.
 */
void Pickup_FloorThemeSet(const char *pack);

/**
 * Names the pack that dresses the pickups of the match in play.
 * @return The pack id, empty for the game.
 */
const char *Pickup_Theme(void);

/**
 * Tells which looks a play mode shows.
 * @param playMode A value of g_gameSettings.controllerMode.
 * @return PACK_PICKUP_MULTIPLAYER for mode 0, a match of its own, else PACK_PICKUP_SINGLEPLAYER.
 */
Pack_PickupMode Pickup_ModeOf(u8 playMode);

/**
 * Finds how an item shows in the match in play.
 * @param item The item id.
 * @param view Receives the answer.
 * @return False for an item that is no pickup.
 */
bool Pickup_ViewOf(s32 item, Pack_PickupView *view);

/**
 * Plays what a pickup sounds like as a fighter takes it.
 * @param item The item id.
 * @param position Where the fighter stands.
 */
void Pickup_SoundTaken(s32 item, CVector3 position);

/**
 * Plays the return of a pickup that a pack dresses, or names the effect that shows the return of one of the game.
 * @param item The item id.
 * @param position Where it returns.
 * @return The effect to start at the item, 0 for none.
 */
s32 Pickup_Return(s32 item, CVector3 position);

/**
 * Moves a pickup by its look.
 * @param item The item id.
 * @param clock The clock of the world, which the turn of every pickup shares.
 * @return Its pose.
 */
PickupPose Pickup_PoseOf(s32 item, f32 clock);

/**
 * Adds the light of a pickup to the view in work and draws the model that a pack gives it.
 * @param object The pickup, placed by Simpinst_BuildObjectTransform.
 * @return False when the pickup shows the model of the game, which the caller draws.
 */
bool Pickup_DrawDressed(struct StaticObject *object);

/** Loads the models that the theme in play gives to the pickups, so none loads as it comes into view. */
void Pickup_LoadTheme(void);

#endif
