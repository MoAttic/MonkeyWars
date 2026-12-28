/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The screen types. Each declares its 9 rect frame, its content slots and the family that names its sounds. Every
 * screen definition names one. Borders and content sizes are in the units of the 284 by 222 menu surface, so a wider or
 * taller window scales them evenly and never changes a shape.
 */
#ifndef UI_SCREEN_TYPE_H
#define UI_SCREEN_TYPE_H

#include <stddef.h>
#include <stdint.h>

#include "motech/ui_region.h"
#include "ui/menu_cues.h"

#ifdef __cplusplus
extern "C" {
#endif

/** One content slot of a screen type: the region that holds it and the policy and natural size of what it holds. */
typedef struct UI_ScreenSlot {
    const char *name;
    MoTechUiRegion region;
    MoTechUiRegionContent content;
} UI_ScreenSlot;

/**
 * A screen type.
 * @behavior Holds the frame borders, the slots and the page family of menu_cues.h.
 * @invariant Constant data. No slot stretches.
 */
typedef struct UI_ScreenType {
    const char *name;
    MoTechInsets borders;
    const UI_ScreenSlot *slots;
    size_t slot_count;
    MenuPage page;
    bool hushed; /* opening such a screen also silences the closing of what it replaces */
} UI_ScreenType;

/** The boot probe and the legal page: silent, as the cartridge boots. */
extern const UI_ScreenType UI_SCREEN_BOOT;
/** The title logo behind the press page: silent. */
extern const UI_ScreenType UI_SCREEN_BACKDROP;
/** The press any button page: silent, the press itself sounds the main menu's opening. */
extern const UI_ScreenType UI_SCREEN_PROMPT;
/** A page of rows on the rock. */
extern const UI_ScreenType UI_SCREEN_MENU;
/** A page of option rows, on the rock or in the console of a paused match. */
extern const UI_ScreenType UI_SCREEN_OPTIONS;
/** The results of a match. */
extern const UI_ScreenType UI_SCREEN_RESULTS;
/** The pause bay: rows over the match they stop. Its panel is simply there, so it comes and goes without a sound. */
extern const UI_ScreenType UI_SCREEN_PAUSE;
/** A page on the steel console: a bay rail on each side of the glass. */
extern const UI_ScreenType UI_SCREEN_CONSOLE;
/** The console of the bot configuration. */
extern const UI_ScreenType UI_SCREEN_BOTS;
/** The console of character select. */
extern const UI_ScreenType UI_SCREEN_FIGHTERS;
/** The console of equipment select. */
extern const UI_ScreenType UI_SCREEN_RACKS;
/** The console of a map of places: the arenas and the trials. */
extern const UI_ScreenType UI_SCREEN_MAP;
/** The console of the badges. */
extern const UI_ScreenType UI_SCREEN_MEDALS;
/** A question or a notice in the middle of the screen. */
extern const UI_ScreenType UI_SCREEN_DIALOG;
/** The match start notice: it arrives with no menu sound, and leaving it sounds as a dialog does. */
extern const UI_ScreenType UI_SCREEN_NOTICE;
/** A full screen sweep over a page change. */
extern const UI_ScreenType UI_SCREEN_WIPE;

/**
 * Tests a declaration.
 * @param type The type.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a null type or name, a negative border, a slot with an unknown region, a
 * stretching or unknown policy, a size that is not above zero, counted slots that are missing, or an unknown page
 * family.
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

#ifdef __cplusplus
}
#endif

#endif
