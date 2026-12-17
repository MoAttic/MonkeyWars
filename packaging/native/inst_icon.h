/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef INST_ICON_H
#define INST_ICON_H
/* Icon generation from extracted ROM sprites: aspect-preserving RGBA scaling, PNG encoding,
 * multi-resolution Windows .ico generation, and Windows PE RT_ICON / RT_GROUP_ICON embedding.
 * Zero copyrighted assets live in the repository; all game icons are generated at install time
 * from the user's ROM. The installer's own M is styled here with a floating outer glow. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define INST_ICON_ICO_SIZES 5

/* Scales src (src_w x src_h RGBA8888) into a centered dst_size x dst_size RGBA8888 square with
 * transparent padding, preserving aspect ratio. Returns a malloc'd buffer owned by the caller. */
uint8_t *inst_icon_scale_rgba(const uint8_t *src, int src_w, int src_h, int dst_size);

/* The luminous glow colour (0xRRGGBB) of an RGBA8888 icon: the mean of its saturated, bright opaque
 * pixels, lifted to full brightness. A grey icon answers a soft white. */
uint32_t inst_icon_glow_color(const uint8_t *rgba, int width, int height);

/* Clears the dark, translucent drop shadow halo around an icon's opaque core in place. Opaque
 * pixels, the anti-aliased edge pixels touching them and light translucent pixels stay. */
void inst_icon_lift_shadow(uint8_t *rgba, int width, int height);

/* Styles an RGBA8888 icon to float over dark and light surfaces alike. Its shadow halo is lifted,
 * its core is fitted centred into a size x size square with room for the halo, and a soft
 * translucent outer glow in inst_icon_glow_color surrounds it. Opaque core pixels stay opaque and
 * keep their colour. Returns a malloc'd size x size RGBA8888 buffer owned by the caller. */
uint8_t *inst_icon_glow_rgba(const uint8_t *src, int src_w, int src_h, int size);

/* Encodes RGBA8888 pixels into a malloc'd PNG byte buffer (*out_size bytes). */
uint8_t *inst_icon_encode_png(const uint8_t *pixels, int width, int height, int pitch,
                              size_t *out_size);

/* Writes RGBA8888 pixels as a PNG file. */
bool inst_icon_write_png(const char *path, const uint8_t *pixels, int width, int height, int pitch);

/* Scales RGBA8888 pixels to dst_size x dst_size and writes a PNG file. */
bool inst_icon_write_scaled_png(const char *path, const uint8_t *src, int src_w, int src_h,
                                int dst_size);

/* Encodes RGBA8888 pixels into a multi-size Windows .ico buffer (16, 32, 48, 64 DIB + 256 PNG). */
uint8_t *inst_icon_encode_ico(const uint8_t *src, int src_w, int src_h, size_t *out_size);

/* Writes a multi-size Windows .ico file from RGBA8888 pixels. */
bool inst_icon_write_ico(const char *path, const uint8_t *src, int src_w, int src_h);

/* One RT_ICON resource blob + metadata for Windows PE resource embedding. */
typedef struct {
    uint16_t id;
    int size;
    uint8_t *bytes;
    size_t length;
} InstPeIcon;

typedef struct {
    InstPeIcon icons[INST_ICON_ICO_SIZES];
    size_t count;
    uint8_t *group_bytes; /* RT_GROUP_ICON payload (GRPICONDIR + GRPICONDIRENTRY[]) */
    size_t group_length;
} InstPeIconGroup;

/* Builds RT_ICON payloads and RT_GROUP_ICON directory from RGBA8888 pixels. */
bool inst_icon_build_pe_group(const uint8_t *src, int src_w, int src_h, InstPeIconGroup *out);
void inst_icon_free_pe_group(InstPeIconGroup *group);

/* On Windows, embeds the extracted sprite as RT_ICON / RT_GROUP_ICON in target_exe via
 * BeginUpdateResource / UpdateResource / EndUpdateResource. Returns false on non-Windows. */
bool inst_icon_embed_win32_exe(const char *target_exe, const uint8_t *src, int src_w, int src_h);

#endif
