/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module SDL text input of the Input plugin over a faked window: the console and a tapped name entry start it, and what an
 * on screen or physical keyboard sends then reaches the name once.
 */
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_scancode.h>
#include <SDL3/SDL_stdinc.h>
#include <SDL3/SDL_video.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "in_life.h"
#include "in_plugin.h"
#include "in_sdl.h"
#include "in_test_support.h"
#include "ui/name_entry.h"

static SDL_Window *const newest = (SDL_Window *)(uintptr_t)16; /* never touched: every call that takes a window is a fake */
static SDL_Window *const primary = (SDL_Window *)(uintptr_t)8;
static SDL_Window *const focused = (SDL_Window *)(uintptr_t)24;
static SDL_Window *focus;
static SDL_Window *active;
static SDL_Window *stopped;
static int windows_open, starts, stops;

/* The linker option --wrap sends each SDL call to the symbol in the quotes, so every fake takes that symbol. */
SDL_Window *Fake_GetKeyboardFocus(void) __asm__("__wrap_SDL_GetKeyboardFocus");
SDL_Window **Fake_GetWindows(int *count) __asm__("__wrap_SDL_GetWindows");
bool Fake_StartTextInput(SDL_Window *window) __asm__("__wrap_SDL_StartTextInput");
bool Fake_StopTextInput(SDL_Window *window) __asm__("__wrap_SDL_StopTextInput");
bool Fake_TextInputActive(SDL_Window *window) __asm__("__wrap_SDL_TextInputActive");

/**
 * Stands in for the focus of SDL.
 * @return The focused window of the test.
 */
SDL_Window *Fake_GetKeyboardFocus(void)
{
    return focus;
}

/**
 * Stands in for the window list of SDL, newest first.
 * @param count Receives the number of windows.
 * @return The list, which the caller frees with SDL_free.
 */
SDL_Window **Fake_GetWindows(int *count)
{
    SDL_Window **list = (SDL_Window **)SDL_calloc(3, sizeof(SDL_Window *));
    TEST_CHECK(list != nullptr);
    if (windows_open == 2) {
        list[0] = newest;
        list[1] = primary;
    }
    *count = windows_open;
    return list;
}

/**
 * Stands in for the start of text input.
 * @param window The window.
 * @return True.
 */
bool Fake_StartTextInput(SDL_Window *window)
{
    TEST_CHECK(window != nullptr);
    active = window;
    ++starts;
    return true;
}

/**
 * Stands in for the end of text input.
 * @param window The window.
 * @return True.
 */
bool Fake_StopTextInput(SDL_Window *window)
{
    TEST_CHECK(window != nullptr);
    stopped = window;
    active = nullptr;
    ++stops;
    return true;
}

/**
 * Stands in for the text input state of a window.
 * @param window The window.
 * @return True while text input is on for it.
 */
bool Fake_TextInputActive(SDL_Window *window)
{
    return window != nullptr && window == active;
}

/**
 * Takes typed keys into the real name entry, as the program does.
 * @param key What the key types.
 * @param ch Its character.
 * @return True when the entry took it.
 */
static bool take(IN_TypedKey key, int ch)
{
    static const int kinds[] = {[IN_TYPED_CHAR] = NAME_KEY_CHAR,
                                [IN_TYPED_BACKSPACE] = UI_NAME_KEY_BACKSPACE,
                                [IN_TYPED_CONFIRM] = NAME_KEY_CONFIRM,
                                [IN_TYPED_CANCEL] = UI_NAME_KEY_CANCEL};
    return name_entry_offer(kinds[key], ch) != 0;
}

/**
 * Puts the name page of the first player up or takes it down.
 * @param up True to put it up.
 */
static void name_page(bool up)
{
    name_entry_set_active(up ? 1u : 0u);
    name_entry_tick(up ? 0 : -1);
}

/**
 * Opens or closes the console.
 * @param open True to open it.
 */
static void console(bool open)
{
    motech_console_set_open(motech_engine_console(InTest_Engine()), open);
}

/**
 * Presses and lets go of a key.
 * @param scancode The key.
 * @param code What it types in the player's layout.
 */
static void key(int scancode, SDL_Keycode code)
{
    SDL_Event event = {.key = {.type = SDL_EVENT_KEY_DOWN, .scancode = (SDL_Scancode)scancode, .key = code, .down = true}};
    IN_SdlEvent(&event);
    event.key.type = SDL_EVENT_KEY_UP;
    event.key.down = false;
    IN_SdlEvent(&event);
}

/**
 * Sends text as SDL delivers it.
 * @param typed The text in UTF-8.
 */
