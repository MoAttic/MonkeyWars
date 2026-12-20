/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef N64C_MENU_POINTER_H
#define N64C_MENU_POINTER_H

#ifdef __cplusplus
extern "C" {
#endif

enum N64cPointerAction {
    N64C_POINTER_HOVER,
    N64C_POINTER_CONFIRM,
    N64C_POINTER_BACK,
    N64C_POINTER_WHEEL_UP,
    N64C_POINTER_WHEEL_DOWN,
    N64C_POINTER_STEP_LEFT,
    N64C_POINTER_STEP_RIGHT,
    N64C_POINTER_STEP_UP,
    N64C_POINTER_STEP_DOWN,
    /* A held left button on a menu slider: PRESS where it went down, DRAG at every move until RELEASE. They carry the
     * pointer's own position, so a drag follows the cursor even when it leaves the bar. */
    N64C_POINTER_PRESS,
    N64C_POINTER_DRAG,
    N64C_POINTER_RELEASE,
};

typedef struct {
    float x, y;
    enum N64cPointerAction action;
} N64cMenuPointer;

typedef struct { float x, y, width, height; } N64cMenuRect;
enum N64cPointerPage { N64C_POINTER_GAME, N64C_POINTER_OPTIONS, N64C_POINTER_PAGES };

/* What the rectangle of a page is the picture of. The renderer knows which raster it presented. A pause tab presents a
 * frontend raster, and the pause picture then stays where the live pause frame was drawn. */
enum N64cPointerRaster { N64C_RASTER_PICTURE, N64C_RASTER_FRONTEND };

/* The renderer supplies drawable pixels. The input adapter supplies logical window coordinates. */
void n64c_menu_pointer_view(enum N64cPointerPage page, N64cMenuRect rect, int width, int height,
                            enum N64cPointerRaster raster);
/* The page's rectangle as fractions of the window from its top left corner, all zero when the renderer set none. */
N64cMenuRect n64c_menu_pointer_rect(enum N64cPointerPage page);
/* The zoom the renderer drew the game page's menu section with (1: none). The next game page view is the rectangle the
 * game's own coordinates cover, so the zoomed picture of a widget maps back to where the game placed it. */
void n64c_menu_pointer_zoom(float zoom);
/* A rectangle grown about its centre by zoom. */
N64cMenuRect n64c_menu_pointer_zoomed(N64cMenuRect rect, float zoom);
/* Horizontal extension (surface pixels past each side of the 284x222 frame) when the presented surface is a widened
 * Controller Pak page, or 0 otherwise. */
void n64c_menu_pointer_pak_extend(float extend);
float n64c_menu_pointer_pak_extend_get(void);
/* Current drawable's widescreen Controller Pak extension (updated whenever the drawable or widescreen setting changes,
 * so the first frame of a Controller Pak open slide knows the wide pillar extent without a one-frame present lag). */
void n64c_menu_wide_pak_extend(float extend);
float n64c_menu_wide_pak_extend_get(void);
/* The window, in pixels, that the Controller Pak page (a nine rect page) is drawn over, or false when the page on screen
 * is not one. On such a page the pointer view is the whole window, so a pointer maps to its window fraction and a widget's
 * bounds are placed by n64c_menu_layout_pak_place before the pointer is tested against them. */
int n64c_menu_pak_window_get(float *width, float *height);
/* A rect in the page's reference space (ref_w by ref_h) placed in window pixels by the nine rect page's map, the map the
 * draws take (n64c_menu_layout.h). Returns 0 when nothing of the rect is left or the window has no area. */
int n64c_menu_layout_pak_place(float window_w, float window_h, float ref_w, float ref_h, float rect[4]);
N64cMenuPointer n64c_menu_pointer_map(enum N64cPointerPage page, N64cMenuPointer pointer, int width, int height);
int n64c_menu_pointer_inside(N64cMenuPointer pointer);
/* Cursor state machine. The cursor starts hidden. Motion shows it and arms clicks, and pad, dpad, hat or stick input
 * hides it until the next motion. */
void n64c_menu_pointer_motion(void);
void n64c_menu_pointer_pad_input(void);
/* Pad axis motion. It hides the cursor only on a real push past the threshold, never on rest, drift or jitter. The state
 * of one axis of one pad belongs to the pad (zero when it connects); returns 1 on a push. */
typedef struct { unsigned char settled, high; } N64cAxisPush;
int n64c_menu_pointer_pad_axis(N64cAxisPush *axis, int value, int threshold);
int n64c_menu_pointer_cursor_visible(void);
int n64c_menu_pointer_armed(void);
/* A mapped pointer (menu fractions) acts only while armed, and a click, wheel or step only inside the menu's bounds. */
int n64c_menu_pointer_accepts(N64cMenuPointer pointer);
/* The guest reports its rendered target and blocks input while it is closing. */
void n64c_menu_pointer_target(int screen, const void *root, int blocked);
/* A gesture keeps its starting epoch through release. */
unsigned n64c_menu_pointer_epoch(void);
int n64c_menu_pointer_submit(N64cMenuPointer pointer, unsigned epoch);
int n64c_menu_pointer_take(N64cMenuPointer *pointer);
void n64c_menu_pointer_cancel_hover(void);
void n64c_menu_pointer_clear(void);
void n64c_menu_pointer_options(N64cMenuPointer pointer);
int n64c_menu_pointer_delta(enum N64cPointerAction action);

/* Screen manager controller navigation IDs. */
enum N64cMenuEvent {
    N64C_MENU_CONFIRM = 1, N64C_MENU_BACK = 2,
    N64C_MENU_UP = 5, N64C_MENU_DOWN, N64C_MENU_LEFT, N64C_MENU_RIGHT
};
typedef void (*N64cPointerFocus)(int row);
typedef void (*N64cPointerRoute)(void *target, int event, int pressed);
enum N64cPointerAxis { N64C_POINTER_LIST, N64C_POINTER_HORIZONTAL, N64C_POINTER_VERTICAL };
/* Both rectangles are in draw coordinates. The clip never changes the position within the widget. */
int n64c_menu_pointer_hit(float x, float y, N64cMenuRect widget, N64cMenuRect clip, float *across);
enum N64cPointerAction n64c_menu_pointer_value_click(float across);
/* The level 0..max a pointer at x puts a slider at, for a track starting at track_x and track_w wide (any one unit).
 * The outermost unit at each end, and everything past it, is that end: 0 on the left and max on the right. A track
 * of two units or less, or a max below 1, gives 0. */
int n64c_menu_pointer_slide_level(float x, float track_x, float track_w, int max);
/* The game says whether the pointer rests on a slider row. A press that finds it so is a slider's, sent as PRESS, DRAG
 * and RELEASE in place of the click. Any other press stays the one CONFIRM at its release. */
void n64c_menu_pointer_slider_hover(int on);
int n64c_menu_pointer_slider_hovered(void);
int n64c_menu_pointer_direction(enum N64cPointerAction action, enum N64cPointerAxis axis);
void n64c_menu_pointer_dispatch(enum N64cPointerAction action, int hit, int focused, enum N64cPointerAxis axis,
                                N64cPointerFocus focus, N64cPointerRoute route, void *target);

#ifdef __cplusplus
}
#endif
#endif
