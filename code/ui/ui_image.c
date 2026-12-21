/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "ui_image.h"
#include "renderer/r_render.h"
#include "renderer/r_shadow.h"
#include "renderer/r_tags.h"
#include <math.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static atomic_int g_ui_switch = -1; /* -1 unread, 0 off, 1 on */

void UI_ImagesSetEnabled(bool on) { atomic_store(&g_ui_switch, on ? 1 : 0); }

bool UI_ImagesActive(void) {
    int state = atomic_load(&g_ui_switch);
    if (state < 0) {
        const char *env = getenv("RW_UI_IMAGES");
        state = env && env[0] == '0' ? 0 : 1;
        atomic_store(&g_ui_switch, state);
    }
    return state == 1;
}

bool UI_ImagesPart(const char *name) {
    (void)name; /* every part is native while the switch is on: no guest command draws a part any more */
    return UI_ImagesActive();
}

bool UI_FillWanted(int left, int top, int right, int bottom) {
    return UI_ImagesPart("fill") && R_RenderFillInListExact(left, top, right, bottom);
}

bool UI_SpansWanted(void) { return UI_ImagesActive() || R_ShadowActive(); }

/* One 5551 colour from its two cartridge order bytes. Quirk, an old cartridge one erased: the RDP widens 5 bits to 8 by
 * shifting, which leaves white at 248. The widened value repeats the top bits so white is 255. */
static void put_5551(uint8_t *out, const uint8_t *entry, bool keep_alpha) {
    const unsigned v = (unsigned)entry[0] << 8u | entry[1];
    const unsigned r = v >> 11u & 31u, g = v >> 6u & 31u, b = v >> 1u & 31u;
    out[0] = (uint8_t)(r << 3u | r >> 2u);
    out[1] = (uint8_t)(g << 3u | g >> 2u);
    out[2] = (uint8_t)(b << 3u | b >> 2u);
    out[3] = !keep_alpha || (v & 1u) ? 255 : 0;
    /* A clear texel has no colour of its own. The menu background's cutout holds the palette's green there, which a
     * filtered sample of its edge would otherwise carry into the picture as a green line. */
    if (!out[3])
        out[0] = out[1] = out[2] = 0;
}

uint8_t *UI_ImageDecode(const uint8_t *pixels, const uint8_t *palette, int pixel_type, int width, int height,
                               int stride, int rows, bool keep_alpha, bool swizzled) {
    if (!pixels || width <= 0 || height <= 0 || stride < width || rows < height ||
        (pixel_type != UI_PIXEL_CI4 && pixel_type != UI_PIXEL_CI8 && pixel_type != UI_PIXEL_RGBA16) ||
        (pixel_type != UI_PIXEL_RGBA16 && !palette) || (size_t)width > SIZE_MAX / 4u / (size_t)height)
        return NULL;
    uint8_t *rgba = malloc((size_t)width * (size_t)height * 4u);
    if (!rgba)
        return NULL;
    /* Quirk kept, the cartridge's own layout: a menu image is stored with each row rounded up to 8 bytes, the line of
     * the texture memory tile the game sets (stride in bytes, in whole 8 byte words), and every reader of the image
     * (the RDP, Fast3D's block load) steps rows by that line. Stepping by the unrounded row shears the picture. */
    const size_t unpadded = pixel_type == UI_PIXEL_CI4 ? ((size_t)stride + 1u) / 2u
                            : pixel_type == UI_PIXEL_CI8 ? (size_t)stride
                                                        : (size_t)stride * 2u;
    const size_t row_bytes = (unpadded + 7u) / 8u * 8u;
    for (int y = 0; y < height; ++y) {
        const uint8_t *row = pixels + (size_t)y * row_bytes;
        /* Quirk kept, the image's row fix (Image_SwizzleImage): a large image is stored with the two 32 bit words of
         * every 8 byte group swapped on the odd rows, which the cartridge's block load undoes. The byte at offset o of
         * an odd row is then at o xor 4. Measured on the 284 wide menu background: the trailing 4 bytes of the row are
         * swapped too (the row is stored at its rounded 288 byte line), so the xor holds across the whole row. */
        const size_t flip = swizzled && ((unsigned)y & 1u) ? 4u : 0u;
        for (int x = 0; x < width; ++x) {
            uint8_t *out = rgba + ((size_t)y * (size_t)width + (size_t)x) * 4u;
            if (pixel_type == UI_PIXEL_RGBA16) {
                const uint8_t entry[2] = {row[((size_t)x * 2u) ^ flip], row[((size_t)x * 2u + 1u) ^ flip]};
                put_5551(out, entry, keep_alpha);
            } else {
                const size_t at = (pixel_type == UI_PIXEL_CI8 ? (size_t)x : (size_t)((unsigned)x >> 1u)) ^ flip;
                const unsigned index = pixel_type == UI_PIXEL_CI8 ? row[at]
                                       : ((unsigned)x & 1u) ? ((unsigned)row[at] & 15u)
                                                 : ((unsigned)row[at] >> 4u);
                put_5551(out, palette + (size_t)index * 2u, keep_alpha);
            }
        }
    }
    return rgba;
}