static void text(const char *typed)
{
    SDL_Event event = {0};
    event.type = SDL_EVENT_TEXT_INPUT;
    event.text.text = typed;
    IN_SdlEvent(&event);
}

/**
 * Touches the screen with one finger.
 */
static void tap(void)
{
    SDL_Event event = {0};
    event.type = SDL_EVENT_FINGER_DOWN;
    IN_SdlEvent(&event);
    event.type = SDL_EVENT_FINGER_UP;
    IN_SdlEvent(&event);
}

/**
 * Checks the next key queued for the first player.
 * @param kind Its expected kind.
 * @param ch Its expected character.
 */
static void taken(int kind, int ch)
{
    NameKey got;
    TEST_CHECK(name_entry_take(0, &got) == 1 && got.kind == kind && got.ch == ch);
}

/**
 * Checks that no key is queued for the first player.
 */
static void nothing_taken(void)
{
    NameKey got;
    TEST_CHECK(name_entry_take(0, &got) == 0);
}

/**
 * Checks the pending line of the console and its cursor.
 * @param line The expected line.
 * @param cursor The expected cursor.
 */
static void pending(const char *line, size_t cursor)
{
    const MoTechConsole *c = motech_engine_console(InTest_Engine());
    TEST_CHECK(strcmp(motech_console_input_line(c), line) == 0);
    TEST_CHECK(motech_console_input_cursor(c) == cursor);
}

/**
 * A name entry comes up with the keyboard closed, where a physical keyboard still types, and only a tap on it opens text
 * input. With no keyboard focus, as under touch on Android, that goes to the primary window, and with no window at all it
 * waits for one.
 */
static void name_entry_opens_on_a_tap_alone(void)
{
    tap(); /* a screen one cannot type on */
    (void)InTest_Frame();
    name_page(true);
    (void)InTest_Frame();
    TEST_CHECK(starts == 0);
    key(SDL_SCANCODE_W, SDLK_W);
    taken(NAME_KEY_CHAR, 'W');
    tap();
    (void)InTest_Frame();
    TEST_CHECK(starts == 0);
    windows_open = 2;
    (void)InTest_Frame();
    (void)InTest_Frame();
    TEST_CHECK(starts == 1 && active == primary);
    name_page(false);
    (void)InTest_Frame();
    (void)InTest_Frame();
    TEST_CHECK(stops == 1 && stopped == primary && active == nullptr);
    tap(); /* a screen one cannot type on */
    (void)InTest_Frame();
    focus = focused;
    name_page(true);
    (void)InTest_Frame();
    TEST_CHECK(starts == 1);
    tap();
    (void)InTest_Frame();
    TEST_CHECK(starts == 2 && active == focused);
    name_page(false);
    (void)InTest_Frame();
    TEST_CHECK(stops == 2 && active == nullptr);
}

/**
 * The console opens text input at once, also over a name entry, and takes the text. Closing it closes the keyboard unless
 * the name entry under it was tapped.
 */
static void console_and_name_entry_overlap(void)
{
    const int started = starts, ended = stops;
    name_page(true);
    console(true);
    (void)InTest_Frame();
    TEST_CHECK(starts == started + 1 && active == focused);
    text("map");
    key(SDL_SCANCODE_BACKSPACE, SDLK_BACKSPACE);
    (void)InTest_Frame();
    nothing_taken();
    TEST_CHECK(strcmp(motech_console_input_line(motech_engine_console(InTest_Engine())), "ma") == 0);
    tap(); /* it raises the keyboard of the console and does not count for the name entry */
    console(false);
    (void)InTest_Frame();
    TEST_CHECK(stops == ended + 1 && active == nullptr);
    tap();
    (void)InTest_Frame();
    console(true);
    (void)InTest_Frame();
    console(false);
    (void)InTest_Frame();
    TEST_CHECK(stops == ended + 1 && active == focused);
    console(true);
    name_page(false);
    (void)InTest_Frame();
    TEST_CHECK(stops == ended + 1);
    console(false);
    (void)InTest_Frame();
    TEST_CHECK(stops == ended + 2 && active == nullptr);
}

/**
 * Turns the wheel.
 * @param notches The travel, up is positive.
 */
static void wheel(float notches)
{
    SDL_Event event = {0};
    event.type = SDL_EVENT_MOUSE_WHEEL;
    event.wheel.y = notches;
    IN_SdlEvent(&event);
}

/**
 * The keys of an open console edit its line, recall its history and scroll its log in the order they come, also within one
 * frame. A held key repeats and Enter does not.
 */
