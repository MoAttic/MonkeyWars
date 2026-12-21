/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef N64C_NATIVE_UI_H
#define N64C_NATIVE_UI_H

#include "gfx/n64c_native_markers.h"
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Native menu images. The game hands the bound menu image (its pixels, palette and the rectangle it draws) and gets
 * back the textured rectangle packet (gfx/n64c_dl_tags.h) to queue (n64c_native_queue_texrect_words) at the place of its
 * display list where the guest's own texture load and rectangle would go. Nothing here is capped: the image is decoded whole, so the
 * 4 KiB texture memory chunking the cartridge needs is not reproduced. */

/* The native menu image switch. Off until N64C_NATIVE_UI=1 or n64c_native_ui_set_enabled(true). */
void n64c_native_ui_set_enabled(bool on);

/* True when the game should write native packets: the switch is on. The packet is in reference pixels. Where it lands on
 * the target (aspect, HUD pillar shift, panel, zoom, scissor) is decided when it is drawn, by native_ui_place.h, for a
 * target of any size and shape, so the picture shape does not gate it. */
bool n64c_native_ui_active(void);

/* Whether one part of the native UI is on: the switch is on and the part is not named in N64C_NATIVE_UI_OFF (a comma list
 * of image, glyph, masked, gradient and fill). The game asks it for each kind of draw it moves to native tags, so a parity
 * run can turn them off one at a time. */
bool n64c_native_ui_part(const char *name);

/* Whether the game submits its placement spans to the native queue (render/native_queue.h): while the native menu switch is
 * on or the native shadow runs, the two readers of them. */
bool n64c_native_spans_wanted(void);

/* Whether the game writes a fill rectangle (its edges as the guest's fill takes them) as a native fill in its list: the
 * native menu switch is on and the edges fit the tag's 10 bits. */
bool n64c_native_fill_wanted(int left, int top, int right, int bottom);

/* Pixel types of a menu image, as the game names them: 4 bit palette, 8 bit palette, 16 bit colour. */
enum { N64C_UI_CI4 = 4, N64C_UI_CI8 = 8, N64C_UI_RGBA16 = 16, N64C_UI_RGBA8 = 32 /* already decoded, 4 bytes a texel */ };

/* A masked image of the HUD: 16 bit 5551 colour texels with a 4 bit opacity image beside them, width by height texels
 * each, composed into RGBA8 (the opacity is the alpha, the colour of a clear texel is 0). Returns a malloc block for the
 * caller to free, or NULL for a bad argument. Hand it to n64c_native_ui_image_packet as an N64C_UI_RGBA8 image. */
uint8_t *n64c_native_ui_compose_masked(const uint8_t *colors, const uint8_t *opacity, int width, int height);

/* Decodes the first width by height texels of an image whose rows are stride texels apart into RGBA8 (row 0 on top),
 * as the RDP reads them: a 4 bit palette index takes the high nibble first, palette entries and 16 bit colour are
 * big endian 5551 (the PI serves them in cartridge byte order). keep_alpha false makes every texel opaque (the
 * combiner has no texture alpha); true keeps the 5551 alpha bit as 0 or 255. Returns a malloc block of width*height*4
 * bytes for the caller to free, or NULL for a bad argument. Rows are 8 byte aligned. swizzled says the image carries
 * the game's row fix: the two 32 bit words of each 8 byte group are swapped on the odd rows and are swapped back here. */
uint8_t *n64c_native_ui_decode(const uint8_t *pixels, const uint8_t *palette, int pixel_type, int width, int height,
                               int stride, int rows, bool keep_alpha, bool swizzled);

/* The bound menu image and rectangle. The rectangle is in screen pixels and u0..v1 are fractions of the image. color
 * is the game's 0xAARRGGBB rectangle colour. mask_component is the image format's mask flag (combiner mode 1) and
 * prim_alpha the game's primitive alpha flag (g_primitiveRenderFlagSelect3000). */
typedef struct N64cUiImage {
    const uint8_t *pixels;
    const uint8_t *palette;
    int pixel_type;
    int width, height, stride, rows;
    bool mask_component;
    bool prim_alpha;
    bool swizzled; /* the image has the row fix (an image that needs the chunked load while the row fix is on) */
    uint32_t color;
    float surface_w, surface_h; /* the cartridge surface the rectangle is in (0 when it is the 320 by 240 reference) */
    float x0, y0, x1, y1;
    float u0, v0, u1, v1;
    /* An image that fills this image's clear texels, placed with its top left at (under_x, under_y) texels (NULL for
     * none): the menu rock has a window cut out for its inset, and the two are drawn as one picture. */
    const struct N64cUiImage *under;
    int under_x, under_y;
    /* The edges of the image whose colour fades smoothly to black (N64C_UI_EDGE_*), 0 for none: the Machine Console
     * Frame's rails end in the dark of the screen instead of a straight metal cut. */
    unsigned fade_edges;
    /* Semantic menu role (N64C_MENU_ROLE_* in code/ui/menu_layout.h), 0 for normal UI images. */
    unsigned role;
} N64cUiImage;

enum {
    N64C_UI_EDGE_LEFT = N64C_NATIVE_FADE_LEFT,
    N64C_UI_EDGE_RIGHT = N64C_NATIVE_FADE_RIGHT,
    N64C_UI_EDGE_TOP = N64C_NATIVE_FADE_TOP,
    N64C_UI_EDGE_BOTTOM = N64C_NATIVE_FADE_BOTTOM
};
/* How far a faded edge reaches into the image: a share of the image's width (sides) or height (top and bottom). */
#define N64C_UI_FADE_SPAN_X 0.5f
#define N64C_UI_FADE_SPAN_Y 0.1f

/* Darkens the colour of the width by height RGBA8 image toward black along the edges named (N64C_UI_EDGE_*): black at
 * the edge, the image's own colour at the end of the span, a smooth step between (never below 0 or above 1), alpha
 * untouched. Where two faded edges meet their darkening multiplies. */
void n64c_native_ui_fade_edges(uint8_t *rgba, int width, int height, unsigned edges);

/* Writes the opaque texels of the under_w by under_h image under_rgba into the clear texels (alpha 0) of the width by
 * height image rgba that lie in the window whose top left is (under_x, under_y). Texels outside the window, and the
 * opaque ones, stay. */
void n64c_native_ui_fill_clear(uint8_t *rgba, int width, int height, const uint8_t *under_rgba, int under_w, int under_h,
                               int under_x, int under_y);

/* The combiner of the image draw as one tint, the colour the packet carries. Mode 2 is texel times environment
 * colour with the primitive alpha when the flag is set. Mode 1 (mask) is the same with the texel alpha kept, so the
 * packet alpha is the primitive alpha and the texture alpha does the cut out. The flag clear gives alpha 1. */
uint32_t n64c_native_ui_tint(uint32_t color, bool prim_alpha);

/* Registers the image and writes the four parts of the packet as w0, w1 pairs into words[8]. False when the image or
 * rectangle cannot be carried (the caller then keeps the guest rectangle). */
bool n64c_native_ui_image_packet(const N64cUiImage *image, uint32_t words[8]);

/* Decodes and caches the authentic ROM 010 metallic medallion bar image for portrait Container reflow. */
void n64c_native_ui_set_medallion_bar(const N64cUiImage *image);

/* Returns the registered native texture id of the ROM 010 medallion bar, or 0 if not yet registered. */
uint32_t n64c_native_ui_medallion_bar_texture(void);

#ifdef __cplusplus
}
#endif
#endif
