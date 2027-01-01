/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Prepack screen: the full window screen shown before a game pack exists. It asks the player to install the game,
 * or tells that the game data is newer or that a ROM cannot be used, and it offers one or two buttons. All text is left
 * aligned. Every pixel is
 * drawn at the native size of the window with the built in MoTech signed distance field font, so text stays sharp at
 * 1080p and 4K. Keyboard, mouse and gamepad all work. The frame renderer and the input mapping are plain functions
 * with no window, so tests run them directly.
 */
#ifndef SYS_PREPACK_H
#define SYS_PREPACK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <SDL3/SDL.h>

#include "motech/font.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The text of one screen. Every string is printable ASCII (see Sys_PrepackAscii) and the strings may be null except
 * primary, and title on a card. With install set the
 * screen is the install screen: title, body, the button, then list_title over two columns whose lines pair up, detail and
 * aside, then notice. */
typedef struct SysPrepackScreen {
    const char *title;     /* one heading line, wrapped when the window is narrow */
    const char *body;      /* the explanation, a newline starts a new paragraph */
    const char *detail;    /* a path or command shown below the body in a quieter tone */
    const char *list_title; /* install screen: the heading of its two columns */
    const char *aside;      /* install screen: the second column, a line for each line of detail */
    const char *notice;    /* a warning line, such as why a ROM was rejected */
    const char *primary;   /* label of the first button, required */
    const char *secondary; /* label of the second button, null for a single button screen */
    const char *hint;      /* the line of input hints under the buttons */
    bool error;            /* true tints the accent rule ember instead of gold */
    bool install;          /* true draws the install screen on a flat dark ground: no title, rule or ornament */
} SysPrepackScreen;

/** A pixel rectangle. */
typedef struct SysPrepackRect {
    int x, y, w, h;
} SysPrepackRect;

/** What one rendered frame holds. */
typedef struct SysPrepackFrame {
    SysPrepackRect button[2]; /* the hit areas, button[1] is empty for a single button screen */
    size_t button_count;
    size_t glyphs_expected;   /* the characters with ink in every string of the screen */
    size_t glyphs_drawn;      /* the quads laid out and drawn */
} SysPrepackFrame;

/** The state the input mapping keeps between events. */
typedef struct SysPrepackInput {
    int focus;          /* the button the keyboard or gamepad would activate */
    int hover;          /* the button under the cursor, -1 for none */
    bool axis_latched;  /* a stick push already moved the focus */
} SysPrepackInput;

/** What an event asks for. */
typedef enum SysPrepackAction {
    SYS_PREPACK_NONE = 0,
    SYS_PREPACK_REDRAW,
    SYS_PREPACK_PRIMARY,
    SYS_PREPACK_SECONDARY,
    SYS_PREPACK_CANCEL,
} SysPrepackAction;

/**
 * Copies a string for display. A byte outside printable ASCII becomes '?', a tab or carriage return becomes a space, a
 * line feed stays as a paragraph break and the result is cut at the capacity. The font holds printable ASCII only, so a path with other characters is shown with a
 * question mark in place of each such byte.
 */
void Sys_PrepackAscii(char *out, size_t cap, const char *text);

/**
 * Turns a distance field sample into pixel coverage.
 * @param sample The atlas value, 128 is the glyph edge.
 * @param range Screen pixels from the edge to the end of the field, from motech_font_sdf_range.
 * @return Coverage 0..1 with an antialiasing ramp one screen pixel wide centered on the edge.
 */
float Sys_PrepackSdfAlpha(float sample, float range);

/**
 * The coverage of one point of a laid out glyph.
 * @param quad The glyph from motech_font_layout.
 * @param x Target x, a pixel centre lies at a half.
 * @param y Target y, a pixel centre lies at a half.
 * @param range Screen pixels from the edge to the end of the field, from motech_font_sdf_range.
 * @return Coverage 0..1, and 0 outside the quad.
 */
float Sys_PrepackGlyphCoverage(const MoTechFontQuad *quad, float x, float y, float range);

/**
 * Draws one frame at the given pixel size into rgba (width * height * 4 bytes, rows top down).
 * @return False with a cause in err when a string holds a byte the font lacks, a laid out string loses a glyph, or the
 * size is zero. Nothing is substituted.
 */
bool Sys_PrepackRender(uint8_t *rgba, uint32_t width, uint32_t height, const SysPrepackScreen *screen,
                       const SysPrepackInput *input, SysPrepackFrame *frame, char *err, size_t err_cap);

/** Returns the button under a pixel, or -1. */
int Sys_PrepackHit(const SysPrepackFrame *frame, float x, float y);

/**
 * Maps one SDL event to an action and updates the input state.
 * @param pixel_scale_x Window pixels per cursor unit horizontally.
 * @param pixel_scale_y Window pixels per cursor unit vertically.
 */
SysPrepackAction Sys_PrepackEvent(const SDL_Event *event, const SysPrepackFrame *frame, SysPrepackInput *input,
                                  float pixel_scale_x, float pixel_scale_y);

/**
 * Shows the screen and waits for a button, a key, a gamepad button or the window close.
 * It draws into the game window when one is open and into a window of its own otherwise.
 * @return SYS_PREPACK_PRIMARY, SYS_PREPACK_SECONDARY or SYS_PREPACK_CANCEL, and SYS_PREPACK_NONE when no display could
 * open, after saying why on stderr.
 */
SysPrepackAction Sys_PrepackShow(const SysPrepackScreen *screen);

/**
 * Waits for a press of any key, mouse button, gamepad button or touch. What was pressed before the call does not count.
 * @param draw Draws the picture that waits, ten times a second and after every press that is none.
 * @return True for a press, false when the window is closed or the run is told to end.
 */
bool Sys_PrepackWaitPress(void (*draw)(void));

/** Shows a single button notice. Returns false when no display could open. */
bool Sys_PrepackNotice(const char *title, const char *text, bool error);

#ifdef __cplusplus
}
#endif

#endif
