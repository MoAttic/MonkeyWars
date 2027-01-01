#ifndef ONSCRN_HUD_DRAW_H
#define ONSCRN_HUD_DRAW_H
/**
 * @module The game side of the 2D HUD: every fill, image tile, gradient and depth clear of the frame goes through R_HudBegin,
 * R_HudEnd, R_HudDepthClear, R_HudFill, R_HudImage and R_HudPicture from here. Coordinates are in the pixels of the reference viewport
 * the game lays out in (g_hudReferenceViewportWidth by g_hudReferenceViewportHeight), measured in the open view. Every call
 * fails fast through G_Fatal on a renderer error. Nothing here has a fallback.
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct R_ImagePlay;

/**
 * Opens the frame recording and the full screen HUD pass of player 0.
 * Must be paired with Hud_FrameClose before the next Hud_FrameOpen.
 */
void Hud_FrameOpen(void);

/**
 * Tells whether a picture will show the frames opened from here on. A frame that none shows records no 3D.
 * @param unseen True when another tick follows before the next picture.
 */
void Hud_FramesUnseen(bool unseen);

/**
 * Closes the open HUD pass. The recorded frame stays open until Hud_FrameFinish or Hud_FrameDiscard.
 */
void Hud_FrameClose(void);

/**
 * Tells whether a frame was opened by Hud_FrameOpen and not yet finished or discarded.
 * @return True while a frame recording is open.
 */
bool Hud_FrameIsOpen(void);

/**
 * Opens a frame that carries the 3D and HUD passes of the last published frame, so a render between two built frames
 * still has a frame to draw the menus into and present. Opens nothing while a frame is open, before any frame was
 * published, or when the render target changed size since.
 * @return True when a replay frame is open.
 */
bool Hud_FrameReplay(void);

/**
 * Finishes the open frame into a packet, stamps it with the tick and the interpolation alpha and publishes it. A frame
 * that was opened as one no picture shows is dropped instead.
 * @param tick Tick number of the frame.
 * @param alpha Interpolation factor of the host between two ticks.
 * @return True when the frame was published, false when it was dropped.
 */
bool Hud_FramePublish(uint64_t tick, double alpha);

/**
 * Drops the open frame unbuilt, for a frame the build skipped or a tick the host never drew.
 */
void Hud_FrameDiscard(void);

/**
 * Opens the pass of one player's panel of a split screen. One view has no panel and the call does nothing.
 * @param views Number of views of the screen.
 * @param player Zero-based player index of the panel.
 * @param left Left edge of the panel in reference pixels.
 * @param top Top edge of the panel in reference pixels.
 * @param width Width of the panel in reference pixels.
 * @param height Height of the panel in reference pixels.
 */
void Hud_PanelBegin(int views, int player, float left, float top, float width, float height);

/**
 * Closes the pass of a panel and reopens the full screen pass. One view has no panel and the call does nothing.
 * @param views Number of views of the screen.
 */
void Hud_PanelEnd(int views);

/**
 * Reopens the full screen pass inside the largest centred frame of a picture's intrinsic aspect that fits the target.
 * Reference coordinates then map over the frame, so sprites, text, fills and 3D views drawn meanwhile keep the aspect
 * of the picture on a target of any shape. Must be paired with Hud_FitEnd and cannot nest.
 * @param contentWidth Intrinsic width of the picture, above zero.
 * @param contentHeight Intrinsic height of the picture, above zero.
 */
void Hud_FitBegin(uint32_t contentWidth, uint32_t contentHeight);

/**
 * Closes the contain frame and reopens the full screen pass.
 */
void Hud_FitEnd(void);

/**
 * Maps a reference X coordinate to an absolute pixel of the target through the open frame.
 * @param x Reference X coordinate.
 * @return Target pixel X.
 */
float Hud_TargetX(float x);

/**
 * Maps a reference Y coordinate to an absolute pixel of the target through the open frame.
 * @param y Reference Y coordinate.
 * @return Target pixel Y.
 */
float Hud_TargetY(float y);

/**
 * Flushes queued HUD quads of the open pass so later 3D passes draw over them.
 */
void Hud_Flush(void);

/**
 * Returns the native render target dimensions of the open frame.
 * @param width Receives the target width in pixels.
 * @param height Receives the target height in pixels.
 */
void Hud_TargetSize(uint32_t *width, uint32_t *height);

