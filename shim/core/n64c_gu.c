/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Public guMtxIdent/gSPMatrix format: the first eight words hold paired
 * signed integer halves, the next eight paired unsigned fractional halves.
 * The float helpers are written from the documented gu contracts (matrix
 * layout, view and projection algebra) and the host libm, without an SDK implementation; sin and cos follow the
 * cartridge's own routines bit for bit (below). */
#include "n64c_gu.h"
#include <math.h>
#include <string.h>
#include <stdatomic.h>

enum { N64C_GU_PLAYERS = 4 };
static atomic_int gameplay_fov[N64C_GU_PLAYERS];
static _Atomic(float) cull_widening = 1.0f;
static _Atomic(float) cull_heightening = 1.0f;

/* Keep the exact projection scale. Rounding down can cull a visible edge. */
void n64c_gu_set_cull_widening(f32 widening)
{
    atomic_store_explicit(&cull_widening, fmaxf(1.0f, widening), memory_order_relaxed);
}

f32 n64c_gu_cull_widening(void)
{
    return atomic_load_explicit(&cull_widening, memory_order_relaxed);
}

void n64c_gu_set_cull_heightening(f32 heightening)
{
    atomic_store_explicit(&cull_heightening, fmaxf(1.0f, heightening), memory_order_relaxed);
}

void n64c_gu_set_cull_window(unsigned width, unsigned height)
{
    f32 widening = 1.0f, heightening = 1.0f;
    if (width && height) {
        const f32 ratio = ((f32)width / (f32)height) / (4.0f / 3.0f);
        if (ratio > 1.0f) widening = ratio;
        else heightening = 1.0f / ratio;
    }
    n64c_gu_set_cull_widening(widening);
    n64c_gu_set_cull_heightening(heightening);}

f32 n64c_gu_cull_heightening(void)
{
    return atomic_load_explicit(&cull_heightening, memory_order_relaxed);
}

void n64c_gu_set_fov(int degrees)
{
    for (int i = 0; i < N64C_GU_PLAYERS; ++i)
        atomic_store_explicit(&gameplay_fov[i], degrees, memory_order_relaxed);
}

void n64c_gu_set_player_fov(int player, int degrees)
{
    if (player < 0 || player >= N64C_GU_PLAYERS) return;
    atomic_store_explicit(&gameplay_fov[player], degrees, memory_order_relaxed);
}

int n64c_gu_gameplay_fovy_for(int player, f32 zoom_blend, f32 zoom_fov, f32 *fovy)
{
    const int slot = player >= 0 && player < N64C_GU_PLAYERS ? player : 0;
    const int degrees = atomic_load_explicit(&gameplay_fov[slot], memory_order_relaxed);
    if (!degrees) return 0;
    const f32 blended = (f32)degrees + zoom_blend * (zoom_fov - (f32)degrees);
    *fovy = fminf(179.0f, fmaxf(1.0f, blended));
    return 1;
}

int n64c_gu_gameplay_fovy(f32 zoom_blend, f32 zoom_fov, f32 *fovy)
{
    return n64c_gu_gameplay_fovy_for(0, zoom_blend, zoom_fov, fovy);
}

/* The game passes atan(slope) to guPerspectiveF, which halves its input. */
static f32 camera_projection_slope(f32 slope)
{
    return slope / (sqrtf(1.0f + slope * slope) + 1.0f);
}

f32 n64c_gu_apply_camera_fov(f32 custom_fovy, f32 neutral_slope, f32 *vertical_slope, f32 *horizontal_slope)
{
    const f32 neutral = camera_projection_slope(neutral_slope);
    if (neutral <= 0.0f) return custom_fovy;

    const f32 ratio = tanf(custom_fovy * 0x1.1df46ap-7f) / neutral;
    const f32 rendered = camera_projection_slope(*vertical_slope) * ratio;
    const f32 cull_scale = fmaxf(1.0f, ratio);
    *vertical_slope *= cull_scale;
    *horizontal_slope *= cull_scale;
    return atanf(rendered) * (2.0f / 0x1.1df46ap-6f);
}

/* The cartridge's half angle in radians for one degree (the camera's g_cameraFrustumAngleConstants[0]). */
#define CULL_HALF_RADIANS_PER_DEGREE 0.008726647f

