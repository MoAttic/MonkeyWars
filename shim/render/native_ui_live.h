// SPDX-License-Identifier: GPL-3.0-or-later
// The draw time source of the native UI placement. Included once, at the end of the interpreter's widescreen prelude
// (shim/cmake/fast3d.cmake), where the thread local facts the list's markers set (the HUD anchor, the split screen
// panel, the menu zoom, the Controller Pak part) are defined. When a native textured rectangle of the list is drawn the
// sprite builder asks this function where the rectangle lands on the target, so the game writes its native packets in
// reference pixels and never needs the interpreter's aspect or panel state at record time.
#ifndef N64C_NATIVE_UI_LIVE_H
#define N64C_NATIVE_UI_LIVE_H

#include <cstdio>
#include <cstdlib>

#include "native_item_place.h"
#include "native_sprite.h"
#include "native_ui_place.h"

namespace N64c {

// Rewrites the sprite into target pixels of the viewport it is drawn on. A Controller Pak draw, a biased pak draw and a
// whole picture rectangle keep their own placement in the interpreter, so those keep the whole picture as the
// reference. False when the placement leaves nothing of the sprite to draw.
inline bool UiLivePlace(N64cNativeSprite* sprite, uint32_t viewport_width, uint32_t viewport_height)
{
    if (g_pak_part != N64C_PAK_NONE || g_pak_biased || g_wide_full_rect)
        return true;
    // N64C_NATIVE_UI_SKIP=id drops every draw of one native image, for a parity run to bisect a defect by image.
    static const long skip = [] {
        const char* id = std::getenv("N64C_NATIVE_UI_SKIP");
        return id ? std::atol(id) : 0L;
    }();
    if (skip && (long)sprite->texture == skip)
        return false;
    Native::UiLive live;
    live.hud_anchor = g_wide_hud_anchor;
    live.hud_panel = g_wide_hud_panel;
    live.panel = Native::WidePanel{g_wide_panel.left, g_wide_panel.right, g_wide_panel.active};
    live.menu_zoom = g_menu_zoom;
    Native::UiRect rect;
    rect.left = sprite->left;
    rect.top = sprite->top;
    rect.right = sprite->right;
    rect.bottom = sprite->bottom;
    rect.u0 = sprite->u0;
    rect.v0 = sprite->v0;
    rect.u1 = sprite->u1;
    rect.v1 = sprite->v1;
    const Native::UiRect before = rect;
    const bool placed = Native::PlaceUiRect((float)sprite->ref_width, (float)sprite->ref_height, (float)viewport_width,
                                    (float)viewport_height, live, rect);
    // N64C_NATIVE_UI_TRACE=1 names the first placements of a run, for a parity run to read.
    // 1 names the first 60 draws, 2 names every draw.
    static const int trace = [] {
        const char* on = std::getenv("N64C_NATIVE_UI_TRACE");
        return on ? std::atoi(on) : 0;
    }();
    static unsigned traced = 0;
    if (trace > 0 && (trace > 1 || traced < 60)) {
        ++traced;
        std::fprintf(stderr,
                     "native ui place tex %u viewport %ux%u ref %dx%d k %.4f ky %.4f hud %u panel %d zoom %.3f in %.2f %.2f "
                     "%.2f %.2f out %.2f %.2f %.2f %.2f uv %.2f %.2f %.2f %.2f kept %d\n",
                     sprite->texture, viewport_width, viewport_height, sprite->ref_width, sprite->ref_height,
                     Native::UiScaleX((float)viewport_width, (float)viewport_height),
                     Native::UiScaleY((float)viewport_width, (float)viewport_height), live.hud_anchor, (int)live.panel.active,
                     live.menu_zoom, before.left, before.top, before.right, before.bottom, rect.left, rect.top,
                     rect.right, rect.bottom, rect.u0, rect.v0, rect.u1, rect.v1, (int)placed);
    }
    if (!placed)
        return false;
    sprite->left = rect.left;
    sprite->top = rect.top;
    sprite->right = rect.right;
    sprite->bottom = rect.bottom;
    sprite->u0 = rect.u0;
    sprite->v0 = rect.v0;
    sprite->u1 = rect.u1;
    sprite->v1 = rect.v1;
    sprite->ref_width = (int32_t)viewport_width;
    sprite->ref_height = (int32_t)viewport_height;
    return true;
}

// The item placement itself (UiItemPlace) is in native_ui_place.h, which has no interpreter state in it.

// Registers the item placement with the standalone presenter when this code is loaded. The reference is weak because a
// build that links the interpreter without the presenter has nothing to register with.
extern "C" __attribute__((weak)) void n64c_native_present_set_place(N64cItemPlaceFn place);

inline const bool g_item_place_registered =
    (n64c_native_present_set_place ? (n64c_native_present_set_place(&Native::UiItemPlace), true) : false);

// A build that links the interpreter without the sprite builder (a bare interpreter test) has nothing to register with,
// so the reference is weak and the registration is skipped when it is absent.
extern "C" __attribute__((weak)) void n64c_native_render_set_place(N64cNativePlaceFn place);

// Registers the placement with the sprite builder when the interpreter's code is loaded.
inline const bool g_ui_live_registered = (n64c_native_render_set_place ? (n64c_native_render_set_place(&UiLivePlace), true)
                                                                       : false);

} // namespace N64c

#endif
