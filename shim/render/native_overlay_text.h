/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef N64C_NATIVE_OVERLAY_TEXT_H
#define N64C_NATIVE_OVERLAY_TEXT_H

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The host's overlay text (the options screen and the in game console) for the game to draw in its own list, in the game's
 * canonical font, as every other native text of the frame. The boot frame loop sets it once per retrace. The game reads it
 * while it builds the frame's list and draws a panel, the lines and the selected line's highlight with native fills and
 * glyphs, so the overlay is one more native item of the list and no host window draw. Any thread may call these. There is
 * no fixed length: the text is held as long as it is. */

/* Whether the overlay is drawn in the list (the native menu switch is on). Off, the host draws the overlay in its window. */
bool n64c_native_overlay_text_wanted(void);

/* Sets the overlay: text of lines separated by newlines, the line to highlight (negative for none) and the largest text
 * scale the host asks for. NULL or an empty text takes the overlay away. */
void n64c_native_overlay_text_set(const char *text, int selected_line, int max_scale);

/* Copies the overlay into buf (at most cap bytes with the terminator) and returns its length in bytes, which a cap of 0
 * asks for alone. 0 when there is none. selected_line and max_scale may be NULL. */
size_t n64c_native_overlay_text_get(char *buf, size_t cap, int *selected_line, int *max_scale);

#ifdef __cplusplus
}
#endif

#endif