int n64c_gu_cull_extents(f32 far_plane, f32 fovy, f32 aspect, f32 *half_x, f32 *half_y)
{
    f32 x = *half_x;
    f32 y = *half_y;
    /* The environment angle can be narrower than the lens. Keep any extra margin, but include the projected corners
     * before roll. */
    if (fovy > 0.0f && fovy < 180.0f) {
        const f32 half = fovy * CULL_HALF_RADIANS_PER_DEGREE;
        const f32 projected_y = far_plane * n64c_sinf(half) / n64c_cosf(half);
        const f32 projected_x = projected_y * aspect;
        if (x < projected_x) x = projected_x;
        if (y < projected_y) y = projected_y;
    }
    x *= n64c_gu_cull_widening();
    y *= n64c_gu_cull_heightening();
    const int changed = x != *half_x || y != *half_y;    *half_x = x;
    *half_y = y;
    return changed;
}
void guMtxIdent(void *matrix)
{
    const u32 identity[16] = {
        0x00010000u, 0, 0x00000001u, 0,
        0, 0x00010000u, 0, 0x00000001u,
        0, 0, 0, 0, 0, 0, 0, 0
    };
    memcpy(matrix, identity, sizeof identity);
}
void guMtxIdentF(f32 mf[4][4])
{
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 4; c++) mf[r][c] = r == c ? 1.0f : 0.0f;
}
/* Truncate toward zero and saturate, as the console FPU converts.
 * Uses pure integer IEEE-754 bit math so neither GCC nor Clang can speculate
 * cvttss2si/cvttsd2si when guest FE_INVALID traps are unmasked. */
static s32 fixed16(f32 value)
{
    u32 bits;
    memcpy(&bits, &value, sizeof bits);
    u32 sign = bits >> 31;
    u32 exp = (bits >> 23) & 0xFFu;
    u32 frac = bits & 0x007FFFFFu;
    if (exp == 0xFFu) {
        if (frac != 0u) return INT32_MAX;
        return sign ? INT32_MIN : INT32_MAX;
    }
    if (exp < 111u) return 0;
    if (exp >= 142u) return sign ? INT32_MIN : INT32_MAX;
    u32 mant = 0x00800000u | frac;
    u32 mag = exp >= 134u ? (mant << (exp - 134u)) : (mant >> (134u - exp));
    return sign ? -(s32)mag : (s32)mag;
}
u32 n64c_f32_to_u32(f32 value)
{
    u32 bits;
    memcpy(&bits, &value, sizeof bits);
    u32 sign = bits >> 31;
    u32 exp = (bits >> 23) & 0xFFu;
    u32 frac = bits & 0x007FFFFFu;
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
    u32 mant = 0x00800000u | frac;
    u32 mag = exp >= 150u ? (mant << (exp - 150u)) : (mant >> (150u - exp));
    return sign ? (u32)(0u - mag) : mag;
}
void guMtxF2L(f32 mf[4][4], void *mtx)
{
    u32 *words = mtx;
    for (int index = 0; index < 16; index += 2) {
        u32 even = (u32)fixed16(mf[index / 4][index % 4]);
        u32 odd = (u32)fixed16(mf[index / 4][index % 4 + 1]);
        words[index / 2] = (even & 0xFFFF0000u) | (odd >> 16);
        words[index / 2 + 8] = (even << 16) | (odd & 0xFFFFu);
    }
}
void guMtxL2F(f32 mf[4][4], const void *mtx)
{
    const u32 *words = mtx;
    for (int index = 0; index < 16; index += 2) {
        u32 whole = words[index / 2], fraction = words[index / 2 + 8];
        s32 even = (s32)((whole & 0xFFFF0000u) | (fraction >> 16));
        s32 odd = (s32)((whole << 16) | (fraction & 0xFFFFu));
        mf[index / 4][index % 4] = (f32)even / 65536.0f;
        mf[index / 4][index % 4 + 1] = (f32)odd / 65536.0f;
    }
}
void guLookAtF(f32 mf[4][4], f32 xEye, f32 yEye, f32 zEye, f32 xAt, f32 yAt, f32 zAt, f32 xUp, f32 yUp, f32 zUp)
{
    guMtxIdentF(mf);
    /* Look axis, negated and normalised. */
    f32 xLook = xAt - xEye, yLook = yAt - yEye, zLook = zAt - zEye;
    f32 length = -1.0f / sqrtf(xLook * xLook + yLook * yLook + zLook * zLook);
    xLook *= length; yLook *= length; zLook *= length;
    /* Right axis = up x look, normalised. */
    f32 xRight = yUp * zLook - zUp * yLook;
    f32 yRight = zUp * xLook - xUp * zLook;
    f32 zRight = xUp * yLook - yUp * xLook;
    length = 1.0f / sqrtf(xRight * xRight + yRight * yRight + zRight * zRight);
    xRight *= length; yRight *= length; zRight *= length;
    /* Up axis = look x right, normalised. */
    xUp = yLook * zRight - zLook * yRight;
    yUp = zLook * xRight - xLook * zRight;
    zUp = xLook * yRight - yLook * xRight;
    length = 1.0f / sqrtf(xUp * xUp + yUp * yUp + zUp * zUp);
    xUp *= length; yUp *= length; zUp *= length;
    mf[0][0] = xRight; mf[1][0] = yRight; mf[2][0] = zRight;
    mf[3][0] = -(xEye * xRight + yEye * yRight + zEye * zRight);
    mf[0][1] = xUp; mf[1][1] = yUp; mf[2][1] = zUp;
    mf[3][1] = -(xEye * xUp + yEye * yUp + zEye * zUp);
    mf[0][2] = xLook; mf[1][2] = yLook; mf[2][2] = zLook;
    mf[3][2] = -(xEye * xLook + yEye * yLook + zEye * zLook);
    mf[0][3] = 0.0f; mf[1][3] = 0.0f; mf[2][3] = 0.0f; mf[3][3] = 1.0f;
}
void guLookAt(void *mtx, f32 xEye, f32 yEye, f32 zEye, f32 xAt, f32 yAt, f32 zAt, f32 xUp, f32 yUp, f32 zUp)
{
    f32 mf[4][4];
    guLookAtF(mf, xEye, yEye, zEye, xAt, yAt, zAt, xUp, yUp, zUp);
    guMtxF2L(mf, mtx);
}
void guPerspectiveF(f32 mf[4][4], u16 *perspNorm, f32 fovy, f32 aspect, f32 near, f32 far, f32 scale)
{
    guMtxIdentF(mf);
    /* The cartridge multiplies by its single-precision degrees-to-radians constant. */
    f32 angle = (fovy * 0x1.1df46ap-6f) * 0.5f;
    f32 cot = n64c_cosf(angle) / n64c_sinf(angle);
    mf[0][0] = cot / aspect;
    mf[1][1] = cot;
    mf[2][2] = (near + far) / (near - far);
    mf[2][3] = -1.0f;
    mf[3][2] = 2.0f * near * far / (near - far);
    mf[3][3] = 0.0f;
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 4; c++) mf[r][c] *= scale;
    if (perspNorm) {
        if (near + far <= 2.0f) *perspNorm = 0xFFFFu;
        else {
            f32 norm = 131072.0f / (near + far);
            u16 value = (u16)(u32)norm;
            *perspNorm = value ? value : 1u;
        }
    }
}
void guPerspective(void *mtx, u16 *perspNorm, f32 fovy, f32 aspect, f32 near, f32 far, f32 scale)
{
    f32 mf[4][4];
    guPerspectiveF(mf, perspNorm, fovy, aspect, near, far, scale);
    guMtxF2L(mf, mtx);
}
/* sin and cos as the cartridge computes them (us-rev1 0x802BC200 and 0x802BB630): a reduction by pi split in two
 * doubles and an odd degree-9 polynomial in double, with the single-precision steps sinf takes (its argument, the
 * reduced angle, its square and the final multiply-add are floats). The host libm rounds differently in the last
 * bit, which moved the AI steering (pp-1p-match poll 9738) and so the animation draws. The exponent test reads the
 * float's bits 22..30: below 2^28 the angle is reduced, at or above it (and NaN, infinity) the result is 0. */
