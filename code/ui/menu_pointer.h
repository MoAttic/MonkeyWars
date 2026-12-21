/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef MENU_POINTER_H
#define MENU_POINTER_H

#ifdef __cplusplus
extern "C" {
#endif

enum PointerAction {
    POINTER_HOVER,
    N64C_POINTER_CONFIRM,
    POINTER_BACK,
    N64C_POINTER_WHEEL_UP,
    POINTER_WHEEL_DOWN,
    N64C_POINTER_STEP_LEFT,
    POINTER_STEP_RIGHT,
    N64C_POINTER_STEP_UP,
    POINTER_STEP_DOWN,
    /* A held left button on a menu slider: PRESS where it went down, DRAG at every move until RELEASE. They carry the
     * pointer's own position, so a drag follows the cursor even when it leaves the bar. */
    N64C_POINTER_PRESS,
    POINTER_DRAG,
    N64C_POINTER_RELEASE,
};

typedef struct {
    float x, y;
    enum PointerAction action;
} MenuPointer;

typedef struct { float x, y, width, height; } MenuRect;
enum PointerPage { POINTER_GAME, N64C_POINTER_OPTIONS, POINTER_PAGES };

/* What the rectangle of a page is the picture of. The renderer knows which raster it presented. A pause tab presents a
 * frontend raster, and the pause picture then stays where the live pause frame was drawn. */
enum PointerRaster { RASTER_PICTURE, N64C_RASTER_FRONTEND };

/* The renderer supplies drawable pixels. The input adapter supplies logical window coordinates. */
void menu_pointer_view(enum PointerPage page, MenuRect rect, int width, int height,
                            enum PointerRaster raster);
/* The page's rectangle as fractions of the window from its top left corner, all zero when the renderer set none. */
MenuRect menu_pointer_rect(enum PointerPage page);
/* The zoom the renderer drew the game page's menu section with (1: none). The next game page view is the rectangle the
 * game's own coordinates cover, so the zoomed picture of a widget maps back to where the game placed it. */
void menu_pointer_zoom(float zoom);
/* A rectangle grown about its centre by zoom. */
MenuRect menu_pointer_zoomed(MenuRect rect, float zoom);
/* Horizontal extension (surface pixels past each side of the 284x222 frame) when the presented surface is a widened
 * Controller Pak page, or 0 otherwise. */
void menu_pointer_pak_extend(float extend);
float menu_pointer_pak_extend_get(void);
/* Current drawable's widescreen Controller Pak extension (updated whenever the drawable or widescreen setting changes,
 * so the first frame of a Controller Pak open slide knows the wide pillar extent without a one-frame present lag). */
void menu_wide_pak_extend(float extend);
float menu_wide_pak_extend_get(void);
/* The window, in pixels, that the Controller Pak page (a nine rect page) is drawn over, or false when the page on screen
 * is not one. On such a page the pointer view is the whole window, so a pointer maps to its window fraction and a widget's
 * bounds are placed by menu_layout_pak_place before the pointer is tested against them. */
int menu_pak_window_get(float *width, float *height);
/* A rect in the page's reference space (ref_w by ref_h) placed in window pixels by the nine rect page's map, the map the
 * draws take (menu_layout.h). Returns 0 when nothing of the rect is left or the window has no area. */
int menu_layout_pak_place(float window_w, float window_h, float ref_w, float ref_h, float rect[4]);
MenuPointer menu_pointer_map(enum PointerPage page, MenuPointer pointer, int width, int height);
int menu_pointer_inside(MenuPointer pointer);
/* Cursor state machine. The cursor starts hidden. Motion shows it and arms clicks, and pad, dpad, hat or stick input
 * hides it until the next motion. */
void menu_pointer_motion(void);
void menu_pointer_pad_input(void);
/* Pad axis motion. It hides the cursor only on a real push past the threshold, never on rest, drift or jitter. The state
 * of one axis of one pad belongs to the pad (zero when it connects); returns 1 on a push. */
typedef struct { unsigned char settled, high; } AxisPush;
int menu_pointer_pad_axis(AxisPush *axis, int value, int threshold);
int menu_pointer_cursor_visible(void);
int menu_pointer_armed(void);
/* A mapped pointer (menu fractions) acts only while armed, and a click, wheel or step only inside the menu's bounds. */
int menu_pointer_accepts(MenuPointer pointer);
/* The guest reports its rendered target and blocks input while it is closing. */
void menu_pointer_target(int screen, const void *root, int blocked);
/* A gesture keeps its starting epoch through release. */
unsigned menu_pointer_epoch(void);
int menu_pointer_submit(MenuPointer pointer, unsigned epoch);
int menu_pointer_take(MenuPointer *pointer);
void menu_pointer_cancel_hover(void);
void menu_pointer_clear(void);
void menu_pointer_options(MenuPointer pointer);
int menu_pointer_delta(enum PointerAction action);

/* Screen manager controller navigation IDs. */
enum MwuiMenuEvent {
    MENU_CONFIRM = 1, MENU_BACK = 2,
    MENU_UP = 5, MENU_DOWN, N64C_MENU_LEFT, MENU_RIGHT
};
typedef void (*PointerFocus)(int row);
typedef void (*PointerRoute)(void *target, int event, int pressed);
enum PointerAxis { POINTER_LIST, N64C_POINTER_HORIZONTAL, POINTER_VERTICAL };
/* Both rectangles are in draw coordinates. The clip never changes the position within the widget. */
int menu_pointer_hit(float x, float y, MenuRect widget, MenuRect clip, float *across);
enum PointerAction menu_pointer_value_click(float across);
/* The level 0..max a pointer at x puts a slider at, for a track starting at track_x and track_w wide (any one unit).
 * The outermost unit at each end, and everything past it, is that end: 0 on the left and max on the right. A track
 * of two units or less, or a max below 1, gives 0. */
int menu_pointer_slide_level(float x, float track_x, float track_w, int max);
/* The game says whether the pointer rests on a slider row. A press that finds it so is a slider's, sent as PRESS, DRAG
 * and RELEASE in place of the click. Any other press stays the one CONFIRM at its release. */
void menu_pointer_slider_hover(int on);
int menu_pointer_slider_hovered(void);
int menu_pointer_direction(enum PointerAction action, enum PointerAxis axis);
void menu_pointer_dispatch(enum PointerAction action, int hit, int focused, enum PointerAxis axis,
                                PointerFocus focus, PointerRoute route, void *target);

#ifdef __cplusplus
}
#endif
#endif
