/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef UI_SCENE_H
#define UI_SCENE_H

#include <stdbool.h>

#include "motech/render.h"
#include "mwui_input.h"
#include "mwui_transition.h"
#include "ui_assets.h"

/**
 * @module The declarative menu the game has up, one scene per layer.
 *
 * A screen is a constant MwuiNode tree. The game sets a scene on a layer and dismisses it. Every frame the present asks
 * UI_SceneEmit to draw the layers from the HUD up to the notice: each scene is centred in the target at the one scale that
 * fits the design size, solved, and drawn through draw_quad and draw_9slice of the renderer table. Skins, images, the
 * wallpapers and the font come from UI_Assets, loaded from images/ui through the VFS. Input goes to the topmost layer that
 * holds a scene. Any thread may set and clear.
 *
 * Each layer holds a lifecycle (mwui_transition.h). A set scene opens, a dismissed scene closes and is cleared when its
 * closing ends, and the game steps every layer once a menu tick with UI_SceneTick. Only the panels of a scene scale by the
 * open fractions, about their own centre. The wallpaper never scales.
 */

/**
 * The scene.
 * @behavior Names the tree, the theme, the surface the theme is laid for and the words and levels of the rows.
 * @invariant The tree and the theme outlive the scene. design_w and design_h are above zero. backdrop is one of
 *            UI_BACKDROP_BLACK up to, not including, UI_BACKDROP_COUNT.
 */
typedef struct UI_Scene {
    const MwuiNode *root;
    const MwuiTheme *theme;
    float design_w, design_h;
    int focus_id;
    int backdrop;
    /* The words of a text key, or nullptr when there are none. */
    const char *(*text)(void *user, const char *key);
    /* The level of a slider or bar row, 0 to 1, or nullptr for a scene with no slider and no bar. */
    float (*level)(void *user, int id);
    void *user;
} UI_Scene;

/**
 * What a scene lays behind its tree, edge to edge of the target.
 * BLACK is opaque black. TITLE is the rock zoomed to cover, graded to calm stone under a smooth vignette. ROCK is the
 * rock zoomed to cover with one uniform scale, centred across and biased down, with its inset image on it. LOADOUT is the
 * dark steel of a loadout bay. LIVE dims the match behind the menu, or is ROCK when no world is behind it. PAUSE lays the
 * measured tint of the cartridge's pause panel over the whole target and over the match, never the rock. A pause scene
 * draws no skin but its panels, its rows draw from the white bank and the focused row sits on a flat bar.
 */
enum {
    UI_BACKDROP_BLACK = 0,
    UI_BACKDROP_TITLE,
    UI_BACKDROP_ROCK,
    UI_BACKDROP_LOADOUT,
    UI_BACKDROP_LIVE,
    UI_BACKDROP_CONSOLE,
    UI_BACKDROP_CONSOLE_WIDE,
    UI_BACKDROP_PAUSE,
    UI_BACKDROP_CLEAR, /* nothing: what lies below shows through */
    UI_BACKDROP_COUNT
};

/**
 * The Machine Console Frame, the metal console around Trial Catalog, Trial Map, Character Select and Weapon Loadout.
 * UI_BACKDROP_CONSOLE is the asymmetric kind: a left console and a narrow right bar. UI_BACKDROP_CONSOLE_WIDE is the
 * symmetric kind, whose right console mirrors the left one (NEEDS_WIDE_RIGHT_BAR). Both draw the rock under the
 * frame at one uniform scale.
 *
 * The frame lives on the cartridge's menu grid of 284 columns by 222 rows. The grid covers the one centred 4:3 rect of
 * the target, the fit. Every box is a span of grid cells and the fit alone maps it to pixels, so no pixel size is written
 * anywhere. Boxes that share a cell edge share the pixel edge, with no gap and no overlap.
 *
 * A console scene solves its tree inside the SCREEN box, at the scale of the fit height over the design height. Its
 * MWUI_VIEWPORT nodes are the 3D bays: the first viewport in tree order takes the upper bay of the left console, the
 * second the lower bay, and on a symmetric frame the third and fourth take the right console's upper and lower bays. A
 * tree with more viewports than bays does not solve.
 */
