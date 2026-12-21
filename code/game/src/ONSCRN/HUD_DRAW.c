/**
 * @module The game side of the 2D HUD over R_HudBegin, R_HudEnd, R_HudDepthClear, R_HudFill and R_HudImage.
 * Every renderer error is fatal: a HUD that cannot draw has no fallback.
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "motech/status.h"
#include "renderer/r_draw.h"
#include "renderer/r_hud.h"
#include "renderer/r_plugin.h"

#include "COMMON/SHAREDTRACKOBJECTPREFIX.H"
#include "COMMON/LONE/HUD_REFERENCE_VIEWPORT_HEIGHT.H"
#include "ONSCRN/HUD_DRAW.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/HUD_ANCHOR.H"

/** Texel formats of a decoded menu image, as Frontend_GetImagePixelType numbers them. */
enum {
    HUD_PIXEL_CI4 = 4,
    HUD_PIXEL_CI8 = 8,
    HUD_PIXEL_RGBA16 = 16
};

static bool s_frameOpen;
static bool s_passOpen;

/**
 * Fails the frame on a renderer status that is not OK.
 * @param status Status of the renderer call.
 * @param what Name of the call for the message.
 */
static void check(int status, const char *what) {
    if (status != MOTECH_OK) {
        G_Fatal("%s failed with status %d", what, status);
    }
}

/**
 * Opens one HUD pass over a view of the reference viewport.
 * @param player Zero-based player index.
 * @param left Left edge of the view.
 * @param width Width of the view.
 */
static void passOpen(int player, float left, float width) {
    const R_Viewport view = {left, 0.0f, width, (float)g_hudReferenceViewportHeight, 0.0f, 1.0f, true};
    if (s_passOpen) {
        G_Fatal("a HUD pass is opened inside another");
    }
    check(R_HudBegin(player, &view), "R_HudBegin");
    s_passOpen = true;
}

/**
 * Closes the open HUD pass.
 */
static void passClose(void) {
    if (!s_passOpen) {
        G_Fatal("a HUD pass is closed that was never opened");
    }
    s_passOpen = false;
    check(R_HudEnd(), "R_HudEnd");
}

void Hud_FrameOpen(void) {
    if (s_frameOpen) {
        Hud_FrameDiscard();
    }
    check(R_FrameBegin((uint32_t)g_hudReferenceViewportWidth, (uint32_t)g_hudReferenceViewportHeight), "R_FrameBegin");
    s_frameOpen = true;
    passOpen(0, 0.0f, (float)g_hudReferenceViewportWidth);
}

void Hud_FrameClose(void) {
    if (!s_frameOpen) {
        G_Fatal("the HUD pass of a frame is closed with no frame open");
    }
    passClose();
}

bool Hud_FrameIsOpen(void) {
    return s_frameOpen;
}

/**
 * Takes the next packet of the live frame queue and ends the recording into it.
 * @param queue Receives the queue the packet belongs to.
 * @return The finished packet.
 */
static R_FramePacket *frameEnd(R_FrameQueue **queue) {
    R_FramePacket *packet;
    if (!s_frameOpen) {
        G_Fatal("a frame is finished that was never opened");
    }
    if (s_passOpen) {
        passClose();
    }
    *queue = R_LiveFrameQueue();
    packet = R_FrameQueueBeginWrite(*queue);
    if (packet == NULL) {
        G_Fatal("the live frame queue has no free packet for the finished frame");
    }
    s_frameOpen = false;
    if (R_FrameEnd(packet) != MOTECH_OK) {
        R_FrameQueueCancelWrite(*queue, packet);
        G_Fatal("R_FrameEnd failed");
    }
    return packet;
}

void Hud_FramePublish(uint64_t tick, double alpha) {
    R_FrameQueue *queue;
    R_FramePacket *packet = frameEnd(&queue);
    packet->tick = tick;
    packet->alpha = alpha;
    R_FrameQueuePublish(queue, packet);
}

void Hud_FrameDiscard(void) {
    R_FrameQueue *queue;
    R_FramePacket *packet = frameEnd(&queue);
    R_FrameQueueCancelWrite(queue, packet);
}

void Hud_PanelBegin(int views, int player, float left, float width) {
    if (views <= 1) {
        return;
    }
    passClose();
    passOpen(player, left, width);
}

void Hud_PanelEnd(int views) {
    if (views <= 1) {
        return;
    }
    passClose();
    passOpen(0, 0.0f, (float)g_hudReferenceViewportWidth);
}

void Hud_AnchorCheck(int anchor) {
    if (anchor != 0 && anchor != HUD_ANCHOR_LEFT && anchor != HUD_ANCHOR_RIGHT && anchor != HUD_ANCHOR_TOP &&
        anchor != HUD_ANCHOR_BOTTOM) {
        G_Fatal("a HUD element names the unknown edge %d", anchor);
    }
}

