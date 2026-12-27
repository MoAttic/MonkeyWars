/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef UI_BOOT_H
#define UI_BOOT_H

#include "motech/console.h"
#include "motech/pack.h"
#include "motech/render.h"
#include "ui_assets.h"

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
 * adding a ROM expansion from the Mods page).
 * @param active True to show the overlay, false to hide it.
 * @param fraction Fill progress in [0.0, 1.0].
 * @param stage Optional short uppercase status caption (e.g. "UNPACKING EU...").
 */
void UI_ProgressOverlaySet(bool active, float fraction, const char *stage);

/**
 * Shows one line of text near the bottom of every frame, in the boot font.
 * @param line The text, cut to what the boot font lays out. nullptr or an empty string takes the line down.
 */
void UI_NoticeSet(const char *line);

/**
 * Controls the held loading bar of a start that unpacked a ROM.
 * @behavior While active every frame draws, under the scenes, black with the boot bar at 100 percent and the press prompt.
 * @param active True to hold the bar, false to drop it.
 */
void UI_BootHoldSet(bool active);

/**
 * Names the ROM the held log of a start says it extracted.
 * @param rom the name, nullptr or "" for none
 */
void UI_BootHoldRomSet(const char *rom);

/**
 * Controls the options notice before the first boot screen (ui_boot_notice.h).
 * @behavior While active every frame draws, under the scenes, black with the lines of the notice at the middle. The held
 *           loading bar comes first: the notice draws once the bar is dropped.
 * @param active True to show the notice, false to drop it.
 */
void UI_BootNoticeSet(bool active);

/**
 * Releases the menu pictures.
 * @behavior Frees every picture and takes the scene down.
 * @invariant Safe before UI_Boot and twice.
 */
void UI_Shutdown(void);

/**
 * Draws the layers of one frame in their order: every scene, the session fade veil, the startup bar overlay, the console.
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
int UI_Draw(const MoTechRendererApi *renderer, const MoTechConsole *console, float target_w, float target_h,
            float design_h);

#endif
