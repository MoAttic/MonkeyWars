#ifndef PORT_HUD_COUNTER_H
#define PORT_HUD_COUNTER_H
/**
 * @module Where the health and ammo counters sit in a view. The cartridge lays a match out on a 480 by 360 grid. The
 * reference viewport may hold another grid, 284 by 222 in the small video mode, so every size and offset is taken on the
 * 480 by 360 grid and converted. A width is multiplied by the square factor of the target, so a counter keeps its shape and
 * the row of counters stays beside the left edge on a wide target. Header only so the layout is tested apart from the game.
 */
#include "PORT/SPLIT_TEXT_SCALE.H"

/** Rows of the grid the cartridge lays the match counters out on. */
#define HUD_COUNTER_GRID_H 360.0f

/** The view a counter is drawn in, in reference pixels. */
typedef struct HudCounterView {
    float left, top, width, height;
    float referenceWidth, referenceHeight; /* the reference viewport */
    float square;                          /* Hud_TextAspectScale of the target */
} HudCounterView;

/** The parts of an ammo counter around its slot, in grid units. offsetX is not scaled down in a split view. */
typedef struct HudAmmoMetrics {
    float offsetX;
    float iconHalfWidth, iconRise;
    float numberInset, numberRise;
} HudAmmoMetrics;

/** An ammo counter in reference pixels: the corners of its icon and its number, and the scale both are drawn at. */
typedef struct HudAmmoPlace {
    float iconX, iconY;
    float numberX, numberY;
    float scale;
} HudAmmoPlace;

/**
 * Gives the share of the full screen a view has, one scale for both axes.
 * @param view The view.
 * @return 1 for a full view, 0.5 for a quarter.
 */
static inline float Hud_CounterShare(const HudCounterView *view) {
    return SplitText_Uniform(view->width / view->referenceWidth, view->height / view->referenceHeight);
}

/**
 * Gives the reference pixels one grid unit covers in a view, which is the scale of a counter's art.
 * @param view The view.
 * @return The scale.
 */
static inline float Hud_CounterScale(const HudCounterView *view) {
    return Hud_CounterShare(view) * view->referenceHeight / HUD_COUNTER_GRID_H;
}

/**
 * Places the ammo counter of one slot.
 * @param view The view.
 * @param metrics The parts of the counter.
 * @param slotX Position of the slot from the left edge of the view, in grid units.
 * @param slotY Position of the slot from the bottom edge of the view, in grid units, below zero inside the view.
 * @return The counter in reference pixels.
 */
static inline HudAmmoPlace Hud_AmmoPlace(const HudCounterView *view, const HudAmmoMetrics *metrics, float slotX,
                                         float slotY) {
    const float scale = Hud_CounterScale(view);
    const float across = scale * view->square;
    const float x = view->left + slotX * across +
                    metrics->offsetX * view->referenceHeight / HUD_COUNTER_GRID_H * view->square;
    const float y = view->top + view->height + slotY * scale;
    const HudAmmoPlace place = {x - metrics->iconHalfWidth * across, y - metrics->iconRise * scale,
                                x - metrics->numberInset * across, y - metrics->numberRise * scale, scale};
    return place;
}

/**
 * Places a counter that starts at an offset from the left edge of a view.
 * @param left Left edge of the view.
 * @param offset The offset in units of the counter's scale.
 * @param scale The scale the counter is drawn at.
 * @param square Hud_TextAspectScale of the target.
 * @return The left edge of the counter in reference pixels.
 */
static inline float Hud_CounterLeft(float left, float offset, float scale, float square) {
    return left + offset * scale * square;
}

#endif
