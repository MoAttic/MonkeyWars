#ifndef CAMERA_CAMERA_VIEW_H
#define CAMERA_CAMERA_VIEW_H
/**
 * @module Per player view state the camera publishes for the native model, sky and ribbon draws.
 *
 * The camera solves the projection, viewport and scissor of each player once per frame and hands the projection to
 * R_ViewSet. Draw callers read the rest here and copy it into the R_ModelState of each draw.
 */
#include <stdbool.h>

struct GameplayCamera;

#include "renderer/r_model.h"
#include "renderer/r_public.h"

/**
 * Gives a seat a surface of its own or hands it back to the shared reference surface. A fault stops the run.
 * @param seat Zero based seat below COM_SEAT_MAX.
 * @param window OS window id of the dedicated surface, 0 for the shared reference surface.
 * @param width Width of the dedicated surface in pixels.
 * @param height Height of the dedicated surface in pixels.
 */
void Camera_SeatSurfaceSet(int seat, int window, float width, float height);

/**
 * The viewport, scissor and fog of one player view.
 */
typedef struct CameraViewState {
    R_Viewport viewport;
    R_Scissor scissor;
    /** The cartridge's distance fog of the view: the fog colour and the near edge the camera blends. Draws copy it
     *  when the level has fog, and the renderer's fog level decides whether it shows. */
    R_FogState fog;
    bool valid;
} CameraViewState;

/**
 * Gives the view state the camera solved for a player this frame.
 * @param player Zero based player index below COM_SEAT_MAX.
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
 * @return Zero based player index below COM_SEAT_MAX.
 */
int Camera_PlayerOf(const void *camera);

/** Lets the players with a view hear and nobody else, after a camera left its player in the middle of a match. */
void Camera_ListenFromViews(void);

/**
 * Makes the world view of a camera the active view of the draws, with how far its eye moved and a stick or its bot turned
 * it since the frame before. A view the renderer refuses stops the run.
 * @param player Zero based player index below COM_SEAT_MAX.
 * @param camera The gameplay camera, updated this frame.
 */
void Camera_WorldViewSet(int player, const void *camera);

/**
 * Advances what the views of a tick hold: the framing transition and the screen messages. The layout of the views calls
 * it once a tick. Camera_DrawActiveViews advances none of it, so a tick no picture shows may skip the draw.
 * @param owner The screen message owner of the players' cameras.
 */
void Camera_StepActiveViews(void *owner);

/**
 * Advances the screen messages of one view by a tick and retires the finished ones.
 * @param owner The screen message owner, which takes the retired messages back.
 * @param view The gameplay camera of the view.
 * @param fadeDue True on the ticks a fade moves on, one authored frame apart. A held message counts every tick.
 */
void Camera_StepMessages(void *owner, struct GameplayCamera *view, bool fadeDue);

/**
 * Draws the screen messages of one view and changes none of them.
 * @param view The gameplay camera of the view.
 */
void Camera_DrawMessages(const struct GameplayCamera *view);

/**
 * Gives the float HUD projection the camera built for the alternate view of a camera.
 * @param camera The gameplay camera the projection belongs to.
 * @param index Lighting buffer index the projection was built for.
 * @return Sixteen column major floats, or null when the camera never built one for that index.
 */
const float *Camera_HudProjection(const void *camera, int index);

#endif
