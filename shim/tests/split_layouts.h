// SPDX-License-Identifier: GPL-3.0-or-later
// The split screen layouts the camera code makes (Camera_UpdateViewportLayoutAndBounds, tests/camera_split), on the
// 480x360 colour image the cartridge draws in play, and the targets the renderer tests draw them on. Shared by the
// split layout unit test and its offscreen render (contact sheet) test.
#ifndef N64C_TEST_SPLIT_LAYOUTS_H
#define N64C_TEST_SPLIT_LAYOUTS_H
#include <cstdint>

namespace SplitTest {

constexpr float kNativeW = 480.0f, kNativeH = 360.0f;
// The camera's insets for two or more views, in the 480x360 image (4 and 6 of the 320x240 reference, times 1.5).
constexpr float kInsetX = 6.0f, kInsetY = 9.0f;

struct Rect {
    float left, top, width, height;
    float Right() const { return left + width; }
    float Bottom() const { return top + height; }
};

struct Layout {
    const char* name;
    int views;
    Rect view[4];
};

// 1P, 2P stacked, 2P side by side, 3P with the third view centred (3 PLAYER LAYOUT CENTRE), 3P classic (CLASSIC, slots
// 0 1 2: the third view bottom left), 4P.
inline const Layout* Layouts(int* count)
{
    constexpr float l = kInsetX, t = kInsetY, w = kNativeW - 2.0f * kInsetX, h = kNativeH - 2.0f * kInsetY;
    constexpr float hw = w / 2.0f, hh = h / 2.0f;
    static const Layout layouts[] = {
        {"1p", 1, {{0.0f, 0.0f, kNativeW, kNativeH}}},
        {"2p-horizontal", 2, {{l, t, w, hh}, {l, t + hh, w, hh}}},
        {"2p-vertical", 2, {{l, t, hw, h}, {l + hw, t, hw, h}}},
        {"3p-centre", 3, {{l, t, hw, hh}, {l + hw, t, hw, hh}, {l + (w - hw) / 2.0f, t + hh, hw, hh}}},
        {"3p-classic", 3, {{l, t, hw, hh}, {l + hw, t, hw, hh}, {l, t + hh, hw, hh}}},
        {"4p", 4, {{l, t, hw, hh}, {l + hw, t, hw, hh}, {l, t + hh, hw, hh}, {l + hw, t + hh, hw, hh}}},
    };
    *count = (int)(sizeof layouts / sizeof layouts[0]);
    return layouts;
}

struct Target {
    const char* name;
    uint32_t width, height;
};

// 16:9, 20:9 and 21:9 (the 2560x1080 ultrawide monitor).
inline const Target* Targets(int* count)
{
    static const Target targets[] = {{"16x9", 1920, 1080}, {"20x9", 2400, 1080}, {"21x9", 2560, 1080}};
    *count = (int)(sizeof targets / sizeof targets[0]);
    return targets;
}

// The aspect factor Fast3D compresses clip x by: (target aspect) / (4 / 3).
inline float AspectK(const Target& target) { return ((float)target.width / (float)target.height) / (4.0f / 3.0f); }

// A HUD element of a view, in native pixels: the game places it a margin in from the view's left or right edge.
constexpr float kHudMargin = 10.0f, kHudWidth = 36.0f;
// The damage and hurt flash corners (sprite 520): drawn at the view's centre plus a signed x offset per corner, so the
// outer edge of each corner sprite sits kFlashInset in from the view's left or right edge.
constexpr float kFlashInset = 6.0f, kFlashWidth = 16.0f, kFlashHeight = 12.0f;

} // namespace SplitTest
#endif
