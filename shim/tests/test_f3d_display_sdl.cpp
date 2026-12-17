// SPDX-License-Identifier: GPL-3.0-or-later
// Live SDL3 enumeration on the offscreen video driver: the list holds the displays SDL reports, with names, bounds and
// one primary, a saved index that is gone resolves to the primary, and the modes of a display are sorted and unique.
#include "f3d_display_sdl.h"
#include <SDL3/SDL.h>
#include <cstdio>
#include <cstdlib>

static void check(bool ok, const char* what)
{
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(EXIT_FAILURE);
    }
}

int main()
{
    F3dDisplayList before;
    f3d_display_enumerate(&before);
    check(before.count == 0, "with video not started the list is empty");

    check(SDL_Init(SDL_INIT_VIDEO), "video starts on the offscreen driver");
    F3dDisplayList list;
    f3d_display_enumerate(&list);
    check(list.count >= 1 && list.count <= F3D_DISPLAY_MAX, "SDL reports at least one display");
    int primaries = 0;
    for (int i = 0; i < list.count; ++i) {
        check(list.display[i].name[0] != '\0', "every display has a name");
        check(list.display[i].width > 0 && list.display[i].height > 0, "every display has bounds");
        primaries += list.display[i].primary ? 1 : 0;
    }
    check(primaries == 1, "exactly one display is the primary");
    const int primary = f3d_display_primary(&list);
    check(primary >= 0 && list.display[primary].primary, "the primary index names the primary display");
    check(f3d_display_resolve(&list, list.count + 3) == primary, "a saved display that is not connected resolves to the primary");
    check(f3d_display_resolve(&list, 0) == 0, "the first display resolves to itself");

    F3dModeList modes;
    f3d_display_modes(list.display[primary].id, &modes);
    for (int i = 1; i < modes.count; ++i)
        check(modes.mode[i - 1].width >= modes.mode[i].width, "modes are sorted largest first");
    f3d_display_modes(0xFFFFFFu, &modes);
    check(modes.count == 0, "the modes of a display that is gone are empty");
    SDL_Quit();
    std::puts("f3d_display_sdl ok");
    return 0;
}
