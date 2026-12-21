/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef UI_IMAGE_H
#define UI_IMAGE_H

#include "renderer/r_marks.h"
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Native menu images. The game hands the bound menu image (its pixels, palette and the rectangle it draws) and gets
 * back the textured rectangle packet (renderer/r_tags.h) to queue (R_QueueTexrectWords) at the place of its
 * display list where the guest's own texture load and rectangle would go. Nothing here is capped: the image is decoded whole, so the
 * 4 KiB texture memory chunking the cartridge needs is not reproduced. */

/* The native menu image switch. Off until RW_UI_IMAGES=1 or UI_ImagesSetEnabled(true). */
void UI_ImagesSetEnabled(bool on);

/* True when the game should write native packets: the switch is on. The packet is in reference pixels. Where it lands on
 * the target (aspect, HUD pillar shift, panel, zoom, scissor) is decided when it is drawn, by ui_place.h, for a
 * target of any size and shape, so the picture shape does not gate it. */
bool UI_ImagesActive(void);

/* Whether one part of the native UI (image, glyph, masked, gradient, fill) is on: every part is while the switch is. */
bool UI_ImagesPart(const char *name);

/* Whether the game submits its placement spans to the native queue (renderer/r_queue.h): while the native menu switch is
 * on or the native shadow runs, the two readers of them. */
bool UI_SpansWanted(void);

/* Whether the game writes a fill rectangle (its edges as the guest's fill takes them) as a native fill in its list: the
 * native menu switch is on and the edges fit the tag's 10 bits. */
bool UI_FillWanted(int left, int top, int right, int bottom);

/* Pixel types of a menu image, as the game names them: 4 bit palette, 8 bit palette, 16 bit colour. */
enum { UI_PIXEL_CI4 = 4, UI_PIXEL_CI8 = 8, UI_PIXEL_RGBA16 = 16, UI_PIXEL_RGBA8 = 32 /* already decoded, 4 bytes a texel */ };

/* A masked image of the HUD: 16 bit 5551 colour texels with a 4 bit opacity image beside them, width by height texels
 * each, composed into RGBA8 (the opacity is the alpha, the colour of a clear texel is 0). Returns a malloc block for the
 * caller to free, or NULL for a bad argument. Hand it to UI_ImagePacket as an UI_PIXEL_RGBA8 image. */
uint8_t *UI_ImageComposeMasked(const uint8_t *colors, const uint8_t *opacity, int width, int height);

/* Decodes the first width by height texels of an image whose rows are stride texels apart into RGBA8 (row 0 on top),
 * as the RDP reads them: a 4 bit palette index takes the high nibble first, palette entries and 16 bit colour are
 * big endian 5551 (the PI serves them in cartridge byte order). keep_alpha false makes every texel opaque (the
 * combiner has no texture alpha); true keeps the 5551 alpha bit as 0 or 255. Returns a malloc block of width*height*4
 * bytes for the caller to free, or NULL for a bad argument. Rows are 8 byte aligned. swizzled says the image carries
 * the game's row fix: the two 32 bit words of each 8 byte group are swapped on the odd rows and are swapped back here. */
uint8_t *UI_ImageDecode(const uint8_t *pixels, const uint8_t *palette, int pixel_type, int width, int height,
                               int stride, int rows, bool keep_alpha, bool swizzled);

/* The bound menu image and rectangle. The rectangle is in screen pixels and u0..v1 are fractions of the image. color
 * is the game's 0xAARRGGBB rectangle colour. mask_component is the image format's mask flag (combiner mode 1) and
 * prim_alpha the game's primitive alpha flag (g_primitiveRenderFlagSelect3000). */
typedef struct UI_Image {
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
    const struct UI_Image *under;
    int under_x, under_y;
    /* The edges of the image whose colour fades smoothly to black (UI_EDGE_*), 0 for none: the Machine Console
     * Frame's rails end in the dark of the screen instead of a straight metal cut. */
    unsigned fade_edges;
    /* Semantic menu role (MENU_ROLE_* in code/ui/ui_layout.h), 0 for normal UI images. */
    unsigned role;
} UI_Image;

enum {
    UI_EDGE_LEFT = R_FADE_LEFT,
    UI_EDGE_RIGHT = R_FADE_RIGHT,
    UI_EDGE_TOP = R_FADE_TOP,
    UI_EDGE_BOTTOM = R_FADE_BOTTOM
};
/* How far a faded edge reaches into the image: a share of the image's width (sides) or height (top and bottom). */
#define UI_FADE_SPAN_X 0.5f
#define UI_FADE_SPAN_Y 0.1f

/* Darkens the colour of the width by height RGBA8 image toward black along the edges named (UI_EDGE_*): black at
 * the edge, the image's own colour at the end of the span, a smooth step between (never below 0 or above 1), alpha
 * untouched. Where two faded edges meet their darkening multiplies. */
void UI_ImageFadeEdges(uint8_t *rgba, int width, int height, unsigned edges);

/* Writes the opaque texels of the under_w by under_h image under_rgba into the clear texels (alpha 0) of the width by
 * height image rgba that lie in the window whose top left is (under_x, under_y). Texels outside the window, and the
 * opaque ones, stay. */
void UI_ImageFillClear(uint8_t *rgba, int width, int height, const uint8_t *under_rgba, int under_w, int under_h,
                               int under_x, int under_y);

/* The combiner of the image draw as one tint, the colour the packet carries. Mode 2 is texel times environment
 * colour with the primitive alpha when the flag is set. Mode 1 (mask) is the same with the texel alpha kept, so the
 * packet alpha is the primitive alpha and the texture alpha does the cut out. The flag clear gives alpha 1. */
uint32_t UI_ImageTint(uint32_t color, bool prim_alpha);

/* The game's rectangle colour 0xAARRGGBB of an environment colour and its alpha, each channel held to 0 to 255. The HUD sprites
 * (the damage, toxic and frozen flash, the weapon wheel icons) tint their texels by the environment colour. */
uint32_t UI_ImageEnvColor(int red, int green, int blue, int alpha);

/* Registers the image and writes the four parts of the packet as w0, w1 pairs into words[8]. False when the image or
 * rectangle cannot be carried (the caller then keeps the guest rectangle). */
bool UI_ImagePacket(const UI_Image *image, uint32_t words[8]);

/* Decodes and caches the authentic ROM 010 metallic medallion bar image for portrait Container reflow. */
void UI_SetMedallionBar(const UI_Image *image);

/* Returns the registered native texture id of the ROM 010 medallion bar, or 0 if not yet registered. */
uint32_t UI_MedallionBarTexture(void);

#ifdef __cplusplus
}
#endif
#endif
