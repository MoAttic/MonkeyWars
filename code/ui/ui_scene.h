/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef UI_SCENE_H
#define UI_SCENE_H

#include <stdbool.h>

#include "motech/render.h"
#include "mwui_input.h"
#include "ui_assets.h"

/**
 * @module The declarative menu the game has up, one scene per layer.
 *
 * A screen is a constant MwuiNode tree. The game sets a scene on a layer and clears it. Every frame the present asks
 * UI_SceneEmit to draw the layers from the HUD up to the notice: each scene is centred in the target at the one scale that
 * fits the design size, solved, and drawn through draw_quad and draw_9slice of the renderer table. Skins, images and the
 * font come from UI_Assets, loaded from images/ui through the VFS. Input goes to the topmost layer that holds a scene. Any
 * thread may set and clear.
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
    /* The level of a slider or bar row, 0 to 1, or nullptr for a scene with no slider and no bar. */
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

/** Layer stack order for declarative UI screens, the lowest drawn first. */
enum {
    UI_LAYER_HUD = 0,
    UI_LAYER_MENU,
    UI_LAYER_NOTICE,
    UI_LAYER_COUNT
};

/** Most boxes of one scene. */
constexpr int UI_SCENE_MAX_BOXES = 256;

/**
 * Sets the scene of a layer.
 * @behavior Replaces any scene of that layer and starts its focus at focus_id.
 * @invariant False for a layer out of range, a scene with no tree, theme or words, or a design size of zero.
 */
bool UI_SceneSet(int layer, const UI_Scene *scene);

/**
 * Takes the scene of a layer down.
 * @behavior Forgets that layer's scene and focus.
 * @invariant Safe when the layer holds no scene or is out of range.
 */
void UI_SceneClear(int layer);

/**
 * Takes every scene down.
 * @behavior Forgets every layer.
 * @invariant Safe when no scene is up.
 */
void UI_SceneClearAll(void);

/**
 * The topmost layer that holds a scene.
 * @behavior Returns UI_LAYER_NOTICE, UI_LAYER_MENU or UI_LAYER_HUD, whichever is highest and held, or -1 for none.
 * @invariant Changes nothing.
 */
int UI_SceneTopLayer(void);

/**
 * Applies one menu input to the topmost scene.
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
 * @behavior Returns the id of the row of the topmost scene under a point given as window fractions, 0 for none. Changes
 *           nothing.
 * @invariant Reads the target of the last emit.
 */
int UI_SceneHitAt(float window_x, float window_y);

/**
 * Where the track of a slider lies.
 * @behavior Writes the left and right edge of the track of slider row id of the topmost scene as fractions of the window
 *           width.
 * @invariant False when no scene is up or it has no such slider.
 */
bool UI_SceneTrack(int id, float *x0, float *x1);

/**
 * One node of a solved scene that carries an id.
 * @behavior Names the id, the kind, whether focus can reach it and its rectangle as fractions of the window.
 * @invariant Only nodes with an id above zero are listed.
 */
typedef struct UI_SceneRow {
    int id;
    MwuiKind kind;
    bool focusable;
    float x0, y0, x1, y1;
} UI_SceneRow;

/**
 * The nodes of a layer's scene that carry an id.
 * @behavior Solves the scene of the layer at full size and writes one row per node with an id, in tree order. The game reads
 *           the rectangle of an MWUI_VIEWPORT here and renders into it. A test reads every focusable row here.
 * @invariant Returns the row count, 0 for a layer with no scene, or -1 for a tree that does not solve or a capacity too
 *            small to hold every row.
 */
int UI_SceneRows(int layer, UI_SceneRow *out, int capacity);

/**
 * The focused row.
 * @behavior Returns the id of the focused node of a layer's scene, 0 for none.
 * @invariant Reads the engine's own focus. A layer out of range answers 0.
 */
int UI_SceneFocus(int layer);

/**
 * Sets the open fractions of an animated scene.
 * @behavior Stores the width and height fractions the next emit draws the layer's scene at.
 * @invariant Nothing happens when the layer holds no scene or it is not animated.
 */
void UI_SceneSetOpen(int layer, float open_x, float open_y);

/**
 * Tests for a scene.
 * @behavior Returns true while any layer holds a scene.
 * @invariant Changes nothing.
 */
bool UI_SceneActive(void);

/**
 * Draws the scenes.
 * @behavior Emits the backdrop, the skins, the bars, the images and the words of each layer's scene from the HUD up through
 *           the renderer table, inside a begin_frame and end_frame the caller owns.
 * @invariant Returns MOTECH_OK for no scene or a held whoosh. A missing skin, image, word or glyph is the error of the
 *            call, nothing is substituted.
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
