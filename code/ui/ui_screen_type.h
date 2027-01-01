/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The screen types. Each declares its 9 rect frame, its content slots, how it comes and goes and what it sounds. Every
 * screen definition names one. Borders and content sizes are in the units of the 284 by 222 menu surface, so a wider or
 * taller window scales them evenly and never changes a shape.
 */
#ifndef UI_SCREEN_TYPE_H
#define UI_SCREEN_TYPE_H

#include <stddef.h>
#include <stdint.h>

#include "motech/ui_region.h"
#include "ui/menu_transition.h"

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
 * @behavior Holds the frame borders, the slots, the animation of each way and the sound of everything the screen does. A sound
 *           left out is silence.
 * @invariant Constant data. No slot stretches. Both animations move one kind of frame.
 */
typedef struct UI_ScreenType {
    const char *name;
    MoTechInsets borders;
    const UI_ScreenSlot *slots;
    size_t slot_count;
    const MenuAnim *in_anim;
    const MenuAnim *out_anim;
    MenuSound in_sound;   /* it starts in */
    MenuSound land_sound; /* its doors have shut */
    MenuSound out_sound;  /* it starts out */
    MenuSound move_sound; /* its cursor moves. A row that is pressed has no sound of its own: what it brings about sounds */
    MenuSound turn_sound; /* a row turns */
    MenuSound strap_sound; /* its strap is pressed */
} UI_ScreenType;

/** The boot probe and the legal page: silent, as the cartridge boots. */
extern const UI_ScreenType UI_SCREEN_BOOT;
/** The title logo behind the press page: silent. */
extern const UI_ScreenType UI_SCREEN_BACKDROP;
/** The press any button page: silent, the press itself sounds the main menu's opening. */
extern const UI_ScreenType UI_SCREEN_PROMPT;
/** A page of rows on the rock. */
extern const UI_ScreenType UI_SCREEN_MENU;
/** The main menu, whose glass has a motion of its own. */
extern const UI_ScreenType UI_SCREEN_MAIN;
/** A page of option rows on the rock. */
extern const UI_ScreenType UI_SCREEN_OPTIONS;
/** The same page in the console of a paused match. Its panels follow the whoosh in silence. */
extern const UI_ScreenType UI_SCREEN_OPTIONS_STEEL;
/** The results of a match. */
extern const UI_ScreenType UI_SCREEN_RESULTS;
/** The pause bay: rows over the match they stop. Its panel is simply there, so it comes and goes without a sound. */
extern const UI_ScreenType UI_SCREEN_PAUSE;
/** A question of the pause bay, as still and as silent. */
extern const UI_ScreenType UI_SCREEN_PAUSE_DIALOG;
/** A page on the steel console: a bay rail on each side of the glass. */
extern const UI_ScreenType UI_SCREEN_CONSOLE;
/** The console of character select. */
extern const UI_ScreenType UI_SCREEN_FIGHTERS;
/** The console of equipment select. */
extern const UI_ScreenType UI_SCREEN_RACKS;
/** The console of a map of places: the arenas and the trials. */
extern const UI_ScreenType UI_SCREEN_MAP;
/** The console of the badges. */
extern const UI_ScreenType UI_SCREEN_MEDALS;
/** CAREER STATS, whose strap shows the next player. It has no cursor and no row that turns. */
extern const UI_ScreenType UI_SCREEN_CAREER;
/** A question or a notice in the middle of the screen. */
extern const UI_ScreenType UI_SCREEN_DIALOG;
/** The match start notice, in the console of the page that opened it: it arrives as its frame does and departs with the whoosh. */
extern const UI_ScreenType UI_SCREEN_NOTICE_STEEL;
/** A full screen sweep over a page change. The game sounds its whoosh as it starts the sweep. */
extern const UI_ScreenType UI_SCREEN_COVER;

/** What a match says over the view of one player. The game tells how far it is in, and it makes no sound of its own. */
extern const UI_ScreenType UI_SCREEN_OVERLAY;

/**
 * Tests a declaration.
 * @param type The type.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a null type or name, a negative border, a slot with an unknown region, a
 * stretching or unknown policy, a size that is not above zero, counted slots that are missing, a missing animation or two
 * that move different frames.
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
