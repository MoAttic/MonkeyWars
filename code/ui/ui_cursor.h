/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef UI_CURSOR_H
#define UI_CURSOR_H

#include "motech/cursor.h"
#include "motech/cvar.h"
#include "motech/pack.h"
#include "motech/render.h"

/**
 * @module The menu mouse cursor: two pack images (normal and hover) drawn at an exact integer scale of the target height,
 * with the system cursor left on whenever the ui_menuCursor cvar is off. Sys_PollInput binds the cvars and sets the
 * pointer, and UI_Draw draws it. The frame loop calls both on one thread, so the module holds no lock.
 */

/** The cvar that turns the custom cursor on. Off leaves the system cursor to the platform. */
#define UI_CURSOR_CVAR "ui_menuCursor"

/**
 * Loads both cursor images.
 * @behavior Reads textures/ui/cursor.png and textures/ui/cursor_hover.png through the VFS, so a mod layer overrides them,
 *           and remembers the VFS and its pack generation. The tip of both images is the top left corner.
 * @invariant A missing or unreadable image is MOTECH_ERR_NOT_FOUND or MOTECH_ERR_FORMAT and leaves the cursor unloaded.
 *            There is no default image. A second call replaces the first.
 */
int UI_CursorLoad(MoTechVfs *vfs);

/**
 * Reloads the images when the pack generation changed.
 * @behavior Compares the generation of the VFS with the loaded one and loads both images again when they differ.
 *           Sets reloaded to true after a swap. reloaded may be nullptr.
 * @invariant Returns MOTECH_ERR_CONTRACT before UI_CursorLoad. A refused reload keeps the old images.
 */
int UI_CursorSync(bool *reloaded);

/**
 * Frees the images and forgets the VFS, the cvars and the pointer.
 * @invariant Safe before UI_CursorLoad and twice.
 */
void UI_CursorUnload(void);

/**
 * Binds the cvar registry that holds ui_menuCursor.
 * @invariant The registry outlives the binding. nullptr unbinds.
 */
void UI_CursorBind(const MoTechCvarRegistry *cvars);

/**
 * Sets the pointer of the frame.
 * @param x Pointer column in target pixels.
 * @param y Pointer row in target pixels.
 * @param present False when no mouse pointer is on the window.
 * @param captured True while the pointer is grabbed for the game view.
 */
void UI_CursorPointerSet(float x, float y, bool present, bool captured);

/**
 * Tells whether the custom cursor is the one on screen.
 * @behavior True when the pointer is present, not captured and ui_menuCursor is on. False means the system cursor shows.
 * @invariant An unbound or unloaded cursor reads false, so the system cursor shows. UI_CursorEmit reports it instead.
 */
bool UI_CursorCustomActive(void);

/**
 * Reads the pointer of the frame.
 * @param x Receives the column in target pixels.
 * @param y Receives the row in target pixels.
 * @return True when a pointer is present and not captured.
 */
bool UI_CursorPointerGet(float *x, float *y);

/**
 * Draws the cursor.
 * @behavior Draws the normal image, or the hover image when hovering, at motech_cursor_scale(target_h, design_h) times its
 *           size with the tip on the pointer rounded to a whole pixel. Draws nothing for an absent or captured pointer or
 *           with ui_menuCursor off.
 * @invariant An absent pointer is MOTECH_OK before anything else is checked. Otherwise an unbound registry, a missing
 *            ui_menuCursor cvar or an unloaded cursor is MOTECH_ERR_CONTRACT, and a target or design height with no valid
 *            scale is MOTECH_ERR_INVALID.
 */
int UI_CursorEmit(const MoTechRendererApi *renderer, float target_h, float design_h, bool hovering);

/**
 * The loaded images.
 * @return The set, or nullptr before UI_CursorLoad.
 */
const MoTechCursorSet *UI_CursorImages(void);

#endif
