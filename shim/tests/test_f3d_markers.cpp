// SPDX-License-Identifier: GPL-3.0-or-later
// The host-only display-list marker payloads (f3d_markers.h): every payload is unique, each has exactly one kind, and
// the interpreter's marker switch routes menu font spans only to the menu font handler and border spans only to the
// border handler. Regression: kMenuFontBegin and kMenuFontEnd once shared 17 and 18 with kBorderTopBegin and
// kBorderBottomBegin, so every menu font span opened a border span and menu text never point sampled.
#include "../fast3d/f3d_markers.h"
#include "../fast3d/f3d_pak_wide.h"
#include "../gfx/n64c_dl_tags.h"
#include "../render/native_item_place.h"
#include "../render/native_markers.h"
#include "ui/n64c_pak_part.h"
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <set>
#include <vector>

// The native list walker keeps its own copy of the placement payloads (render/native_item_place.h), so a standalone
// build needs no interpreter header. This is where the two copies are held equal.
static_assert(N64C_MARK_HUD_LEFT_BEGIN == N64c::kHudLeftBegin && N64C_MARK_HUD_END == N64c::kHudEnd &&
                  N64C_MARK_FULL_WIDE_BEGIN == N64c::kFullWideBegin && N64C_MARK_FULL_WIDE_END == N64c::kFullWideEnd &&
                  N64C_MARK_MENU_ZOOM_BEGIN == N64c::kMenuZoomBegin && N64C_MARK_MENU_ZOOM_END == N64c::kMenuZoomEnd &&
                  N64C_MARK_HUD_RIGHT_BEGIN == N64c::kHudRightBegin &&
                  N64C_MARK_BORDER_LEFT_BEGIN == N64c::kBorderLeftBegin &&
                  N64C_MARK_BORDER_RIGHT_BEGIN == N64c::kBorderRightBegin && N64C_MARK_BORDER_END == N64c::kBorderEnd &&
                  N64C_MARK_BORDER_TOP_BEGIN == N64c::kBorderTopBegin &&
                  N64C_MARK_BORDER_BOTTOM_BEGIN == N64c::kBorderBottomBegin && N64C_MARK_PANEL_END == N64c::kPanelEnd &&
                  N64C_MARK_HUD_PANEL_LEFT_BEGIN == N64c::kHudPanelLeftBegin &&
                  N64C_MARK_HUD_PANEL_RIGHT_BEGIN == N64c::kHudPanelRightBegin &&
                  N64C_MARK_PANEL_BEGIN_BASE == N64c::kPanelBeginBase && N64C_MARK_PANEL_SLOTS == N64c::kPanelSlots,
              "the walker's placement payloads equal the interpreter's");

// render/native_markers.h is the clean copy of the same constants and table. This is where it is held equal to the
// interpreter's, so the native side can stand without it.
#define N64C_MARKER_SAME(name) (N64c::Native::name == N64c::name)
static_assert(N64C_MARKER_SAME(kHudMarker) && N64C_MARKER_SAME(kHudLeftBegin) && N64C_MARKER_SAME(kHudEnd) &&
                  N64C_MARKER_SAME(kWorldBegin) && N64C_MARKER_SAME(kWorldEnd) && N64C_MARKER_SAME(kWeaponBegin) &&
                  N64C_MARKER_SAME(kWeaponEnd) && N64C_MARKER_SAME(kFullWideBegin) &&
                  N64C_MARKER_SAME(kFullWideEnd) && N64C_MARKER_SAME(kMenuZoomBegin) &&
                  N64C_MARKER_SAME(kMenuZoomEnd) && N64C_MARKER_SAME(kHudRightBegin) &&
                  N64C_MARKER_SAME(kBorderLeftBegin) && N64C_MARKER_SAME(kBorderRightBegin) &&
                  N64C_MARKER_SAME(kBorderEnd) && N64C_MARKER_SAME(kBorderTopBegin) &&
                  N64C_MARKER_SAME(kBorderBottomBegin) && N64C_MARKER_SAME(kPanelEnd) &&
                  N64C_MARKER_SAME(kHudPanelLeftBegin) && N64C_MARKER_SAME(kHudPanelRightBegin) &&
                  N64C_MARKER_SAME(kMenuFontBegin) && N64C_MARKER_SAME(kMenuFontEnd) &&
                  N64C_MARKER_SAME(kMenuCoverBegin) && N64C_MARKER_SAME(kMenuCoverEnd) &&
                  N64C_MARKER_SAME(kRockSkipBegin) && N64C_MARKER_SAME(kPakPartFirst) &&
                  N64C_MARKER_SAME(kPanelBeginBase) && N64C_MARKER_SAME(kPanelSlots),
              "the native marker constants equal the interpreter's");
