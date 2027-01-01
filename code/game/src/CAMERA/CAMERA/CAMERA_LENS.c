/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file CAMERA_LENS.c
 * @brief Native C23 camera lens, Hor+/Vert+ cull extents, look-at, perspective, and float conversion math.
 */
#include "CAMERA/CAMERA_LENS.H"


#include <math.h>
#include <pthread.h>
#include <stdatomic.h>
#include <string.h>

#include "qcommon/com_seat.h"

/* The field of view of a player belongs to its seat. */
static Com_SeatTable seats;
static pthread_once_t seats_once = PTHREAD_ONCE_INIT;

static void seats_init(void)
{
    (void)Com_SeatTableInit(&seats, COM_SEAT_MAX);
}

static Com_SeatTable *seat_table(void)
{
    (void)pthread_once(&seats_once, seats_init);
    return &seats;
}
static _Atomic(float) cull_widening = 1.0f;
static _Atomic(float) cull_heightening = 1.0f;

static constexpr float CULL_HALF_RADIANS_PER_DEGREE = 0.008726647f;
static constexpr float DEG_TO_RAD = 0x1.1df46ap-6f;
static constexpr float HALF_DEG_TO_RAD = 0x1.1df46ap-7f;

/**
 * Sets the horizontal cull widening of a wide window.
 * @param widening Factor of the cull half width, values below one are raised to one.
 */
void Camera_SetCullWidening(float widening)
{
    atomic_store_explicit(&cull_widening, fmaxf(1.0f, widening), memory_order_relaxed);
}

/**
 * Sets the vertical cull heightening of a tall window.
 * @param heightening Factor of the cull half height, values below one are raised to one.
 */
void Camera_SetCullHeightening(float heightening)
{
    atomic_store_explicit(&cull_heightening, fmaxf(1.0f, heightening), memory_order_relaxed);
}

/**
 * Derives the cull widening and heightening from the shape the pane really fills against the shape its projection was
 * built for, so a pane of any grid cell and any window is culled for the whole picture it shows.
 * @param width Pane width in pixels, zero for the neutral shape.
 * @param height Pane height in pixels, zero for the neutral shape.
 * @param projection_aspect Width over height the pane's projection was built for.
 */
void Camera_SetCullPane(float width, float height, float projection_aspect)
{
    float widening = 1.0f;
    float heightening = 1.0f;
    if (width > 0.0f && height > 0.0f && projection_aspect > 0.0f) {
        const float ratio = (width / height) / projection_aspect;
        /* A ratio of zero, infinity or NaN has no finite cull factor, so it keeps the neutral shape. */
        if (isnormal(ratio) && isfinite(1.0f / ratio)) {
            if (ratio > 1.0f) widening = ratio;
            else heightening = 1.0f / ratio;
        }
    }
    Camera_SetCullWidening(widening);
    Camera_SetCullHeightening(heightening);
}

void Camera_FitLens(float surface_aspect, float *fovy, float *aspect)
{
    const float wider = surface_aspect / CAMERA_BASE_ASPECT;
    if (wider < 1.0f) *fovy = atanf(tanf(*fovy * HALF_DEG_TO_RAD) / wider) * (2.0f / DEG_TO_RAD);
    *aspect *= wider;
}

void Camera_FitSlopes(float surface_aspect, float *vertical_slope, float *horizontal_slope)
{
    const float wider = surface_aspect / CAMERA_BASE_ASPECT;
    if (wider > 1.0f) *horizontal_slope *= wider;
    else *vertical_slope /= wider;
}

void Camera_FitTour(float base_slope, float window_aspect, float *vertical_slope, float *horizontal_slope)
{
    *vertical_slope = base_slope / fminf(window_aspect, CAMERA_TOUR_ASPECT);
    *horizontal_slope = *vertical_slope * window_aspect;
}

void Camera_AnchorWeapon(float mf[16], float surface_aspect)
{
    const float wider = surface_aspect / CAMERA_BASE_ASPECT;
    /* Each adds a multiple of clip w to clip x or y, so the edge the weapon is held at stays where it was. */
    const int row = wider > 1.0f ? 0 : 1;
    const float shift = wider > 1.0f ? 1.0f - 1.0f / wider : wider - 1.0f;
    for (int column = 0; column < 4; ++column) mf[column * 4 + row] += shift * mf[column * 4 + 3];
}

/**
 * Sets the gameplay field of view of every player.
 * @param degrees Vertical field of view in degrees, zero for the scene default.
 */
void Camera_SetFov(int degrees)
{
    for (int i = 0; i < COM_SEAT_MAX; ++i)
        (void)Com_SeatSetFov(seat_table(), i, degrees);
}

/**
 * Sets the gameplay field of view of one player.
 * @param player Seat index below COM_SEAT_MAX.
 * @param degrees Vertical field of view in degrees, zero for the scene default.
 * @return COM_SEAT_OK, COM_SEAT_ERR_RANGE for a seat that does not exist or COM_SEAT_ERR_INVALID for a bad angle.
 */
