/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The line of a menu that tells the player which input confirms, built from what Player 1 plays on. The
 * cartridge's strings name the A button in fixed words; the menu never draws them, it asks this module, so a key
 * rebind and a pad of any family read live the next time the line is drawn.
 */
#ifndef UI_PROMPT_LINE_H
#define UI_PROMPT_LINE_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Room that holds any line of this module, its end mark included. */
enum { PROMPT_LINE_BYTES = 64 };

/**
 * Writes the input Player 1 confirms with as an inline keycap (MWUI_CAP_MARK around the image key of its steel cap) and
 * the noun of that input: the cap "cap/kb_enter" and KEY, "cap/mouse_left" and BUTTON or "cap/switch_b" and BUTTON. The
 * keyboard family reads the first key the config binds to the confirm menu action. A pad family reads the button its seat
 * layout presses for confirm. The steel cap pack must be loaded.
 * @param out Receives the words, PROMPT_LINE_BYTES is enough.
 * @param capacity Size of out.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND with out holding "NO KEY BOUND TO CONFIRM" when the keyboard binds nothing to
 *         confirm, MOTECH_ERR_INVALID for a missing buffer or one too short, or the status the seat family read
 *         returned.
 */
int prompt_confirm_input(char *out, size_t capacity);

/**
 * Writes "PRESS THE <input>" of prompt_confirm_input: PRESS THE, the Enter keycap and KEY for a keyboard bound to Enter.
 * @param out Receives the line, PROMPT_LINE_BYTES is enough.
 * @param capacity Size of out.
 * @return The status of prompt_confirm_input, with out holding the line the player should read for MOTECH_OK and
 *         MOTECH_ERR_NOT_FOUND.
 */
int prompt_press_confirm(char *out, size_t capacity);

/**
 * Writes the inline keycap of the input Player 1 confirms with, with no words.
 * @param out Receives the line, PROMPT_LINE_BYTES is enough.
 * @param capacity Size of out.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND with an empty line for a keyboard with nothing bound to confirm, MOTECH_ERR_INVALID
 *         for a missing buffer or a line that does not fit, or the status the seat family read returned.
 */
int prompt_confirm_cap(char *out, size_t capacity);

/**
 * Writes the words on the strap of a console page and the inline keycap of the input that presses it: the first key the
 * config binds to the options menu action, or on a pad family the first pad button it binds to it.
 * @param words The words of the strap.
 * @param out Receives the line, PROMPT_LINE_BYTES is enough.
 * @param capacity Size of out.
 * @return MOTECH_OK, also with nothing bound to the action, whose line holds the words alone,
 *         MOTECH_ERR_INVALID for a missing argument or a line that does not fit, or the status the seat family read returned.
 */
int prompt_strap(const char *words, char *out, size_t capacity);

/**
 * Writes one of the two lines that say how to turn through the choices of a page: "PRESS" with the keycap of the key or pad
 * button bound to the menu's left and then "OR" with the one bound to its right. An action with no such input reads "LEFT" or
 * "RIGHT" for its cap. The cartridge's own pad alone reads "MOVE STICK" and then "< OR >".
 * @param right 0 for the first line, else the second.
 * @param out Receives the line, PROMPT_LINE_BYTES is enough.
 * @param capacity Size of out.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a missing buffer or a line that does not fit, or the status the seat family read
 *         returned.
 */
int prompt_turn(int right, char *out, size_t capacity);

#ifdef __cplusplus
}
#endif

#endif
