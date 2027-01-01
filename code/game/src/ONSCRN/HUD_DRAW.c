/**
 * @module The game side of the 2D HUD over R_HudBegin, R_HudEnd, R_HudDepthClear, R_HudFill and R_HudImage.
 * Every renderer error is fatal: a HUD that cannot draw has no fallback.
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "motech/interp.h"
#include "motech/status.h"
#include "renderer/r_draw.h"
#include "renderer/r_font.h"
#include "renderer/r_hud.h"
#include "renderer/r_plugin.h"
#include "sys/sys_public.h"

#include "COMMON/HUD_FIT.H"
#include "COMMON/SHAREDTRACKOBJECTPREFIX.H"
#include "COMMON/LONE/HUD_REFERENCE_VIEWPORT_HEIGHT.H"
#include "ONSCRN/HUD_DRAW.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/HUD_ANCHOR.H"
#include "PORT/HUD_TEXT_FIT.H"

/** Texel formats of a decoded menu image, as Frontend_GetImagePixelType numbers them. */
enum {
    HUD_PIXEL_CI4 = 4,
    HUD_PIXEL_CI8 = 8,
    HUD_PIXEL_RGBA16 = 16
};

/** The glyphs of the longest line of game text. */
enum { HUD_LINE_GLYPHS = 512 };

static bool s_frameOpen;
static bool s_unseen;
/* Whether the open frame was marked as one no picture shows: it holds no 3D and the renderer refuses to finish it. */
static bool s_openUnseen;
static bool s_passOpen;
static int s_passPlayer;
static uint32_t s_targetW;
static uint32_t s_targetH;
static float s_panelLeft;
static float s_panelTop;
static float s_panelWidth;
static float s_panelHeight;
static float s_scaleX = 1.0f;
static float s_scaleY = 1.0f;
/* The rows of art of the open pass, from Hud_FitUnit, and the edge the open element is placed from. */
static float s_unitY = 1.0f;
static HudFitRow s_row = HUD_FIT_ROW_CENTRE;
static bool s_anchorOpen;
static float s_originX;
static float s_originY;
static bool s_fitOpen;
/* The open pass is one view of a split screen, whose lines are fitted into it. */
static bool s_splitPane;
/* The scale of the content of the open view about its middle, Hud_ContentScaleSet. */
static float s_content = 1.0f;

/**
 * Converts a full-screen reference X coordinate into open-panel target pixels.
 * @param x Reference X coordinate.
 * @return Panel-local target pixel X.
 */
static float toViewX(float x) {
    return ((x - s_panelLeft) * s_content + s_panelWidth * (1.0f - s_content) * 0.5f) * s_scaleX;
}

/**
 * Converts a full-screen reference Y coordinate into open-panel target pixels.
 * @param y Reference Y coordinate.
 * @return Panel-local target pixel Y.
 */
static float toViewY(float y) {
    return Hud_FitPad(s_panelHeight, s_scaleY, s_unitY, s_row) +
           ((y - s_panelTop) * s_content + s_panelHeight * (1.0f - s_content) * 0.5f) * s_unitY;
}

/**
 * Converts a reference Y coordinate into the target pixel row of the open panel the 3D picture has it on.
 * @param y Reference Y coordinate.
 * @return Panel-local target pixel Y.
 */
static float toSceneY(float y) {
    return ((y - s_panelTop) * s_content + s_panelHeight * (1.0f - s_content) * 0.5f) * s_scaleY;
}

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
 * @param top Top edge of the view.
 * @param width Width of the view.
 * @param height Height of the view.
 */
static void passOpen(int player, float left, float top, float width, float height) {
    const R_Viewport view = {s_originX + left * s_scaleX, s_originY + top * s_scaleY, width * s_scaleX,
                             height * s_scaleY, 0.0f, 1.0f, true};
    if (s_passOpen) {
        G_Fatal("a HUD pass is opened inside another");
    }
    /* A contain frame already holds one picture at its own aspect and is never refitted. */
    s_unitY = s_fitOpen ? s_scaleY
                        : Hud_FitUnit(s_scaleX, s_scaleY, (int)g_hudReferenceViewportWidth,
                                      (int)g_hudReferenceViewportHeight);
    check(R_HudBegin(player, &view), "R_HudBegin");
    s_passOpen = true;
    s_passPlayer = player;
    s_panelLeft = left;
    s_panelTop = top;
    s_panelWidth = width;
    s_panelHeight = height;
}

