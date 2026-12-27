/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef UI_TESTS_FAKE_CURSORS_H
#define UI_TESTS_FAKE_CURSORS_H

#include <string.h>

#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_surface.h>

/**
 * @module SDL's cursor calls, linked over the real ones with --wrap of SDL_CreateColorCursor, SDL_SetCursor,
 * SDL_DestroyCursor and SDL_GetDefaultCursor. Include it in one file of a test.
 */

enum { FAKE_CURSOR_SLOTS = 8, FAKE_CURSOR_BYTES = 128 * 128 * 4 };

/** What SDL was given for one cursor. */
typedef struct {
    int side, hot_x, hot_y;
    bool live;
    uint8_t rgba[FAKE_CURSOR_BYTES];
} FakeCursor;

static struct {
    FakeCursor made[FAKE_CURSOR_SLOTS], standard;
    FakeCursor *current; /* nullptr while SDL holds its default */
    int created, destroyed, sets, redraws;
    bool refuse;
} fake_cursors;

/** The cursor of ours SDL holds, or nullptr for its default. */
static inline const FakeCursor *fake_cursor_shown(void)
{
    return fake_cursors.current;
}

SDL_Cursor *fake_create_cursor(SDL_Surface *surface, int hot_x, int hot_y) __asm__("__wrap_SDL_CreateColorCursor");
SDL_Cursor *fake_create_cursor(SDL_Surface *surface, int hot_x, int hot_y)
{
    if (fake_cursors.refuse || surface->w != surface->h || surface->w > 128 || surface->format != SDL_PIXELFORMAT_RGBA32)
        return nullptr;
    FakeCursor *cursor = &fake_cursors.made[fake_cursors.created++ % FAKE_CURSOR_SLOTS];
    *cursor = (FakeCursor){.side = surface->w, .hot_x = hot_x, .hot_y = hot_y, .live = true};
    for (int row = 0; row < surface->h; ++row)
        memcpy(&cursor->rgba[(size_t)row * (size_t)surface->w * 4u],
               (const uint8_t *)surface->pixels + (size_t)row * (size_t)surface->pitch, (size_t)surface->w * 4u);
    return (SDL_Cursor *)cursor;
}

bool fake_set_cursor(SDL_Cursor *cursor) __asm__("__wrap_SDL_SetCursor");
bool fake_set_cursor(SDL_Cursor *cursor)
{
    if (!cursor) { /* SDL's redraw of what it holds */
        ++fake_cursors.redraws;
        return true;
    }
    ++fake_cursors.sets;
    FakeCursor *given = (FakeCursor *)cursor;
    fake_cursors.current = given == &fake_cursors.standard ? nullptr : given;
    return true;
}

void fake_destroy_cursor(SDL_Cursor *cursor) __asm__("__wrap_SDL_DestroyCursor");
void fake_destroy_cursor(SDL_Cursor *cursor)
{
    FakeCursor *given = (FakeCursor *)cursor;
    if (!given || !given->live)
        return;
    given->live = false;
    ++fake_cursors.destroyed;
}

SDL_Cursor *fake_default_cursor(void) __asm__("__wrap_SDL_GetDefaultCursor");
SDL_Cursor *fake_default_cursor(void)
{
    return (SDL_Cursor *)&fake_cursors.standard;
}

#endif
