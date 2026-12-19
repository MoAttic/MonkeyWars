/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The host side of the in game console (code/ui/n64c_console.h): turns SDL keyboard events into console keys and typed
 * text. The grave accent key (the key under Escape, the tilde key) opens and closes the console, Escape closes it,
 * and while it is open every key down and typed character goes to it instead of the game. */
#ifndef RAGE_CONSOLE_INPUT_H
#define RAGE_CONSOLE_INPUT_H
#include <SDL3/SDL.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Offers an SDL event. Answers nonzero when the console took it (a key down or typed text while open, or the toggle key).
 * Key ups, the mouse and the pads are never taken. This is the function n64c_input_set_console_offer takes. */
int ConsoleInput_Offer(const SDL_Event *event);

#ifdef __cplusplus
}
#endif
#endif