/**
 * Closes the open HUD pass.
 */
static void passClose(void) {
    if (!s_passOpen) {
        G_Fatal("a HUD pass is closed that was never opened");
    }
    if (s_anchorOpen) {
        G_Fatal("a HUD pass is closed inside an anchored element");
    }
    s_passOpen = false;
    check(R_HudEnd(), "R_HudEnd");
}

void Hud_FramesUnseen(bool unseen) {
    s_unseen = unseen;
}

void Hud_FrameOpen(void) {
    uint32_t targetW = 0;
    uint32_t targetH = 0;
    if (s_frameOpen) {
        Hud_FrameDiscard();
    }
    (void)Sys_SetRenderSize(0, 0);
    if (!Sys_RenderTargetSize(&targetW, &targetH) || targetW == 0 || targetH == 0) {
        G_Fatal("Sys_RenderTargetSize refused the native frame target");
    }
    if (g_hudReferenceViewportWidth <= 0 || g_hudReferenceViewportHeight <= 0) {
        G_Fatal("reference viewport size %dx%d is not usable", (int)g_hudReferenceViewportWidth,
                (int)g_hudReferenceViewportHeight);
    }
    check(R_FrameBegin(targetW, targetH), "R_FrameBegin");
    s_openUnseen = s_unseen;
    if (s_openUnseen) {
        check(R_FrameUnseen(), "R_FrameUnseen");
    }
    s_frameOpen = true;
    s_targetW = targetW;
    s_targetH = targetH;
    s_fitOpen = false;
    s_splitPane = false;
    s_content = 1.0f;
    s_originX = 0.0f;
    s_originY = 0.0f;
    s_scaleX = (float)targetW / (float)g_hudReferenceViewportWidth;
    s_scaleY = (float)targetH / (float)g_hudReferenceViewportHeight;
    passOpen(0, 0.0f, 0.0f, (float)g_hudReferenceViewportWidth, (float)g_hudReferenceViewportHeight);
}

bool Hud_FrameReplay(void) {
    uint32_t targetW = 0;
    uint32_t targetH = 0;
    const bool noPicture = s_targetW == 0 || s_targetH == 0;
    if (s_frameOpen || noPicture || !R_FrameReplayable()) {
        return false;
    }
    (void)Sys_SetRenderSize(0, 0);
    if (!Sys_RenderTargetSize(&targetW, &targetH) || targetW != s_targetW || targetH != s_targetH) {
        /* The target changed since the last built frame: the next built frame draws it, a replay cannot. */
        return false;
    }
    if (R_FrameReplay(targetW, targetH) != MOTECH_OK) {
        return false;
    }
    s_frameOpen = true;
    s_openUnseen = false;
    s_passOpen = false;
    s_fitOpen = false;
    return true;
}

void Hud_TargetSize(uint32_t *width, uint32_t *height) {
    if (width != NULL) {
        *width = s_targetW;
    }
    if (height != NULL) {
        *height = s_targetH;
    }
}