/**
 * Draws one UTF-8 line of game text mapped from reference coordinates into the open HUD panel with independent X and Y
 * glyph scales. Both scales follow the vertical viewport scale so 4:3 glyph proportions stay authentic on widescreen.
 * In a panel of a split screen the line shrinks and moves so that it and its drop shadow stay inside the panel.
 * @param utf8 Null-terminated UTF-8 string.
 * @param x Left origin in full-screen reference coordinates.
 * @param y Top origin in reference coordinates.
 * @param scaleX Horizontal glyph scale in reference units.
 * @param scaleY Vertical glyph scale in reference units.
 * @param shadow Target pixels the drop shadow of the line falls down and right.
 * @param isShadow True to draw the shadow pass, that far from the line.
 * @param rgba Text color and alpha bytes.
 * @return MOTECH_OK or a negative MoTechStatus error code.
 */
int Hud_TextXY(const char *utf8, float x, float y, float scaleX, float scaleY, float shadow, bool isShadow,
               const uint8_t rgba[4]);

/**
 * Scales everything drawn in the open view about its middle, until Hud_PanelEnd or the next call.
 * @param scale Above 0 and at most 1, anything else is fatal.
 * @return The scale before.
 */
float Hud_ContentScaleSet(float scale);

/**
 * Returns the ratio of vertical to horizontal HUD viewport scale (1.0 on 4:3, 0.75 on 16:9). Multiplying a reference
 * text width by this factor converts it to the reference X span occupied by unstretched HUD text.
 * @return Positive scale ratio.
 */
float Hud_TextAspectScale(void);

/**
 * Returns the width of the open pass: the whole reference viewport, or the panel of one player of a split screen.
 * @return Width in reference pixels.
 */
float Hud_PanelWidth(void);

/**
 * Enters a HUD element placed from an edge of the open view. On a view taller than its art the row edge decides whether
 * the art drawn until Hud_AnchorEnd stands on the first rows of the view, about its middle or on its last rows. An
 * element cannot nest and ends inside its pass.
 * @param column HUD_ANCHOR_LEFT, HUD_ANCHOR_RIGHT or HUD_ANCHOR_CENTRE.
 * @param row HUD_ANCHOR_TOP, HUD_ANCHOR_BOTTOM or HUD_ANCHOR_CENTRE.
 */
void Hud_AnchorBegin(int column, int row);

/**
 * Leaves the anchored element. Art then stands about the middle of the view again.
 */
void Hud_AnchorEnd(void);

/**
 * Gives the reference row that puts art on the row of the open view a 3D point projects to. The world fills every row of
 * the view and the art only the rows of Hud_FitUnit, so a marker over the world takes its row through here.
 * @param y Row of the point, with the reference rows spread over the whole view.
 * @return The row to draw at, y itself on a view no taller than its art.
 */
float Hud_SceneRow(float y);

/**
 * Clears the depth buffer inside the open view.
 */
void Hud_DepthClear(void);

/**
 * Fills one rectangle of the open view with a flat color. The reference rows spread over every row of the view, as the
 * 3D passes do, so a divider, a letterbox band or a wash meets the picture at its edges. An empty rectangle or a clear
 * alpha draws nothing.
 * @param x0 Left edge.
 * @param y0 Top edge.
 * @param x1 Right edge.
 * @param y1 Bottom edge.
 * @param r Red.
 * @param g Green.
 * @param b Blue.
 * @param a Alpha.
 */
void Hud_Fill(float x0, float y0, float x1, float y1, uint8_t r, uint8_t g, uint8_t b, uint8_t a);

/**
 * Fills one rectangle that belongs to HUD art, such as the bar of a gauge, in the rows of the art around it. An empty
 * rectangle or a clear alpha draws nothing.
 * @param x0 Left edge.
 * @param y0 Top edge.
 * @param x1 Right edge.
 * @param y1 Bottom edge.
 * @param r Red.
 * @param g Green.
 * @param b Blue.
 * @param a Alpha.
 */
void Hud_ArtFill(float x0, float y0, float x1, float y1, uint8_t r, uint8_t g, uint8_t b, uint8_t a);

/**
 * Fills one rectangle with a color on each corner, blended linearly between them.
 * @param x0 Left edge.
 * @param y0 Top edge.
 * @param x1 Right edge.
 * @param y1 Bottom edge.
 * @param rgba Corner colors: top left, top right, bottom right, bottom left.
 */
void Hud_Gradient(float x0, float y0, float x1, float y1, const uint8_t rgba[4][4]);

/**
 * Decodes one 16 bit image tile with a 4 bit opacity plane, or a 4 bit intensity tile when the plane is NULL, into a
 * picture of four bytes a texel.
 * @param rgba Receives the tile, its first texel at this address.
 * @param stride Texels in a row of the picture, at least the tile width.
 * @param pixels Tile texels in cartridge byte order.
 * @param opacity Four bit opacity plane, two texels a byte, or NULL for an intensity tile.
 * @param width Width of the tile in texels.
 * @param height Height of the tile in texels.
 */
void Hud_TileDecode(uint8_t *rgba, size_t stride, const uint8_t *pixels, const uint8_t *opacity, int width,
                    int height);

