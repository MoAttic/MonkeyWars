/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef UI_BOOT_H
#define UI_BOOT_H

#include "motech/console.h"
#include "motech/pack.h"
#include "motech/render.h"

/**
 * @module The UI plugin's lifecycle: load the pictures once, draw the scene and the console every frame.
 */

/**
 * Loads the menu pictures.
 * @behavior Reads the skin PNGs, the font atlas and the steel cap pack from the VFS and keeps them for UI_Draw.
 * @invariant Returns MOTECH_ERR_NOT_FOUND or MOTECH_ERR_FORMAT for a missing or wrong picture and leaves the UI unloaded.
 *            There is no default picture.
 */
int UI_Boot(const MoTechVfs *vfs);

/**
 * Releases the menu pictures.
 * @behavior Frees every picture and takes the scene down.
 * @invariant Safe before UI_Boot and twice.
 */
void UI_Shutdown(void);

/**
 * Draws the scene and then the console.
 * @behavior Calls UI_SceneEmit and UI_ConsoleEmit inside the frame the caller began on the renderer table. console may be
 *           nullptr for a frame with no console.
 * @invariant Returns MOTECH_ERR_CONTRACT before UI_Boot. The design height is the one the scene was set with.
 */
int UI_Draw(const MoTechRendererApi *renderer, const MoTechConsole *console, float target_w, float target_h,
            float design_h);

#endif
