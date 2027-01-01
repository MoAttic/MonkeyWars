#ifndef CAMERA_CAMERA_LENS_H
#define CAMERA_CAMERA_LENS_H
/**
 * @module Native C23 camera projection, look-at, Hor+/Vert+ cull extents, FOV, and IEEE-754 float-to-u32 math.
 */
#include <math.h>
#include <stdbool.h>
#include <stdint.h>

/** The vertical field of view of the menus in degrees: the lens the placements of the 3D fighters and heads are made for. */
#define CAMERA_MENU_FOVY 45.0f
/** The vertical field of view of the game in degrees: the lens a sight is blended from. */
#define CAMERA_GAME_FOVY 75.0f
/** The shape of the picture a field of view of the cartridge is given for. A camera of another shape keeps its width. */
#define CAMERA_FOVY_SHAPE 1.2792794f
/** The distance of the near plane of every view of the world. */
#define CAMERA_NEAR_PLANE 16.0f
/** The fog position of a view and of a region runs from 0 to this along the encoded depth. */
#define CAMERA_FOG_DEPTH_UNITS 1000.0f

/**
 * Tells whether a camera looks through the lens of the menus.
 * @param frontend A menu is up.
 * @param menu_mode The menu before a match has the frontend: its mode flag is 1.
 * @param paused A match stands paused under the menu.
 * @param shared The camera is the shared one, which draws the 3D of the menus, and not the one of a player.
 * @return True before a match for every camera, and over a paused match for the shared one alone: the players keep their view.
 */
static inline bool Camera_TakesMenuLens(bool frontend, bool menu_mode, bool paused, bool shared) {
    return frontend && (menu_mode || (paused && shared));
}

/**
 * Tells how much larger a camera's picture has to be drawn to look as through the lens of the menus.
 * @param fovy The vertical field of view the camera has now, in degrees.
 * @param aspect The width of its picture over the height.
 * @return 1 under the lens of the menus, more under a wider one, and 1 for a camera that was never set up.
 */
static inline float Camera_MenuLensGain(float fovy, float aspect) {
    const float radians = .017453294f;
    if (!(fovy > 0.0f) || !(fovy < 180.0f) || !(aspect > 0.0f)) {
        return 1.0f;
    }
    const float menu = atanf(tanf(CAMERA_MENU_FOVY * radians) * CAMERA_FOVY_SHAPE / aspect);
    return tanf(fovy * radians * 0.5f) / tanf(menu * 0.5f);
}

/** The widest half angle of the cull pyramid in radians, about 80 degrees. */
#define CAMERA_CULL_ANGLE_MAX 1.4f

/**
 * Sets the horizontal frustum cull widening factor for widescreen viewports.
 * @param widening Factor >= 1.0 applied to horizontal frustum half-extents.
 */
void Camera_SetCullWidening(float widening);

/**
 * Sets the vertical frustum cull heightening factor for narrow viewports.
 * @param heightening Factor >= 1.0 applied to vertical frustum half-extents.
 */
void Camera_SetCullHeightening(float heightening);

/**
 * Updates Hor+/Vert+ cull widening and heightening from the pixel shape of a pane against its projection's shape.
 * @param width Pane width in pixels, zero for the neutral shape.
 * @param height Pane height in pixels, zero for the neutral shape.
 * @param projection_aspect Width over height the pane's projection was built for.
 */
void Camera_SetCullPane(float width, float height, float projection_aspect);

/** Width over height of the picture the cartridge's lenses and pane shapes are authored for. */
#define CAMERA_BASE_ASPECT (4.0f / 3.0f)

/**
 * Fits a lens authored for CAMERA_BASE_ASPECT to a surface. A wider surface shows more at the sides (Hor+) and keeps the
 * vertical angle. A taller one shows more above and below (Vert+) and keeps the horizontal angle. A picture grows with the
 * tangent of half its angle, so that is what the fit scales.
 * @param surface_aspect Width over height of the surface, positive.
 * @param fovy In/out vertical field of view in degrees, above 0 and under 180.
 * @param aspect In/out width over height of the picture.
 */
void Camera_FitLens(float surface_aspect, float *fovy, float *aspect);

/**
 * Fits the cull slopes of a lens to a surface in the way Camera_FitLens fits its picture.
 * @param surface_aspect Width over height of the surface, positive.
 * @param vertical_slope In/out vertical slope.
 * @param horizontal_slope In/out horizontal slope.
 */
void Camera_FitSlopes(float surface_aspect, float *vertical_slope, float *horizontal_slope);

/** Width over height of the bay the cartridge shows the tour of an arena in, which its lens is framed for. */
#define CAMERA_TOUR_ASPECT (66.0f / 79.0f)