void Hud_Flush(void) {
    if (!s_passOpen) {
        return;
    }
    const int player = s_passPlayer;
    const float left = s_panelLeft;
    const float top = s_panelTop;
    const float width = s_panelWidth;
    const float height = s_panelHeight;
    passClose();
    passOpen(player, left, top, width, height);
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
 * Closes the open pass of the recording and checks that a frame is open.
 */
static void frameSeal(void) {
    if (!s_frameOpen) {
        G_Fatal("a frame is finished that was never opened");
    }
    if (s_passOpen) {
        passClose();
    }
}

bool Hud_FramePublish(uint64_t tick, double alpha) {
    (void)tick;
    /* Every present is a picture at an alpha of the tick: a value outside 0 to 1 is a defect of the loop, never clamped. */
    if (!motech_interp_alpha_valid(alpha)) {
        G_Fatal("a picture is published at the alpha %f, outside 0 to 1", alpha);
    }
    /* A tick is marked unseen while another is due, and that one need not build a frame: a tick of the mode switch builds
     * none. The unseen frame is then still open at the render. It holds no 3D, so it is dropped and the picture on screen
     * stays up until the next built frame. */
    if (s_frameOpen && s_openUnseen) {
        Hud_FrameDiscard();
        return false;
    }
    frameSeal();
    s_frameOpen = false;
    /* The renderer draws the finished frame and presents it, on its own render thread when r_smp is on. */
    check(R_RendererApi()->end_frame(nullptr), "end_frame");
    return true;
}

void Hud_FrameDiscard(void) {
    frameSeal();
    s_frameOpen = false;
    check(R_FrameDrop(), "R_FrameDrop");
}

void Hud_PanelBegin(int views, int player, float left, float top, float width, float height) {
    if (views <= 1) {
        return;
    }
    passClose();
    passOpen(player, left, top, width, height);
    s_splitPane = true;
}

void Hud_PanelEnd(int views) {
    if (views <= 1) {
        return;
    }
    passClose();
    s_splitPane = false;
    s_content = 1.0f;
    passOpen(0, 0.0f, 0.0f, (float)g_hudReferenceViewportWidth, (float)g_hudReferenceViewportHeight);
}

float Hud_ContentScaleSet(float scale) {
    const float before = s_content;
    if (!(scale > 0.0f) || scale > 1.0f) {
        /* invariant: a caller scales a view by Hud_MenuScale of a view with an area, by 1 or by the scale before */
        G_Fatal("the content of a view is scaled by %f, outside 0 to 1", (double)scale);
    }
    s_content = scale;
    return before;
}

void Hud_FitBegin(uint32_t contentWidth, uint32_t contentHeight) {
    HudFitFrame frame;
    if (!s_frameOpen || !s_passOpen) {
        G_Fatal("the contain frame is opened with no HUD pass open");
    }
    if (s_fitOpen) {
        G_Fatal("the contain frame is opened inside another");
    }
    if (!Hud_FitContain(s_targetW, s_targetH, contentWidth, contentHeight, &frame)) {
        G_Fatal("a %ux%u picture has no contain frame in the %ux%u target", (unsigned)contentWidth,
                (unsigned)contentHeight, (unsigned)s_targetW, (unsigned)s_targetH);
    }
    passClose();
    s_fitOpen = true;
    s_originX = frame.x;
    s_originY = frame.y;
    Hud_FitScale(&frame, (int)g_hudReferenceViewportWidth, (int)g_hudReferenceViewportHeight, &s_scaleX, &s_scaleY);
    passOpen(0, 0.0f, 0.0f, (float)g_hudReferenceViewportWidth, (float)g_hudReferenceViewportHeight);
}

void Hud_FitEnd(void) {
    if (!s_fitOpen) {
        G_Fatal("the contain frame is closed that was never opened");
    }
    passClose();
    s_fitOpen = false;
    s_originX = 0.0f;
    s_originY = 0.0f;
    s_scaleX = (float)s_targetW / (float)g_hudReferenceViewportWidth;
    s_scaleY = (float)s_targetH / (float)g_hudReferenceViewportHeight;
    passOpen(0, 0.0f, 0.0f, (float)g_hudReferenceViewportWidth, (float)g_hudReferenceViewportHeight);
}

float Hud_TargetX(float x) {
    return s_originX + x * s_scaleX;
}

float Hud_TargetY(float y) {
    return s_originY + y * s_scaleY;
}

void Hud_AnchorBegin(int column, int row) {
    if (column != HUD_ANCHOR_CENTRE && column != HUD_ANCHOR_LEFT && column != HUD_ANCHOR_RIGHT) {
        G_Fatal("a HUD element names the unknown column edge %d", column);
    }
    if (row != HUD_ANCHOR_CENTRE && row != HUD_ANCHOR_TOP && row != HUD_ANCHOR_BOTTOM) {
        G_Fatal("a HUD element names the unknown row edge %d", row);
    }
    if (s_anchorOpen) {
        G_Fatal("an anchored HUD element is opened inside another");
    }
    s_anchorOpen = true;
    if (row == HUD_ANCHOR_TOP) {
        s_row = HUD_FIT_ROW_TOP;
    } else if (row == HUD_ANCHOR_BOTTOM) {
        s_row = HUD_FIT_ROW_BOTTOM;
    } else {
        s_row = HUD_FIT_ROW_CENTRE;
    }
}

void Hud_AnchorEnd(void) {
    if (!s_anchorOpen) {
        G_Fatal("an anchored HUD element is closed that was never opened");
    }
    s_anchorOpen = false;
    s_row = HUD_FIT_ROW_CENTRE;
}

float Hud_SceneRow(float y) {
    /* Written as a step from y, so a view whose rows are the rows of its art gives y back to the bit. */
    return y + (y - s_panelTop) * (s_scaleY / s_unitY - 1.0f) -
           Hud_FitPad(s_panelHeight, s_scaleY, s_unitY, s_row) / s_unitY;
}

void Hud_DepthClear(void) {
    check(R_HudDepthClear(), "R_HudDepthClear");
}

/**
 * Fills one rectangle of the open view with its rows mapped as the caller asks.
 * @param box Left, top, right and bottom edge in reference pixels.
 * @param rgba Color and alpha bytes.
 * @param rows toSceneY for the rows of the picture or toViewY for the rows of the art.
 */
static void fill(const float box[4], const uint8_t rgba[4], float (*rows)(float)) {
    const float x0 = box[0] < 0.0f ? 0.0f : box[0];
    const float y0 = box[1] < 0.0f ? 0.0f : box[1];
    if (rgba[3] == 0 || !(box[2] > x0) || !(box[3] > y0)) {
        return;
    }
    check(R_HudFill(toViewX(x0), rows(y0), toViewX(box[2]), rows(box[3]), rgba), "R_HudFill");
}

void Hud_Fill(float x0, float y0, float x1, float y1, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    const float box[4] = {x0, y0, x1, y1};
    const uint8_t rgba[4] = {r, g, b, a};
    fill(box, rgba, toSceneY);
}

void Hud_ArtFill(float x0, float y0, float x1, float y1, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    const float box[4] = {x0, y0, x1, y1};
    const uint8_t rgba[4] = {r, g, b, a};
    fill(box, rgba, toViewY);
}

float Hud_TextAspectScale(void) {
    return Hud_FitSquareWidth(s_scaleX, s_unitY);
}

float Hud_PanelWidth(void) {
    if (!s_passOpen) {
        G_Fatal("the width of a HUD pass is asked with no pass open");
    }
    return s_panelWidth / s_content;
}

/**
 * Moves and shrinks a line so that it and its drop shadow stay inside the open view of a split screen.
 * @param utf8 The line.
 * @param shadow Pixels its drop shadow falls.
 * @param at Left and top edge in view pixels, updated.
 * @param scale Horizontal and vertical glyph scale in view pixels, updated.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a view with no room, or the failure of the layout.
 */
static int lineFit(const char *utf8, float shadow, float at[2], float scale[2]) {
    static R_FontPlace places[HUD_LINE_GLYPHS];
    size_t count = 0;
    const int status = R_FontLayoutXY(R_FontLanguage(), utf8, 0.0f, 0.0f, scale[0], scale[1], places,
                                      HUD_LINE_GLYPHS, &count);
    if (status != MOTECH_OK) {
        return status;
    }
    float width = 0.0f, height = 0.0f;
    for (size_t i = 0; i < count; ++i) {
        width = places[i].x + places[i].w > width ? places[i].x + places[i].w : width;
        height = places[i].y + places[i].h > height ? places[i].y + places[i].h : height;
    }
    const HudTextFit fit = Hud_FitLineIn(s_panelWidth * s_scaleX, s_panelHeight * s_scaleY, at[0], at[1], width,
                                         height, shadow);
    if (!(fit.shrink > 0.0f)) {
        return MOTECH_ERR_INVALID;
    }
    at[0] = fit.x;
    at[1] = fit.y;
    scale[0] *= fit.shrink;
    scale[1] *= fit.shrink;
    return MOTECH_OK;
}

int Hud_TextXY(const char *utf8, float x, float y, float scaleX, float scaleY, float shadow, bool isShadow,
               const uint8_t rgba[4]) {
    float at[2] = {toViewX(x), toViewY(y)};
    float scale[2] = {scaleX * s_unitY * s_content, scaleY * s_unitY * s_content};
    if (s_splitPane) {
        const int status = lineFit(utf8, shadow, at, scale);
        if (status != MOTECH_OK) {
            return status;
        }
    }
    const float drop = isShadow ? shadow : 0.0f;
    return R_HudTextXY(utf8, at[0] + drop, at[1] + drop, scale[0], scale[1], rgba);
}

/**
 * Splits a packed tint into the byte order of the renderer.
 * @param tint Red in the top byte, alpha in the low byte.
 * @param out Receives red, green, blue and alpha.
 */
static void tintBytes(uint32_t tint, uint8_t out[4]) {
    out[0] = (uint8_t)(tint >> 24u);
    out[1] = (uint8_t)(tint >> 16u);
    out[2] = (uint8_t)(tint >> 8u);
    out[3] = (uint8_t)tint;
}

/**
 * Registers texels with the renderer.
 * @param rgba Width by height texels of four bytes.
 * @param width Width in texels.
 * @param height Height in texels.
 * @return The texture, a refusal is fatal.
 */
static R_TextureHandle texelsRegister(const uint8_t *rgba, int width, int height) {
    const R_TextureHandle texture = R_RegisterTexture((uint32_t)width, (uint32_t)height, rgba);
    if (texture == R_TEXTURE_NONE) {
        G_Fatal("the renderer refused a %dx%d HUD texture", width, height);
    }
    return texture;
}

uint32_t Hud_PictureRegister(const uint8_t *rgba, int width, int height) {
    return texelsRegister(rgba, width, height);
}

void Hud_PicturePlay(uint32_t texture, const R_ImagePlay *play, float x0, float y0, float x1, float y1, uint32_t tint) {
    uint8_t tintRgba[4];
    const R_Quad quad = {toViewX(x0), toViewY(y0), toViewX(x1), toViewY(y1), 0.0f, 0.0f, 1.0f, 1.0f};
    tintBytes(tint, tintRgba);
    check(R_HudPicturePlay(texture, play, &quad, tintRgba), "R_HudPicturePlay");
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
    check(R_HudImage(texelsRegister(rgba, width, height), quad, tint, R_BLEND_ALPHA), "R_HudImage");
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

void Hud_TileDecode(uint8_t *rgba, size_t stride, const uint8_t *pixels, const uint8_t *opacity, int width,
                    int height) {
    for (size_t i = 0; i < (size_t)width * (size_t)height; ++i) {
        uint8_t *out = rgba + (i / (size_t)width * stride + i % (size_t)width) * 4u;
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
}

/**
 * Tells whether a texel buffer of a size can be drawn.
 * @param texels Texel bytes.
 * @param width Width in texels.
 * @param height Height in texels.
 * @return True when there are texels and both sides are above zero.
 */
static bool hasTexels(const uint8_t *texels, int width, int height) {
    return texels != NULL && width > 0 && height > 0;
}

void Hud_Tile(const uint8_t *pixels, const uint8_t *opacity, int width, int height, float x, float y, float w, float h,
              uint32_t rgba) {
    uint8_t tint[4];
    uint8_t *data;
    R_Quad quad = {toViewX(x), toViewY(y), toViewX(x + w), toViewY(y + h), 0.0f, 0.0f, 1.0f, 1.0f};
    const bool area = w > 0.0f && h > 0.0f;
    if (!hasTexels(pixels, width, height) || !area || (rgba & 255u) == 0) {
        return;
    }
    data = malloc((size_t)width * (size_t)height * 4u);
    if (data == NULL) {
        G_Fatal("no memory for a %dx%d HUD tile", width, height);
    }
    Hud_TileDecode(data, (size_t)width, pixels, opacity, width, height);
    tintBytes(rgba, tint);
    imageDraw(data, width, height, &quad, tint);
    free(data);
}

/**
 * Decodes a coverage tile to white texels with the coverage as their alpha.
 * @param coverage Four bit coverage, two texels a byte.
 * @param width Width of the tile in texels.
 * @param height Height of the tile in texels.
 * @return Newly allocated texels, released with free.
 */
static uint8_t *flashDecode(const uint8_t *coverage, int width, int height) {
    const size_t count = (size_t)width * (size_t)height;
    uint8_t *data = malloc(count * 4u);
    if (data == NULL) {
        G_Fatal("no memory for a %dx%d flash tile", width, height);
    }
    for (size_t i = 0; i < count; ++i) {
        const unsigned pair = coverage[i >> 1u];
        data[4u * i] = data[4u * i + 1u] = data[4u * i + 2u] = 255;
        data[4u * i + 3u] = (uint8_t)((i & 1u ? pair & 15u : pair >> 4u) * 17u);
    }
    return data;
}

void Hud_FlashRegister(const uint8_t *coverage, int width, int height) {
    uint8_t *data = flashDecode(coverage, width, height);
    texelsRegister(data, width, height);
    free(data);
}

void Hud_FlashTile(const uint8_t *coverage, int width, int height, float x, float y, float sx, float sy, float left,
                   float top, float right, float bottom, uint32_t tint) {
    const float at[2] = {x, y};
    const float scale[2] = {sx, sy};
    const float clip[4] = {left, top, right, bottom};
    uint8_t tintRgba[4];
    const bool scaled = scale[0] > 0.0f && scale[1] > 0.0f;
    if (!hasTexels(coverage, width, height) || !scaled) {
        G_Fatal("a flash tile has no coverage or no size");
    }
    const float l = at[0] < clip[0] ? clip[0] : at[0];
    const float t = at[1] < clip[1] ? clip[1] : at[1];
    float r = at[0] + (float)width * scale[0];
    float b = at[1] + (float)height * scale[1];
    if (r > clip[2]) {
        r = clip[2];
    }
    if (b > clip[3]) {
        b = clip[3];
    }
    if (r <= l || b <= t || (tint & 255u) == 0) {
        return;
    }
    uint8_t *data = flashDecode(coverage, width, height);
    const R_Quad quad = {toViewX(l), toViewY(t), toViewX(r), toViewY(b),
                         (l - at[0]) / (scale[0] * (float)width), (t - at[1]) / (scale[1] * (float)height),
                         (r - at[0]) / (scale[0] * (float)width), (b - at[1]) / (scale[1] * (float)height)};
    tintBytes(tint, tintRgba);
    imageDraw(data, width, height, &quad, tintRgba);
    free(data);
}

void Hud_Image(const uint8_t *rgba, int width, int height, float x0, float y0, float x1, float y1, float u0, float v0,
               float u1, float v1, uint32_t tint) {
    uint8_t tintRgba[4];
    const R_Quad quad = {toViewX(x0), toViewY(y0), toViewX(x1), toViewY(y1), u0, v0, u1, v1};
    const bool area = x1 > x0 && y1 > y0;
    if (!hasTexels(rgba, width, height) || !area) {
        G_Fatal("a HUD image has no texels or no area");
    }
    tintBytes(tint, tintRgba);
    check(R_HudPicture(texelsRegister(rgba, width, height), &quad, tintRgba), "R_HudPicture");
}

void Hud_Gradient(float x0, float y0, float x1, float y1, const uint8_t rgba[4][4]) {
    /* A two by two texture sampled between its texel centers (0.25 and 0.75) is the linear blend of the four corner
     * colors from corner to corner. */
    const uint8_t white[4] = {255, 255, 255, 255};
    uint8_t texels[16];
    const R_Quad quad = {toViewX(x0), toViewY(y0), toViewX(x1), toViewY(y1), 0.25f, 0.25f, 0.75f, 0.75f};
    if (!(x1 > x0) || !(y1 > y0)) {
        return;
    }
    memcpy(texels + 0, rgba[0], 4);
    memcpy(texels + 4, rgba[1], 4);
    memcpy(texels + 8, rgba[3], 4);
    memcpy(texels + 12, rgba[2], 4);
    imageDraw(texels, 2, 2, &quad, white);
}

/**
 * Fails the frame on a menu image whose layout cannot be decoded.
 * @param pixels Texel bytes.
 * @param palette Palette bytes of an indexed image.
 * @param pixelType HUD_PIXEL_CI4, HUD_PIXEL_CI8 or HUD_PIXEL_RGBA16.
 * @param width Width in texels.
 * @param height Height in texels.
 * @param stride Texels of one stored row.
 */
static void layoutCheck(const uint8_t *pixels, const uint8_t *palette, int pixelType, int width, int height,
                        int stride) {
    const bool indexed = pixelType == HUD_PIXEL_CI4 || pixelType == HUD_PIXEL_CI8;
    const bool typed = indexed || pixelType == HUD_PIXEL_RGBA16;
    const bool sized = hasTexels(pixels, width, height) && stride >= width;
    const bool coloured = !indexed || palette != NULL;
    if (!sized || !typed || !coloured) {
        G_Fatal("a menu image has an unusable layout: type %d, %dx%d, stride %d", pixelType, width, height, stride);
    }
}

/**
 * Gives the bytes of one stored row. The cartridge stores each row rounded up to 8 bytes.
 * @param pixelType Texel format.
 * @param stride Texels of one stored row.
 * @return Bytes from one row to the next.
 */
static size_t rowSize(int pixelType, int stride) {
    size_t unpadded = (size_t)stride * 2u;
    if (pixelType == HUD_PIXEL_CI4) {
        unpadded = ((size_t)stride + 1u) / 2u;
    } else if (pixelType == HUD_PIXEL_CI8) {
        unpadded = (size_t)stride;
    }
    return (unpadded + 7u) / 8u * 8u;
}

/**
 * Reads the palette index of one texel of an indexed row.
 * @param row Stored row.
 * @param pixelType HUD_PIXEL_CI4 or HUD_PIXEL_CI8.
 * @param x Texel column.
 * @param flip Byte offset bits of a swapped row.
 * @return Palette index.
 */
static unsigned paletteIndex(const uint8_t *row, int pixelType, int x, size_t flip) {
    if (pixelType == HUD_PIXEL_CI8) {
        return row[(size_t)x ^ flip];
    }
    const unsigned pair = row[(size_t)((unsigned)x >> 1u) ^ flip];
    return (unsigned)x & 1u ? pair & 15u : pair >> 4u;
}

uint8_t *Hud_ImageDecode(const uint8_t *pixels, const uint8_t *palette, int pixelType, int width, int height,
                         int stride, bool keepAlpha, bool swizzled) {
    layoutCheck(pixels, palette, pixelType, width, height, stride);
    uint8_t *rgba = malloc((size_t)width * (size_t)height * 4u);
    if (rgba == NULL) {
        G_Fatal("no memory for a %dx%d menu image", width, height);
    }
    /* A large image holds its odd rows with the two words of every 8 byte group swapped. */
    const size_t rowBytes = rowSize(pixelType, stride);
    for (int y = 0; y < height; ++y) {
        const uint8_t *row = pixels + (size_t)y * rowBytes;
        const size_t flip = swizzled && ((unsigned)y & 1u) ? 4u : 0u;
        for (int x = 0; x < width; ++x) {
            uint8_t *out = rgba + ((size_t)y * (size_t)width + (size_t)x) * 4u;
            if (pixelType == HUD_PIXEL_RGBA16) {
                const uint8_t entry[2] = {row[((size_t)x * 2u) ^ flip], row[((size_t)x * 2u + 1u) ^ flip]};
                put5551(out, entry, keepAlpha);
            } else {
                put5551(out, palette + (size_t)paletteIndex(row, pixelType, x, flip) * 2u, keepAlpha);
            }
        }
    }
    return rgba;
}
