// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstddef>
#include <cstdint>

// Host-only display-list markers. The shim inserts a command whose first word is kHudMarker and whose second word is
// one payload below. A translated texture image uses a real host pointer or zero for its operand, so a payload never
// reaches the texture decoder. Every payload is declared here, once, so no two spans can share a value. The values are
// the ones native_item_place.h names for C (N64C_MARK_*). The constants live in N64c::Native so one translation unit
// may include the interpreter's own copy in N64c as well.
namespace N64c::Native {
constexpr uintptr_t kHudMarker = 0xfd000000u;

// A HUD span names the view edge its element is placed from, a border span the side of a view's border rectangle.
// The game declares both (n64c_hud.h).
constexpr uintptr_t kHudLeftBegin = 1, kHudEnd = 2;
constexpr uintptr_t kWorldBegin = 3, kWorldEnd = 4;
constexpr uintptr_t kWeaponBegin = 7, kWeaponEnd = 8;
constexpr uintptr_t kFullWideBegin = 9, kFullWideEnd = 10;
constexpr uintptr_t kMenuZoomBegin = 11, kMenuZoomEnd = 12;
constexpr uintptr_t kHudRightBegin = 13, kBorderLeftBegin = 14, kBorderRightBegin = 15, kBorderEnd = 16;
constexpr uintptr_t kBorderTopBegin = 17, kBorderBottomBegin = 18;
constexpr uintptr_t kPanelEnd = 19, kHudPanelLeftBegin = 20, kHudPanelRightBegin = 21;
constexpr uintptr_t kMenuFontBegin = 22, kMenuFontEnd = 23;
// The menu cover's rock (at its begin) and frame sides (at its end), apart from the world spans that seal the 3D view.
constexpr uintptr_t kMenuCoverBegin = 24, kMenuCoverEnd = 25;
// The start of a rock whose cover the last picture already copied. The draws of the rock are held back to the cover's
// begin marker, which draws the kept copy when it still matches and otherwise plays the rock again.
constexpr uintptr_t kRockSkipBegin = 26;
// A HUD span anchored to the top or the bottom view edge (the vertical counterpart of kHudLeftBegin and kHudRightBegin).
constexpr uintptr_t kHudTopBegin = 27, kHudBottomBegin = 28;
// The pieces of the menu's stone backdrop, placed together through one aspect cover (native_ui_place.h).
constexpr uintptr_t kBackdropBegin = 29, kBackdropEnd = 30;

// The Controller Pak part markers (N64C_PAK_PART_MARKER in n64c_pak_part.h) own [kPakPartFirst, kPanelBeginBase).
// The panel begin markers name a slot of the run's panel table above them.
constexpr uintptr_t kPakPartFirst = 0x100;
constexpr uintptr_t kPanelBeginBase = 0x200;
constexpr unsigned kPanelSlots = 64;

// The span each payload opens or closes. The interpreter's marker handlers dispatch on it. A NativeFill marker is one of
// the two halves of a colour fill the game tagged in its list (n64c_dl_tags.h): the top two bits of its payload name the
// half, so the payload sits above every other one on a 64 bit host and no span shares a value with it.
enum class MarkerKind {
    None, Hud, Border, World, Weapon, FullWide, MenuZoom, Panel, MenuFont, MenuCover, PakPart, NativeFill, RockSkip,
    Backdrop
};

struct MarkerPayload {
    uintptr_t value;
    MarkerKind kind;
};

// Every single-value payload. A new marker is added here and nowhere else decides its kind.
constexpr MarkerPayload kMarkerPayloads[] = {
    {kHudLeftBegin, MarkerKind::Hud},          {kHudRightBegin, MarkerKind::Hud},
    {kHudPanelLeftBegin, MarkerKind::Hud},     {kHudPanelRightBegin, MarkerKind::Hud},
    {kHudEnd, MarkerKind::Hud},                {kBorderLeftBegin, MarkerKind::Border},
    {kHudTopBegin, MarkerKind::Hud},           {kHudBottomBegin, MarkerKind::Hud},
    {kBackdropBegin, MarkerKind::Backdrop},    {kBackdropEnd, MarkerKind::Backdrop},
    {kBorderRightBegin, MarkerKind::Border},   {kBorderTopBegin, MarkerKind::Border},
    {kBorderBottomBegin, MarkerKind::Border},  {kBorderEnd, MarkerKind::Border},
    {kWorldBegin, MarkerKind::World},          {kWorldEnd, MarkerKind::World},
    {kWeaponBegin, MarkerKind::Weapon},        {kWeaponEnd, MarkerKind::Weapon},
    {kFullWideBegin, MarkerKind::FullWide},    {kFullWideEnd, MarkerKind::FullWide},
    {kMenuZoomBegin, MarkerKind::MenuZoom},    {kMenuZoomEnd, MarkerKind::MenuZoom},
    {kPanelEnd, MarkerKind::Panel},            {kMenuFontBegin, MarkerKind::MenuFont},
    {kMenuFontEnd, MarkerKind::MenuFont},      {kMenuCoverBegin, MarkerKind::MenuCover},
    {kMenuCoverEnd, MarkerKind::MenuCover},    {kRockSkipBegin, MarkerKind::RockSkip},
};

constexpr bool IsPanelBegin(uintptr_t marker)
{
    return marker >= kPanelBeginBase && marker < kPanelBeginBase + kPanelSlots;
}

constexpr MarkerKind MarkerKindOf(uintptr_t marker)
{
    for (const MarkerPayload& payload : kMarkerPayloads)
        if (payload.value == marker)
            return payload.kind;
    if (IsPanelBegin(marker))
        return MarkerKind::Panel;
    if (marker >= kPakPartFirst && marker < kPanelBeginBase)
        return MarkerKind::PakPart;
    if constexpr (sizeof(uintptr_t) >= 8) {
        if (((uint64_t)marker >> 62) != 0)
            return MarkerKind::NativeFill;
    }
    return MarkerKind::None;
}

// Whether a marker submits the draw batch under way before it takes effect. A world or cover boundary calls out to the
// host, and the weapon pass is read when the batch draws, so those three cut the batch. The font, zoom, full wide and
// Pak part states are read when a triangle or rectangle is added, and a change of the 2D state or the scissor they cause
// cuts the batch itself, so their markers leave it whole. The native fill flushes only when a handler is set.
constexpr bool MarkerFlushesBatch(MarkerKind kind)
{
    return kind == MarkerKind::World || kind == MarkerKind::MenuCover || kind == MarkerKind::Weapon ||
           kind == MarkerKind::RockSkip;
}

constexpr bool IsBorderBegin(uintptr_t marker)
{
    return MarkerKindOf(marker) == MarkerKind::Border && marker != kBorderEnd;
}

constexpr bool MarkerPayloadsAreDistinct()
{
    constexpr size_t count = sizeof(kMarkerPayloads) / sizeof(kMarkerPayloads[0]);
    for (size_t i = 0; i < count; ++i) {
        if (kMarkerPayloads[i].value == 0 || kMarkerPayloads[i].value >= kPakPartFirst)
            return false;
        for (size_t j = i + 1; j < count; ++j)
            if (kMarkerPayloads[i].value == kMarkerPayloads[j].value)
                return false;
    }
    return true;
}

static_assert(MarkerPayloadsAreDistinct(), "every marker payload is nonzero, unique and below the Pak part markers");
static_assert(kPakPartFirst < kPanelBeginBase, "the Pak part markers sit below the panel begin markers");
static_assert(kMenuFontBegin != kBorderTopBegin && kMenuFontEnd != kBorderBottomBegin,
              "menu font markers never share a value with border markers");
static_assert(MarkerKindOf(kMenuFontBegin) == MarkerKind::MenuFont && MarkerKindOf(kMenuFontEnd) == MarkerKind::MenuFont,
              "menu font markers dispatch to the menu font handler");
static_assert(MarkerKindOf(kBorderTopBegin) == MarkerKind::Border && MarkerKindOf(kBorderBottomBegin) == MarkerKind::Border,
              "border markers dispatch to the border handler");
} // namespace N64c::Native
