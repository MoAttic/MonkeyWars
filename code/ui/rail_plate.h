/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Metal plate patches over the chrome rails of the Trial Catalog, Player Stats and Character Select pages.
 *
 * The cartridge bakes things into the rail art that the port does not want: the yellow button socket beside the
 * PLAYERS, OPTIONS and SKINS tab, a faint dark outline around the Trial Catalog's bust and weapon container, and a framed
 * empty box below its fourth weapon slot. This module says where they are, as rects of the rail art (100 by 217, the art
 * a rail rect is drawn from), so the presenter can lay procedural metal over each and draw the prompt cap of the active
 * input device in the socket. The socket is covered by a dark chrome disc that matches the recessed surround, and the
 * rest by tileable plate in the rail's grey. It also keeps the 3D bust's scissor inside the bust's inner bezel.
 * Pure C: no SDL, no GL, no file reads. Every rect is [x0, y0, x1, y1]. */
#ifndef RAIL_PLATE_H
#define RAIL_PLATE_H

#include "steel_caps.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    RAIL_ART_W = 100,
    RAIL_ART_H = 217,
    RAIL_PLATE_TEX = 64,        /* edge of the plate and disc textures, texels */
    RAIL_PLATE_TILE = 16,       /* the art rail units one plate texture covers, on both axes */
    RAIL_PLATE_PATCH_MAX = 6,
    RAIL_PLATE_TILE_MAX = 64,   /* tiles one patch may take */
    RAIL_OWNER_CHARACTER_SELECT = 7,
    RAIL_OWNER_WEAPON_LOADOUT = 8,
    RAIL_OWNER_TRIAL_CATALOG = 10,
    RAIL_OWNER_PLAYER_STATS = 16,
    RAIL_OWNER_PAUSE_BAY = 22,
    MWUI_RAIL_LEFT = 0,
    MWUI_RAIL_RIGHT = 1
};

/* The prompt the socket shows: the option button, which is C-UP on the cartridge pad. */
#define RAIL_SOCKET_GLYPH PROMPT_OPTION

typedef enum {
    RAIL_PATCH_SOCKET = 0,      /* the baked button socket and its yellow disc: drawn as a chrome disc */
    RAIL_PATCH_SLOT4_BOX,       /* the empty framed box below the fourth weapon slot */
    UI_RAIL_PATCH_OUTLINE_TOP,     /* the outer 1 px dark outline of the combined container, top */
    RAIL_PATCH_OUTLINE_RIGHT,
    RAIL_PATCH_TRIM,
    RAIL_PATCH_BLANK,
    UI_RAIL_PATCH_OUTLINE_BOTTOM
} RailPatchKind;

typedef struct {
    int kind;
    int rail;      /* MWUI_RAIL_LEFT or MWUI_RAIL_RIGHT: the rail whose art the rect is in */
    float rect[4]; /* in that rail's art units */
} RailPatch;

/* The patches of a page, by its screen owner id, written to out (at most cap). Owners 10 (Trial Catalog) takes the socket,
 * the slot 4 box and the outline on its left rail, 16 (Player Stats) the left socket, 7 and 8 (Character Select and the
 * weapon loadout) the socket of each rail. Returns the count, 0 for any other page. The left side of the outline is not
 * patched: it lies on the rail's dark chrome edge and has no outline to remove. */
int rail_plate_patches(int owner, RailPatch *out, int cap);

/* Character preview bits run across each row before moving down. */
enum { RAIL_CHARACTER_PATCH_MAX = 16 };
int rail_character_patches(unsigned occupied, RailPatch out[RAIL_CHARACTER_PATCH_MAX]);
int rail_empty_bay(int owner, RailPatch *out);

/* The fill of the empty space under the weapon slots: the dark recessed bay colour the Pause Bay's bays have. */
#define RAIL_BAY_FILL_RGB 0x00141518u

/* Whether a patch is one flat fill, and its colour 0xRRGGBB when it is. The slot 4 box is the recessed bay fill and not a
 * light plate, so the empty space below the weapon slots reads as part of the dark bay beside it. */
int rail_plate_fill_rgb(int kind, uint32_t *rgb);

/* True when the page draws a prompt cap in a socket. */
int rail_plate_has_socket(int owner);

/* The disc that covers a socket, as centre and radius in art units of the rail. */
void rail_plate_socket_disc(int rail, float out[3]);

/* Maps a rail art rect into the pixels of the rail rect [x0, y0, x1, y1] it is drawn on. */
void rail_plate_to_pixels(const float rail_px[4], const float art[4], float out[4]);

/* The art rect of the cap drawn in a socket: the cap of cap_w by cap_h steel cap pixels, kept in its aspect, centred in the
 * disc and never past its inner face. */
void rail_plate_cap_rect(int rail, int cap_w, int cap_h, float out[4]);

/* The cap that names the socket's prompt for an input family. */
void rail_plate_socket_cap(InputFamily family, SteelCap *out);

/* One tile of plate: the rect it covers in art units and the texture area (0 to 1) it shows. */
typedef struct {
    float rect[4];
    float uv[4];
} RailPlateQuad;

/* Cuts dst (art units) into tiles of the plate texture on one grid that starts at the art's origin, so patches next to
 * each other and next to old patches continue the same metal with no seam. Returns the tile count (at most cap). */
int rail_plate_tiles(const float dst[4], RailPlateQuad *out, int cap);

/* A tileable metal plate in the rail's colour: size by size RGBA8, every edge continuing into the opposite one. */
void rail_plate_rgba(uint8_t *rgba, int size);

/* The chrome disc of a socket: size by size RGBA8, opaque inside, a darker rim at its edge and clear outside it. The face
 * has the tone of the recessed chrome around the socket, darker than the plate. */
void rail_plate_disc_rgba(uint8_t *rgba, int size);

/* The 3D bust's scissor limit in the pixels of the rail rect: the bust's inner bezel taken in by the bevel, so the picture
 * never reaches the bezel itself. */
void rail_plate_bust_limit(const float rail_px[4], float out[4]);

/* Clamps a scissor [x0, y0, x1, y1] to limit. Returns 0 when nothing is left (out holds an empty rect). */
int rail_plate_clamp_scissor(const float clip[4], const float limit[4], float out[4]);

#ifdef __cplusplus
}
#endif

#endif
