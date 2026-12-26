/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The strict reader of motech.sky/1, the cloud layers over a pack arena.
 *
 * A layer is flat and lies height + rise * eye over zero, where eye is the height of the camera. Its texture repeats
 * every tile metres, slides back by the part slide of the camera's way and drifts. It is seen from below only, shows
 * from fade[0] under it and in full from fade[1], and at the level distance d from the camera it keeps the square of
 * 1 - d / reach of its opacity. The layers are drawn in their order.
 */
#ifndef PACK_SKY_H
#define PACK_SKY_H

#include <stddef.h>
#include <stdint.h>

#include "motech/pack.h"
#include "motech/status.h"

#ifdef __cplusplus
extern "C" {
#endif

enum { PACK_SKY_LAYERS = 4, PACK_SKY_PATH_BYTES = 192 };

/** One cloud layer, in metres. */
typedef struct Pack_SkyLayer {
    float height, tile, opacity;
} Pack_SkyLayer;

/** One sky.json. */
typedef struct Pack_Sky {
    char texture[PACK_SKY_PATH_BYTES]; /* pack path of the PNG every layer shows */
    float rise, slide;                 /* parts of the camera's way, 0 to 1 */
    float drift[2];                    /* metres each second along x and z */
    float fade[2];                     /* metres under a layer: it starts to show, it shows in full */
    float reach;                       /* metres */
    uint32_t layer_count;
    Pack_SkyLayer layers[PACK_SKY_LAYERS];
} Pack_Sky;

/**
 * Reads the text of one sky.json. Every member of the schema is required and no other is taken.
 * @param text The document.
 * @param size Bytes of the document.
 * @param out Receives the sky, zeroed on a refusal.
 * @param why Receives the reason of a refusal, or null.
 * @param capacity Size of why.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a bad argument or MOTECH_ERR_FORMAT for a document that breaks the schema.
 */
int Pack_SkyParse(const char *text, size_t size, Pack_Sky *out, char *why, size_t capacity);

/**
 * Reads <directory>/sky.json of a mounted pack.
 * @return MOTECH_ERR_NOT_FOUND for an arena with no sky, which writes no reason, else the status of the read or of
 * Pack_SkyParse.
 */
int Pack_SkyLoad(MoTechVfs *vfs, const char *directory, Pack_Sky *out, char *why, size_t capacity);

#ifdef __cplusplus
}
#endif

#endif
