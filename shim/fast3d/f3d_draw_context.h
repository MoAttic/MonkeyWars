// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "f3d_widescreen.h"

namespace N64c {
struct Preset21RasterPass;

// What the caller of Interpreter::Run says about the task it runs: the one place the patched Fast3D reads it from. The
// interpreter holds a pointer to the context for the length of one Run (Interpreter::mN64cDraw) and takes its own idle
// context again when the run ends, so no draw state outlives the task that set it, whatever way the run is left. A
// default context is a plain 4:3 game draw: no menu page, no Controller Pak page, no zoom, no shadow replay.
struct DrawContext {
    // The task draws a menu page (a frontend or rock page): its edge masks stay inside the frame (WideFill).
    bool wide_menu_page = false;
    // The menu page reaches the bottom row the cartridge scissor leaves out (rock/frontend page or metallic frame).
    bool wide_menu_bottom = false;
    // The menu page is a Controller Pak page: its draws are placed by their tagged part (f3d_pak_wide.h).
    bool pak_wide = false;
    // The zoom the menu zoom markers apply between them (1: none asked).
    float menu_zoom_factor = 1.0f;
    // The shadow replay the task asked for (f3d_native_raster.h), none when the draws take Fast3D's ordinary path.
    Preset21RasterPass* shadow = nullptr;
    // Answered by the run: the target rectangle its perspective draws were clipped to when that is a panel inside the
    // 4:3 frame (PanelArea). Empty until a panel draws.
    PanelArea panel_3d{};
    // Answered by the run: one of its perspective draws was a whole-frame view (WholeViewDraw).
    bool whole_view_3d = false;
    // Answered by the run: framebuffer that captured the menu rock cover, and the exact
    // full-screen fill/fade transform drawn over it after capture.
    int cover_fb = -1;
    CoverFade cover_fade{};
    // Interpolated replay texture cache reuse: when the live texture cache matches this snapshot's epoch,
    // remap snapshot RDRAM pointers back to guest_lo before falling back to decoding from the snapshot.
    const uint8_t* snapshot_lo = nullptr;
    const uint8_t* snapshot_hi = nullptr;
    const uint8_t* guest_lo = nullptr;
    // Answered by the run: true if a replay draw missed the live cache and inserted a snapshot-backed texture.
    bool inserted_snapshot_texture = false;
};
} // namespace N64c