static void console_keys(void)
{
    MoTechConsole *c = motech_engine_console(InTest_Engine());
    motech_console_log_clear(c);
    console(true);
    (void)InTest_Frame();
    text("echo oe");
    key(SDL_SCANCODE_LEFT, SDLK_LEFT);
    text("n");
    pending("echo one", 7);
    key(SDL_SCANCODE_RETURN, SDLK_RETURN);
    text("echo two");
    key(SDL_SCANCODE_KP_ENTER, SDLK_KP_ENTER);
    TEST_CHECK(motech_console_log_count(c) == 4 && strcmp(motech_console_log_line(c, 0), "> echo one") == 0 &&
               strcmp(motech_console_log_line(c, 1), "one") == 0 && strcmp(motech_console_log_line(c, 3), "two") == 0);

    text("draft");
    key(SDL_SCANCODE_UP, SDLK_UP);
    pending("echo two", 8);
    key(SDL_SCANCODE_UP, SDLK_UP);
    pending("echo one", 8);
    key(SDL_SCANCODE_DOWN, SDLK_DOWN);
    key(SDL_SCANCODE_DOWN, SDLK_DOWN);
    pending("draft", 5);
    key(SDL_SCANCODE_HOME, SDLK_HOME);
    key(SDL_SCANCODE_DELETE, SDLK_DELETE);
    pending("raft", 0);
    key(SDL_SCANCODE_RIGHT, SDLK_RIGHT);
    key(SDL_SCANCODE_BACKSPACE, SDLK_BACKSPACE);
    pending("aft", 0);
    key(SDL_SCANCODE_END, SDLK_END);
    pending("aft", 3);

    SDL_Event held = {.key = {.type = SDL_EVENT_KEY_DOWN, .scancode = SDL_SCANCODE_BACKSPACE, .down = true, .repeat = true}};
    IN_SdlEvent(&held);
    pending("af", 2);
    held.key.scancode = SDL_SCANCODE_RETURN;
    IN_SdlEvent(&held);
    pending("af", 2);
    held.key.scancode = SDL_SCANCODE_GRAVE; /* a held toggle key does not close the console again */
    IN_SdlEvent(&held);
    (void)InTest_Frame();
    TEST_CHECK(motech_console_is_open(c));

    for (int i = 0; i < 50; ++i)
        motech_console_print(c, "line");
    motech_console_set_view(c, 10, 10);
    key(SDL_SCANCODE_PAGEUP, SDLK_PAGEUP);
    TEST_CHECK(motech_console_scroll_offset(c) == 9);
    key(SDL_SCANCODE_PAGEDOWN, SDLK_PAGEDOWN);
    TEST_CHECK(motech_console_scroll_offset(c) == 0);
    wheel(2.0f);
    TEST_CHECK(motech_console_scroll_offset(c) == 6);
    wheel(-0.5f);
    TEST_CHECK(motech_console_scroll_offset(c) == 6);
    wheel(-0.5f);
    TEST_CHECK(motech_console_scroll_offset(c) == 3);
    key(SDL_SCANCODE_RETURN, SDLK_RETURN);
    TEST_CHECK(motech_console_scroll_offset(c) == 0);

    /* A closed console leaves the keys to the game. */
    console(false);
    (void)InTest_Frame();
    key(SDL_SCANCODE_UP, SDLK_UP);
    wheel(1.0f);
    pending("", 0);
    TEST_CHECK(motech_console_scroll_offset(c) == 0);
    (void)InTest_Frame();
    IN_ClearMenuInputs();
}

/**
 * A character arrives as a key press and as text, and the name takes it once. A burst of an on screen keyboard arrives
 * whole, and Backspace, Return, Done on the keypad, Escape and Back edit and leave the name.
 */
static void typed_name_arrives_once(void)
{
    name_page(true);
    tap();
    IN_ClearMenuInputs();
    (void)InTest_Frame();
    key(SDL_SCANCODE_W, SDLK_W);
    nothing_taken();
    text("w");
    taken(NAME_KEY_CHAR, 'W');
    nothing_taken();
    text("ab 7!\xC3\xA9z\n");
    static const int burst[] = {'A', 'B', ' ', '7', 0xC9, 'Z'};
    for (size_t i = 0; i < sizeof burst / sizeof burst[0]; ++i)
        taken(NAME_KEY_CHAR, burst[i]);
    nothing_taken();
    key(SDL_SCANCODE_BACKSPACE, SDLK_BACKSPACE);
    taken(UI_NAME_KEY_BACKSPACE, 0);
    key(SDL_SCANCODE_RETURN, SDLK_RETURN);
    taken(NAME_KEY_CONFIRM, 0);
    key(SDL_SCANCODE_KP_ENTER, SDLK_KP_ENTER);
    taken(NAME_KEY_CONFIRM, 0);
    key(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE);
    taken(UI_NAME_KEY_CANCEL, 0);
    key(SDL_SCANCODE_AC_BACK, SDLK_AC_BACK);
    taken(UI_NAME_KEY_CANCEL, 0);
    (void)InTest_Frame();
    TEST_CHECK(IN_ConsumeMenuEdges(0) == 0u);
}

