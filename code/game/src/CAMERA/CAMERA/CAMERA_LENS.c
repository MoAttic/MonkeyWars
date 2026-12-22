/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file CAMERA_LENS.c
 * @brief Native C23 camera lens, Hor+/Vert+ cull extents, look-at, perspective, and float conversion math.
 */
#include "CAMERA/CAMERA_LENS.H"

#include <math.h>
#include <stdatomic.h>
#include <string.h>

enum { CAMERA_LENS_PLAYERS = 4 };
static atomic_int gameplay_fov[CAMERA_LENS_PLAYERS];
static _Atomic(float) cull_widening = 1.0f;
static _Atomic(float) cull_heightening = 1.0f;

static constexpr float CULL_HALF_RADIANS_PER_DEGREE = 0.008726647f;
static constexpr float DEG_TO_RAD = 0x1.1df46ap-6f;
static constexpr float HALF_DEG_TO_RAD = 0x1.1df46ap-7f;

void Camera_SetCullWidening(float widening)
{
    atomic_store_explicit(&cull_widening, fmaxf(1.0f, widening), memory_order_relaxed);
}

void Camera_SetCullHeightening(float heightening)
{
    atomic_store_explicit(&cull_heightening, fmaxf(1.0f, heightening), memory_order_relaxed);
}

void Camera_SetCullWindow(unsigned width, unsigned height)
{
    float widening = 1.0f;
    float heightening = 1.0f;
    if (width && height) {
        const float ratio = ((float)width / (float)height) / (4.0f / 3.0f);
        if (ratio > 1.0f) widening = ratio;
        else heightening = 1.0f / ratio;
    }
    Camera_SetCullWidening(widening);
    Camera_SetCullHeightening(heightening);
}

void Camera_SetFov(int degrees)
{
    for (int i = 0; i < CAMERA_LENS_PLAYERS; ++i)
        atomic_store_explicit(&gameplay_fov[i], degrees, memory_order_relaxed);
}

void Camera_SetPlayerFov(int player, int degrees)
{
    if (player < 0 || player >= CAMERA_LENS_PLAYERS) return;
    atomic_store_explicit(&gameplay_fov[player], degrees, memory_order_relaxed);
}

int Camera_GameplayFovy(int player, float zoom_blend, float zoom_fov, float *fovy)
{
    const int slot = (player >= 0 && player < CAMERA_LENS_PLAYERS) ? player : 0;
    const int degrees = atomic_load_explicit(&gameplay_fov[slot], memory_order_relaxed);
    if (!degrees) return 0;
    const float blended = (float)degrees + zoom_blend * (zoom_fov - (float)degrees);
    *fovy = fminf(179.0f, fmaxf(1.0f, blended));
    return 1;
}

static float projection_slope(float slope)
{
    return slope / (sqrtf(1.0f + slope * slope) + 1.0f);
}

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

static void mat4_identity(float mf[16])
{
    memset(mf, 0, 16 * sizeof(float));
    mf[0] = 1.0f;
    mf[5] = 1.0f;
    mf[10] = 1.0f;
    mf[15] = 1.0f;
}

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
        if (near_z + far_z <= 2.0f) *persp_norm = 0xFFFFu;
        else {
            const float norm = 131072.0f / (near_z + far_z);
            const uint16_t value = (uint16_t)(uint32_t)norm;
            *persp_norm = value ? value : 1u;
        }
    }
}

uint32_t Game_F32ToU32(float value)
{
    uint32_t bits;
    memcpy(&bits, &value, sizeof bits);
    const uint32_t sign = bits >> 31;
    const uint32_t exp = (bits >> 23) & 0xFFu;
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
