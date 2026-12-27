#ifndef COMMON_HUD_FIT_H
#define COMMON_HUD_FIT_H
/**
 * @module The contain fit of a picture inside a target of any shape. A boot screen draws inside the largest centred
 * rectangle of its own intrinsic aspect that fits the target, so its art is never stretched and the rest of the target
 * stays as pillar or letter bars. Header only so the solve is tested apart from the renderer.
 */
#include <stdbool.h>
#include <stdint.h>

/** A rectangle of target pixels. */
typedef struct HudFitFrame {
    float x;
    float y;
    float width;
    float height;
} HudFitFrame;

/**
 * Solves the largest centred rectangle of the aspect of a picture that fits a target.
 * @param targetWidth Width of the target in pixels.
 * @param targetHeight Height of the target in pixels.
 * @param contentWidth Intrinsic width of the picture, above zero.
 * @param contentHeight Intrinsic height of the picture, above zero.
 * @param out Receives the frame.
 * @return True when solved, false for an empty target, an empty picture or a missing out.
 */
static inline bool Hud_FitContain(uint32_t targetWidth, uint32_t targetHeight, uint32_t contentWidth,
                                  uint32_t contentHeight, HudFitFrame *out) {
    double width = (double)targetWidth;
    double height = (double)targetHeight;
    if (out == 0 || targetWidth == 0 || targetHeight == 0 || contentWidth == 0 || contentHeight == 0) {
        return false;
    }
    if (width * (double)contentHeight > height * (double)contentWidth) {
        width = height * (double)contentWidth / (double)contentHeight;
    } else {
        height = width * (double)contentHeight / (double)contentWidth;
    }
    out->x = (float)(((double)targetWidth - width) * 0.5);
    out->y = (float)(((double)targetHeight - height) * 0.5);
    out->width = (float)width;
    out->height = (float)height;
    return true;
}

/**
 * Gives the target pixels one reference pixel covers when the reference viewport fills a frame.
 * @param frame The frame the reference viewport maps over.
 * @param referenceWidth Reference viewport width, above zero.
 * @param referenceHeight Reference viewport height, above zero.
 * @param scaleX Receives target pixels per reference column.
 * @param scaleY Receives target pixels per reference row.
 */
static inline void Hud_FitScale(const HudFitFrame *frame, int referenceWidth, int referenceHeight, float *scaleX,
                                float *scaleY) {
    *scaleX = frame->width / (float)referenceWidth;
    *scaleY = frame->height / (float)referenceHeight;
}

/**
 * Gives the factor that turns a reference width into the reference width of the same art drawn with square pixels. It
 * is the vertical over the horizontal target scale: 1.0 on 4:3 and inside a contain frame of the reference aspect,
 * 0.75 on 16:9, 0.5625 on 21:9.
 * @param scaleX Target pixels per reference column, above zero.
 * @param scaleY Target pixels per reference row.
 * @return The factor, or 1.0 when scaleX is not above zero.
 */
static inline float Hud_FitSquareWidth(float scaleX, float scaleY) {
    return scaleX > 0.0f ? scaleY / scaleX : 1.0f;
}

/**
 * Gives the target pixels one reference row of HUD art covers. The art is drawn for a 4:3 picture: a target at least
 * that wide sizes it by the rows, a narrower one by the width of a 4:3 picture as wide as the target, so the art keeps
 * square pixels and stays inside the sides.
 * @param scaleX Target pixels per reference column.
 * @param scaleY Target pixels per reference row.
 * @param referenceWidth Reference viewport width, above zero.
 * @param referenceHeight Reference viewport height, above zero.
 * @return The pixels per row of art, never more than scaleY.
 */
static inline float Hud_FitUnit(float scaleX, float scaleY, int referenceWidth, int referenceHeight) {
    const float across = scaleX * (3.0f * (float)referenceWidth) / (4.0f * (float)referenceHeight);
    return scaleY > across ? across : scaleY;
}

/** Where HUD art stands in the rows its panel has to spare. */
typedef enum HudFitRow { HUD_FIT_ROW_TOP, HUD_FIT_ROW_CENTRE, HUD_FIT_ROW_BOTTOM } HudFitRow;

/**
 * Gives the target rows above the art of a panel. Art measured from the top edge starts on the first row the panel
 * covers, art measured from the bottom edge ends on its last one and every other art is centred.
 * @param panelHeight Height of the panel in reference rows.
 * @param scaleY Target pixels per reference row.
 * @param unit Target pixels per row of art, from Hud_FitUnit.
 * @param row The edge the art is measured from.
 * @return The rows, 0 on a target no taller than the reference.
 */
static inline float Hud_FitPad(float panelHeight, float scaleY, float unit, HudFitRow row) {
    const float spare = panelHeight * (scaleY - unit);
    return row == HUD_FIT_ROW_TOP ? 0.0f : row == HUD_FIT_ROW_BOTTOM ? spare : spare * 0.5f;
}

#endif