void Hud_DepthClear(void) {
    check(R_HudDepthClear(), "R_HudDepthClear");
}

void Hud_Fill(float x0, float y0, float x1, float y1, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    const uint8_t rgba[4] = {r, g, b, a};
    if (x0 < 0.0f) {
        x0 = 0.0f;
    }
    if (y0 < 0.0f) {
        y0 = 0.0f;
    }
    if (a == 0 || !(x1 > x0) || !(y1 > y0)) {
        return;
    }
    check(R_HudFill(x0, y0, x1, y1, rgba), "R_HudFill");
}

/**
 * Splits a packed tint into the byte order of the renderer.
 * @param tint Red in the top byte, alpha in the low byte.
 * @param out Receives red, green, blue and alpha.
 */
static void tintBytes(uint32_t tint, uint8_t out[4]) {
    out[0] = (uint8_t)(tint >> 24);
    out[1] = (uint8_t)(tint >> 16);
    out[2] = (uint8_t)(tint >> 8);
    out[3] = (uint8_t)tint;
}

/**
 * Registers texels with the renderer and draws them as one quad of the open view.
 * @param rgba Width by height texels of four bytes.
 * @param width Width in texels.
 * @param height Height in texels.
 * @param quad Destination rectangle and texture coordinates.
 * @param tint Tint bytes.
 */
static void imageDraw(const uint8_t *rgba, int width, int height, const R_Quad *quad, const uint8_t tint[4]) {
    const R_TextureHandle texture = R_RegisterTexture((uint32_t)width, (uint32_t)height, rgba);
    if (texture == R_TEXTURE_NONE) {
        G_Fatal("the renderer refused a %dx%d HUD texture", width, height);
    }
    check(R_HudImage(texture, quad, tint, R_BLEND_ALPHA), "R_HudImage");
}

/**
 * Widens a 5551 cartridge color to four bytes. A clear texel keeps no color of its own.
 * @param out Receives red, green, blue and alpha.
 * @param entry The two cartridge order bytes.
 * @param keepAlpha True to read the alpha bit.
 */
static void put5551(uint8_t *out, const uint8_t *entry, bool keepAlpha) {
    const unsigned v = (unsigned)entry[0] << 8u | entry[1];
    const unsigned r = v >> 11u & 31u;
    const unsigned g = v >> 6u & 31u;
    const unsigned b = v >> 1u & 31u;
    out[0] = (uint8_t)(r << 3u | r >> 2u);
    out[1] = (uint8_t)(g << 3u | g >> 2u);
    out[2] = (uint8_t)(b << 3u | b >> 2u);
    out[3] = !keepAlpha || (v & 1u) ? 255 : 0;
    if (!out[3]) {
        out[0] = out[1] = out[2] = 0;
    }
}

void Hud_Tile(const uint8_t *pixels, const uint8_t *opacity, int width, int height, float x, float y, float w, float h,
              uint32_t rgba) {
    uint8_t tint[4];
    uint8_t *data;
    size_t i;
    R_Quad quad = {x, y, x + w, y + h, 0.0f, 0.0f, 1.0f, 1.0f};
    if (pixels == NULL || width <= 0 || height <= 0 || !(w > 0.0f) || !(h > 0.0f) || (rgba & 255u) == 0) {
        return;
    }
    data = malloc((size_t)width * (size_t)height * 4u);
    if (data == NULL) {
        G_Fatal("no memory for a %dx%d HUD tile", width, height);
    }
    for (i = 0; i < (size_t)width * (size_t)height; ++i) {
        uint8_t *out = data + i * 4u;
        if (opacity == NULL) {
            const unsigned pair = pixels[i >> 1u];
            const uint8_t level = (uint8_t)((i & 1u ? pair & 15u : pair >> 4u) * 17u);
            out[0] = out[1] = out[2] = out[3] = level;
        } else {
            const unsigned byte = opacity[i >> 1u];
            put5551(out, pixels + i * 2u, false);
            out[3] = (uint8_t)((i & 1u ? byte & 15u : byte >> 4u) * 17u);
            if (!out[3]) {
                out[0] = out[1] = out[2] = 0;
            }
        }
    }
    tintBytes(rgba, tint);
    imageDraw(data, width, height, &quad, tint);
    free(data);
}

