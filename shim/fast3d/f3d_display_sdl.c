/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "f3d_display_sdl.h"

#include <SDL3/SDL.h>

void f3d_display_enumerate(F3dDisplayList *list) {
    memset(list, 0, sizeof *list);
    int count = 0;
    SDL_DisplayID *ids = SDL_GetDisplays(&count);
    if (!ids) return;
    const SDL_DisplayID primary = SDL_GetPrimaryDisplay();
    for (int i = 0; i < count; ++i) {
        SDL_Rect bounds;
        if (!SDL_GetDisplayBounds(ids[i], &bounds)) continue;
        f3d_display_add(list, (unsigned)ids[i], SDL_GetDisplayName(ids[i]), bounds.x, bounds.y, bounds.w, bounds.h,
                        ids[i] == primary);
    }
    SDL_free(ids);
}

void f3d_display_modes(unsigned display_id, F3dModeList *list) {
    memset(list, 0, sizeof *list);
    int count = 0;
    SDL_DisplayMode **modes = SDL_GetFullscreenDisplayModes((SDL_DisplayID)display_id, &count);
    if (!modes) return;
    for (int i = 0; i < count; ++i) f3d_modes_add(list, modes[i]->w, modes[i]->h, modes[i]->refresh_rate);
    SDL_free(modes);
}
