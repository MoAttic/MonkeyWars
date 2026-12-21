/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef R_MATH_H
#define R_MATH_H
#include "../../shim/n64c_os.h"
/* Public libultra gu contracts, written from the documented behaviour. A float matrix is mf[row][column]
 * (a point is a row vector, translation in row 3). A fixed-point Mtx is 16 words (64 bytes, host word
 * order): words 0..7 hold the signed integer halves of two elements each (even element high), words 8..15
 * the unsigned fractions, element = integer + fraction / 65536. */
void R_MtxIdentF(f32 mf[4][4]);
void R_MtxF2L(f32 mf[4][4], void *mtx);
void R_MtxL2F(f32 mf[4][4], const void *mtx);
/* Bounded float-to-32-bit conversion matching the console unsigned branch
 * without invoking FPU float-to-int instructions that can trap on FE_INVALID. */
u32 R_F32ToU32(f32 value);
/* Right-handed look-at view matrix; the look axis is stored negated (z toward the viewer). */
void R_LookAtF(f32 mf[4][4], f32 xEye, f32 yEye, f32 zEye, f32 xAt, f32 yAt, f32 zAt, f32 xUp, f32 yUp, f32 zUp);
void R_LookAt(void *mtx, f32 xEye, f32 yEye, f32 zEye, f32 xAt, f32 yAt, f32 zAt, f32 xUp, f32 yUp, f32 zUp);
/* fovy in degrees. perspNorm (may be NULL) receives 65536 * 2 / (near + far) as a u16 (0xFFFF when near + far <= 2). */
void R_PerspectiveF(f32 mf[4][4], u16 *perspNorm, f32 fovy, f32 aspect, f32 near, f32 far, f32 scale);
void R_Perspective(void *mtx, u16 *perspNorm, f32 fovy, f32 aspect, f32 near, f32 far, f32 scale);
void R_Lens_set_fov(int degrees);
void R_Lens_set_player_fov(int player, int degrees);
/* How much wider or taller than the cartridge's 4:3 picture the window is (1 or more). The gameplay camera culls its
 * frustum across that full picture (Hor+ horizontally, Vert+ vertically) so no visible edge pops geometry early. */
void R_Lens_set_cull_widening(f32 widening);
f32 R_Lens_cull_widening(void);
void R_Lens_set_cull_heightening(f32 heightening);
/* Sets both from a window (or render target) of width by height pixels: widening is its aspect over 4:3 when wider and
 * heightening is 4:3 over its aspect when taller, so the culling frustum matches the Hor+ and Vert+ picture. A zero size
 * leaves the cartridge's picture (both 1). */
void R_Lens_set_cull_window(unsigned width, unsigned height);
f32 R_Lens_cull_heightening(void);
/* For the gameplay camera call site. ORIGINAL returns zero and leaves *fovy untouched. */
int R_Lens_gameplay_fovy(f32 zoom_blend, f32 zoom_fov, f32 *fovy);
int R_Lens_gameplay_fovy_for(int player, f32 zoom_blend, f32 zoom_fov, f32 *fovy);
/* Retarget the neutral lens and retain camera effects and the cartridge culling margin. */
f32 R_Lens_apply_camera_fov(f32 custom_fovy, f32 neutral_slope, f32 *vertical_slope, f32 *horizontal_slope);
/* The gameplay camera's culling frustum: half_x and half_y are the far face's half extents the cartridge culls with. They
 * grow to hold the projected far face (far_plane, fovy and aspect, the lens the camera draws with), then by the window's
 * Hor+ and Vert+ widening so no visible edge pops geometry early. Returns 1 when either extent changed, else 0. */
int R_Lens_cull_extents(f32 far_plane, f32 fovy, f32 aspect, f32 *half_x, f32 *half_y);
/* sinf and cosf bit for bit as the cartridge computes them (0 for |x| >= 2^28 and NaN), sqrtf from libm (exact). */
f32 R_Sinf(f32 x);
f32 R_Cosf(f32 x);
f32 R_Sqrtf(f32 x);
#endif
