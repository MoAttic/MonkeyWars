/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Layer 1: the SDL side of the in game console (code/sys/n64/console_input.h) with built events and no window. */
#include "sys/n64/console_input.h"
#include "ui/n64c_console.h"
#include "sys/sys_public.h"
#include "../test_check.h"
#include <stdlib.h>
#include <string.h>

void Sys_Log(const char *message) { (void)message; }
void Sys_Free(void *memory) { free(memory); }
void *Sys_LoadFile(const char *path, size_t maximum, size_t *size) {
    (void)path;
    (void)maximum;
    *size = 0;
    return NULL;
}
bool Sys_ReadFile(const char *path, void *buffer, size_t capacity, size_t *size) {
    (void)path;
    (void)buffer;
    (void)capacity;
    *size = 0;
    return false;
}
bool Sys_WriteFile(const char *path, const void *buffer, size_t size) {
    (void)path;
    (void)buffer;
    (void)size;
    return false;
}

static Com_Context common;
static char heard[64];
static void hear_command(void *context, const Com_Command *command) {
    (void)context;
    snprintf(heard, sizeof heard, "%s", command->argc > 1 ? command->argv[1] : "");
}
static void execute(void *context) {
    Com_Context *c = context;
    Com_CommandExecute(&c->commands, SIZE_MAX);
}

static SDL_Event key_event(SDL_EventType type, SDL_Keycode key, SDL_Scancode scancode, SDL_Keymod mod, bool repeat) {
    SDL_Event event;
    memset(&event, 0, sizeof event);
    event.type = type;
    event.key.key = key;
    event.key.scancode = scancode;
    event.key.mod = mod;
    event.key.repeat = repeat;
    return event;
}
static int press(SDL_Keycode key, SDL_Scancode scancode) {
    SDL_Event event = key_event(SDL_EVENT_KEY_DOWN, key, scancode, SDL_KMOD_NONE, false);
    return ConsoleInput_Offer(&event);
}
static int text(const char *typed) {
    SDL_Event event;
    memset(&event, 0, sizeof event);
    event.type = SDL_EVENT_TEXT_INPUT;
    event.text.text = typed;
    return ConsoleInput_Offer(&event);
}

int main(void) {
    Test_Check(Com_CommandRegister(&common.commands, "hear", hear_command, NULL), "register hear");
    Test_Check(n64c_console_attach(&common, execute, &common), "attach");

    /* Closed: nothing is taken but the toggle key. */
    Test_Check(!press(SDLK_A, SDL_SCANCODE_A) && !press(SDLK_RETURN, SDL_SCANCODE_RETURN) &&
                   !press(SDLK_ESCAPE, SDL_SCANCODE_ESCAPE) && !text("a"),
               "a closed console takes no keys and no text");
    SDL_Event up = key_event(SDL_EVENT_KEY_UP, SDLK_GRAVE, SDL_SCANCODE_GRAVE, SDL_KMOD_NONE, false);
    Test_Check(!ConsoleInput_Offer(&up), "a key up is never taken");
    SDL_Event ctrl_grave = key_event(SDL_EVENT_KEY_DOWN, SDLK_GRAVE, SDL_SCANCODE_GRAVE, SDL_KMOD_LCTRL, false);
    Test_Check(!ConsoleInput_Offer(&ctrl_grave) && !n64c_console_is_open(), "Ctrl with the key is not the toggle");

    Test_Check(press(SDLK_GRAVE, SDL_SCANCODE_GRAVE) && n64c_console_is_open(), "the grave key opens it");
    SDL_Event repeat = key_event(SDL_EVENT_KEY_DOWN, SDLK_GRAVE, SDL_SCANCODE_GRAVE, SDL_KMOD_NONE, true);
    Test_Check(ConsoleInput_Offer(&repeat) && n64c_console_is_open(), "a held toggle key does not flicker it");
    Test_Check(text("`") && text("~") && !n64c_console_input()[0], "the toggle key's own character is not typed");
    Test_Check(text("hear ") && text("this") && !strcmp(n64c_console_input(), "hear this"), "typed text reaches the line");
    Test_Check(press(SDLK_LEFT, SDL_SCANCODE_LEFT) && press(SDLK_BACKSPACE, SDL_SCANCODE_BACKSPACE) &&
                   !strcmp(n64c_console_input(), "hear ths") && n64c_console_caret() == 7,
               "arrows and backspace edit it");
    Test_Check(press(SDLK_HOME, SDL_SCANCODE_HOME) && n64c_console_caret() == 0 && press(SDLK_END, SDL_SCANCODE_END) &&
                   n64c_console_caret() == 8 && press(SDLK_DELETE, SDL_SCANCODE_DELETE),
               "home, end and delete");
    Test_Check(press(SDLK_A, SDL_SCANCODE_A) && !strcmp(n64c_console_input(), "hear ths"),
               "a key that is not an edit is taken, and its character arrives as text");
    SDL_Event clear = key_event(SDL_EVENT_KEY_DOWN, SDLK_U, SDL_SCANCODE_U, SDL_KMOD_LCTRL, false);
    Test_Check(ConsoleInput_Offer(&clear) && !n64c_console_input()[0], "Ctrl+U clears the line");
    Test_Check(text("hear one") && press(SDLK_RETURN, SDL_SCANCODE_RETURN) && !strcmp(heard, "one"), "Enter runs the line");
    Test_Check(text("hear two") && press(SDLK_KP_ENTER, SDL_SCANCODE_KP_ENTER) && !strcmp(heard, "two"), "keypad Enter too");
    Test_Check(text("hear three"), "type a line");
    SDL_Event held_enter = key_event(SDL_EVENT_KEY_DOWN, SDLK_RETURN, SDL_SCANCODE_RETURN, SDL_KMOD_NONE, true);
    Test_Check(ConsoleInput_Offer(&held_enter) && strcmp(heard, "three"), "a held Enter does not run the line again");
    Test_Check(press(SDLK_UP, SDL_SCANCODE_UP) && !strcmp(n64c_console_input(), "hear two"), "up is the history");
    Test_Check(press(SDLK_TAB, SDL_SCANCODE_TAB) && press(SDLK_PAGEUP, SDL_SCANCODE_PAGEUP) &&
                   press(SDLK_PAGEDOWN, SDL_SCANCODE_PAGEDOWN) && press(SDLK_DOWN, SDL_SCANCODE_DOWN),
               "tab, the page keys and down are taken");
    Test_Check(!ConsoleInput_Offer(&up), "key ups still go to the game");
    SDL_Event motion;
    memset(&motion, 0, sizeof motion);
    motion.type = SDL_EVENT_MOUSE_MOTION;
    Test_Check(!ConsoleInput_Offer(&motion), "the mouse is never taken");
    Test_Check(press(SDLK_ESCAPE, SDL_SCANCODE_ESCAPE) && !n64c_console_is_open(), "Escape closes it");
    Test_Check(!press(SDLK_A, SDL_SCANCODE_A) && !text("a"), "and the game has its keys back");
    Test_Check(press(SDLK_GRAVE, SDL_SCANCODE_GRAVE) && n64c_console_is_open() &&
                   press(SDLK_GRAVE, SDL_SCANCODE_GRAVE) && !n64c_console_is_open(),
               "the grave key toggles both ways");
    n64c_console_detach();
    Com_CommandBufferFree(&common.commands);
    return 0;
}