static const double trig_poly[5] = { 1.0, -0.16666659550427756, 0.008333066246082155, -0.0001980960290193795,
    2.605780637968037e-06 }; /* 3FF0000000000000 BFC55554BC83656D 3F8110ED3804C2A0 BF29F6FFEEA56814 3EC5DBDF0E314BFE */
static const double trig_inv_pi = 0.3183098861837907;      /* 3FD45F306DC9C883 */
static const double trig_pi_high = 3.1415926218032837;     /* 400921FB50000000 */
static const double trig_pi_low = 3.178650954705639e-08;   /* 3E6110B4611A6263 */
static u32 trig_exponent(f32 x)
{
    u32 bits;
    memcpy(&bits, &x, sizeof bits);
    return (bits >> 22) & 0x1FFu;
}
static double trig_poly_tail(double xsq)
{
    return ((trig_poly[4] * xsq + trig_poly[3]) * xsq + trig_poly[2]) * xsq + trig_poly[1];
}
f32 n64c_sinf(f32 x)
{
    u32 xpt = trig_exponent(x);
    if (xpt < 255) {
        if (xpt < 230) return x;
        f32 xsq = x * x;
        f32 poly = (f32)trig_poly_tail((double)xsq);
        f32 term = x * xsq;
        return x + term * poly;
    }
    if (xpt >= 310) return 0.0f;
    f32 dn = (f32)((double)x * trig_inv_pi);
    s32 n = (s32)(dn >= 0.0f ? dn + 0.5f : dn - 0.5f);
    double nd = (double)(f32)n;
    x = (f32)((double)x - nd * trig_pi_high);
    x = (f32)((double)x - nd * trig_pi_low);
    f32 xsq = x * x;
    f32 poly = (f32)trig_poly_tail((double)xsq);
    f32 term = x * xsq;
    f32 result = x + term * poly;
    return (n & 1) ? -result : result;
}
f32 n64c_cosf(f32 x)
{
    if (trig_exponent(x) >= 310) return 0.0f;
    double dx = (double)fabsf(x);
    double dn = dx * trig_inv_pi + 0.5;
    s32 n = (s32)(dn >= 0.0 ? dn + 0.5 : dn - 0.5);
    double nd = (double)n - 0.5;
    dx = dx - nd * trig_pi_high;
    dx = dx - nd * trig_pi_low;
    double xsq = dx * dx;
    double poly = trig_poly_tail(xsq);
    double term = dx * xsq;
    f32 result = (f32)(dx + term * poly);
    return (n & 1) ? -result : result;
}
f32 n64c_sqrtf(f32 x) { return sqrtf(x); }
