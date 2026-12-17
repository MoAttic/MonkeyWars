/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The live SDL3 side of the monitor model (f3d_display.h): the connected displays and the modes of one of them. */
#ifndef F3D_DISPLAY_SDL_H
#define F3D_DISPLAY_SDL_H

#include "f3d_display.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Fills the list from SDL_GetDisplays, SDL_GetDisplayName and SDL_GetDisplayBounds. Empty when video is not started. */
void f3d_display_enumerate(F3dDisplayList *list);

/* The fullscreen modes of one display, largest first. Empty when the display is gone. */
void f3d_display_modes(unsigned display_id, F3dModeList *list);

#ifdef __cplusplus
}
#endif
#endif