constexpr int UI_CONSOLE_COLUMNS = 284;
constexpr int UI_CONSOLE_ROWS = 222;

/** The named parts of a Machine Console Frame. The right parts of a symmetric frame are the mirror of the left ones. */
typedef enum UI_ConsolePart {
    UI_CONSOLE_FRAME = 0,       /* the whole metal, every console and the screen between */
    UI_CONSOLE_LEFT,            /* the left console, outer rail to inner rail */
    UI_CONSOLE_RIGHT,           /* the right console of a symmetric frame, or the narrow right bar of the other */
    UI_CONSOLE_SCREEN,          /* the columns between the consoles, where the rows live */
    UI_CONSOLE_UPPER_BAY,       /* the left console's upper opening */
    UI_CONSOLE_STRAP,           /* the strap across the left console */
    UI_CONSOLE_LOWER_BAY,       /* the left console's lower opening */
    UI_CONSOLE_RIGHT_UPPER_BAY, /* symmetric only */
    UI_CONSOLE_RIGHT_STRAP,     /* symmetric only */
    UI_CONSOLE_RIGHT_LOWER_BAY, /* symmetric only */
    UI_CONSOLE_PART_COUNT
} UI_ConsolePart;

/**
 * The pixel box of one part of the frame.
 * @behavior Every edge rounds to the nearest pixel through one formula and holds inside the target, so two parts that share
 *           a cell edge share the pixel edge.
 * @param target_w the target width in pixels
 * @param target_h the target height in pixels
 * @param wide true for the symmetric frame
 * @param part the part
 * @param out receives the box, right and bottom exclusive. A part with no pixel is an empty box.
 * @return true for a part this kind has, false for a target with no area or a part the asymmetric frame lacks
 */
bool UI_ConsoleBox(float target_w, float target_h, bool wide, UI_ConsolePart part, MwuiRect *out);

/**
 * Solves a console tree for a target.
 * @behavior The tree lays out inside the SCREEN box at the scale of the fit height over design_h. A panel root is sized
 *           like a scene's panel root, any other root fills the screen. Each MWUI_VIEWPORT box then takes its bay.
 * @param root the tree
 * @param theme the theme
 * @param design_h the design height of the scene's units
 * @param wide true for the symmetric frame
 * @param target_w the target width in pixels
 * @param target_h the target height in pixels
 * @param boxes receives the boxes in tree order
 * @param capacity the capacity of boxes
 * @param scale receives the pixels per design unit
 * @return the box count, 0 for a target whose screen column holds no pixel, or -1 for a tree that does not solve, one with
 *         more viewports than bays or a capacity too small
 */
int UI_ConsoleSolve(const MwuiNode *root, const MwuiTheme *theme, float design_h, bool wide, float target_w,
                    float target_h, MwuiBox *boxes, int capacity, float *scale);

/** Layer stack order for declarative UI screens, the lowest drawn first. */
enum {
    UI_LAYER_HUD = 0,
    UI_LAYER_MENU,
    UI_LAYER_NOTICE,
    UI_LAYER_COVER, /* a wipe over everything below it */
    UI_LAYER_COUNT
};

/** Most boxes of one scene. */
constexpr int UI_SCENE_MAX_BOXES = MWUI_HIT_MAX_BOXES;

/**
 * Sets the scene of a layer.
 * @behavior Replaces any scene of that layer, starts its focus at focus_id and starts its opening from nothing. The open
 *           sound is reported by the next UI_SceneTick.
 * @invariant False for a layer out of range, a scene with no tree, theme or words, a backdrop out of range or a design
 *            size of zero.
 */
bool UI_SceneSet(int layer, const UI_Scene *scene);

/**
 * Sets the scene of a layer standing open.
 * @behavior Replaces any scene of that layer with no closing, no hold and no sound, at full extent, with the focus at
 *           focus_id. Events the layer had not reported yet are dropped.
 * @invariant False as for UI_SceneSet.
 */
bool UI_SceneShow(int layer, const UI_Scene *scene);

