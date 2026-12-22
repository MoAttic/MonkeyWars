#ifndef COMMON_HUD_FIT_H
#define COMMON_HUD_FIT_H
/**
 * @module The centred 4:3 frame of the cartridge's picture inside a target of any shape. A screen laid out for the
 * cartridge (the boot screens) draws inside this frame so its art keeps the authentic aspect on a wide target and the
 * rest of the target stays as pillar or letter bars. Header only so the solve is tested apart from the renderer.
 */
#include <stdbool.h>
#include <stdint.h>

/** The cartridge's picture aspect as a width over a height. */
#define HUD_FIT_ASPECT_W 4.0
#define HUD_FIT_ASPECT_H 3.0

/** A rectangle of target pixels. */
typedef struct HudFitFrame {
    float x;
    float y;
    float width;
    float height;
} HudFitFrame;

/**
 * Solves the largest centred 4:3 rectangle that fits a target.
 * @param targetWidth Width of the target in pixels.
 * @param targetHeight Height of the target in pixels.
 * @param out Receives the frame.
 * @return True when solved, false for an empty target or a missing out.
 */
static inline bool Hud_FitSolve(uint32_t targetWidth, uint32_t targetHeight, HudFitFrame *out) {
    double width = (double)targetWidth;
    double height = (double)targetHeight;
    if (out == 0 || targetWidth == 0 || targetHeight == 0) {
        return false;
    }
    if (width * HUD_FIT_ASPECT_H > height * HUD_FIT_ASPECT_W) {
        width = height * HUD_FIT_ASPECT_W / HUD_FIT_ASPECT_H;
    } else {
        height = width * HUD_FIT_ASPECT_H / HUD_FIT_ASPECT_W;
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
 * is the vertical over the horizontal target scale: 1.0 on 4:3 and in the 4:3 frame, 0.75 on 16:9, 0.5625 on 21:9.
 * @param scaleX Target pixels per reference column, above zero.
 * @param scaleY Target pixels per reference row.
 * @return The factor, or 1.0 when scaleX is not above zero.
 */
static inline float Hud_FitSquareWidth(float scaleX, float scaleY) {
    return scaleX > 0.0f ? scaleY / scaleX : 1.0f;
}

#endif
