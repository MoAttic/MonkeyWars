/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Metal plate patches over the left chrome rail of the Trial Catalog and Player Stats pages.
 *
 * The cartridge bakes three things into the rail art that the port does not want: the yellow N64 C-UP socket beside the
 * PLAYERS and OPTIONS tab, a faint dark outline around the bust and weapon container, and a framed empty box below the
 * fourth weapon slot. This module says where they are, as rects of the rail art (100 by 217, the art the left rail
 * rect is drawn from), so the presenter can lay seamless procedural metal plate over each and draw the prompt cap of the
 * active input device in the socket. It also keeps the 3D bust's scissor inside the bust's inner bezel.
 * Pure C: no SDL, no GL, no file reads. Every rect is [x0, y0, x1, y1]. */
#ifndef N64C_RAIL_PLATE_H
#define N64C_RAIL_PLATE_H

#include "n64c_steel_caps.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    N64C_RAIL_ART_W = 100,
    N64C_RAIL_ART_H = 217,
    N64C_RAIL_PLATE_TEX = 64,        /* edge of the plate texture, texels */
    N64C_RAIL_PLATE_TILE = 16,       /* the art rail units one plate texture covers, on both axes */
    N64C_RAIL_PLATE_PATCH_MAX = 6,
    N64C_RAIL_PLATE_TILE_MAX = 16,   /* tiles one patch may take */
    N64C_RAIL_OWNER_TRIAL_CATALOG = 10,
    N64C_RAIL_OWNER_PLAYER_STATS = 16
};

/* The prompt the socket shows: the option button, which is C-UP on the N64 pad. */
#define N64C_RAIL_SOCKET_GLYPH N64C_PROMPT_OPTION

typedef enum {
    N64C_RAIL_PATCH_SOCKET = 0,      /* the baked C-UP socket and its yellow disc */
    N64C_RAIL_PATCH_SLOT4_BOX,       /* the empty framed box below the fourth weapon slot */
    N64C_RAIL_PATCH_OUTLINE_TOP,     /* the outer 1 px dark outline of the combined container, top */
    N64C_RAIL_PATCH_OUTLINE_RIGHT,
    N64C_RAIL_PATCH_OUTLINE_BOTTOM
} N64cRailPatchKind;

typedef struct {
    int kind;
    float rect[4]; /* in rail art units */
} N64cRailPatch;

/* The patches of a page, by its screen owner id, written to out (at most cap). Owner 10 (Trial Catalog) takes the socket,
 * the slot 4 box and the outline; owner 16 (Player Stats) takes the socket. Returns the count, 0 for any other page.
 * The left side of the outline is not patched: it lies on the rail's dark chrome edge and has no outline to remove. */
int n64c_rail_plate_patches(int owner, N64cRailPatch *out, int cap);

/* True when the page draws a prompt cap in the socket. */
int n64c_rail_plate_has_socket(int owner);

/* Maps a rail art rect into the pixels of the rail rect [x0, y0, x1, y1] it is drawn on. */
void n64c_rail_plate_to_pixels(const float rail_px[4], const float art[4], float out[4]);

/* The art rect of the cap drawn in the socket: the cap of cap_w by cap_h steel cap pixels, kept in its aspect, centred in
 * the socket and never past it. */
void n64c_rail_plate_cap_rect(int cap_w, int cap_h, float out[4]);

/* The cap that names the socket's prompt for an input family. */
void n64c_rail_plate_socket_cap(N64cInputFamily family, N64cSteelCap *out);

/* One tile of plate: the rect it covers in art units and the texture area (0 to 1) it shows. */
typedef struct {
    float rect[4];
    float uv[4];
} N64cRailPlateQuad;

/* Cuts dst (art units) into tiles of the plate texture on one grid that starts at the art's origin, so patches next to
 * each other and next to old patches continue the same metal with no seam. Returns the tile count (at most cap). */
int n64c_rail_plate_tiles(const float dst[4], N64cRailPlateQuad *out, int cap);

/* A tileable metal plate in the rail's colour: size by size RGBA8, every edge continuing into the opposite one. */
void n64c_rail_plate_rgba(uint8_t *rgba, int size);

/* The 3D bust's scissor limit in the pixels of the rail rect: the bust's inner bezel taken in by the bevel, so the picture
 * never reaches the bezel itself. */
void n64c_rail_plate_bust_limit(const float rail_px[4], float out[4]);

/* Clamps a scissor [x0, y0, x1, y1] to limit. Returns 0 when nothing is left (out holds an empty rect). */
int n64c_rail_plate_clamp_scissor(const float clip[4], const float limit[4], float out[4]);

#ifdef __cplusplus
}
#endif

#endif