/**
 * Updates the scene of a layer in place without restarting its opening transition.
 * @behavior Replaces the tree, callbacks, backdrop and focus of an active layer while keeping its current lifecycle state.
 *           When a screen change is queued, updates the queued scene and leaves the closing scene as it is.
 * @invariant False for a layer out of range, an empty or closing layer, or a scene UI_SceneSet would refuse.
 */
bool UI_SceneUpdate(int layer, const UI_Scene *scene);

/**
 * Takes the scene of a layer down at once.
 * @behavior Forgets that layer's scene, focus and lifecycle with no closing.
 * @invariant Safe when the layer holds no scene or is out of range.
 */
void UI_SceneClear(int layer);

/**
 * Takes every scene down at once.
 * @behavior Forgets every layer.
 * @invariant Safe when no scene is up.
 */
void UI_SceneClearAll(void);

/**
 * The topmost layer that holds a scene.
 * @behavior Returns UI_LAYER_COVER, UI_LAYER_NOTICE, UI_LAYER_MENU or UI_LAYER_HUD, the highest one held, or -1. A
 *           closing scene is held until its closing ends.
 * @invariant Changes nothing.
 */
int UI_SceneTopLayer(void);

/**
 * Steps every layer once.
 * @behavior Advances the lifecycle of every held scene by one menu tick, the hold and the install of a queued scene. A
 *           scene whose closing ends with nothing queued is cleared. Writes the OR of the MWUI_EVENT_* bits the tick and
 *           the sets, dismissals, queues and focus moves since the last tick raised: the open, close and move sounds,
 *           OPENED and CLOSED.
 * @invariant events may be nullptr. Safe when no scene is up.
 */
void UI_SceneTick(int *events);

/**
 * Sets how far through the menu tick up now the next UI_SceneEmit draws.
 * @behavior Every emit draws the panel curves and the focus pulse at the blend of the tick before and the newest
 *           tick at this phase, so a render at any rate moves the menus smoothly while the ticks keep their authored speed.
 *           The phase is 1 until it is set, which draws the newest tick as it stands.
 * @param phase 0 for the tick before to 1 for the newest tick, clamped, a value that is not a number counts as 0
 */
void UI_ScenePhaseSet(double phase);

/**
 * Starts the closing of a layer.
 * @behavior The scene stays drawn and closes by the cartridge's curve. UI_SceneTick clears it and reports
 *           MWUI_EVENT_CLOSED on the tick the closing ends.
 * @invariant False for a layer out of range, with no scene or already closing. Cancels a queued screen change, and a layer
 *            that holds between a close and an open is cleared at once.
 */
bool UI_SceneDismiss(int layer);

/**
 * Queues the next scene of a layer behind the scene it shows: the screen change of the cartridge.
 * @behavior Copies next. The shown scene closes (MWUI_CLOSE_TICKS, close sound), the layer holds its backdrop with no panel
 *           for MWUI_SWITCH_HOLD_TICKS menu ticks, then next installs as a fresh opening (MWUI_OPEN_TICKS, open sound) that
 *           takes its first tick in the tick the hold ends. A layer already closing, queued or holding takes next behind
 *           that with no second close sound, and a scene queued before is replaced. The layer takes no input from the
 *           queue until the new scene is installed.
 * @invariant False for a layer out of range or with no scene, or a next scene that UI_SceneSet would refuse.
 */
bool UI_SceneQueue(int layer, const UI_Scene *next);

/**
 * Tells whether a layer holds a scene.
 * @behavior True while the layer's scene is drawn, closing or held.
 * @invariant False for a layer out of range. Changes nothing.
 */
bool UI_SceneHeld(int layer);

/**
 * Tells whether a layer has finished moving.
 * @behavior True when the layer is open or holds no scene.
 * @invariant False for a layer out of range. Changes nothing.
 */
bool UI_SceneSettled(int layer);

/**
 * Applies one menu input to the topmost scene.
 * @behavior Moves the focus or answers the action in *out. (x, y) is the pointer in target pixels.
 * @invariant False when no scene is up or its tree does not solve. A scene that closes, holds or waits for a queued change
 *            answers true with no action.
 */
