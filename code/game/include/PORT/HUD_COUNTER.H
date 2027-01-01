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

/** Columns of the grid the cartridge lays the match counters out on. */
#define HUD_COUNTER_GRID_W 480.0f
/** A right counter that starts past this column of the grid stands in from the right edge of the screen. */
#define HUD_SCORE_INSET_COLUMN 200.0f
/** How far in it stands, in grid units. A split view does not scale it. */
#define HUD_SCORE_INSET 12.0f
/** Reference pixels between the kill counter and the end of the kill names. */
#define HUD_KILL_NAME_GAP 12.0f
/** Reference pixels a full screen line of centred text keeps clear. */
#define HUD_LINE_MARGIN 44.0f

/** A counter beside the right edge, or the match clock, in reference pixels. */
typedef struct HudScorePlace {
    float x, y;
    float scale;  /* the scale its art is drawn at */
    float across; /* reference columns one grid unit covers, for the offsets between its parts */
} HudScorePlace;

/** A sprite in reference pixels: its top left corner and the scale it is drawn at. */
typedef struct HudSpritePlace {
    float x, y;
    float scaleX, scaleY;
} HudSpritePlace;

/**
 * Places a counter beside the right edge of a view: the kills, the Frag Tag time and the captured flags.
 * @param view The view.
 * @param moverX Position of the counter from the right edge in grid units, below zero inside the view.
 * @param moverY Position of the counter from the top edge in grid units.
 * @return The counter in reference pixels.
 */
static inline HudScorePlace Hud_ScorePlace(const HudCounterView *view, float moverX, float moverY) {
    const float scale = Hud_CounterScale(view);
    const float right = view->left + view->width;
    const float column = right * HUD_COUNTER_GRID_W / view->referenceWidth + moverX * Hud_CounterShare(view);
    const float inset = column > HUD_SCORE_INSET_COLUMN ? HUD_SCORE_INSET * view->referenceHeight / HUD_COUNTER_GRID_H : 0.0f;
    const HudScorePlace place = {right + (moverX * scale - inset) * view->square, view->top + moverY * scale, scale,
                                 scale * view->square};
    return place;
}

/** Row of the grid the match clock starts on when one view fills the screen. */
#define HUD_CLOCK_ROW 20.0f
/** Row of the grid it starts on in a split screen, across the middle where the views meet. */
#define HUD_CLOCK_SPLIT_ROW 175.0f

/**
 * Places the match clock across the middle of the screen, in the scale of one view.
 * @param view The first view.
 * @param views How many views the screen holds.
 * @return The centre column and the top row of the clock in reference pixels, and its scale.
 */
static inline HudScorePlace Hud_ClockPlace(const HudCounterView *view, int views) {
    const float scale = Hud_CounterScale(view);
    const float row = views == 1 ? HUD_CLOCK_ROW : HUD_CLOCK_SPLIT_ROW;
    const HudScorePlace place = {view->referenceWidth * 0.5f, row * view->referenceHeight / HUD_COUNTER_GRID_H, scale,
                                 scale * view->square};
    return place;
}

/**
 * Gives the left edge of a kill name, which ends beside the kill counter.
 * @param counterX Left edge of the kill counter.
 * @param width Width of the name and of the newer names on its right, measured before the square factor.
 * @param indent Reference pixels the names move toward the counter.
 * @param square Hud_TextAspectScale of the target.
 * @return The left edge in reference pixels.
 */
static inline float Hud_KillNameLeft(float counterX, float width, float indent, float square) {
    return counterX + (indent - HUD_KILL_NAME_GAP - width) * square;
}

/**
 * Tells whether a kill name is drawn. The newest name always is, and an older one only while it starts inside the view.
 * @param left Left edge of the name in reference pixels.
 * @param viewLeft Left edge of the view.
 * @param newerWidth Width of the newer names on its right.
 * @return True to draw it.
 */
static inline int Hud_KillNameShown(float left, float viewLeft, float newerWidth) {
    return !(newerWidth > 0.0f) || left >= viewLeft;
}

/**
 * Places a sprite about the centre of a view. The sprite and its distance from the centre take one scale for both axes, so
 * a ring of sprites keeps its full screen shape in every split view.
 * @param view The view.
 * @param gridWidth Columns of the grid the sprite is authored on.
 * @param gridHeight Rows of that grid.
 * @param atX Centre of the sprite across, -1 at the left edge of a 4:3 view and 1 at its right edge.
 * @param atY Centre of the sprite down, -1 at the top edge and 1 at the bottom edge.
 * @param width Width of the sprite in texels.
 * @param height Height of the sprite in texels.
 * @param size Size of the sprite, 1 for its authored size.
 * @return The sprite in reference pixels.
 */
static inline HudSpritePlace Hud_CentredSprite(const HudCounterView *view, float gridWidth, float gridHeight, float atX,
                                               float atY, float width, float height, float size) {
    const float spanX = Hud_CounterShare(view) * view->referenceWidth;
    const float spanY = Hud_CounterShare(view) * view->referenceHeight;
    const float scaleX = spanX / gridWidth * size;
    const float scaleY = spanY / gridHeight * size;
    const HudSpritePlace place = {
        view->left + view->width * 0.5f + (atX * spanX - width * scaleX) * 0.5f * view->square,
        view->top + view->height * 0.5f + (atY * spanY - height * scaleY) * 0.5f, scaleX, scaleY};
    return place;
}

/**
 * Places a sprite from the bottom right corner of a view.
 * @param view The view.
 * @param offset Distance of its top left corner from the corner of the view on both axes, below zero inside the view.
 * @return The sprite in reference pixels.
 */
static inline HudSpritePlace Hud_CornerSprite(const HudCounterView *view, float offset) {
    const float share = Hud_CounterShare(view);
    const HudSpritePlace place = {view->left + view->width + offset * share * view->square,
                                  view->top + view->height + offset * share, share, share};
    return place;
}

/**
 * Gives the longest centred line a pass holds. A longer line shrinks to it. The full screen keeps the limit of the
 * cartridge, and the panel of a split screen keeps its share of it in its own pixels, so no line leaves its panel.
 * @param referenceWidth Width of the reference viewport.
 * @param panelWidth Width of the open pass in reference pixels.
 * @param square Hud_TextAspectScale of the target.
 * @return The limit, measured before the square factor.
 */
static inline float Hud_LineLimit(float referenceWidth, float panelWidth, float square) {
    const float full = referenceWidth - HUD_LINE_MARGIN;
    return panelWidth < referenceWidth ? full * panelWidth / referenceWidth / square : full;
}

#endif
