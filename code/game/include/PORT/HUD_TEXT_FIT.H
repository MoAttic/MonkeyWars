#ifndef PORT_HUD_TEXT_FIT_H
#define PORT_HUD_TEXT_FIT_H
/**
 * @module The fit of a line of HUD text into one view of a split screen. A line wider or taller than its view shrinks on
 * both axes, and a line that would cross an edge moves inside it. Header only so the solve is tested apart from the game.
 */

/** The share of the screen a view has across and down below which its menus shrink: a quarter shows a menu whole. */
#define HUD_MENU_AUTHORED_SHARE 0.5f

/** Where a line stands in its view and how far it shrinks, 0 for a view with no room for it. */
typedef struct HudTextFit {
    float x, y;
    float shrink;
} HudTextFit;

static inline float hud_held(float value, float high) {
    return value < 0.0f ? 0.0f : value > high ? high : value;
}

/**
 * Fits a line into a view. All values are target pixels, measured from the top left corner of the view.
 * @param viewWidth Width of the view.
 * @param viewHeight Height of the view.
 * @param x Left edge the caller asks for.
 * @param y Top edge the caller asks for.
 * @param width Width of the line.
 * @param height Height of the line.
 * @param room Pixels kept free right of and below the line, where its drop shadow falls.
 * @return The place and the factor of both glyph scales.
 */
static inline HudTextFit Hud_FitLineIn(float viewWidth, float viewHeight, float x, float y, float width, float height,
                                       float room) {
    const float across = viewWidth - room, down = viewHeight - room;
    HudTextFit fit = {0.0f, 0.0f, 0.0f};
    if (!(across > 0.0f) || !(down > 0.0f)) {
        return fit;
    }
    fit.shrink = width > across ? across / width : 1.0f;
    if (height * fit.shrink > down) {
        fit.shrink = down / height;
    }
    fit.x = hud_held(x, across - width * fit.shrink);
    fit.y = hud_held(y, down - height * fit.shrink);
    return fit;
}

/**
 * Gives the scale of the menus of one view. A menu is authored for a view of a quarter of the screen or more, so a smaller
 * view shows it shrunk by the share it lacks, on both axes.
 * @param viewWidth Width of the view in reference pixels.
 * @param viewHeight Height of the view in reference pixels.
 * @param referenceWidth Width of the reference viewport.
 * @param referenceHeight Height of the reference viewport.
 * @return The scale, above 0 and at most 1.
 */
static inline float Hud_MenuScale(float viewWidth, float viewHeight, float referenceWidth, float referenceHeight) {
    const float across = viewWidth / referenceWidth, down = viewHeight / referenceHeight;
    const float scale = (across < down ? across : down) / HUD_MENU_AUTHORED_SHARE;
    return scale < 1.0f ? scale : 1.0f;
}

#endif