uint8_t *UI_ImageComposeMasked(const uint8_t *colors, const uint8_t *opacity, int width, int height) {
    if (!colors || !opacity || width <= 0 || height <= 0 || (size_t)width > SIZE_MAX / 4u / (size_t)height)
        return NULL;
    uint8_t *rgba = malloc((size_t)width * (size_t)height * 4u);
    if (!rgba)
        return NULL;
    /* The colour image holds 16 bit texels packed row after row, and the opacity image 4 bit levels two a byte, the high
     * nibble first, as one block. Quirk erased: the cartridge reads a width that is not a multiple of 16 at a row line
     * that smears the rows. Here a row follows the row before it. The 5551 alpha bit is not read: the opacity image
     * is the cut out. */
    for (size_t i = 0; i < (size_t)width * (size_t)height; ++i) {
        uint8_t *out = rgba + i * 4u;
        put_5551(out, colors + i * 2u, false);
        const uint8_t byte = opacity[i >> 1u];
        out[3] = (uint8_t)(((i & 1u) ? ((unsigned)byte & 0xfu) : ((unsigned)byte >> 4u)) * 17u);
        if (!out[3])
            out[0] = out[1] = out[2] = 0;
    }
    return rgba;
}

/* 0 at the edge (distance 0), 1 at the end of the span and beyond, smooth between. */
static float fade_step(float distance, float span) {
    if (!(span > 0.0f) || distance >= span)
        return 1.0f;
    const float t = distance / span;
    return t * t * (3.0f - 2.0f * t);
}

void UI_ImageFadeEdges(uint8_t *rgba, int width, int height, unsigned edges) {
    if (!rgba || width <= 0 || height <= 0 || !edges)
        return;
    const float span_x = (float)width * UI_FADE_SPAN_X, span_y = (float)height * UI_FADE_SPAN_Y;
    for (int y = 0; y < height; ++y) {
        const float cy = (float)y + 0.5f;
        float row = 1.0f;
        if (edges & (unsigned)UI_EDGE_TOP)
            row *= fade_step(cy, span_y);
        if (edges & (unsigned)UI_EDGE_BOTTOM)
            row *= fade_step((float)height - cy, span_y);
        for (int x = 0; x < width; ++x) {
            const float cx = (float)x + 0.5f;
            float shade = row;
            if (edges & (unsigned)UI_EDGE_LEFT)
                shade *= fade_step(cx, span_x);
            if (edges & (unsigned)UI_EDGE_RIGHT)
                shade *= fade_step((float)width - cx, span_x);
            uint8_t *out = rgba + ((size_t)y * (size_t)width + (size_t)x) * 4u;
            out[0] = (uint8_t)((float)out[0] * shade + 0.5f);
            out[1] = (uint8_t)((float)out[1] * shade + 0.5f);
            out[2] = (uint8_t)((float)out[2] * shade + 0.5f);
        }
    }
}

void UI_ImageFillClear(uint8_t *rgba, int width, int height, const uint8_t *under_rgba, int under_w, int under_h,
                               int under_x, int under_y) {
    if (!rgba || !under_rgba || width <= 0 || height <= 0 || under_w <= 0 || under_h <= 0)
        return;
    for (int y = 0; y < under_h; ++y) {
        const int row = under_y + y;
        if (row < 0 || row >= height)
            continue;
        for (int x = 0; x < under_w; ++x) {
            const int column = under_x + x;
            if (column < 0 || column >= width)
                continue;
            uint8_t *out = rgba + ((size_t)row * (size_t)width + (size_t)column) * 4u;
            const uint8_t *in = under_rgba + ((size_t)y * (size_t)under_w + (size_t)x) * 4u;
            if (out[3] == 0 && in[3] != 0) {
                out[0] = in[0];
                out[1] = in[1];
                out[2] = in[2];
                out[3] = 255;
            }
        }
    }
}

