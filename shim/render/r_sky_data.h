/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef R_SKY_DATA_H
#define R_SKY_DATA_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The sky owners as native data. The game gives each owner's source values to these functions, which return the
 * vertices and records the guest list was built from. The game writes the same guest commands from them, so the
 * picture stays as it was, and the renderer can draw the same data as a native mesh. Nothing here reads guest memory.
 * This header holds no renderer types so the game units can include it. */

/* Sky_DrawClippedEffectFan: the fan of one effect layer, already clipped against the view's plane. */
typedef struct {
    float x, y, z;
} R_SkyPoint;

typedef struct {
    R_SkyPoint points[5]; /* the fan: the centre first, then four rim points */
    float fan_centre_y;     /* view->fan[0].y */
    float fan_rim_y_sum;    /* view->fan[1].y + [2].y + [3].y + [4].y */
    uint8_t centre[3];
    uint8_t rim[3];
    float fade;      /* alpha of the centre point */
    float offset_s;  /* object offsetS, added to the texture coordinates */
    float offset_t;
} R_SkyFanInput;

/* One vertex as the guest wrote it (UnitVtx): positions and texture coordinates are the 16 bit values of the list. */
typedef struct {
    int16_t x, y, z;
    int16_t s, t; /* S10.5 texels */
    uint8_t r, g, b, a;
} R_SkyVertex;

enum { R_SKY_FAN_MAX_TRIANGLES = 4 };

/* True when the fan sits below the view's centre point (the facing the fan draws). */
int R_SkyFanBelow(float fan_centre_y, float fan_rim_y_sum);

/* Builds the visible triangles of a fan, three vertices each, in the order the guest drew them. Returns the number of
 * triangles (0 to 4). face_out, when given, gets the face index (0 to 3) of each, which the guest used as vertex slot. */
size_t R_SkyFanBuild(const R_SkyFanInput *in, R_SkyVertex out[3 * R_SKY_FAN_MAX_TRIANGLES],
                          uint8_t face_out[R_SKY_FAN_MAX_TRIANGLES]);

/* The material record of a fan: what the guest loaded into TMEM and the combiner. Equal records draw alike. */
typedef struct {
    uint32_t texture_id; /* the texture resource the layer names */
    uint32_t frame;      /* animation frame shown */
    int32_t scale_s;     /* log scaled tile size the guest loaded */
    int32_t scale_t;
    uint32_t combine;    /* Geometry_SetCombineMode preset: 32 uses the env colour, 33 does not */
    uint8_t env[3];      /* env colour, used by preset 32 */
    uint8_t pad;         /* always zero, so records compare as bytes */
    uint32_t texel_hash_lo; /* R_SkyTexelHash of the decoded frame, so equal texels share one texture */
    uint32_t texel_hash_hi;
    uint32_t palette;    /* palette variation (the secondary index of the frame load) */
} R_SkyFanMaterialKey;

/* The texels of one frame as the guest loads them into TMEM (Textload_LoadTextureFrame). The frame header names a
 * format: 0 is CI8 with a 256 entry palette, 1 and 3 are CI4 with a 16 entry palette, 2 is RGBA32. Width and height are
 * 1 << log2. Palette entries are RGBA16 (5551) and CI4 holds the high nibble first. Bytes are in the order the cartridge
 * stores them, big endian. */
enum { R_SKY_FRAME_MAX_LOG2 = 10 };

/* Bytes of texel data a frame occupies, or 0 for an unknown format or size. */
size_t R_SkyFrameBytes(int format, int log2_width, int log2_height);
/* Entries of palette a format reads, 0 for RGBA32. */
size_t R_SkyFramePaletteEntries(int format);

/* Decodes a frame to RGBA8 rows from the top, width * height * 4 bytes. Returns 0 when the format or size is unknown or
 * a palette is missing. */
int R_SkyDecodeFrame(int format, int log2_width, int log2_height, const uint8_t *texels,
                          const uint8_t *palette, uint8_t *rgba_out);

/* FNV-1a over the size and the decoded texels. The same texels give the same hash whatever frame or resource held them. */
uint64_t R_SkyTexelHash(const uint8_t *rgba, uint32_t width, uint32_t height);

