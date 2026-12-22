#ifndef CAMERA_CAMERA_VIEW_H
#define CAMERA_CAMERA_VIEW_H
/**
 * @module Per player view state the camera publishes for the native model, sky and ribbon draws.
 *
 * The camera solves the projection, viewport and scissor of each player once per frame and hands the projection to
 * R_ViewSet. Draw callers read the rest here and copy it into the R_ModelState of each draw.
 */
#include <stdbool.h>

#include "renderer/r_model.h"
#include "renderer/r_public.h"

enum { CAMERA_VIEW_PLAYERS = 4 };

/**
 * The viewport, scissor and preview flag of one player view.
 */
typedef struct CameraViewState {
    R_Viewport viewport;
    R_Scissor scissor;
    /** The cartridge's distance fog of the view: the fog colour and the near edge the camera blends. Draws copy it
     *  when the level has fog, and the renderer's fog level decides whether it shows. */
    R_FogState fog;
    bool preview;
    bool valid;
} CameraViewState;

/**
 * Gives the view state the camera solved for a player this frame.
 * @param player Zero based player index below CAMERA_VIEW_PLAYERS.
 * @return The state, or null when the index is out of range or the camera has not solved that player.
 */
const CameraViewState *Camera_ViewState(int player);

/**
 * Gives the view state of the camera currently drawing world layers, or null outside a camera draw.
 * @return The active state, or null.
 */
const CameraViewState *Camera_ActiveViewState(void);

/**
 * Gives the player index that owns a camera.
 * @param camera The gameplay camera, a view of one player.
 * @return Zero based player index below CAMERA_VIEW_PLAYERS.
 */
int Camera_PlayerOf(const void *camera);

/**
 * Gives the float HUD projection the camera built for the alternate view of a camera.
 * @param camera The gameplay camera the projection belongs to.
 * @param index Lighting buffer index the projection was built for.
 * @return Sixteen column major floats, or null when the camera never built one for that index.
 */
const float *Camera_HudProjection(const void *camera, int index);

#endif
