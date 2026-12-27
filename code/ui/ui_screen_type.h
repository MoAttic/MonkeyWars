/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The screen types. Each declares its 9 rect frame, its content slots and the sound cue of each change. Every
 * screen definition names one. Borders and content sizes are in the units of the 284 by 222 menu surface, so a wider or
 * taller window scales them evenly and never changes a shape.
 */
#ifndef UI_SCREEN_TYPE_H
#define UI_SCREEN_TYPE_H

#include <stddef.h>
#include <stdint.h>

#include "motech/ui_region.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The cue id of silence. */
enum { UI_CUE_SILENT = 0 };

/** One content slot of a screen type: the region that holds it and the policy and natural size of what it holds. */
typedef struct UI_ScreenSlot {
    const char *name;
    MoTechUiRegion region;
    MoTechUiRegionContent content;
} UI_ScreenSlot;

/**
 * A screen type.
 * @behavior Holds the frame borders, the slots and the cues: enter for an opening, exit for a closing, leave for a screen
 * that left its layer and move for a cursor step.
 * @invariant Constant data. Each cue is UI_CUE_SILENT or the cartridge's cue of that change. No slot stretches.
 */
typedef struct UI_ScreenType {
    const char *name;
    MoTechInsets borders;
    const UI_ScreenSlot *slots;
    size_t slot_count;
    uint32_t enter_cue, exit_cue, leave_cue, move_cue;
} UI_ScreenType;

/** The boot probe and the legal page: silent, as the cartridge boots. */
extern const UI_ScreenType UI_SCREEN_BOOT;
/** The title logo behind the press page: silent. */
extern const UI_ScreenType UI_SCREEN_BACKDROP;
/** The press any button page: silent, the press itself sounds the main menu's opening. */
extern const UI_ScreenType UI_SCREEN_PROMPT;
/** A page of rows on the rock. */
extern const UI_ScreenType UI_SCREEN_MENU;
/** The pause panel over a match: it opens in silence, and every other change sounds as on a page of rows. */
extern const UI_ScreenType UI_SCREEN_PAUSE;
/** A page on the steel console: a bay rail on each side of the glass. */
extern const UI_ScreenType UI_SCREEN_CONSOLE;
/** A question or a notice in the middle of the screen. */
extern const UI_ScreenType UI_SCREEN_DIALOG;
/** A full screen sweep over a page change. */
extern const UI_ScreenType UI_SCREEN_WIPE;

/**
 * Tests a declaration.
 * @param type The type.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a null type or name, a negative border, a slot with an unknown region, a
 * stretching or unknown policy, a size that is not above zero, counted slots that are missing, or a cue that is neither
 * silent nor the cartridge's cue of that change.
 */
[[nodiscard]] int UI_ScreenTypeCheck(const UI_ScreenType *type);

/**
 * Cuts the nine regions of a type on a surface.
 * @param type The type.
 * @param width The surface width.
 * @param height The surface height.
 * @param out Receives the regions in MoTechUiRegion order, unchanged on failure.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a type UI_ScreenTypeCheck refuses, a null out or a size that is not above
 * zero, or the refusal of the region layout.
 */
[[nodiscard]] int UI_ScreenTypeRegions(const UI_ScreenType *type, float width, float height,
                                       MoTechRect out[MOTECH_UI_REGION_COUNT]);

/**
 * The sound events a type never raises.
 * @param type A checked type.
 * @return The MWUI_EVENT_* sound bits whose cue is silent.
 */
unsigned UI_ScreenTypeMuted(const UI_ScreenType *type);

#ifdef __cplusplus
}
#endif

#endif