#undef N64C_MARKER_SAME

constexpr bool NativeMarkerTableMatches()
{
    constexpr size_t count = sizeof(N64c::kMarkerPayloads) / sizeof(N64c::kMarkerPayloads[0]);
    constexpr size_t native_count = sizeof(N64c::Native::kMarkerPayloads) / sizeof(N64c::Native::kMarkerPayloads[0]);
    if (count != native_count)
        return false;
    for (size_t i = 0; i < count; ++i)
        if (N64c::kMarkerPayloads[i].value != N64c::Native::kMarkerPayloads[i].value ||
            (int)N64c::kMarkerPayloads[i].kind != (int)N64c::Native::kMarkerPayloads[i].kind)
            return false;
    for (uintptr_t marker = 0; marker < 0x300; ++marker)
        if ((int)N64c::MarkerKindOf(marker) != (int)N64c::Native::MarkerKindOf(marker) ||
            N64c::MarkerFlushesBatch(N64c::MarkerKindOf(marker)) !=
                N64c::Native::MarkerFlushesBatch(N64c::Native::MarkerKindOf(marker)))
            return false;
    return true;
}
static_assert(NativeMarkerTableMatches(), "the native marker table and kinds equal the interpreter's");

namespace {
int failures = 0;
int checks = 0;

void check(bool ok, const char* what)
{
    ++checks;
    if (!ok) {
        std::printf("FAIL %s\n", what);
        ++failures;
    }
}

constexpr uintptr_t kPayloadSweepEnd = N64c::kPanelBeginBase + N64c::kPanelSlots + 0x100;

void every_payload_is_unique_and_reserved()
{
    std::set<uintptr_t> seen;
    for (const N64c::MarkerPayload& payload : N64c::kMarkerPayloads) {
        check(payload.value != 0, "a marker payload is never zero (a null texture operand)");
        check(seen.insert(payload.value).second, "every marker payload value is unique");
        check(payload.value < N64c::kPakPartFirst, "a single-value payload sits below the Pak part markers");
        check(!N64c::IsPanelBegin(payload.value), "a single-value payload never names a panel slot");
        check(N64c::MarkerKindOf(payload.value) == payload.kind, "a payload dispatches to the kind it declares");
        check(payload.kind != N64c::MarkerKind::None && payload.kind != N64c::MarkerKind::PakPart,
              "a single-value payload has a handler kind of its own");
    }
    check(N64c::kPakPartFirst == N64C_PAK_PART_MARKER, "the Pak part range starts at N64C_PAK_PART_MARKER");
    for (uint32_t part = 0; part < N64C_PAK_COUNT; ++part) {
        for (uint32_t biased : {0u, (uint32_t)N64C_PAK_PART_BIASED_FLAG}) {
            const uintptr_t marker = N64C_PAK_PART_MARKER + (part | biased);
            check(N64c::MarkerKindOf(marker) == N64c::MarkerKind::PakPart, "every Pak part marker is a Pak part");
            check(!seen.count(marker), "no single-value payload collides with a Pak part marker");
        }
    }
    for (unsigned slot = 0; slot < N64c::kPanelSlots; ++slot) {
        const uintptr_t marker = N64c::kPanelBeginBase + slot;
        check(N64c::MarkerKindOf(marker) == N64c::MarkerKind::Panel, "every panel begin marker is a panel");
        check(!seen.count(marker), "no single-value payload collides with a panel begin marker");
    }
    check(N64c::MarkerKindOf(0) == N64c::MarkerKind::None, "a zero operand is no marker");
    check(N64c::MarkerKindOf(kPayloadSweepEnd) == N64c::MarkerKind::None, "a payload past the panels is no marker");
}

void menu_font_and_border_payloads_never_cross()
{
    check(N64c::kMenuFontBegin != N64c::kMenuFontEnd, "the menu font span has distinct begin and end");
    for (uintptr_t font : {N64c::kMenuFontBegin, N64c::kMenuFontEnd}) {
        check(N64c::MarkerKindOf(font) == N64c::MarkerKind::MenuFont, "a menu font marker is a menu font marker");
        check(!N64c::IsBorderBegin(font), "a menu font marker never opens a border span");
        for (uintptr_t border : {N64c::kBorderLeftBegin, N64c::kBorderRightBegin, N64c::kBorderTopBegin,
                                 N64c::kBorderBottomBegin, N64c::kBorderEnd})
            check(font != border, "a menu font marker never shares a value with a border marker");
    }
    for (uintptr_t border : {N64c::kBorderLeftBegin, N64c::kBorderRightBegin, N64c::kBorderTopBegin,
                             N64c::kBorderBottomBegin, N64c::kBorderEnd})
        check(N64c::MarkerKindOf(border) == N64c::MarkerKind::Border, "a border marker is a border marker");
    check(N64c::MarkerKindOf(17) == N64c::MarkerKind::Border && N64c::MarkerKindOf(18) == N64c::MarkerKind::Border,
          "payloads 17 and 18 belong to the top and bottom border spans alone");
    std::size_t border_begins = 0;
    for (uintptr_t marker = 0; marker < kPayloadSweepEnd; ++marker) {
        if (N64c::IsBorderBegin(marker)) {
            ++border_begins;
            check(N64c::MarkerKindOf(marker) == N64c::MarkerKind::Border, "only border payloads open a border span");
        }
    }
    check(border_begins == 4, "exactly the four border sides open a border span");
}

// The interpreter's marker switch (shim/cmake/fast3d.cmake) reduced to the two pieces of state at stake.
struct MarkerState {
    bool menu_font = false;
    uintptr_t border = 0; // the open border begin payload, zero when none
    unsigned border_spans = 0;
    unsigned font_spans = 0;
    bool world = false;
    unsigned world_begins = 0, world_ends = 0, rocks = 0, frame_sides = 0;

