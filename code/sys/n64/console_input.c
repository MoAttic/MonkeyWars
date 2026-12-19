/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "console_input.h"
#include "../../ui/n64c_console.h"
#include <string.h>

/* Typed text goes through SDL's text input, so the keyboard layout and the shift state make the characters. It is on only
 * while the console is open, so the game's own keys never raise an on screen keyboard. */
static void text_input(const SDL_Event *event, bool on)
{
    SDL_Window *window = SDL_GetWindowFromID(event->key.windowID);
    if (!window) return;
    if (on) (void)SDL_StartTextInput(window);
    else (void)SDL_StopTextInput(window);
}

int ConsoleInput_Offer(const SDL_Event *event)
{
    if (event->type == SDL_EVENT_TEXT_INPUT) {
        if (!n64c_console_is_open()) return 0;
        /* The toggle key types its own character too. */
        if (!strcmp(event->text.text, "`") || !strcmp(event->text.text, "~")) return 1;
        n64c_console_type(event->text.text);
        return 1;
    }
    if (event->type != SDL_EVENT_KEY_DOWN) return 0;
    const SDL_Keycode key = event->key.key;
    const bool control = (event->key.mod & SDL_KMOD_CTRL) != 0;
    const bool toggle = event->key.scancode == SDL_SCANCODE_GRAVE && !(event->key.mod & (SDL_KMOD_CTRL | SDL_KMOD_ALT));
    if (toggle) {
        if (event->key.repeat) return n64c_console_is_open();
        n64c_console_toggle();
        text_input(event, n64c_console_is_open());
        return 1;
    }
    if (!n64c_console_is_open()) return 0;
    if (key == SDLK_ESCAPE) {
        if (!event->key.repeat) {
            n64c_console_set_open(false);
            text_input(event, false);
        }
        return 1;
    }
    if (control && key == SDLK_U) {
        n64c_console_key(N64C_CONSOLE_KEY_CLEAR_LINE);
        return 1;
    }
    if (control && key == SDLK_V) {
        char *clipboard = SDL_GetClipboardText();
        if (clipboard) {
            n64c_console_type(clipboard);
            SDL_free(clipboard);
        }
        return 1;
    }
    switch (key) {
    case SDLK_BACKSPACE: n64c_console_key(N64C_CONSOLE_KEY_BACKSPACE); break;
    case SDLK_DELETE: n64c_console_key(N64C_CONSOLE_KEY_DELETE); break;
    case SDLK_LEFT: n64c_console_key(N64C_CONSOLE_KEY_LEFT); break;
    case SDLK_RIGHT: n64c_console_key(N64C_CONSOLE_KEY_RIGHT); break;
    case SDLK_HOME: n64c_console_key(N64C_CONSOLE_KEY_HOME); break;
    case SDLK_END: n64c_console_key(N64C_CONSOLE_KEY_END); break;
    case SDLK_UP: n64c_console_key(N64C_CONSOLE_KEY_UP); break;
    case SDLK_DOWN: n64c_console_key(N64C_CONSOLE_KEY_DOWN); break;
    case SDLK_PAGEUP: n64c_console_key(N64C_CONSOLE_KEY_PAGE_UP); break;
    case SDLK_PAGEDOWN: n64c_console_key(N64C_CONSOLE_KEY_PAGE_DOWN); break;
    case SDLK_TAB: n64c_console_key(N64C_CONSOLE_KEY_TAB); break;
    case SDLK_RETURN:
    case SDLK_KP_ENTER:
        if (!event->key.repeat) n64c_console_key(N64C_CONSOLE_KEY_ENTER); /* a held Enter runs the line once */
        break;
    default: break; /* every other key is taken: typed characters arrive as text input */
    }
    return 1;
}