bool UI_SceneInput(MwuiInput input, float x, float y, MwuiAction *out);

/**
 * Applies one direction, accept or back of a seat that has its own cursor to the topmost scene.
 * @behavior Steps from focus over the rows of every seat and the rows of this one, and leaves the focus of the layer alone. The
 *           screen keeps the cursor of the seat, so the answer names where it goes.
 * @param input a direction, accept or back
 * @param seat the zero based seat, which the action carries
 * @param focus the row the cursor of the seat stands on
 * @param out receives the action
 * @return false when no scene is up or its tree does not solve. A scene that closes, holds or waits for a queued change
 *         answers true with no action.
 */
bool UI_SceneSeatInput(MwuiInput input, int seat, int focus, MwuiAction *out);

/**
 * The same input with the pointer as fractions of the window.
 * @behavior Scales the fractions by the target of the last emit.
 * @invariant The scene takes the input at its full size even while it opens.
 */
bool UI_SceneInputAt(MwuiInput input, float window_x, float window_y, MwuiAction *out);

/**
 * Applies one pointer event to the topmost scene through the one pointer grammar of the widgets (mwui_nav_pointer).
 * @behavior Maps the point of the event from the window into the target of the last emit (letterboxed at the target's own
 *           aspect), solves the scene there and steps the stream of the layer. Hover focuses, a click activates, a press or
 *           drag on a slider track sets its level, a press on the left or right half of a choice or tab turns it by minus one
 *           or one, a wheel turns the row under the pointer and a secondary press goes back. A move or release in the bars
 *           holds to the picture's edge, a press or wheel in the bars hits nothing. The answer is written to *out.
 * @param event the pointer event, its point in window units and its serial above every serial consumed before
 * @param window_w the window width in window units, above zero
 * @param window_h the window height in window units, above zero
 * @param out receives the action, NONE when the event made none
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND when no scene is up, MOTECH_ERR_CONTRACT for a tree that does not solve,
 *         MOTECH_ERR_EXISTS for a serial already consumed, or MOTECH_ERR_INVALID for a bad argument or event
 * @invariant A scene that closes, holds or waits for a queued change takes the event as MOTECH_OK with no action.
 */
int UI_ScenePointer(const MoTechPointerEvent *event, float window_w, float window_h, MwuiAction *out);

/**
 * Routes one pointer event through the topmost open screen and hands the action it answers to G_MenuAction.
 * @behavior Reads UI_ScenePointer. A slider level is turned into the adjust steps the game's own row takes, read back from
 *           the screen's level callback, until the row stands at the level or stops moving, so the game sees only the
 *           actions it already handles.
 * @param event the pointer event, as UI_ScenePointer
 * @param window_w the window width
 * @param window_h the window height
 * @return MOTECH_OK when the event was read, MOTECH_ERR_NOT_FOUND when no screen is open, otherwise the status of
 *         UI_ScenePointer or of G_MenuAction
 */
int UI_ScreenPointer(const MoTechPointerEvent *event, float window_w, float window_h);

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
 * Tests for a scene.
 * @behavior Returns true while any layer holds a scene.
 * @invariant Changes nothing.
 */
bool UI_SceneActive(void);

/**
 * Tells the scene whether a match is behind the menu.
 * @behavior A UI_BACKDROP_LIVE scene dims the match when live and wears the rock when not.
 * @invariant Starts false.
 */
void UI_SceneSetWorld(bool live);

/**
 * Draws the scenes.
 * @behavior Emits the backdrop, the skins, the bars, the images, the keycaps and the words of each layer's scene from the
 *           HUD up through the renderer table, inside a begin_frame and end_frame the caller owns. A scene with a window
 *           viewport shows the 3D there, so no scene below it draws.
 * @invariant Returns MOTECH_OK for no scene. A missing skin, image, word or glyph is the error of the call, nothing is
 *            substituted.
 */
int UI_SceneEmit(const UI_Assets *assets, const MoTechRendererApi *renderer, float target_w, float target_h);

#endif
