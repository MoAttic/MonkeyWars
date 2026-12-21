/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef MENU_POINTER_H
#define MENU_POINTER_H

#ifdef __cplusplus
extern "C" {
#endif

enum PointerAction {
    POINTER_HOVER,
    POINTER_CONFIRM,
    POINTER_BACK,
    POINTER_WHEEL_UP,
    POINTER_WHEEL_DOWN,
    POINTER_STEP_LEFT,
    POINTER_STEP_RIGHT,
    POINTER_STEP_UP,
    POINTER_STEP_DOWN,
    /* A held left button on a menu slider: PRESS where it went down, DRAG at every move until RELEASE. They carry the
     * pointer's own position, so a drag follows the cursor even when it leaves the bar. */
    POINTER_PRESS,
    POINTER_DRAG,
    POINTER_RELEASE,
};

typedef struct {
    float x, y;
    enum PointerAction action;
} MenuPointer;

typedef struct { float x, y, width, height; } MenuRect;
enum PointerPage { POINTER_GAME, POINTER_OPTIONS, POINTER_PAGES };

/* What the rectangle of a page is the picture of. The renderer knows which raster it presented. A pause tab presents a
 * frontend raster, and the pause picture then stays where the live pause frame was drawn. */
enum PointerRaster { RASTER_PICTURE, N64C_RASTER_FRONTEND };

/* The renderer supplies drawable pixels. The input adapter supplies logical window coordinates. */
void UI_PointerView(enum PointerPage page, MenuRect rect, int width, int height,
                            enum PointerRaster raster);
/* The page's rectangle as fractions of the window from its top left corner, all zero when the renderer set none. */
MenuRect UI_PointerRect(enum PointerPage page);
/* The zoom the renderer drew the game page's menu section with (1: none). The next game page view is the rectangle the
 * game's own coordinates cover, so the zoomed picture of a widget maps back to where the game placed it. */
void UI_PointerZoom(float zoom);
/* A rectangle grown about its centre by zoom. */
MenuRect UI_PointerZoomed(MenuRect rect, float zoom);
/* Horizontal extension (surface pixels past each side of the 284x222 frame) when the presented surface is a widened
 * Controller Pak page, or 0 otherwise. */
void UI_PointerPakExtend(float extend);
float UI_PointerPakExtendGet(void);
/* Current drawable's widescreen Controller Pak extension (updated whenever the drawable or widescreen setting changes,
 * so the first frame of a Controller Pak open slide knows the wide pillar extent without a one-frame present lag). */
void UI_MenuWidePakExtend(float extend);
float UI_MenuWidePakExtendGet(void);
/* The window, in pixels, that the Controller Pak page (a nine rect page) is drawn over, or false when the page on screen
 * is not one. On such a page the pointer view is the whole window, so a pointer maps to its window fraction and a widget's
 * bounds are placed by UI_LayoutPakPlace before the pointer is tested against them. */
int UI_MenuPakWindowGet(float *width, float *height);
/* A rect in the page's reference space (ref_w by ref_h) placed in window pixels by the nine rect page's map, the map the
 * draws take (ui_layout.h). Returns 0 when nothing of the rect is left or the window has no area. */
int UI_LayoutPakPlace(float window_w, float window_h, float ref_w, float ref_h, float rect[4]);
MenuPointer UI_PointerMap(enum PointerPage page, MenuPointer pointer, int width, int height);
int UI_PointerInside(MenuPointer pointer);
/* Cursor state machine. The cursor starts hidden. Motion shows it and arms clicks, and pad, dpad, hat or stick input
 * hides it until the next motion. */
void UI_PointerMotion(void);
void UI_PointerPadInput(void);
/* Pad axis motion. It hides the cursor only on a real push past the threshold, never on rest, drift or jitter. The state
 * of one axis of one pad belongs to the pad (zero when it connects); returns 1 on a push. */
typedef struct { unsigned char settled, high; } AxisPush;
int UI_PointerPadAxis(AxisPush *axis, int value, int threshold);
int UI_PointerCursorVisible(void);
int UI_PointerArmed(void);
/* A mapped pointer (menu fractions) acts only while armed, and a click, wheel or step only inside the menu's bounds. */
int UI_PointerAccepts(MenuPointer pointer);
/* The guest reports its rendered target and blocks input while it is closing. */
void UI_PointerTarget(int screen, const void *root, int blocked);
/* A gesture keeps its starting epoch through release. */
unsigned UI_PointerEpoch(void);
int UI_PointerSubmit(MenuPointer pointer, unsigned epoch);
int UI_PointerTake(MenuPointer *pointer);
void UI_PointerCancelHover(void);
void UI_PointerClear(void);
void UI_PointerOptions(MenuPointer pointer);
int UI_PointerDelta(enum PointerAction action);

/* Screen manager controller navigation IDs. */
enum MwuiMenuEvent {
    MENU_CONFIRM = 1, MENU_BACK = 2,
    MENU_UP = 5, MENU_DOWN, N64C_MENU_LEFT, MENU_RIGHT
};
typedef void (*PointerFocus)(int row);
typedef void (*PointerRoute)(void *target, int event, int pressed);
enum PointerAxis { POINTER_LIST, POINTER_HORIZONTAL, POINTER_VERTICAL };
/* Both rectangles are in draw coordinates. The clip never changes the position within the widget. */
int UI_PointerHit(float x, float y, MenuRect widget, MenuRect clip, float *across);
enum PointerAction UI_PointerValueClick(float across);
/* The level 0..max a pointer at x puts a slider at, for a track starting at track_x and track_w wide (any one unit).
 * The outermost unit at each end, and everything past it, is that end: 0 on the left and max on the right. A track
 * of two units or less, or a max below 1, gives 0. */
int UI_PointerSlideLevel(float x, float track_x, float track_w, int max);
/* The game says whether the pointer rests on a slider row. A press that finds it so is a slider's, sent as PRESS, DRAG
 * and RELEASE in place of the click. Any other press stays the one CONFIRM at its release. */
void UI_PointerSliderHover(int on);
int UI_PointerSliderHovered(void);
int UI_PointerDirection(enum PointerAction action, enum PointerAxis axis);
void UI_PointerDispatch(enum PointerAction action, int hit, int focused, enum PointerAxis axis,
                                PointerFocus focus, PointerRoute route, void *target);

#ifdef __cplusplus
}
#endif
#endif
