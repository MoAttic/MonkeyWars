/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef N64C_NATIVE_TEXTURE_H
#define N64C_NATIVE_TEXTURE_H

#include "native_extract.h"

/* The texture resolver of the native extractor (N64cExtractHooks.resolve_texture). It reads the texels a render tile
 * shows straight from the guest image the last load named, decodes them to RGBA8 and registers them by content with
 * R_RegisterTexture, so the same image is one texture however often it is asked for.
 *
 * Formats: RGBA 16 and 32 bit, colour index 4 and 8 bit through the loaded palette (RGBA16 or IA16 entries, as the other
 * mode names), intensity alpha 4, 8 and 16 bit, intensity 4 and 8 bit (alpha equals the intensity, as on the RDP).
 * Anything else (YUV, the odd sizes the hardware cannot sample) returns R_TEXTURE_NONE and the list stays guest.
 * The image is the tile's G_SETTILESIZE box, so the extractor's uv minus the tile origin lands on it. The decode is
 * texel exact and takes no frame rate or resolution input. */
R_TextureHandle n64c_native_resolve_texture(void *user, const N64cExtractTex *tex, uint32_t *width, uint32_t *height);

#endif
