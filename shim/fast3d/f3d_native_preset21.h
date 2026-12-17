/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The RDP state of the game's scaled transition ("preset 21"): the one draw the renderer replays through the software RDP
 * for its exact dither and coverage. The raster replay (f3d_native_shadow.c) reads the cartridge's own words and the Fast3D
 * draw (f3d_native_raster.h) reads Fast3D's packed form; both name the state here, once. The low nibble of the OtherMode
 * high word is reserved and differs between the cartridge stream and the GBI, so it is shifted out of the comparison. */
#ifndef N64C_F3D_NATIVE_PRESET21_H
#define N64C_F3D_NATIVE_PRESET21_H

#include <stdint.h>

#define N64C_PRESET21_MODE_H_HIGH 0x102c1u /* OtherMode high word >> 4 */
#define N64C_PRESET21_MODE_L 0x00504240u   /* OtherMode low word */
#define N64C_PRESET21_COMBINE_H 0x511bffu  /* the combiner's two cartridge words, as the RDP command holds them */
#define N64C_PRESET21_COMBINE_L 0x3ffdfe38u

/* The state a shadow replay is asked to serve, in the cartridge's words: the requester names it, and the replay of the
 * task and the draw of Fast3D each serve exactly the state they were asked for, never one they keep for themselves. */
typedef struct N64cShadowState {
    uint32_t mode_h_high; /* OtherMode high word >> 4 */
    uint32_t mode_l;
    uint32_t combine_h, combine_l;
} N64cShadowState;

#define N64C_PRESET21_STATE \
    { N64C_PRESET21_MODE_H_HIGH, N64C_PRESET21_MODE_L, N64C_PRESET21_COMBINE_H, N64C_PRESET21_COMBINE_L }

#endif