void Hud_FlashTile(const uint8_t *coverage, int width, int height, float x, float y, float sx, float sy, float left,
                   float top, float right, float bottom, uint32_t tint) {
    uint8_t tintRgba[4];
    uint8_t *data;
    size_t i;
    float l;
    float t;
    float r;
    float b;
    R_Quad quad;
    if (coverage == NULL || width <= 0 || height <= 0 || !(sx > 0.0f && sy > 0.0f)) {
        G_Fatal("a flash tile has no coverage or no size");
    }
    l = x < left ? left : x;
    t = y < top ? top : y;
    r = x + (float)width * sx;
    b = y + (float)height * sy;
    if (r > right) {
        r = right;
    }
    if (b > bottom) {
        b = bottom;
    }
    if (r <= l || b <= t || (tint & 255u) == 0) {
        return;
    }
    data = malloc((size_t)width * (size_t)height * 4u);
    if (data == NULL) {
        G_Fatal("no memory for a %dx%d flash tile", width, height);
    }
    for (i = 0; i < (size_t)width * (size_t)height; ++i) {
        const unsigned pair = coverage[i >> 1u];
        data[4u * i] = data[4u * i + 1u] = data[4u * i + 2u] = 255;
        data[4u * i + 3u] = (uint8_t)((i & 1u ? pair & 15u : pair >> 4u) * 17u);
    }
    quad = (R_Quad){l, t, r, b, (l - x) / (sx * (float)width), (t - y) / (sy * (float)height),
                    (r - x) / (sx * (float)width), (b - y) / (sy * (float)height)};
    tintBytes(tint, tintRgba);
    imageDraw(data, width, height, &quad, tintRgba);
    free(data);
}

void Hud_Image(const uint8_t *rgba, int width, int height, float x0, float y0, float x1, float y1, float u0, float v0,
               float u1, float v1, uint32_t tint) {
    uint8_t tintRgba[4];
    const R_Quad quad = {x0, y0, x1, y1, u0, v0, u1, v1};
    if (rgba == NULL || width <= 0 || height <= 0 || !(x1 > x0) || !(y1 > y0)) {
        G_Fatal("a HUD image has no texels or no area");
    }
    tintBytes(tint, tintRgba);
    imageDraw(rgba, width, height, &quad, tintRgba);
}

void Hud_Gradient(float x0, float y0, float x1, float y1, const uint8_t rgba[4][4]) {
    /* A two by two texture sampled between its texel centers (0.25 and 0.75) is the linear blend of the four corner
     * colors from corner to corner. */
    const uint8_t white[4] = {255, 255, 255, 255};
    uint8_t texels[16];
    const R_Quad quad = {x0, y0, x1, y1, 0.25f, 0.25f, 0.75f, 0.75f};
    if (!(x1 > x0) || !(y1 > y0)) {
        return;
    }
    memcpy(texels + 0, rgba[0], 4);
    memcpy(texels + 4, rgba[1], 4);
    memcpy(texels + 8, rgba[3], 4);
    memcpy(texels + 12, rgba[2], 4);
    imageDraw(texels, 2, 2, &quad, white);
}

uint8_t *Hud_ImageDecode(const uint8_t *pixels, const uint8_t *palette, int pixelType, int width, int height,
                         int stride, bool keepAlpha, bool swizzled) {
    uint8_t *rgba;
    size_t unpadded;
    size_t rowBytes;
    int y;
    int x;
    if (pixels == NULL || width <= 0 || height <= 0 || stride < width ||
        (pixelType != HUD_PIXEL_CI4 && pixelType != HUD_PIXEL_CI8 && pixelType != HUD_PIXEL_RGBA16) ||
        (pixelType != HUD_PIXEL_RGBA16 && palette == NULL)) {
        G_Fatal("a menu image has an unusable layout: type %d, %dx%d, stride %d", pixelType, width, height, stride);
    }
    rgba = malloc((size_t)width * (size_t)height * 4u);
    if (rgba == NULL) {
        G_Fatal("no memory for a %dx%d menu image", width, height);
    }
    /* The cartridge stores each row rounded up to 8 bytes, and a large image holds its odd rows with the two words of
     * every 8 byte group swapped. */
    unpadded = pixelType == HUD_PIXEL_CI4 ? ((size_t)stride + 1u) / 2u
               : pixelType == HUD_PIXEL_CI8 ? (size_t)stride
                                            : (size_t)stride * 2u;
    rowBytes = (unpadded + 7u) / 8u * 8u;
    for (y = 0; y < height; ++y) {
        const uint8_t *row = pixels + (size_t)y * rowBytes;
        const size_t flip = swizzled && ((unsigned)y & 1u) ? 4u : 0u;
        for (x = 0; x < width; ++x) {
            uint8_t *out = rgba + ((size_t)y * (size_t)width + (size_t)x) * 4u;
            if (pixelType == HUD_PIXEL_RGBA16) {
                const uint8_t entry[2] = {row[((size_t)x * 2u) ^ flip], row[((size_t)x * 2u + 1u) ^ flip]};
                put5551(out, entry, keepAlpha);
            } else {
                const size_t at = (pixelType == HUD_PIXEL_CI8 ? (size_t)x : (size_t)((unsigned)x >> 1u)) ^ flip;
                const unsigned index = pixelType == HUD_PIXEL_CI8 ? row[at]
                                       : ((unsigned)x & 1u)       ? ((unsigned)row[at] & 15u)
                                                                  : ((unsigned)row[at] >> 4u);
                put5551(out, palette + (size_t)index * 2u, keepAlpha);
            }
        }
    }
    return rgba;
}
