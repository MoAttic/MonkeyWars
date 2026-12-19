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

// Places an item of the native list on a target (native_item_place.h): the HUD span it was written in anchors it to a view
// edge, a border span to a side, and the picture's aspect widens or centers the rest, as the interpreter places the same
// item. A target of 4:3 with no menu zoom, and a full wide quad, keep the whole reference picture stretched to the
// target. A split screen panel's span and a menu zoom section's factor come from the game's own span tags
// (n64c_dl_tags.h), so an item inside them is placed within that panel and at that zoom. A panel or zoom the list names
// no geometry for is placed as the whole view at zoom 1.
inline bool UiItemPlace(const N64cListPlace* place, bool fill, float target_w, float target_h, float rect[4],
                        float uv[4])
{
    // The RDP's screen, N64C_NATIVE_REF_WIDTH by N64C_NATIVE_REF_HEIGHT, or for a fill the colour image it was drawn on.
    const float ref_w = fill ? n64c_place_fill_ref_width(place) : 320.0f;
    const float ref_h = fill ? n64c_place_fill_ref_height(place) : 240.0f;
    if (!(target_w > 0.0f) || !(target_h > 0.0f))
        return false;
    const float k = Native::UiScaleX(target_w, target_h), ky = Native::UiScaleY(target_w, target_h);
    const bool zoomed = place && place->menu_zoom && place->zoom > 0.0f && place->zoom != 1.0f;
    if (!place || place->full_wide || (k == 1.0f && ky == 1.0f && !zoomed)) {
        const float sx = target_w / ref_w, sy = target_h / ref_h;
        rect[0] *= sx;
        rect[1] *= sy;
        rect[2] *= sx;
        rect[3] *= sy;
        return true;
    }
    Native::UiLive live;
    live.hud_anchor = place->hud_anchor == N64C_PLACE_LEFT    ? (unsigned)Native::WideLeft
                      : place->hud_anchor == N64C_PLACE_RIGHT ? (unsigned)Native::WideRight
                                                              : (unsigned)Native::WideNone;
    live.hud_panel = place->hud_panel;
    if (place->panel_known) { // the split screen view's own span, which the game's panel tag carried
        live.panel.left = place->panel_left;
        live.panel.right = place->panel_right;
        live.panel.active = true;
    }
    if (zoomed)
        live.menu_zoom = place->zoom;
    Native::UiRect r;
    r.left = rect[0];
    r.top = rect[1];
    r.right = rect[2];
    r.bottom = rect[3];
    if (uv) {
        r.u0 = uv[0];
        r.v0 = uv[1];
        r.u1 = uv[2];
        r.v1 = uv[3];
    }
    bool placed;
    if (fill) {
        const unsigned border = place->border == N64C_PLACE_LEFT     ? (unsigned)Native::WideLeft
                                : place->border == N64C_PLACE_RIGHT  ? (unsigned)Native::WideRight
                                : place->border == N64C_PLACE_TOP    ? (unsigned)Native::WideTop
                                : place->border == N64C_PLACE_BOTTOM ? (unsigned)Native::WideBottom
                                                                     : (unsigned)Native::WideNone;
        placed = Native::PlaceUiFill(ref_w, ref_h, target_w, target_h, live, border, r);
    } else {
        placed = Native::PlaceUiRect(ref_w, ref_h, target_w, target_h, live, r);
    }
    if (!placed)
        return false;
    rect[0] = r.left;
    rect[1] = r.top;
    rect[2] = r.right;
    rect[3] = r.bottom;
    if (uv) {
        uv[0] = r.u0;
        uv[1] = r.v0;
        uv[2] = r.u1;
        uv[3] = r.v1;
    }
    return true;
}

// Registers the item placement with the standalone presenter when this code is loaded. The reference is weak because a
// build that links the interpreter without the presenter has nothing to register with.
extern "C" __attribute__((weak)) void n64c_native_present_set_place(N64cItemPlaceFn place);

inline const bool g_item_place_registered =
    (n64c_native_present_set_place ? (n64c_native_present_set_place(&UiItemPlace), true) : false);

// A build that links the interpreter without the sprite builder (a bare interpreter test) has nothing to register with,
// so the reference is weak and the registration is skipped when it is absent.
extern "C" __attribute__((weak)) void n64c_native_render_set_place(N64cNativePlaceFn place);

// Registers the placement with the sprite builder when the interpreter's code is loaded.
inline const bool g_ui_live_registered = (n64c_native_render_set_place ? (n64c_native_render_set_place(&UiLivePlace), true)
                                                                       : false);

} // namespace N64c

#endif