int Camera_SetPlayerFov(int player, int degrees)
{
    return Com_SeatSetFov(seat_table(), player, degrees);
}

/**
 * Gives the slope the cartridge draws half of an angle of its lens with.
 * @param degrees Angle of the lens, above 0 and under 180.
 * @return Tangent of half the vertical angle of the picture.
 */
static float drawn_half_slope(float degrees)
{
    const float angle = degrees * DEG_TO_RAD;
    return tanf(atan2f(sinf(angle) * (CAMERA_FOVY_SHAPE / CAMERA_BASE_ASPECT), cosf(angle)) * 0.5f);
}

/**
 * Computes the gameplay vertical field of view of a player with the zoom on it, as strong as on the lens of the game.
 * @param player Seat index, a seat outside the contract has no custom field of view.
 * @param zoom_blend Zoom blend from zero to one.
 * @param zoom_fov Field of view in degrees the lens of the game has at full zoom.
 * @param fovy Receives the field of view in degrees, clamped to one through 179.
 * @return Nonzero when the player sets a field of view, zero to keep the scene default.
 */
int Camera_GameplayFovy(int player, float zoom_blend, float zoom_fov, float *fovy)
{
    const int degrees = Com_SeatFov(seat_table(), player);
    if (!degrees) return 0;
    *fovy = (float)degrees;
    if (zoom_blend == 0.0f) return 1;
    const float authored = CAMERA_GAME_FOVY + zoom_blend * (zoom_fov - CAMERA_GAME_FOVY);
    float zoomed = authored;
    if (authored > 0.0f && authored < 180.0f) {
        const float power = drawn_half_slope(CAMERA_GAME_FOVY) / drawn_half_slope(authored);
        zoomed = atanf(tanf((float)degrees * HALF_DEG_TO_RAD) / power) * (2.0f / DEG_TO_RAD);
    }
    *fovy = fminf(179.0f, fmaxf(1.0f, zoomed));
    return 1;
}

/**
 * Converts a tangent of the full angle into the tangent of the half angle.
 * @param slope Tangent of the full angle.
 * @return Tangent of the half angle.
 */
static float projection_slope(float slope)
{
    return slope / (sqrtf(1.0f + slope * slope) + 1.0f);
}

/**
 * Applies a custom field of view to a projection and widens the cull slopes to match.
 * @param custom_fovy Custom vertical field of view in degrees.
 * @param neutral_slope Tangent of the scene's neutral vertical angle.
 * @param vertical_slope Vertical cull slope, scaled in place.
 * @param horizontal_slope Horizontal cull slope, scaled in place.
 * @return The vertical field of view to render with, in degrees.
 */
float Camera_ApplyFov(float custom_fovy, float neutral_slope, float *vertical_slope, float *horizontal_slope)
{
    const float neutral = projection_slope(neutral_slope);
    if (neutral <= 0.0f) return custom_fovy;
    const float ratio = tanf(custom_fovy * HALF_DEG_TO_RAD) / neutral;
    const float rendered = projection_slope(*vertical_slope) * ratio;
    const float cull_scale = fmaxf(1.0f, ratio);
    *vertical_slope *= cull_scale;
    *horizontal_slope *= cull_scale;
    return atanf(rendered) * (2.0f / DEG_TO_RAD);
}

/**
 * Grows the cull half extents to cover the view frustum at the far plane, then applies the window cull factors.
 * @param far_plane Distance of the far plane.
 * @param fovy Vertical field of view in degrees, a value outside zero to 180 adds no frustum extent.
 * @param aspect Width over height of the view.
 * @param half_x Cull half width, updated in place.
 * @param half_y Cull half height, updated in place.
 * @return Nonzero when either extent changed.
 */
int Camera_CullExtents(float far_plane, float fovy, float aspect, float *half_x, float *half_y)
{
    float x = *half_x;
    float y = *half_y;
    if (fovy > 0.0f && fovy < 180.0f) {
        const float half = fovy * CULL_HALF_RADIANS_PER_DEGREE;
        const float projected_y = far_plane * sinf(half) / cosf(half);
        const float projected_x = projected_y * aspect;
        if (x < projected_x) x = projected_x;
        if (y < projected_y) y = projected_y;
    }
    x *= atomic_load_explicit(&cull_widening, memory_order_relaxed);
    y *= atomic_load_explicit(&cull_heightening, memory_order_relaxed);
    const int changed = (x != *half_x) || (y != *half_y);
    *half_x = x;
    *half_y = y;
    return changed;
}

/**
 * Writes the identity matrix.
 * @param mf Column-major 4x4 matrix that receives the identity.
 */
static void mat4_identity(float mf[16])
{
    memset(mf, 0, 16 * sizeof(float));
    mf[0] = 1.0f;
    mf[5] = 1.0f;
    mf[10] = 1.0f;
    mf[15] = 1.0f;
}

