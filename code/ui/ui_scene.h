/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef UI_SCENE_H
#define UI_SCENE_H

#include <stdbool.h>

#include "motech/render.h"
#include "mwui_input.h"
#include "ui_assets.h"

/**
 * @module The one declarative menu the game has up.
 *
 * A screen is a constant MwuiNode tree. The game sets a scene and clears it. Every frame the present asks UI_SceneEmit to
 * draw it: the scene is centred in the target at the one scale that fits the design size, solved, and drawn through
 * draw_quad and draw_9slice of the renderer table. Skins and the font come from UI_Assets, loaded from images/ui through
 * the VFS. Any thread may set and clear.
 */

/**
 * The scene.
 * @behavior Names the tree, the theme, the surface the theme is laid for and the words and levels of the rows.
 * @invariant The tree and the theme outlive the scene. design_w and design_h are above zero.
 */
typedef struct UI_Scene {
    const MwuiNode *root;
    const MwuiTheme *theme;
    float design_w, design_h;
    int focus_id;
    bool animated;
    float open_x, open_y;
    int backdrop;
    /* The words of a text key, or nullptr when there are none. */
    const char *(*text)(void *user, const char *key);
    /* The level of a slider row, 0 to 1, or nullptr for a scene with no slider. */
    float (*level)(void *user, int id);
    void *user;
} UI_Scene;

/** What a scene lays behind its tree, edge to edge of the target. */
enum {
    UI_BACKDROP_NONE = 0,
    UI_BACKDROP_SCANLINES,
    UI_BACKDROP_LOADOUT,
    UI_BACKDROP_ROCK,
    UI_BACKDROP_OBSIDIAN,
    UI_BACKDROP_GLASS
};

/** Layer stack order for declarative UI screens. */
enum {
    UI_LAYER_HUD = 0,
    UI_LAYER_MENU,
    UI_LAYER_NOTICE
};

/** Most boxes of one scene. */
constexpr int UI_SCENE_MAX_BOXES = 64;

/**
 * Sets the scene.
 * @behavior Replaces any scene and starts the focus at focus_id.
 * @invariant False for a scene with no tree, theme or words, or a design size of zero.
 */
bool UI_SceneSet(const UI_Scene *scene);

/**
 * Takes the scene down.
 * @behavior Forgets the scene and the focus.
 * @invariant Safe when no scene is up.
 */
void UI_SceneClear(void);

/**
 * Applies one menu input to the scene now up.
 * @behavior Moves the focus or answers the action in *out. (x, y) is the pointer in target pixels.
 * @invariant False when no scene is up or its tree does not solve.
 */
bool UI_SceneInput(MwuiInput input, float x, float y, MwuiAction *out);

/**
 * The same input with the pointer as fractions of the window.
 * @behavior Scales the fractions by the target of the last emit.
 * @invariant The scene takes the input at its full size even while it opens.
 */
bool UI_SceneInputAt(MwuiInput input, float window_x, float window_y, MwuiAction *out);

/** How long a whoosh note holds the scene back, in milliseconds. */
constexpr int UI_SCENE_WHOOSH_HOLD_MS = 80;

/**
 * Notes that the menu whoosh sweep is on screen.
 * @behavior The scene draws nothing for UI_SCENE_WHOOSH_HOLD_MS after a note.
 * @invariant Each draw of the sweep renews the note.
 */
void UI_SceneWhooshNote(void);

/**
 * Ends the whoosh hold.
 * @behavior The scene draws again at once.
 * @invariant Safe when no note is held.
 */
void UI_SceneWhooshClear(void);

/**
 * The focusable row under a point.
 * @behavior Returns the id of the row under a point given as window fractions, 0 for none. Changes nothing.
 * @invariant Reads the target of the last emit.
 */
int UI_SceneHitAt(float window_x, float window_y);

/**
 * Where the track of a slider lies.
 * @behavior Writes the left and right edge of the track of slider row id as fractions of the window width.
 * @invariant False when no scene is up or it has no such slider.
 */
bool UI_SceneTrack(int id, float *x0, float *x1);

/**
 * The focused row.
 * @behavior Returns the id of the focused button or slider, 0 for none.
 * @invariant Reads the engine's own focus.
 */
int UI_SceneFocus(void);

/**
 * Sets the open fractions of an animated scene.
 * @behavior Stores the width and height fractions the next emit draws at.
 * @invariant Nothing happens when no scene is up or it is not animated.
 */
void UI_SceneSetOpen(float open_x, float open_y);

/**
 * Tests for a scene.
 * @behavior Returns true while a scene is up.
 * @invariant Changes nothing.
 */
bool UI_SceneActive(void);

/**
 * Draws the scene.
 * @behavior Emits the backdrop, the skins, the slider bars and the words of the scene through the renderer table, inside
 *           a begin_frame and end_frame the caller owns.
 * @invariant Returns MOTECH_OK for no scene or a held whoosh. A missing skin, word or glyph is the error of the call,
 *            nothing is substituted.
 */
int UI_SceneEmit(const UI_Assets *assets, const MoTechRendererApi *renderer, float target_w, float target_h);

/** Which layer of a game screen to draw. */
enum { UI_LAYER_UNDER = 0, UI_LAYER_OVER };

/**
 * The layers a game screen wears without a tree of its own.
 * @behavior Names the backdrop, the part (under or over the screen's art), the sidebar rectangle in target pixels and the
 *           design height the skin texels are scaled against.
 * @invariant design_h is above zero. An empty sidebar rectangle draws no sidebar.
 */
typedef struct UI_Layers {
    int backdrop;
    int part;
    float sidebar[4];
    float design_h;
} UI_Layers;

/**
 * Draws the layers.
 * @behavior Emits the backdrop under, or the scanlines, inset frame and sidebar over, a game screen.
 * @invariant Same error rule as UI_SceneEmit.
 */
int UI_LayersEmit(const UI_Assets *assets, const MoTechRendererApi *renderer, const UI_Layers *layers, float target_w,
                  float target_h);

#endif