/**
 * Finds the slopes of the lens of a tour in a window of any shape. The bay of the cartridge has the picture of the cartridge. A wider
 * window keeps its height and shows more at the sides, and a slimmer one keeps its width and shows more above and below, so a window
 * always holds the whole picture of the bay and never stretches it.
 * @param base_slope The slope across the lens has on the cartridge, positive.
 * @param window_aspect Width over height of the window in pixels of the picture, positive.
 * @param vertical_slope Receives the vertical slope.
 * @param horizontal_slope Receives the horizontal slope.
 */
void Camera_FitTour(float base_slope, float window_aspect, float *vertical_slope, float *horizontal_slope);

/**
 * Holds the first person weapon at the right edge of a wider surface and at the bottom edge of a taller one, after its
 * projection was fitted with Camera_FitLens.
 * @param mf Column-major 4x4 weapon projection, changed in place.
 * @param surface_aspect Width over height of the surface, positive.
 */
void Camera_AnchorWeapon(float mf[16], float surface_aspect);

/**
 * Sets a shared custom gameplay vertical FOV in degrees for all players (0 disables).
 * @param degrees Vertical FOV in degrees, or 0 for default.
 */
void Camera_SetFov(int degrees);

/**
 * Sets a custom gameplay vertical FOV in degrees for one player (0 disables).
 * @param player Zero based player index, below COM_SEAT_MAX.
 * @param degrees Vertical FOV in degrees, or 0 for default.
 * @return 0 when set, a negative Com_SeatStatus for a seat or angle out of range.
 */
int Camera_SetPlayerFov(int player, int degrees);

/**
 * Resolves the custom gameplay FOV for a player with the weapon zoom on it. The zoom draws the world as many times larger
 * as it does from the lens of the game, CAMERA_GAME_FOVY, so a sight is as strong at any field of view.
 * @param player Zero based player index.
 * @param zoom_blend Zoom blend factor in [0, 1].
 * @param zoom_fov FOV in degrees the lens of the game has at full blend.
 * @param fovy Receives the clamped vertical FOV in degrees.
 * @return 1 when a custom FOV is active, 0 otherwise.
 */
int Camera_GameplayFovy(int player, float zoom_blend, float zoom_fov, float *fovy);

/**
 * Applies a custom vertical FOV while scaling frustum cull slopes proportionally.
 * @param custom_fovy Custom vertical FOV in degrees.
 * @param neutral_slope Neutral vertical projection slope.
 * @param vertical_slope In/out vertical slope.
 * @param horizontal_slope In/out horizontal slope.
 * @return Effective vertical FOV in degrees for projection.
 */
float Camera_ApplyFov(float custom_fovy, float neutral_slope, float *vertical_slope, float *horizontal_slope);

/**
 * Gives the half angle of the cartridge's cull pyramid, which grows in a straight line with the aspect. It is held under
 * a right angle, past which a very wide view would turn the pyramid inside out. Camera_CullExtents still covers the
 * whole projected picture.
 * @param angle Vertical field of view times aspect times the cartridge's half angle constant.
 * @return The angle in radians, at most CAMERA_CULL_ANGLE_MAX.
 */
static inline float Camera_CullHalfAngle(float angle) {
    return angle < CAMERA_CULL_ANGLE_MAX ? angle : CAMERA_CULL_ANGLE_MAX;
}

/**
 * Expands frustum half-extents for the projected lens and Hor+/Vert+ viewport ratio.
 * @param far_plane Far clip distance.
 * @param fovy Vertical FOV in degrees.
 * @param aspect Viewport aspect ratio.
 * @param half_x In/out far plane half-width.
 * @param half_y In/out far plane half-height.
 * @return 1 when either half-extent changed, 0 otherwise.
 */
int Camera_CullExtents(float far_plane, float fovy, float aspect, float *half_x, float *half_y);

/**
 * Builds a row-major right-handed look-at view matrix.
 * @param mf Receives 16 floats.
 * @param x_eye Eye X.
 * @param y_eye Eye Y.
 * @param z_eye Eye Z.
 * @param x_at Target X.
 * @param y_at Target Y.
 * @param z_at Target Z.
 * @param x_up Up X.
 * @param y_up Up Y.
 * @param z_up Up Z.
 */
void Camera_LookAt(float mf[16], float x_eye, float y_eye, float z_eye, float x_at, float y_at, float z_at,
                   float x_up, float y_up, float z_up);

/**
 * Builds a row-major perspective projection matrix.
 * @param mf Receives 16 floats.
 * @param persp_norm Optional perspective normalization factor output.
 * @param fovy Vertical FOV in degrees.
 * @param aspect Viewport width / height.
 * @param near_z Near clip distance.
 * @param far_z Far clip distance.
 * @param scale Uniform matrix scale factor.
 */
void Camera_Perspective(float mf[16], uint16_t *persp_norm, float fovy, float aspect, float near_z, float far_z,
                        float scale);

/**
 * Converts an IEEE-754 float to uint32_t with saturating truncation toward zero without host FP traps.
 * @param value Input float.
 * @return Saturated truncated 32-bit unsigned result.
 */
uint32_t Game_F32ToU32(float value);

#endif
