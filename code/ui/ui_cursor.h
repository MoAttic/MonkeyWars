/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef UI_CURSOR_H
#define UI_CURSOR_H

#include <stdint.h>

#include "motech/cursor.h"
#include "motech/cvar.h"
#include "motech/pack.h"

/**
 * @module The menu mouse cursor: two pack images (normal and hover) filtered down to the size of the picture on screen and
 * shown as SDL hardware color cursors, with the system cursor left on whenever the ui_menuCursor cvar is off.
 * Sys_PollInput binds the cvars and sets the pointer and the picture, and UI_Draw applies the cursor. The frame loop calls
 * both on one thread, so the module holds no lock.
 */

/** The cvar that turns the custom cursor on. Off leaves the system cursor to the platform. */
#define UI_CURSOR_CVAR "ui_menuCursor"

/** The width and height of both cursor images. */
#define UI_CURSOR_ART_SIDE 128

/**
 * Loads both cursor images.
 * @behavior Reads textures/ui/cursor.png and textures/ui/cursor_hover.png through the VFS, so a mod layer overrides them,
 *           and remembers the VFS and its pack generation. The tip of both images is a sixteenth of the side in from the
 *           top left corner.
 * @invariant A missing or unreadable image is MOTECH_ERR_NOT_FOUND or MOTECH_ERR_FORMAT, as is an image of another size
 *            than UI_CURSOR_ART_SIDE square (MOTECH_ERR_FORMAT). A refused load changes nothing. There is no default
 *            image. A second call replaces the first.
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
 * Hands SDL its default cursor back, frees the SDL cursors and the images and forgets the VFS, the cvars, the pointer and
 * the picture.
 * @invariant Safe before UI_CursorLoad and twice. Call it before SDL_Quit.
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
 * Sets the height of the picture on screen, which sets the size of the cursor.
 * @param height The height of the picture inside its letterbox, in window units.
 */
void UI_CursorPictureSet(float height);

/**
 * Reads the pointer of the frame.
 * @param x Receives the column in target pixels.
 * @param y Receives the row in target pixels.
 * @return True when a pointer is present and not captured.
 */
bool UI_CursorPointerGet(float *x, float *y);

/**
 * Filters a square image down by area.
 * @behavior Each output pixel is the average of the source area it covers, with color weighted by coverage.
 * @param source A square image of at most UI_CURSOR_ART_SIDE.
 * @param side The output side, from 1 to the source side.
 * @param out Receives side * side RGBA pixels.
 * @return MOTECH_OK or MOTECH_ERR_INVALID, which writes nothing
 */
int UI_CursorDownscale(const MoTechImage *source, int side, uint8_t *out);

/**
 * Shows the cursor of the frame.
 * @behavior Sets the normal hardware cursor, or the hover one when hovering. Its side is 16 times
 *           motech_cursor_scale(picture height, design_h), at most UI_CURSOR_ART_SIDE, and its hotspot a sixteenth of the
 *           side. The SDL cursors are made again only when the side or the images change. An absent or captured pointer or
 *           ui_menuCursor off gives SDL its default cursor back. Whether a cursor is visible is the caller's of
 *           SDL_ShowCursor.
 * @invariant An absent pointer is MOTECH_OK before anything else is checked. Otherwise an unbound registry, a missing
 *            ui_menuCursor cvar or an unloaded cursor is MOTECH_ERR_CONTRACT, a picture or design height with no valid
 *            scale is MOTECH_ERR_INVALID, and a cursor SDL refuses is MOTECH_ERR_IO.
 */
int UI_CursorApply(float design_h, bool hovering);

/**
 * The loaded images.
 * @return The set, or nullptr before UI_CursorLoad.
 */
const MoTechCursorSet *UI_CursorImages(void);

#endif
