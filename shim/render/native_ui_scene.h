/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef NATIVE_UI_SCENE_H
#define NATIVE_UI_SCENE_H

#include "native_ui_text.h"
#include "ui/mwui_input.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The one declarative menu the game mod has up. The mod sets a scene and clears it. Every frame the present asks the engine
 * to emit it: the engine centres the tree in the target at the one scale that fits the design size, solves it, and hands
 * the renderer the skins and then the text. The engine names no screen: the tree, the theme, the skin pixels and the
 * words are the mod's. Any thread may set and clear. */

typedef struct {
    const MwuiNode *root;      /* the tree, in storage that lasts until the scene is cleared */
    const MwuiTheme *theme;
    float design_w, design_h;  /* the surface the theme's numbers are laid for, such as 320 by 240 */
    int language;              /* the font cache language the text is read under */
    int focus_id;              /* the focused button, 0 for none */
    /* An animated scene is drawn at open_x and open_y of its measured size, centred (the mod's lifecycle,
     * mwui_transition.h, steps them with native_ui_scene_set_open). Its words show once it stands at full size. A
     * scene that is not animated is simply there at full size. */
    bool animated;
    float open_x, open_y;
    /* What the scene lays behind its tree, edge to edge of the target and never pillarboxed: nothing, the 4 texel pitch
     * scanlines alone, or the loadout bay (the shared dark steel Bayer backdrop, the scanlines and the inset frame). */
    int backdrop;
    /* Fills rgba with the skin's texels at the theme's size and returns the byte count, 0 for a skin it has none of. */
    size_t (*skin_pixels)(void *user, MwuiSkin skin, uint8_t *rgba, size_t capacity);
    /* The words of a text key, or NULL when there are none. */
    const char *(*text)(void *user, const char *key);
    /* The level of a slider row, 0 to 1, or NULL for a scene with no slider. */
    float (*level)(void *user, int id);
    void *user;
} NativeUiScene;

enum { NATIVE_UI_BACKDROP_NONE = 0, NATIVE_UI_BACKDROP_SCANLINES, NATIVE_UI_BACKDROP_LOADOUT };

/* Most boxes of one scene. */
enum { NATIVE_UI_SCENE_MAX_BOXES = 64 };

/* Sets the scene, replacing any. False for a scene with no tree, theme, skin source or words, or a design size of zero. */
bool native_ui_scene_set(const NativeUiScene *scene);
void native_ui_scene_clear(void);

/* Applies one menu input (a direction, accept, back or the pointer at (x, y) in target pixels) to the scene now up and
 * answers the action in *out. The engine keeps the focus: it starts at the scene's focus_id, or at the first focusable
 * box when that is 0, and it is what the next frame draws as focused. The tree is solved for the target of the last
 * frame emitted, or the scene's design size before one. False when no scene is up or its tree does not solve. */
bool native_ui_scene_input(MwuiInput input, float x, float y, MwuiAction *out);

/* The same, with the pointer as fractions of the window (0 to 1 from its top left), for a caller that does not know the
 * target's size in pixels. The scene takes the input at its full size even while it opens. */
bool native_ui_scene_input_at(MwuiInput input, float window_x, float window_y, MwuiAction *out);

/* The game draws the menu whoosh (the 13 frame sweep of image 103) in its own list, which the scene is drawn after: while
 * the sweep is on screen the scene draws nothing, so the sweep covers the old page and lifts off the new one. A note holds
 * the scene back for NATIVE_UI_WHOOSH_HOLD_MS, a little over two game ticks, so each draw of the sweep renews it. */
enum { NATIVE_UI_WHOOSH_HOLD_MS = 80 };
void native_ui_scene_whoosh_note(void);
void native_ui_scene_whoosh_clear(void);

/* The id of the focusable row under a point given as window fractions, 0 for none. Nothing changes: it only looks. */
int native_ui_scene_hit_at(float window_x, float window_y);

/* Where the track of slider row id lies across the window, as fractions of its width (x0 left, x1 right), for a pointer to
 * turn into a level. False when no scene is up or it has no such slider. */
bool native_ui_scene_track(int id, float *x0, float *x1);

/* The id of the focused button or slider of the scene now up, 0 for none. */
int native_ui_scene_focus(void);

/* Sets the open fractions of the animated scene now up. Nothing when no scene is up or it is not animated. */
void native_ui_scene_set_open(float open_x, float open_y);
bool native_ui_scene_active(void);

typedef struct NativeUiSceneDraw NativeUiSceneDraw;
NativeUiSceneDraw *native_ui_scene_open(void);
void native_ui_scene_close(NativeUiSceneDraw *draw);

/* Hands the sink the draws of the scene for a target (it takes ownership of each, true when it did). Nothing while no
 * scene is set. *skipped, when not NULL, counts the skins and words the scene named and the engine could not draw. False
 * for a missing argument, a tree too big or a sink that refused a draw. */
bool native_ui_scene_emit(NativeUiSceneDraw *draw, float target_w, float target_h, NativeUiSink sink, void *user,
                               int *skipped);

/* The layers a game screen wears from the mod's menu theme without a tree of its own: the shared dark steel Bayer backdrop
 * under the screen's art (NATIVE_UI_LAYER_UNDER), then over the art the full bleed scanlines, the 14 texel inset frame and a
 * sidebar bevel over a rect in target pixels (NATIVE_UI_LAYER_OVER). backdrop is a NATIVE_UI_BACKDROP_ value: scanlines alone
 * for Character Select, the loadout bay for Trial Catalog and Pause Bay Options. */
enum { NATIVE_UI_LAYER_UNDER = 0, NATIVE_UI_LAYER_OVER };
typedef struct {
    int backdrop;
    int part;
    float sidebar[4]; /* x0, y0, x1, y1 in target pixels, an empty rect for none */
} NativeUiLayers;
bool native_ui_layers_emit(NativeUiSceneDraw *draw, const NativeUiLayers *layers, float target_w, float target_h,
                           NativeUiSink sink, void *user, int *skipped);

#ifdef __cplusplus
}
#endif

#endif
