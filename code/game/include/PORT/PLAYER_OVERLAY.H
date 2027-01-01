/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef PORT_PLAYER_OVERLAY_H
#define PORT_PLAYER_OVERLAY_H
/**
 * @module What a match says over the view of a player who fell: who it was, whether the player goes on, or that the game is over.
 *
 * Each camera holds one. This module keeps its time, reads the pad of its player and brings the player back. The picture is a
 * scene of the menus for that one view (ui/screens/match_overlay.h), which a server has none of. Its steps are authored frames
 * and its buttons are read on every tick, so a player comes back on the same tick at every display rate.
 */
#include <stdbool.h>

#include "TYPES.H"

struct ControllerProfile;
struct GameplayCamera;
struct SharedPlayer;

/** The overlays, and none. */
typedef enum PlayerOverlayKind {
    PLAYER_OVERLAY_NONE = 0,
    PLAYER_OVERLAY_KILLED,    /* how the player died, and the prompt that brings a person back */
    PLAYER_OVERLAY_CONTINUE,  /* asks a player with lives left to go on */
    PLAYER_OVERLAY_GAME_OVER, /* waits for the timer that ends the match */
} PlayerOverlayKind;

/** The way of an overlay. It takes a button only while it stands. */
typedef enum PlayerOverlayPhase {
    PLAYER_OVERLAY_WAITS = 0, /* the first frame, before it is seen */
    PLAYER_OVERLAY_ENTERS,
    PLAYER_OVERLAY_STANDS,
    PLAYER_OVERLAY_FADES, /* an answer was given */
    PLAYER_OVERLAY_ENDS,  /* the last frame */
} PlayerOverlayPhase;

/** The overlay of one camera. All zero is none. */
typedef struct PlayerOverlay {
    PlayerOverlayKind kind;
    PlayerOverlayPhase phase;
    f32 share; /* how far it is in, 0 to 1 */
    bool no;   /* the cursor of PLAYER_OVERLAY_CONTINUE is on NO */
    struct SharedPlayer *player;
    struct ControllerProfile *pad; /* the pad of the player, which outlives it */
} PlayerOverlay;

/**
 * Opens an overlay over the view of a player, in place of the one the view had, and lets the buttons the player holds go.
 * @param camera The camera of the view.
 * @param kind The overlay, not none.
 * @param player The player the camera follows, which has a controller.
 */
void PlayerOverlay_Open(struct GameplayCamera *camera, PlayerOverlayKind kind, struct SharedPlayer *player);

/**
 * Steps the overlay of a camera by one tick: its timer, its way in and out and the buttons of its player.
 * @param camera The camera.
 */
void PlayerOverlay_Update(struct GameplayCamera *camera);

/**
 * Takes the overlay of a camera down at once, for a view that goes to another player or away.
 * @param camera The camera.
 */
void PlayerOverlay_Clear(struct GameplayCamera *camera);

/**
 * Shows the overlay of a camera over its view in the frame that is built. The HUD frame is open.
 * @param camera The camera.
 */
void PlayerOverlay_Show(const struct GameplayCamera *camera);

/**
 * Tells whether a view has an overlay.
 * @param overlay The overlay of its camera.
 * @return True from its opening to its last frame.
 */
static inline bool PlayerOverlay_Up(const PlayerOverlay *overlay) {
    return overlay->kind != PLAYER_OVERLAY_NONE;
}

/**
 * Tells whether the overlay of a view still covers it.
 * @param overlay The overlay of its camera.
 * @return True for an overlay that has not come to its last frame.
 */
static inline bool PlayerOverlay_Covers(const PlayerOverlay *overlay) {
    return PlayerOverlay_Up(overlay) && overlay->phase != PLAYER_OVERLAY_ENDS;
}

#endif