/**
 * Draws one 16 bit image tile with a 4 bit opacity plane, or a 4 bit intensity tile when the plane is NULL. The width w
 * is a reference width and is drawn as given: a caller that wants square pixels on a wide target multiplies the
 * authored width by Hud_TextAspectScale before it calls, and advances its next tile by the same width.
 * @param pixels Tile texels in cartridge byte order.
 * @param opacity Four bit opacity plane, two texels a byte, or NULL for an intensity tile.
 * @param width Width of the tile in texels.
 * @param height Height of the tile in texels.
 * @param x Left edge of the drawn tile.
 * @param y Top edge of the drawn tile.
 * @param w Drawn width.
 * @param h Drawn height.
 * @param rgba Tint, red in the top byte and alpha in the low byte.
 */
void Hud_Tile(const uint8_t *pixels, const uint8_t *opacity, int width, int height, float x, float y, float w, float h,
              uint32_t rgba);

/**
 * Registers decoded texels before the HUD draws them, as Hud_Tile and Hud_Image do on a draw. A refusal is fatal.
 * @param rgba Width by height texels of four bytes.
 * @param width Width in texels.
 * @param height Height in texels.
 * @return The registered texture.
 */
uint32_t Hud_PictureRegister(const uint8_t *rgba, int width, int height);

/**
 * Draws a registered picture of an animation into a rectangle of the open view, on its way through the play.
 * @param texture The picture the animation stands on, of Hud_PictureRegister.
 * @param play The play, its images textures of Hud_PictureRegister.
 * @param x0 Left edge.
 * @param y0 Top edge.
 * @param x1 Right edge.
 * @param y1 Bottom edge.
 * @param tint Tint, red in the top byte and alpha in the low byte.
 */
void Hud_PicturePlay(uint32_t texture, const struct R_ImagePlay *play, float x0, float y0, float x1, float y1, uint32_t tint);

/**
 * Registers a coverage tile of a screen flash corner, as Hud_FlashTile does on a draw. A refusal is fatal.
 * @param coverage Four bit coverage, two texels a byte.
 * @param width Width of the tile in texels.
 * @param height Height of the tile in texels.
 */
void Hud_FlashRegister(const uint8_t *coverage, int width, int height);

/**
 * Draws a coverage tile of a screen flash corner, cropped to the corner's panel.
 * @param coverage Four bit coverage, two texels a byte.
 * @param width Width of the tile in texels.
 * @param height Height of the tile in texels.
 * @param x Left edge of the tile before the crop.
 * @param y Top edge of the tile before the crop.
 * @param sx Horizontal scale of a texel.
 * @param sy Vertical scale of a texel.
 * @param left Left edge of the panel.
 * @param top Top edge of the panel.
 * @param right Right edge of the panel.
 * @param bottom Bottom edge of the panel.
 * @param tint Tint, red in the top byte and alpha in the low byte.
 */
void Hud_FlashTile(const uint8_t *coverage, int width, int height, float x, float y, float sx, float sy, float left,
                   float top, float right, float bottom, uint32_t tint);

/**
 * Draws a decoded menu image into a rectangle of the open view, as a whole picture (R_HudPicture).
 * @param rgba Width by height texels of four bytes.
 * @param width Width of the image in texels.
 * @param height Height of the image in texels.
 * @param x0 Left edge.
 * @param y0 Top edge.
 * @param x1 Right edge.
 * @param y1 Bottom edge.
 * @param u0 Left texture coordinate.
 * @param v0 Top texture coordinate.
 * @param u1 Right texture coordinate.
 * @param v1 Bottom texture coordinate.
 * @param tint Tint, red in the top byte and alpha in the low byte.
 */
void Hud_Image(const uint8_t *rgba, int width, int height, float x0, float y0, float x1, float y1, float u0, float v0,
               float u1, float v1, uint32_t tint);

/**
 * Decodes a cartridge menu image (4 bit or 8 bit palette, or 16 bit color) to four bytes a texel. A layout it cannot read is fatal.
 * @param pixels Texels in cartridge order, each row rounded up to 8 bytes.
 * @param palette 5551 palette for the palette types, else NULL.
 * @param pixelType 4, 8 or 16 as Frontend_GetImagePixelType numbers them.
 * @param width Width in texels.
 * @param height Height in texels.
 * @param stride Texels in a stored row.
 * @param keepAlpha True to read the alpha bit of each color.
 * @param swizzled True when the odd rows hold their words swapped.
 * @return Newly allocated width by height texels, released with free.
 */
uint8_t *Hud_ImageDecode(const uint8_t *pixels, const uint8_t *palette, int pixelType, int width, int height,
                         int stride, bool keepAlpha, bool swizzled);

#ifdef __cplusplus
}
#endif

#endif
