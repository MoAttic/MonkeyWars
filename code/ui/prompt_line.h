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
 * Writes the name of the input Player 1 confirms with, quoted, and the noun of that input: "'ENTER' KEY",
 * "'MOUSE 1' BUTTON" or "'B' BUTTON". The keyboard family reads the first key the config binds to the confirm menu
 * action. A pad family reads the button its seat layout presses for confirm.
 * @param out Receives the words, PROMPT_LINE_BYTES is enough.
 * @param capacity Size of out.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND with out holding "NO KEY BOUND TO CONFIRM" when the keyboard binds nothing to
 *         confirm, MOTECH_ERR_INVALID for a missing buffer or one too short, or the status the seat family read
 *         returned.
 */
int prompt_confirm_input(char *out, size_t capacity);

/**
 * Writes "PRESS THE <input>" of prompt_confirm_input: "PRESS THE 'ENTER' KEY" for a keyboard bound to Enter.
 * @param out Receives the line, PROMPT_LINE_BYTES is enough.
 * @param capacity Size of out.
 * @return The status of prompt_confirm_input, with out holding the line the player should read for MOTECH_OK and
 *         MOTECH_ERR_NOT_FOUND.
 */
int prompt_press_confirm(char *out, size_t capacity);

#ifdef __cplusplus
}
#endif

#endif
