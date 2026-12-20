/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "native_ui.h"
#include "native_render.h"
#include "native_shadow.h"
#include "gfx/n64c_dl_tags.h"
#include <math.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static atomic_int g_ui_switch = -1; /* -1 unread, 0 off, 1 on */

void n64c_native_ui_set_enabled(bool on) { atomic_store(&g_ui_switch, on ? 1 : 0); }

bool n64c_native_ui_active(void) {
    int state = atomic_load(&g_ui_switch);
    if (state < 0) {
        const char *env = getenv("N64C_NATIVE_UI");
        state = env && env[0] == '0' ? 0 : 1;
        atomic_store(&g_ui_switch, state);
    }
    return state == 1;
}

bool n64c_native_ui_part(const char *name) {
    /* N64C_NATIVE_UI_OFF=glyph,masked names the parts of the native UI to leave to the guest's commands, for a parity run to
     * find the part a difference comes from. */
    static const char *off;
    static int read;
    if (!n64c_native_ui_active())
        return false;
    if (!read) {
        off = getenv("N64C_NATIVE_UI_OFF");
        read = 1;
    }
    if (!off || !name || !name[0])
        return true;
    const size_t length = strlen(name);
    for (const char *at = off; *at;) {
        const char *end = strchr(at, ',');
        const size_t span = end ? (size_t)(end - at) : strlen(at);
        if (span == length && !strncmp(at, name, length))
            return false;
        at += span + (end ? 1 : 0);
    }
    return true;
}

bool n64c_native_fill_wanted(int left, int top, int right, int bottom) {
    return n64c_native_ui_part("fill") && n64c_native_render_fill_in_list_exact(left, top, right, bottom);
}

bool n64c_native_spans_wanted(void) { return n64c_native_ui_active() || n64c_native_shadow_active(); }

/* One 5551 colour from its two cartridge order bytes. Quirk, an old N64 one erased: the RDP widens 5 bits to 8 by
 * shifting, which leaves white at 248. The widened value repeats the top bits so white is 255. */
static void put_5551(uint8_t *out, const uint8_t *entry, bool keep_alpha) {
    const unsigned v = (unsigned)entry[0] << 8 | entry[1];
    const unsigned r = v >> 11 & 31u, g = v >> 6 & 31u, b = v >> 1 & 31u;
    out[0] = (uint8_t)(r << 3 | r >> 2);
    out[1] = (uint8_t)(g << 3 | g >> 2);
    out[2] = (uint8_t)(b << 3 | b >> 2);
    out[3] = !keep_alpha || (v & 1u) ? 255 : 0;
    /* A clear texel has no colour of its own. The menu background's cutout holds the palette's green there, which a
     * filtered sample of its edge would otherwise carry into the picture as a green line. */
    if (!out[3])
        out[0] = out[1] = out[2] = 0;
}

uint8_t *n64c_native_ui_decode(const uint8_t *pixels, const uint8_t *palette, int pixel_type, int width, int height,
                               int stride, int rows, bool keep_alpha, bool swizzled) {
    if (!pixels || width <= 0 || height <= 0 || stride < width || rows < height ||
        (pixel_type != N64C_UI_CI4 && pixel_type != N64C_UI_CI8 && pixel_type != N64C_UI_RGBA16) ||
        (pixel_type != N64C_UI_RGBA16 && !palette) || (size_t)width > SIZE_MAX / 4u / (size_t)height)
        return NULL;
    uint8_t *rgba = malloc((size_t)width * (size_t)height * 4u);
    if (!rgba)
        return NULL;
    /* Quirk kept, the cartridge's own layout: a menu image is stored with each row rounded up to 8 bytes, the line of
     * the texture memory tile the game sets (stride in bytes, in whole 8 byte words), and every reader of the image
     * (the RDP, Fast3D's block load) steps rows by that line. Stepping by the unrounded row shears the picture. */
    const size_t unpadded = pixel_type == N64C_UI_CI4 ? ((size_t)stride + 1u) / 2u
                            : pixel_type == N64C_UI_CI8 ? (size_t)stride
                                                        : (size_t)stride * 2u;
    const size_t row_bytes = (unpadded + 7u) / 8u * 8u;
    for (int y = 0; y < height; ++y) {
        const uint8_t *row = pixels + (size_t)y * row_bytes;
        /* Quirk kept, the image's row fix (Image_SwizzleImage): a large image is stored with the two 32 bit words of
         * every 8 byte group swapped on the odd rows, which the cartridge's block load undoes. The byte at offset o of
         * an odd row is then at o xor 4. Measured on the 284 wide menu background: the trailing 4 bytes of the row are
         * swapped too (the row is stored at its rounded 288 byte line), so the xor holds across the whole row. */
        const size_t flip = swizzled && (y & 1) ? 4u : 0u;
        for (int x = 0; x < width; ++x) {
            uint8_t *out = rgba + ((size_t)y * (size_t)width + (size_t)x) * 4u;
            if (pixel_type == N64C_UI_RGBA16) {
                const uint8_t entry[2] = {row[((size_t)x * 2u) ^ flip], row[((size_t)x * 2u + 1u) ^ flip]};
                put_5551(out, entry, keep_alpha);
            } else {
                const size_t at = (pixel_type == N64C_UI_CI8 ? (size_t)x : (size_t)(x >> 1)) ^ flip;
                const unsigned index = pixel_type == N64C_UI_CI8 ? row[at]
                                       : (x & 1) ? (row[at] & 15u)
                                                 : (unsigned)(row[at] >> 4);
                put_5551(out, palette + (size_t)index * 2u, keep_alpha);
            }
        }
    }
    return rgba;
}