uint32_t UI_ImageTint(uint32_t color, bool prim_alpha) {
    const uint32_t a = prim_alpha ? color >> 24u & 0xffu : 255u;
    return (color >> 16u & 0xffu) << 24u | (color >> 8u & 0xffu) << 16u | (color & 0xffu) << 8u | a;
}

uint32_t UI_ImageEnvColor(int red, int green, int blue, int alpha) {
    const uint32_t r = (uint32_t)(red < 0 ? 0 : red > 255 ? 255 : red);
    const uint32_t g = (uint32_t)(green < 0 ? 0 : green > 255 ? 255 : green);
    const uint32_t b = (uint32_t)(blue < 0 ? 0 : blue > 255 ? 255 : blue);
    const uint32_t a = (uint32_t)(alpha < 0 ? 0 : alpha > 255 ? 255 : alpha);
    return a << 24u | r << 16u | g << 8u | b;
}

/* Quarter pixels of an edge, or -1 when the 12 bit field cannot hold it. Quirk kept: a rectangle edge sits on a
 * quarter pixel, as the RDP's does, so the native rectangle covers what the guest's covers. */
static int quarter(float v) {
    const long q = lroundf(v * 4.0f);
    return q < 0 || q > 4095 ? -1 : (int)q;
}

bool UI_ImagePacket(const UI_Image *image, uint32_t words[8]) {
    if (!image || !words)
        return false;
    /* The packet's rectangle is in the draw handler's reference (R_REF_WIDTH by R_REF_HEIGHT). The
     * game's rectangle is in its own surface, 284 by 222 for a menu. The placement depends only on where an edge lies
     * as a share of the surface, so the edges are carried over by that share. */
    const float to_ref_x = image->surface_w > 0.0f ? (float)R_REF_WIDTH / image->surface_w : 1.0f;
    const float to_ref_y = image->surface_h > 0.0f ? (float)R_REF_HEIGHT / image->surface_h : 1.0f;
    const int left = quarter(image->x0 * to_ref_x), top = quarter(image->y0 * to_ref_y),
              right = quarter(image->x1 * to_ref_x), bottom = quarter(image->y1 * to_ref_y);
    if (left < 0 || top < 0 || right <= left || bottom <= top || image->u1 < image->u0 || image->v1 < image->v0 ||
        image->width <= 0 || image->height <= 0)
        return false;
    /* The texture start and step, truncated so the step never reads past the image edge. */
    const float span_x = (float)(right - left) / 4.0f, span_y = (float)(bottom - top) / 4.0f;
    const float s = image->u0 * (float)image->width * 32.0f, t = image->v0 * (float)image->height * 32.0f;
    const float dsdx = (image->u1 - image->u0) * (float)image->width / span_x * 1024.0f;
    const float dtdy = (image->v1 - image->v0) * (float)image->height / span_y * 1024.0f;
    if (s < 0.0f || t < 0.0f || s > 32767.0f || t > 32767.0f || dsdx > 32767.0f || dtdy > 32767.0f)
        return false;
    uint8_t *rgba;
    if (image->pixel_type == UI_PIXEL_RGBA8) {
        /* Already decoded (a masked image the game composed): width by height texels, 4 bytes each, no row padding. */
        const size_t bytes = (size_t)image->width * (size_t)image->height * 4u;
        if (!image->pixels || (size_t)image->width > SIZE_MAX / 4u / (size_t)image->height)
            return false;
        rgba = malloc(bytes);
        if (rgba)
            memcpy(rgba, image->pixels, bytes);
    } else {
        rgba = UI_ImageDecode(image->pixels, image->palette, image->pixel_type, image->width, image->height,
                                     image->stride, image->rows, image->mask_component, image->swizzled);
    }
    if (!rgba)
        return false;
    if (image->under && image->under->pixel_type != UI_PIXEL_RGBA8) {
        const UI_Image *under = image->under;
        uint8_t *under_rgba = UI_ImageDecode(under->pixels, under->palette, under->pixel_type, under->width,
                                                    under->height, under->stride, under->rows, false, under->swizzled);
        if (under_rgba) {
            UI_ImageFillClear(rgba, image->width, image->height, under_rgba, under->width, under->height,
                                      image->under_x, image->under_y);
            free(under_rgba);
        }
    }
    UI_ImageFadeEdges(rgba, image->width, image->height, image->fade_edges);
    const size_t known = R_TextureStoreCount();
    const uint32_t id = R_TextureStoreRegister((uint32_t)image->width, (uint32_t)image->height, rgba);
    if (!id) {
        free(rgba);
        return false;
    }
    /* RW_UI_TRACE names each image the first time it is registered, for a parity run to read.
     * RW_UI_DUMP=dir also writes each new image there as a ppm, texels with alpha 0 in magenta. */
    if (R_TextureStoreCount() > known) {
        const char *dir = getenv("RW_UI_DUMP");
        if (dir && dir[0]) {
            char path[1024];
            (void)snprintf(path, sizeof path, "%s/image-%u.ppm", dir, (unsigned)id);
            FILE *file = fopen(path, "wb");
            if (file) {
                (void)fprintf(file, "P6\n%d %d\n255\n", image->width, image->height);
                for (size_t i = 0; i < (size_t)image->width * (size_t)image->height; ++i) {
                    const uint8_t magenta[3] = {255, 0, 255};
                    (void)fwrite(rgba[i * 4 + 3] ? rgba + i * 4 : magenta, 1, 3, file);
                }
                (void)fclose(file);
            }
            /* The colour of every texel whatever its alpha, to read what a transparent texel holds. */
            (void)snprintf(path, sizeof path, "%s/image-%u.rgb.ppm", dir, (unsigned)id);
            file = fopen(path, "wb");
            if (file) {
                (void)fprintf(file, "P6\n%d %d\n255\n", image->width, image->height);
                for (size_t i = 0; i < (size_t)image->width * (size_t)image->height; ++i)
                    (void)fwrite(rgba + i * 4, 1, 3, file);
                (void)fclose(file);
            }
        }
        const char *trace = getenv("RW_UI_TRACE");
        if (trace && trace[0] != '0')
            (void)fprintf(stderr,
                    "native ui image %u type %d size %dx%d stride %d rows %d mask %d primalpha %d swizzled %d color %08x\n",
                    (unsigned)id, image->pixel_type, image->width, image->height, image->stride, image->rows,
                    image->mask_component, image->prim_alpha, image->swizzled, (unsigned)image->color);
    }
    free(rgba);
    R_TagTexRect packet = {.texture = id,
                            .left = (uint32_t)left,
                            .top = (uint32_t)top,
                            .right = (uint32_t)right,
                            .bottom = (uint32_t)bottom,
                            .s = (int32_t)s,
                            .t = (int32_t)t,
                            .dsdx = (int32_t)dsdx,
                            .dtdy = (int32_t)dtdy,
                            .rgba = UI_ImageTint(image->color, image->prim_alpha),
                            /* Look kept: menu art is drawn bilinear, as the cartridge's rectangle filter does. */
                            .flags = R_TagTexrectWithRole(R_TAG_TEXRECT_FILTER_LINEAR, image->role)};
    uint64_t part[R_TAG_TEXRECT_PARTS];
    R_TagTexrectPack(&packet, part);
    for (unsigned i = 0; i < R_TAG_TEXRECT_PARTS; ++i) {
        const size_t at = (size_t)i << 1u;
        words[at] = R_TagTexrectW0(part[i]);
        words[at | 1u] = R_TagTexrectW1(i, part[i]);
    }
    return true;
}

static atomic_uint_fast32_t g_medallion_bar_tex = 0;

void UI_SetMedallionBar(const UI_Image *image) {
    if (!image || image->width <= 0 || image->height <= 0 || !image->pixels)
        return;
    const uint32_t prev = (uint32_t)atomic_load(&g_medallion_bar_tex);
    R_Texture existing;
    if (prev != 0 && R_TextureStoreGet(prev, &existing))
        return;
    uint8_t *rgba = UI_ImageDecode(image->pixels, image->palette, image->pixel_type, image->width, image->height,
                                          image->stride, image->rows, image->mask_component, image->swizzled);
    if (!rgba)
        return;
    const uint32_t id = R_TextureStoreRegister((uint32_t)image->width, (uint32_t)image->height, rgba);
    free(rgba);
    if (id != 0)
        atomic_store(&g_medallion_bar_tex, id);
}

uint32_t UI_MedallionBarTexture(void) {
    const uint32_t id = (uint32_t)atomic_load(&g_medallion_bar_tex);
    R_Texture existing;
    return (id != 0 && R_TextureStoreGet(id, &existing)) ? id : 0;
}
