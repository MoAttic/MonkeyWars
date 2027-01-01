/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef UI_BOOT_H
#define UI_BOOT_H

#include <stdint.h>

#include "motech/console.h"
#include "motech/extract_screen.h"
#include "motech/pack.h"
#include "motech/render.h"
#include "ui_assets.h"

struct SysBootFont;

/**
 * @module The UI plugin's lifecycle: load the pictures once, draw the scene and the console every frame.
 */

/**
 * Loads the menu pictures.
 * @behavior Reads the skin PNGs, the font atlas and the steel cap pack from the VFS and keeps them for UI_Draw.
 * @invariant Returns MOTECH_ERR_NOT_FOUND or MOTECH_ERR_FORMAT for a missing or wrong picture and leaves the UI unloaded.
 *            There is no default picture.
 */
int UI_Boot(MoTechVfs *vfs);

/**
 * Hot-reloads menu skins, font atlas, rock backdrop, and steel caps from the live VFS in place
 * without closing open screens or restarting the game.
 * @param vfs Remounted virtual file system.
 * @return MOTECH_OK or a negative MoTechStatus (keeping previous assets active on failure).
 */
int UI_Reload(MoTechVfs *vfs);

/**
 * Controls the in-game loading bar overlay drawn directly over the active rock backdrop (e.g. when
 * a refresh of the Mods page builds the pack of an added ROM).
 * @param active True to show the overlay, false to hide it.
 * @param fraction Fill progress in [0.0, 1.0].
 * @param stage Optional short name of the work (e.g. "EXTRACTING NUS-NRWE-USA"), drawn in capitals with growing dots.
 *              nullptr keeps the name set before.
 */
void UI_ProgressOverlaySet(bool active, float fraction, const char *stage);

/**
 * Sets the live text under the overlay's bar and the time its dots are at.
 * @param activity What is being worked on, nullptr or "" for none.
 * @param milliseconds A clock that runs on.
 */
void UI_ProgressOverlayLive(const char *activity, uint64_t milliseconds);

/**
 * Holds the opening extraction screen of a start that extracted a ROM.
 * @behavior While a screen is set every frame draws it under the scenes, its lines in the font, until it is dropped.
 * @param screen The screen, borrowed. nullptr drops it.
 * @param font The boot font of its lines, borrowed. nullptr drops it.
 */
void UI_BootExtractSet(const MoTechExtractScreen *screen, const struct SysBootFont *font);

/**
 * Releases the menu pictures.
 * @behavior Frees every picture and takes the scene down.
 * @invariant Safe before UI_Boot and twice.
 */
void UI_Shutdown(void);

/**
 * Draws the layers of one frame in their order: every scene, the session fade veil, the inset panel, the startup bar
 * overlay, the console.
 * @behavior The veil covers the title and every menu screen the scenes drew and lies under the bar and the console, as the
 *           cartridge's session fade covers the whole frame it built. console may be nullptr for a frame with no console.
 * @param assets The loaded assets the scenes and the console read.
 * @return MOTECH_OK or the first status a layer returned.
 */
int UI_FrameEmit(const UI_Assets *assets, const MoTechRendererApi *renderer, const MoTechConsole *console, float target_w,
                 float target_h, float design_h);

/**
 * Draws the frame (UI_FrameEmit) and then the cursor.
 * @behavior Calls UI_FrameEmit inside the frame the caller began on the renderer table. console may be nullptr for a frame
 *           with no console.
 * @invariant Returns MOTECH_ERR_CONTRACT before UI_Boot. The design height is the one the scene was set with.
 */
int UI_Draw(const MoTechRendererApi *renderer, MoTechConsole *console, float target_w, float target_h, float design_h);

#endif