uint8_t *n64c_native_ui_compose_masked(const uint8_t *colors, const uint8_t *opacity, int width, int height) {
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
        const uint8_t byte = opacity[i >> 1];
        out[3] = (uint8_t)(((i & 1u) ? (byte & 0xfu) : (byte >> 4)) * 17u);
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

void n64c_native_ui_fade_edges(uint8_t *rgba, int width, int height, unsigned edges) {
    if (!rgba || width <= 0 || height <= 0 || !edges)
        return;
    const float span_x = (float)width * N64C_UI_FADE_SPAN_X, span_y = (float)height * N64C_UI_FADE_SPAN_Y;
    for (int y = 0; y < height; ++y) {
        const float cy = (float)y + 0.5f;
        float row = 1.0f;
        if (edges & N64C_UI_EDGE_TOP)
            row *= fade_step(cy, span_y);
        if (edges & N64C_UI_EDGE_BOTTOM)
            row *= fade_step((float)height - cy, span_y);
        for (int x = 0; x < width; ++x) {
            const float cx = (float)x + 0.5f;
            float shade = row;
            if (edges & N64C_UI_EDGE_LEFT)
                shade *= fade_step(cx, span_x);
            if (edges & N64C_UI_EDGE_RIGHT)
                shade *= fade_step((float)width - cx, span_x);
            uint8_t *out = rgba + ((size_t)y * (size_t)width + (size_t)x) * 4u;
            out[0] = (uint8_t)((float)out[0] * shade + 0.5f);
            out[1] = (uint8_t)((float)out[1] * shade + 0.5f);
            out[2] = (uint8_t)((float)out[2] * shade + 0.5f);
        }
    }
}

void n64c_native_ui_fill_clear(uint8_t *rgba, int width, int height, const uint8_t *under_rgba, int under_w, int under_h,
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

uint32_t n64c_native_ui_tint(uint32_t color, bool prim_alpha) {
    const uint32_t a = prim_alpha ? color >> 24 & 0xffu : 255u;
    return (color >> 16 & 0xffu) << 24 | (color >> 8 & 0xffu) << 16 | (color & 0xffu) << 8 | a;
}

/* Quarter pixels of an edge, or -1 when the 12 bit field cannot hold it. Quirk kept: a rectangle edge sits on a
 * quarter pixel, as the RDP's does, so the native rectangle covers what the guest's covers. */
static int quarter(float v) {
    const long q = lroundf(v * 4.0f);
    return q < 0 || q > 4095 ? -1 : (int)q;
}

bool n64c_native_ui_image_packet(const N64cUiImage *image, uint32_t words[8]) {
    if (!image || !words)
        return false;
    /* The packet's rectangle is in the draw handler's reference (N64C_NATIVE_REF_WIDTH by N64C_NATIVE_REF_HEIGHT). The
     * game's rectangle is in its own surface, 284 by 222 for a menu. The placement depends only on where an edge lies
     * as a share of the surface, so the edges are carried over by that share. */
    const float to_ref_x = image->surface_w > 0.0f ? (float)N64C_NATIVE_REF_WIDTH / image->surface_w : 1.0f;
    const float to_ref_y = image->surface_h > 0.0f ? (float)N64C_NATIVE_REF_HEIGHT / image->surface_h : 1.0f;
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
    if (image->pixel_type == N64C_UI_RGBA8) {
        /* Already decoded (a masked image the game composed): width by height texels, 4 bytes each, no row padding. */
        const size_t bytes = (size_t)image->width * (size_t)image->height * 4u;
        if (!image->pixels || (size_t)image->width > SIZE_MAX / 4u / (size_t)image->height)
            return false;
        rgba = malloc(bytes);
        if (rgba)
            memcpy(rgba, image->pixels, bytes);
    } else {
        rgba = n64c_native_ui_decode(image->pixels, image->palette, image->pixel_type, image->width, image->height,
                                     image->stride, image->rows, image->mask_component, image->swizzled);
    }
    if (!rgba)
        return false;
    if (image->under && image->under->pixel_type != N64C_UI_RGBA8) {
        const N64cUiImage *under = image->under;
        uint8_t *under_rgba = n64c_native_ui_decode(under->pixels, under->palette, under->pixel_type, under->width,
                                                    under->height, under->stride, under->rows, false, under->swizzled);
        if (under_rgba) {
            n64c_native_ui_fill_clear(rgba, image->width, image->height, under_rgba, under->width, under->height,
                                      image->under_x, image->under_y);
            free(under_rgba);
        }
    }
    n64c_native_ui_fade_edges(rgba, image->width, image->height, image->fade_edges);
    const size_t known = n64c_native_texture_count();
    const uint32_t id = n64c_native_texture_register((uint32_t)image->width, (uint32_t)image->height, rgba);
    if (!id) {
        free(rgba);
        return false;
    }
    /* N64C_NATIVE_UI_TRACE names each image the first time it is registered, for a parity run to read.
     * N64C_NATIVE_UI_DUMP=dir also writes each new image there as a ppm, texels with alpha 0 in magenta. */
    if (n64c_native_texture_count() > known) {
        const char *dir = getenv("N64C_NATIVE_UI_DUMP");
        if (dir && dir[0]) {
            char path[1024];
            snprintf(path, sizeof path, "%s/image-%u.ppm", dir, (unsigned)id);
            FILE *file = fopen(path, "wb");
            if (file) {
                fprintf(file, "P6\n%d %d\n255\n", image->width, image->height);
                for (size_t i = 0; i < (size_t)image->width * (size_t)image->height; ++i) {
                    const uint8_t magenta[3] = {255, 0, 255};
                    fwrite(rgba[i * 4 + 3] ? rgba + i * 4 : magenta, 1, 3, file);
                }
                fclose(file);
            }
            /* The colour of every texel whatever its alpha, to read what a transparent texel holds. */
            snprintf(path, sizeof path, "%s/image-%u.rgb.ppm", dir, (unsigned)id);
            file = fopen(path, "wb");
            if (file) {
                fprintf(file, "P6\n%d %d\n255\n", image->width, image->height);
                for (size_t i = 0; i < (size_t)image->width * (size_t)image->height; ++i)
                    fwrite(rgba + i * 4, 1, 3, file);
                fclose(file);
            }
        }
        const char *trace = getenv("N64C_NATIVE_UI_TRACE");
        if (trace && trace[0] != '0')
            fprintf(stderr,
                    "native ui image %u type %d size %dx%d stride %d rows %d mask %d primalpha %d swizzled %d color %08x\n",
                    (unsigned)id, image->pixel_type, image->width, image->height, image->stride, image->rows,
                    image->mask_component, image->prim_alpha, image->swizzled, (unsigned)image->color);
    }
    free(rgba);
    N64cDlTexRect packet = {.texture = id,
                            .left = (uint32_t)left,
                            .top = (uint32_t)top,
                            .right = (uint32_t)right,
                            .bottom = (uint32_t)bottom,
                            .s = (int32_t)s,
                            .t = (int32_t)t,
                            .dsdx = (int32_t)dsdx,
                            .dtdy = (int32_t)dtdy,
                            .rgba = n64c_native_ui_tint(image->color, image->prim_alpha),
                            /* Look kept: menu art is drawn bilinear, as the cartridge's rectangle filter does. */
                            .flags = n64c_dl_texrect_with_role(N64C_DL_TEXRECT_FILTER_LINEAR, image->role)};
    uint64_t part[N64C_DL_TEXRECT_PARTS];
    n64c_dl_texrect_pack(&packet, part);
    for (unsigned i = 0; i < N64C_DL_TEXRECT_PARTS; ++i) {
        words[i * 2] = n64c_dl_texrect_w0(part[i]);
        words[i * 2 + 1] = n64c_dl_texrect_w1(i, part[i]);
    }
    return true;
}

static atomic_uint_fast32_t g_medallion_bar_tex = 0;

void n64c_native_ui_set_medallion_bar(const N64cUiImage *image) {
    if (!image || image->width <= 0 || image->height <= 0 || !image->pixels)
        return;
    const uint32_t prev = (uint32_t)atomic_load(&g_medallion_bar_tex);
    R_Texture existing;
    if (prev != 0 && n64c_native_texture_get(prev, &existing))
        return;
    uint8_t *rgba = n64c_native_ui_decode(image->pixels, image->palette, image->pixel_type, image->width, image->height,
                                          image->stride, image->rows, image->mask_component, image->swizzled);
    if (!rgba)
        return;
    const uint32_t id = n64c_native_texture_register((uint32_t)image->width, (uint32_t)image->height, rgba);
    free(rgba);
    if (id != 0)
        atomic_store(&g_medallion_bar_tex, id);
}

uint32_t n64c_native_ui_medallion_bar_texture(void) {
    const uint32_t id = (uint32_t)atomic_load(&g_medallion_bar_tex);
    R_Texture existing;
    return (id != 0 && n64c_native_texture_get(id, &existing)) ? id : 0;
}