/** Typed characters no name and no console line takes, each in UTF-8. */
static const char *const unsupported[] = {
    "\xC3\xB9",             /* U+00F9 u with a grave accent, which no cartridge has */
    "\xCC\x81",             /* U+0301 a combining acute accent */
    "\xC3\x9F",             /* U+00DF sharp s */
    "\xC2\xA0",             /* U+00A0 a no break space */
    "\xE2\x80\x8D",         /* U+200D a zero width joiner */
    "\xE2\x80\x99",         /* U+2019 the quote a phone keyboard puts for an apostrophe */
    "\xE4\xB8\xAD",         /* U+4E2D a Han character */
    "\xEF\xBC\xA1",         /* U+FF21 a full width A */
    "\xF0\x9F\x98\x80",     /* U+1F600 an emoji */
    "\x80\xFF",             /* bytes of no UTF-8 sequence */
    "\xF0\x9F",             /* a sequence cut short */
    "\x01\x1B\x7F\t\r\n",   /* control characters */
};

/**
 * Unsupported characters are dropped whole, from a name and from the console, and the supported ones around them stay.
 */
static void unsupported_characters_are_dropped(void)
{
    name_page(true);
    (void)InTest_Frame();
    for (size_t i = 0; i < sizeof unsupported / sizeof unsupported[0]; ++i) {
        text(unsupported[i]);
        nothing_taken();
    }
    text("a\xF0\x9F\x98\x80z\xC3\xA9" "0\xE4\xB8\xAD" "9");
    static const int kept[] = {'A', 'Z', 0xC9, '0', '9'};
    for (size_t i = 0; i < sizeof kept / sizeof kept[0]; ++i)
        taken(NAME_KEY_CHAR, kept[i]);
    nothing_taken();
    for (char letter = 'a'; letter <= 'z'; ++letter) {
        const char typed[] = {letter, '\0'};
        text(typed);
        taken(NAME_KEY_CHAR, letter - 'a' + 'A');
    }
    text(" ");
    taken(NAME_KEY_CHAR, ' ');
    name_page(false);

    console(true);
    (void)InTest_Frame();
    text("say ");
    for (size_t i = 0; i < sizeof unsupported / sizeof unsupported[0]; ++i)
        text(unsupported[i]);
    text("h\xC3\xA9i!~");
    pending("say hi!~", 8);
    key(SDL_SCANCODE_RETURN, SDLK_RETURN);
    console(false);
    (void)InTest_Frame();
}

/**
 * When the player dismisses the on screen keyboard SDL ends text input. The keys of a physical keyboard type again, and the
 * next tap raises the keyboard.
 */
static void dismissed_keyboard_returns_on_a_tap(void)
{
    const int started = starts;
    active = nullptr;
    (void)InTest_Frame();
    TEST_CHECK(starts == started); /* it is not forced up again */
    key(SDL_SCANCODE_Q, SDLK_Q);
    taken(NAME_KEY_CHAR, 'Q');
    key(SDL_SCANCODE_2, 0xE9); /* the key beside 1 on a French keyboard */
    taken(NAME_KEY_CHAR, 0xC9);
    tap();
    TEST_CHECK(starts == started + 1 && active == focused);
    name_page(false);
    (void)InTest_Frame();
}

/**
 * Runs the tests.
 * @return 0 when all pass.
 */
int main(void)
{
    TEST_CHECK(InTest_Engine() != nullptr);
    const MoTechPluginInfo info = IN_Plugin();
    TEST_CHECK(motech_engine_register_plugin(InTest_Engine(), &info) == MOTECH_OK);
    IN_TypingSet(take);
    name_entry_opens_on_a_tap_alone();
    console_and_name_entry_overlap();
    console_keys();
    typed_name_arrives_once();
    dismissed_keyboard_returns_on_a_tap();
    unsupported_characters_are_dropped();
    name_page(true);
    tap();
    (void)InTest_Frame();
    const int ended = stops;
    IN_Shutdown();
    TEST_CHECK(stops == ended + 1);
    InTest_Destroy();
    name_entry_reset();
    return 0;
}