/* A cache of material slots keyed by their source data. The first lookup of a key adds a slot, later ones return it. */
typedef struct {
    R_SkyFanMaterialKey *keys;
    size_t count;
    size_t capacity;
} R_SkyMaterialCache;

/* Returns the slot of key, adding it when new. -1 when memory ran out. */
int32_t R_SkyMaterialCacheSlot(R_SkyMaterialCache *cache, const R_SkyFanMaterialKey *key);
void R_SkyMaterialCacheRelease(R_SkyMaterialCache *cache);

/* Sky_DrawLensFlare: the sprites of one flare, in the order the guest drew them. */
typedef struct {
    float x, y;      /* screen position of the source in reference pixels */
    float intensity; /* 0..1 */
    int32_t special; /* the source flare, not a trailing one */
    int32_t view_width;
    int32_t view_height;
    float radii[7];
    int32_t alphas[7];
    int32_t colors[21];
} R_SkyFlareInput;

typedef struct {
    int16_t x, y;     /* top left of the sprite */
    float size;       /* scale of the sprite */
    int32_t resource; /* sprite resource 600 or 601 */
    int32_t env[3];
    float env_alpha;  /* as the guest computed it, before its 8 bit conversion */
} R_SkyFlareQuad;

enum { R_SKY_FLARE_MAX_QUADS = 7 };

/* Returns the number of sprites, 0 to 7. */
size_t R_SkyFlareBuild(const R_SkyFlareInput *in, R_SkyFlareQuad out[R_SKY_FLARE_MAX_QUADS]);

/* The native draw of the sky owners, behind the r_nativeWorld setting (R_WorldMode).
 * 0 keeps the guest draws alone, which is the picture the hashes cover.
 * 1 also submits the native draw after the guest's.
 * 2 draws the native one in place of the guest's, to diff the two pictures. */
extern int R_WorldMode;

/* One sky fan: the triangles the guest drew and the frame the guest loaded for them. The texels and palette point at
 * the cartridge's bytes in the order it stores them (R_SkyDecodeFrame). scale_s and scale_t are the gSPTexture
 * scales over 65536. The submit function returns the id of a stored draw, or 0 when it drew nothing. It is set by the
 * renderer when it opens and is null in the game's own unit tests. */
typedef struct {
    const R_SkyVertex *vertices;
    size_t triangles;
    const uint8_t *texels;
    const uint8_t *palette;
    int format;
    int log2_width;
    int log2_height;
    float scale_s;
    float scale_t;
    uint32_t combine; /* 32 uses the env colour, 33 does not */
    uint8_t env[3];
} R_SkyFanSubmit;

extern uint64_t (*R_SkyFanNativeSubmit)(const R_SkyFanSubmit *fan);

/* One I4 intensity tile of a lens flare sprite and the texture rectangle the guest draws it as. The rectangle is in
 * the RDP screen in quarter pixels, dsdx and dtdy are the texture steps with 10 fraction bits. The pixels are the
 * tile's 4 bit intensities, high nibble first, width * height / 2 bytes. env is the guest's environment colour. The
 * flare combiner is (env - prim) * texel + prim with alpha texel * env alpha. The game sets prim to black in the
 * list when the native flare is on and passes no prim here, so the colour is env * texel. */
typedef struct {
    const uint8_t *pixels;
    uint32_t width, height;
    uint32_t left, top, right, bottom;
    int32_t dsdx, dtdy;
    uint8_t env[4];
} R_SkyFlareTile;

/* With parts null, answers whether the renderer can draw the tile natively now (false on a widescreen picture, where
 * the interpreter places a texture rectangle by its own rules, or for an empty tile). With parts set, registers the
 * texture and fills the four packet parts of n64c_dl_tags.h (N64cDlTexRect) the game writes as tagged no-ops. Null in
 * the game's own unit tests. */
extern int (*R_SkyFlareNativeTile)(const R_SkyFlareTile *tile, uint64_t parts[4]);

#ifdef __cplusplus
}
#endif

#endif