    void Apply(uintptr_t marker)
    {
        switch (N64c::MarkerKindOf(marker)) {
        case N64c::MarkerKind::Border:
            border = marker == N64c::kBorderEnd ? 0 : marker;
            border_spans += marker != N64c::kBorderEnd;
            break;
        case N64c::MarkerKind::MenuFont:
            menu_font = marker == N64c::kMenuFontBegin;
            font_spans += menu_font;
            break;
        case N64c::MarkerKind::World:
            world = marker == N64c::kWorldBegin;
            world_begins += world;
            world_ends += !world;
            break;
        case N64c::MarkerKind::MenuCover:
            rocks += marker == N64c::kMenuCoverBegin;
            frame_sides += marker == N64c::kMenuCoverEnd;
            break;
        default:
            break;
        }
    }
};

void interpreter_switch_keeps_spans_apart()
{
    MarkerState menu;
    menu.Apply(N64c::kMenuFontBegin);
    check(menu.menu_font, "a menu font begin turns menu font sampling on");
    check(menu.border == 0 && menu.border_spans == 0, "a menu font begin opens no border span");
    menu.Apply(N64c::kMenuFontEnd);
    check(!menu.menu_font, "a menu font end turns menu font sampling off");
    check(menu.border == 0 && menu.border_spans == 0, "a menu font end opens no border span");

    MarkerState split;
    for (uintptr_t side : {N64c::kBorderTopBegin, N64c::kBorderBottomBegin}) {
        split.Apply(side);
        check(split.border == side, "a top or bottom border begin opens its own side");
        check(!split.menu_font && split.font_spans == 0, "a border begin never turns menu font sampling on");
        split.Apply(N64c::kBorderEnd);
        check(split.border == 0, "a border end closes the border span");
    }

    // A split-screen HUD frame: border spans and a menu font span interleave in one list.
    const std::vector<uintptr_t> frame = {
        N64c::kBorderTopBegin,    N64c::kBorderEnd,     N64c::kMenuFontBegin, N64c::kMenuFontEnd,
        N64c::kBorderBottomBegin, N64c::kMenuFontBegin, N64c::kMenuFontEnd,   N64c::kBorderEnd,
    };
    MarkerState mixed;
    for (uintptr_t marker : frame) {
        const uintptr_t border_before = mixed.border;
        mixed.Apply(marker);
        if (N64c::MarkerKindOf(marker) == N64c::MarkerKind::MenuFont)
            check(mixed.border == border_before, "a menu font marker leaves the open border span untouched");
    }
    check(mixed.border_spans == 2 && mixed.font_spans == 2, "each span in the frame opens exactly once");
    check(mixed.border == 0 && !mixed.menu_font, "every span in the frame is closed at its end");
}

// Regression: the menu cover drew its rock at a world begin and its frame sides at a world end, so a frame could not
// bracket its 3D view for the seal while a menu cover was up. A pause menu over the 3D view at the native scale carries
// both: each marker reaches its own handler only.
void menu_cover_and_world_payloads_never_cross()
{
    for (uintptr_t cover : {N64c::kMenuCoverBegin, N64c::kMenuCoverEnd}) {
        check(N64c::MarkerKindOf(cover) == N64c::MarkerKind::MenuCover, "a menu cover marker is a menu cover marker");
        check(cover != N64c::kWorldBegin && cover != N64c::kWorldEnd, "a menu cover marker is never a world marker");
    }
    check(N64c::MarkerKindOf(N64c::kWorldBegin) == N64c::MarkerKind::World &&
              N64c::MarkerKindOf(N64c::kWorldEnd) == N64c::MarkerKind::World,
          "the world markers open and close the world span alone");
    const std::vector<uintptr_t> pause = {
        N64c::kWorldBegin, N64c::kWorldEnd, N64c::kMenuCoverBegin, N64c::kMenuFontBegin,
        N64c::kMenuFontEnd, N64c::kMenuCoverEnd,
    };
    MarkerState frame;
    for (uintptr_t marker : pause) {
        const bool world_before = frame.world;
        frame.Apply(marker);
        if (N64c::MarkerKindOf(marker) == N64c::MarkerKind::MenuCover)
            check(frame.world == world_before, "a menu cover marker leaves the world span untouched");
    }
    check(frame.world_begins == 1 && frame.world_ends == 1, "the 3D view opens and closes its world span once");
    check(frame.rocks == 1 && frame.frame_sides == 1, "the menu cover draws its rock and its frame sides once");
    check(!frame.world, "the world span is closed at the end of the frame");
}

// A native fill marker holds the top two bits of its payload: the walker's packing reads back as a fill marker on a 64 bit
// host and no span payload reaches it.
void native_fill_markers_never_cross_other_payloads()
{
    for (uintptr_t marker = 0; marker < kPayloadSweepEnd; ++marker)
        check(N64c::MarkerKindOf(marker) != N64c::MarkerKind::NativeFill, "no span payload is a native fill");
    if (sizeof(uintptr_t) < 8)
        return;
    const uint64_t color = n64c_dl_fill_color_marker(n64c_dl_fill_color_w0(1, 2, 3), n64c_dl_fill_color_w1(4));
    const uint64_t rect = n64c_dl_fill_rect_marker(n64c_dl_fill_rect_w0(5, 6), n64c_dl_fill_rect_w1(7, 8));
    check(N64c::MarkerKindOf((uintptr_t)color) == N64c::MarkerKind::NativeFill, "the colour half is a native fill");
    check(N64c::MarkerKindOf((uintptr_t)rect) == N64c::MarkerKind::NativeFill, "the rectangle half is a native fill");
    check((color & N64C_DL_FILL_COLOR_BIT) && !(color & N64C_DL_FILL_RECT_BIT), "the colour half names itself");
    check((rect & N64C_DL_FILL_RECT_BIT) && !(rect & N64C_DL_FILL_COLOR_BIT), "the rectangle half names itself");
    check((color >> 24 & 0xff) == 1 && (color >> 16 & 0xff) == 2 && (color >> 8 & 0xff) == 3 && (color & 0xff) == 4,
          "the colour reads back");
    check((rect >> 30 & 0x3ff) == 5 && (rect >> 20 & 0x3ff) == 6 && (rect >> 10 & 0x3ff) == 7 && (rect & 0x3ff) == 8,
          "the rectangle reads back");
}

// Only the markers whose state is read when the batch draws, or that call out to the host, cut the batch. The states
// read when a triangle is added keep it whole, so a menu page of font spans draws in as few batches as its state allows.
void only_draw_time_markers_cut_the_batch()
{
    using N64c::MarkerKind;
    check(N64c::MarkerFlushesBatch(MarkerKind::World), "a world boundary cuts the batch");
    check(N64c::MarkerFlushesBatch(MarkerKind::MenuCover), "a cover boundary cuts the batch");
    check(N64c::MarkerFlushesBatch(MarkerKind::Weapon), "the weapon pass is read when the batch draws");
    check(!N64c::MarkerFlushesBatch(MarkerKind::MenuFont), "a font span keeps the batch");
    check(!N64c::MarkerFlushesBatch(MarkerKind::MenuZoom), "a zoom span keeps the batch");
    check(!N64c::MarkerFlushesBatch(MarkerKind::FullWide), "a full wide span keeps the batch");
    check(!N64c::MarkerFlushesBatch(MarkerKind::PakPart), "a Pak part keeps the batch");
    check(!N64c::MarkerFlushesBatch(MarkerKind::Hud) && !N64c::MarkerFlushesBatch(MarkerKind::Border) &&
              !N64c::MarkerFlushesBatch(MarkerKind::Panel) && !N64c::MarkerFlushesBatch(MarkerKind::None),
          "the anchor markers never cut the batch");
    for (const N64c::MarkerPayload& payload : N64c::kMarkerPayloads)
        check(N64c::MarkerFlushesBatch(N64c::MarkerKindOf(payload.value)) ==
                  (payload.kind == MarkerKind::World || payload.kind == MarkerKind::MenuCover ||
                   payload.kind == MarkerKind::Weapon || payload.kind == MarkerKind::RockSkip),
              "each payload cuts the batch by its kind");
    check(N64c::MarkerKindOf(N64c::kRockSkipBegin) == MarkerKind::RockSkip &&
              N64c::MarkerFlushesBatch(MarkerKind::RockSkip),
          "the rock skip marker cuts the batch and has its own kind");
    check(N64c::kRockSkipBegin != N64c::kMenuCoverBegin && N64c::kRockSkipBegin != N64c::kMenuCoverEnd,
          "the rock skip marker is no cover marker");
}
} // namespace

int main()
{
    only_draw_time_markers_cut_the_batch();
    native_fill_markers_never_cross_other_payloads();
    every_payload_is_unique_and_reserved();
    menu_font_and_border_payloads_never_cross();
    interpreter_switch_keeps_spans_apart();
    menu_cover_and_world_payloads_never_cross();
    std::printf("f3d_markers: %d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