/**
 * Builds a look-at view matrix.
 * @param mf Column-major 4x4 matrix that receives the view.
 * @param x_eye Eye x.
 * @param y_eye Eye y.
 * @param z_eye Eye z.
 * @param x_at Target x.
 * @param y_at Target y.
 * @param z_at Target z.
 * @param x_up Up hint x.
 * @param y_up Up hint y.
 * @param z_up Up hint z.
 */
void Camera_LookAt(float mf[16], float x_eye, float y_eye, float z_eye, float x_at, float y_at, float z_at,
                   float x_up, float y_up, float z_up)
{
    mat4_identity(mf);
    float x_look = x_at - x_eye;
    float y_look = y_at - y_eye;
    float z_look = z_at - z_eye;
    float inv_len = -1.0f / sqrtf(x_look * x_look + y_look * y_look + z_look * z_look);
    x_look *= inv_len;
    y_look *= inv_len;
    z_look *= inv_len;

    float x_right = y_up * z_look - z_up * y_look;
    float y_right = z_up * x_look - x_up * z_look;
    float z_right = x_up * y_look - y_up * x_look;
    inv_len = 1.0f / sqrtf(x_right * x_right + y_right * y_right + z_right * z_right);
    x_right *= inv_len;
    y_right *= inv_len;
    z_right *= inv_len;

    x_up = y_look * z_right - z_look * y_right;
    y_up = z_look * x_right - x_look * z_right;
    z_up = x_look * y_right - y_look * x_right;
    inv_len = 1.0f / sqrtf(x_up * x_up + y_up * y_up + z_up * z_up);
    x_up *= inv_len;
    y_up *= inv_len;
    z_up *= inv_len;

    mf[0] = x_right;
    mf[4] = y_right;
    mf[8] = z_right;
    mf[12] = -(x_eye * x_right + y_eye * y_right + z_eye * z_right);
    mf[1] = x_up;
    mf[5] = y_up;
    mf[9] = z_up;
    mf[13] = -(x_eye * x_up + y_eye * y_up + z_eye * z_up);
    mf[2] = x_look;
    mf[6] = y_look;
    mf[10] = z_look;
    mf[14] = -(x_eye * x_look + y_eye * y_look + z_eye * z_look);
    mf[3] = 0.0f;
    mf[7] = 0.0f;
    mf[11] = 0.0f;
    mf[15] = 1.0f;
}

/**
 * Builds a perspective projection matrix and its normalisation word.
 * @param mf Column-major 4x4 matrix that receives the projection.
 * @param persp_norm Receives the perspective normalisation word, or NULL to skip it.
 * @param fovy Vertical field of view in degrees.
 * @param aspect Width over height of the view.
 * @param near_z Distance of the near plane.
 * @param far_z Distance of the far plane.
 * @param scale Factor applied to every matrix element.
 */
void Camera_Perspective(float mf[16], uint16_t *persp_norm, float fovy, float aspect, float near_z, float far_z,
                        float scale)
{
    mat4_identity(mf);
    const float angle = (fovy * DEG_TO_RAD) * 0.5f;
    const float cot = cosf(angle) / sinf(angle);
    mf[0] = cot / aspect;
    mf[5] = cot;
    mf[10] = (near_z + far_z) / (near_z - far_z);
    mf[11] = -1.0f;
    mf[14] = 2.0f * near_z * far_z / (near_z - far_z);
    mf[15] = 0.0f;
    for (int i = 0; i < 16; ++i) mf[i] *= scale;
    if (persp_norm) {
        if (!(near_z + far_z > 2.0f)) *persp_norm = 0xFFFFu;
        else {
            const float norm = 131072.0f / (near_z + far_z);
            const uint16_t value = (uint16_t)(uint32_t)norm;
            *persp_norm = value ? value : 1u;
        }
    }
}

/**
 * Converts a float to an unsigned 32 bit integer with the saturating rules of the original conversion.
 * @param value Float to convert.
 * @return The truncated value, saturated at the ends of the range, with NaN reading as 0x7FFFFFFF.
 */
uint32_t Game_F32ToU32(float value)
{
    uint32_t bits;
    memcpy(&bits, &value, sizeof bits);
    const uint32_t sign = bits >> 31U;
    const uint32_t exp = (bits >> 23U) & 0xFFu;
    const uint32_t frac = bits & 0x007FFFFFu;
    if (exp == 0xFFu) {
        if (frac != 0u) return 0x7FFFFFFFu;
        return sign ? 0x80000000u : 0xFFFFFFFFu;
    }
    if (exp < 127u) return 0u;
    if (sign) {
        if (exp >= 158u) return 0x80000000u;
    } else {
        if (exp >= 159u) return 0xFFFFFFFFu;
    }
    const uint32_t mant = 0x00800000u | frac;
    const uint32_t mag = exp >= 150u ? (mant << (exp - 150u)) : (mant >> (150u - exp));
    return sign ? (uint32_t)(0u - mag) : mag;
}
