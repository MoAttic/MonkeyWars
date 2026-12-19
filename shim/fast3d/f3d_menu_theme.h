// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ui/n64c_menu.h"
#include "ui/n64c_screens.h"
#include "f3d_widescreen.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace N64c {
// A page owns its widgets. The selected choice has one identity across rows.
using MenuKey = std::array<uintptr_t, 4>;

enum class MenuBackdropKind { Original, Rock, LiveWorld, PauseRock };

// What one page asks of the renderer, read from the screen registry (n64c_screens.h): what it puts behind its
// widgets, what it needs, and how far its pause panel is zoomed. A Rock page gets the cartridge's own rock art zoomed
// over the whole window (MenuCover). A page the registry does not know is reported by the menu when it opens and
// draws with `registered` false: original art in a frontend, the live world in a pause.
struct MenuRenderConfig {
    int owner;
    const char* name;
    MenuBackdropKind backdrop;
    unsigned needs = 0;       // N64C_NEEDS_* bits of the page
    float pause_zoom = 0.0f;  // the pause panel's zoom, 0 when it is drawn at 1.0
    bool registered = true;
};

constexpr MenuBackdropKind Original = MenuBackdropKind::Original;
constexpr MenuBackdropKind Rock = MenuBackdropKind::Rock;
constexpr MenuBackdropKind LiveWorld = MenuBackdropKind::LiveWorld;
// A pause page. With a match behind it the cartridge draws no rock and the live world shows. A pause with no
// world (a trial) draws the rock panel, and the rock search then finds it and covers the window like a
// frontend page.
constexpr MenuBackdropKind PauseRock = MenuBackdropKind::PauseRock;

inline MenuRenderConfig MenuConfig(unsigned context, int owner)
{
    const N64cScreen* screen = n64c_screen_find(owner);
    if (context == N64C_MENU_MAIN) {
        if (!screen || screen->backdrop == N64C_BACKDROP_NONE)
            return {owner, "Unregistered frontend page", Original, 0, 0.0f, false};
        return {owner, screen->name, screen->backdrop == N64C_BACKDROP_ROCK ? Rock : Original, screen->needs, 0.0f,
                true};
    }
    if (context == N64C_MENU_PAUSE) {
        if (!screen || screen->pause == N64C_PAUSE_NONE)
            return {owner, "Unregistered pause page", LiveWorld, 0, 0.0f, false};
        // A solid backdrop is a frontend page's rock over whatever came before it. In a pause the level is what the
        // cartridge shows behind every page, so no page of a pause covers it.
        return {owner, screen->name, PauseRock, screen->needs & ~(unsigned)N64C_NEEDS_SOLID_BACKDROP, screen->pause_zoom,
                true};
    }
    return {-1, "Gameplay", LiveWorld};
}

// The in match pause root and its confirmation submenus (Quit Game, Restart Match) are laid out for the cartridge's
// small pause panel: their rows sit about 1.7 times closer than the main menu's. They are drawn this much larger,
// about the centre of the picture, so their rows read at the size of the frontend menus at every output size. The
// pause option pages and frontend menus stay at 1.0x.
constexpr float PauseRootZoom(const MenuRenderConfig& config, bool enhanced)
{
    return enhanced && config.pause_zoom > 0.0f ? config.pause_zoom : 1.0f;
}

constexpr uint32_t kMenuWidth = 284, kMenuHeight = 222;

// The front end's rock art and its inset are two image widgets of the menu archive, and the menu code tags their
// draws (n64c_f3d_menu_art in n64c_hud.h): the rock is archive texture 1 (284x183, rows 18 to 200), the inset is
// archive texture 7 (67x73, rows 128 to 200). The renderer reads the tags and never works the art out from the
// combiner, the strips or the height of what was drawn.
enum class MenuArt { Rock, Inset };

// One tagged draw: the commands [first, end) counted from the start of the list, and the rows and columns it covers in
// menu pixels (bottom is the first row below it, right the first column past it).
struct MenuArtTag {
    size_t first, end;
    MenuArt art;
    unsigned top, bottom;
    unsigned left = 0, right = 0;
    float alpha = 1.0f;
};

struct MenuBackdrop {
    size_t first = 0, end = 0;    // The rock's draw, in commands.
    unsigned top = 0, bottom = 0; // Guest coordinates in quarter pixels.
    size_t layer_end = 0;         // The end of the rock layer: the rock's end, or its inset's when one follows.
    bool inset = false;           // The rock has the inset drawn right over it.
    // The console opening the inset glazes, in menu pixels (right and bottom exclusive). Empty without an inset.
    unsigned opening_left = 0, opening_top = 0, opening_right = 0, opening_bottom = 0;
    float alpha = 1.0f;           // Widget opacity [0..1] for Title rock backdrop synchronization.
    bool plugged = false;         // The inset plugs the rock at the rock's own opacity: the rock layer is whole rock.
    bool console_pane = false;    // The metal console frames the opening: the cover paints its lower left pane there.
    explicit operator bool() const { return first != end; }
};

// The backdrop of a page from its tagged draws in drawing order. A page that draws a rock over a parent's rock
// (an overlay options page) is covered by the last rock. The inset belongs to it when it is the next art drawn
// after that rock, so it zooms with the rock; any widget after it stays unzoomed.
inline MenuBackdrop MenuBackdropFromArt(const std::vector<MenuArtTag>& tags)
{
    constexpr unsigned quarters_per_pixel = 4;
    for (size_t i = tags.size(); i-- > 0;) {
        if (tags[i].art != MenuArt::Rock)
            continue;
        MenuBackdrop rock;
        rock.first = tags[i].first;
        rock.end = rock.layer_end = tags[i].end;
        rock.top = tags[i].top * quarters_per_pixel;
        rock.bottom = tags[i].bottom * quarters_per_pixel;
        rock.alpha = std::clamp(tags[i].alpha, 0.0f, 1.0f);
        if (i + 1 < tags.size() && tags[i + 1].art == MenuArt::Inset && tags[i + 1].first >= rock.end) {
            const MenuArtTag& inset = tags[i + 1];
            rock.layer_end = inset.end;
            rock.inset = true;
            rock.opening_left = inset.left;
            rock.opening_top = inset.top;
            rock.opening_right = inset.right;
            rock.opening_bottom = inset.bottom;
        }
        return rock;
    }
    return {};
}

// A frontend page whose rock art is zoomed over the whole window. Pause pages keep the live world.
// The remastered look switch keeps its meaning: with it off the art stays native, except that a
// widescreen window still never shows black pillars.
constexpr bool FillMenuBackdrop(const MenuRenderConfig& config, bool enhanced, bool remastered, bool widescreen)
{
    return enhanced && (remastered || widescreen) && (config.backdrop == Rock || config.backdrop == PauseRock);
}

// A Rock page paints its whole frame in every mode: the cartridge's rock covers only the centred 4:3 frame between
// the VI margins, so without this zoomed fill the page shows as a shrunken picture in a black border, Enhanced Menus
// off or on, wide window or 4:3. A pause rock page does so when Enhanced Menus is on.
constexpr bool FillMenuFrame(const MenuRenderConfig& config, bool enhanced)
{
    return config.backdrop == Rock || (enhanced && config.backdrop == PauseRock);
}

// Whether a page takes the window wide rock cover: every rock page but a pause page, a metallic console page included.
// The black either side of a console is the VI's 4:3 frame, not a background, and left black it cuts the page off at
// the 4:3 edge as a hard pillarbox (the Galaxy S21 Ultra report). A console page also gets its side assets
// (MenuExtendsFrameSides) over that rock.
constexpr bool MenuTakesRockCover(unsigned context)
{
    return context != N64C_MENU_PAUSE;
}

// Whether a tagged page with metallic frame bars gets its side assets drawn on a widescreen surface, with or without a
// rock cover under them (a pause page has none: its assets feather the bezel into the black).
constexpr bool MenuExtendsFrameSides(bool tagged, bool world_candidate, bool widescreen, bool bars_drawn,
                                     bool full_wide)
{
    return tagged && !world_candidate && widescreen && bars_drawn && !full_wide;
}

// A surface presented as a frontend page: a frontend context, or a pause whose list drew the rock panel.
constexpr bool MenuFrontendPage(unsigned context, bool rock_drawn)
{
    return context == N64C_MENU_MAIN || (context == N64C_MENU_PAUSE && rock_drawn);
}

// A frontend page of the cartridge's own full screen artwork (the title and press any button).
// Cover the window with the title's rock before drawing the logo and prompt at their native positions.
// Intro/legal (owner 0) and the legal/Acclaim studio logo screens (owner 2) are text and logos on pure black
// from edge to edge: they already fill the window with matching black, and zooming would crop text like WWW.ACCLAIM.NET.
// The same pages have the VI overscan dead border cropped out in every mode (CropOriginalPage), enhanced or not:
// the present frames the art by the rock's rows (kMenuWallpaperTop and kMenuWallpaperBottom through MenuRockArea).
constexpr bool CropOriginalPage(const MenuRenderConfig& config)
{
    return config.backdrop == Original && (config.needs & N64C_NEEDS_BORDER_CROP);
}
constexpr bool FillOriginalPage(const MenuRenderConfig& config, bool enhanced, bool remastered, bool widescreen)
{
    return enhanced && (remastered || widescreen) && CropOriginalPage(config);
}

// A rectangle of a surface in Fast3D FBO pixels (x from left, y from top).
struct MenuArea {
    uint32_t x, y, width, height;
};

// Where the cartridge's rock sits on a surface width x height wide, drawn at the aspect scale k: the
// centred 4:3 frame across, the rock's own rows down. The frontend's scissor stops one column short on
// the right, so the last column of the frame holds no rock. Leave it out, and one more pixel for the
// filter at the new edge.
//
// A bilinear (GL_LINEAR) sample reads the 2x2 texels around its position, so it reaches at most one texel past the
// position it is taken at. Every edge this file keeps clean of a neighbour (the unpainted last column, the 3D
// panel hole) is padded by that one texel.
inline constexpr float kLinearFilterReach = 1.0f;
// The rock art's own last three rows are the dark edge shading of the image: a measured property of the cartridge
// art (rows 198 to 200 of the 18..201 rock). Not derived from a VI value.
inline constexpr unsigned kMenuRockShadingRows = 3;
inline MenuArea MenuRockArea(const MenuBackdrop& rock, uint32_t width, uint32_t height, float k)
{
    constexpr float rows = (float)kMenuHeight * 4.0f;
    const float kx = std::max(k, 1.0f);
    const float ky = k > 0.0f && k < 1.0f ? 1.0f / k : 1.0f;
    const WideSpan frame = WideFrameSpan(0.0f, (float)width, (float)width, kx);
    const WideSpan vframe = WideFrameSpan(0.0f, (float)height, (float)height, ky);
    const uint32_t x = (uint32_t)std::clamp(std::lround(frame.x), 0L, (long)width);
    const float painted = frame.w * (float)(kMenuWidth - 1) / (float)kMenuWidth;
    const uint32_t end = (uint32_t)std::clamp(std::lround(frame.x + painted - kLinearFilterReach), (long)x, (long)width);
    // The image's last rows are its dark edge shading, which would show as a black band where the zoom
    // keeps the whole height (a 4:3 window). Leave them out too.
    constexpr float shading = (float)kMenuRockShadingRows * 4.0f; // rows in quarter pixels
    const float last = rock.bottom > rock.top + 2.0f * shading ? rock.bottom - shading : (float)rock.bottom;
    const uint32_t top = (uint32_t)std::clamp(std::lround(vframe.x + vframe.w * rock.top / rows), 0L, (long)height);
    const uint32_t bottom = (uint32_t)std::clamp(std::lround(vframe.x + vframe.w * last / rows), (long)top, (long)height);
    return {x, top, end - x, bottom - top};
}

// The part of a source that one uniform scale shows when it covers a destination: the larger of the
// two axis scales, so neither axis stretches and neither leaves a bar. Both fractions are of the
// source's own extent, centred. One of them is always 1.
struct MenuCover {
    float x, y;
};

inline MenuCover MenuCoverFraction(uint32_t source_width, uint32_t source_height, uint32_t width, uint32_t height)
{
    if (!source_width || !source_height || !width || !height)
        return {1.0f, 1.0f};
    const double across = (double)width * source_height, down = (double)height * source_width;
    return across >= down ? MenuCover{1.0f, (float)(down / across)} : MenuCover{(float)(across / down), 1.0f};
}

// The rock spans rows 18 through 200. Keep the lower part visible during menu transitions.
constexpr float kMenuWallpaperBias = 0.85f;
constexpr unsigned kMenuWallpaperTop = 18 * 4, kMenuWallpaperBottom = 201 * 4;
// ---- The Title page (F3dTitleCompose) -------------------------------------------------------------------------------
// The cartridge draws its Title as a precomposed splash over its clean rock. The cover copies the clean rock out of the
// art region first (F3dMenuCover, capture only) and clears the surface. The splash then fills the same art region: the
// rock again, the TUROK RAGE WARS logo with its baked drop shadow, and a baked dark ring that darkens the top and bottom
// rows. The game draws PRESS ANY BUTTON in its own font over the ring's lower rows. F3dTitleCompose covers the window
// with the clean rock alone, graded to calm stone under a smooth vignette, lifts the logo and the prompt out of the
// splash by their difference from the aligned clean rock, one sample per menu pixel, and draws each back at its own
// place.

// The art region in menu pixels: 282 painted columns (MenuRockArea leaves the frame's last two out) by its 180 rock rows.
// A menu pixel shows as kTitlePixelAspect times as wide as tall, as the 284x222 frame does on a 4:3 picture.
inline constexpr uint32_t kTitleArtColumns = kMenuWidth - 2;
inline constexpr uint32_t kTitleArtRows = (kMenuWallpaperBottom - kMenuWallpaperTop) / 4u - kMenuRockShadingRows;
inline constexpr float kTitlePixelAspect = (4.0f * kMenuHeight) / (3.0f * kMenuWidth);

// The surface texels one menu pixel of the art region covers across and down. The surface draws the cartridge's art
// magnified texel for texel, so the centre of each such block is that menu pixel exactly. MenuRockArea ends the art
// kLinearFilterReach short of the frame's 283 painted columns, so the frame's own pitch is the art's width plus that
// over 283.
struct TitleArtPitch {
    float x, y;
};
inline TitleArtPitch TitleArtPitchOf(const MenuArea& art)
{
    return {((float)art.width + kLinearFilterReach) / (float)(kMenuWidth - 1), (float)art.height / (float)kTitleArtRows};
}

// A box of the art region in menu pixels: columns x0 to x1 and rows y0 to y1, the ends excluded.
struct TitleArtRect {
    uint32_t x0, y0, x1, y1;
    constexpr uint32_t Width() const { return x1 - x0; }
    constexpr uint32_t Height() const { return y1 - y0; }
};
// The logo with its baked drop shadow, and its ink: the opaque logo the layout sizes and centres. On the live splash the
// logo differs from the clean rock on columns 40 to 240 and rows 50 to 131. Everything else in the box is the clean rock
// under the ring, so the lift leaves it clear.
inline constexpr TitleArtRect kTitleLogoBox{31, 43, 249, 139};
inline constexpr TitleArtRect kTitleLogoInk{40, 50, 240, 130};
// PRESS ANY BUTTON as the game draws it (columns 101 to 181, rows 166 to 172), with room round it, and its ink.
inline constexpr TitleArtRect kTitlePromptBox{93, 162, 190, 177};
inline constexpr TitleArtRect kTitlePromptInk{101, 166, 181, 172};
static_assert(kTitleLogoBox.y1 <= kTitlePromptBox.y0 && kTitlePromptBox.y1 <= kTitleArtRows &&
                  kTitleLogoBox.x1 <= kTitleArtColumns,
              "the boxes lie inside the art, the logo's above the prompt's");
// The luminance of the prompt's ink at the top of its blink (194 of 255 on the live splash). The lift reads how much
// of the ink covers each menu pixel from it, so the blink comes through as the game draws it.
inline constexpr float kTitlePromptInkLevel = 0.76f;
// How much of the lifted logo, prompt and shadows a fade frame shows. The lift undoes the fade (divides the surface by
// the fade's multiplier), and an 8-bit surface at a small multiplier holds a few steps of the splash: one step is
// 1/(255 * mul) of the splash, so coverage decided by a threshold swings from frame to frame as the multiplier moves.
// That was the shimmer of the logo and the prompt on the first frames of the Title's fade in. Below kTitleLiftFloor
// the sprites are not shown, above kTitleLiftFull they are whole, and between them they rise by a smoothstep, so no
// frame decides coverage from a handful of steps and no frame pops. The rock and its vignette are not lifted and fade
// proportionally from the first frame. kTitleSpriteGainGlsl is the GLSL twin.
inline constexpr float kTitleLiftFloor = 0.04f;
inline constexpr float kTitleLiftFull = 0.18f;
inline float TitleSpriteGain(float mul)
{
    const float t = std::clamp((mul - kTitleLiftFloor) / (kTitleLiftFull - kTitleLiftFloor), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

// The splash's baked ring darkens whole rows evenly, edge to edge: to 0.1 at the art's top row, clear from row 48 to
// row 142, and to 0.1 again at its bottom. Its strength on a row is the ratio of the splash to the clean rock in four
// columns of pure rock beside a sprite. The columns keep clear of the inset seam the cover bridges in its copy
// (columns 18 to 85 from row 110 down).
struct TitleRingTaps {
    uint32_t c0, c1, c2, c3;
};
inline constexpr TitleRingTaps kTitleLogoRingTaps{6, 12, 260, 268};
inline constexpr TitleRingTaps kTitlePromptRingTaps{198, 210, 222, 234};

// The vignette over the rock: a smooth top fade, a smooth bottom fade and a round radial fade, multiplied. No row is
// solid black. The top fade darkens by top_max at the top edge and clears at top_end. The bottom fade starts at
// bottom_start and darkens by bottom_max at the bottom edge. Both are fractions of the window height from the top. The
// radial fade is a circle in window pixels, so it never stretches on an ultrawide or a portrait window: its radius is
// in half diagonals, clear inside radial_inner and darkening by radial_max at radial_outer (the corners). Every fade is
// a smoothstep, so the light has no step and no kink. TitleVignetteShade is the light left at a window position.
// kTitleVignetteGlsl is its GLSL twin.
struct TitleVignette {
    float top_end, top_max;
    float bottom_start, bottom_max;
    float radial_inner, radial_outer, radial_max;
};
inline constexpr TitleVignette kTitleVignette{0.30f, 0.85f, 0.60f, 0.88f, 0.45f, 1.00f, 0.28f};
static_assert(kTitleVignette.top_end < kTitleVignette.bottom_start && kTitleVignette.top_max < 1.0f &&
                  kTitleVignette.bottom_max < 1.0f && kTitleVignette.radial_max < 1.0f &&
                  kTitleVignette.radial_inner < kTitleVignette.radial_outer,
              "the vignette leaves a clear middle and never reaches solid black");

// GLSL's smoothstep, for the CPU twins.
inline float TitleSmoothstep(float edge0, float edge1, float x)
{
    const float t = std::clamp((x - edge0) / (edge1 - edge0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

// The light the vignette leaves at window position (x, y) in fractions from the top left of a width x height window.
inline float TitleVignetteShade(float x, float y, uint32_t width, uint32_t height,
                                const TitleVignette& v = kTitleVignette)
{
    const float w = (float)std::max(width, 1u), h = (float)std::max(height, 1u);
    const float top = 1.0f - v.top_max * (1.0f - TitleSmoothstep(0.0f, v.top_end, y));
    const float bottom = 1.0f - v.bottom_max * TitleSmoothstep(v.bottom_start, 1.0f, y);
    const float d = std::hypot((x - 0.5f) * w, (y - 0.5f) * h) / (0.5f * std::hypot(w, h));
    const float round = 1.0f - v.radial_max * TitleSmoothstep(v.radial_inner, v.radial_outer, d);
    return top * bottom * round;
}
// win is the window position in fractions from the top left and size the window in pixels. fade holds (top_end,
// top_max, bottom_start, bottom_max) and radial holds (inner, outer, max).
inline constexpr const char* kTitleVignetteGlsl = R"(
        float title_shade(vec2 win, vec2 size, vec4 fade, vec3 radial) {
            float top = 1.0 - fade.y * (1.0 - smoothstep(0.0, fade.x, win.y));
            float bottom = 1.0 - fade.w * smoothstep(fade.z, 1.0, win.y);
            float d = length((win - 0.5) * size) / (0.5 * length(size));
            float round = 1.0 - radial.z * smoothstep(radial.x, radial.y, d);
            return top * bottom * round;
        }
)";

// A colour grade: saturation about the pixel's own luma, contrast about mid grey, then a luminance gain and a tint.
// TitleGradeColor applies it to a straight (not premultiplied) colour. kTitleGradeGlsl is its GLSL twin.
struct TitleGrade {
    float saturation, luminance, contrast;
    float tint_r, tint_g, tint_b;
};
inline constexpr float kTitleGradePivot = 0.5f;
// The rock is graded to faithful matte N64 stone with a gentle cool balance so it stays close to raw ROM brightness
// without oversaturation.
inline constexpr TitleGrade kTitleRockGrade{0.82f, 0.86f, 0.96f, 0.99f, 1.00f, 1.01f};
// The logo is graded softly to a matte finish, keeping its crimson and chrome faithful to the N64 art.
inline constexpr TitleGrade kTitleLogoGrade{0.90f, 0.97f, 0.98f, 1.0f, 1.0f, 1.0f};
// PRESS ANY BUTTON is tinted a warm stone silver. A tint is linear, so the blink and the fade come through in
// proportion.
inline constexpr float kTitlePromptTint[3] = {0.88f, 0.85f, 0.78f};

inline std::array<float, 3> TitleGradeColor(float r, float g, float b, const TitleGrade& grade)
{
    const float y = 0.299f * r + 0.587f * g + 0.114f * b;
    const float tint[3] = {grade.tint_r, grade.tint_g, grade.tint_b};
    std::array<float, 3> c{r, g, b};
    for (int i = 0; i < 3; ++i) {
        const float s = y + (c[i] - y) * grade.saturation;
        const float k = kTitleGradePivot + (s - kTitleGradePivot) * grade.contrast;
        c[i] = std::clamp(k * grade.luminance * tint[i], 0.0f, 1.0f);
    }
    return c;
}
// g holds (saturation, luminance, contrast).
inline constexpr const char* kTitleGradeGlsl = R"(
        vec3 title_grade(vec3 c, vec3 g, vec3 tint) {
            float y = dot(c, vec3(0.299, 0.587, 0.114));
            c = y + (c - y) * g.x;
            c = 0.5 + (c - 0.5) * g.z;
            return clamp(c * g.y * tint, 0.0, 1.0);
        }
)";

// The rock is softened in screen space after its smooth upscale, by a Gaussian of this sigma in window pixels on a
// 1080 pixel short side (scaled with the short side). The compose takes it as a 3x3 tap 1-2-1 kernel whose taps are
// sigma times the square root of two apart, which has that sigma.
inline constexpr float kTitleRockSoften = 1.1f;
inline float TitleRockSoftenStep(uint32_t width, uint32_t height)
{
    return kTitleRockSoften * std::sqrt(2.0f) * (float)std::min(width, height) / 1080.0f;
}

// The ringing free upscale of a premultiplied sprite on a sheet: a Mitchell-Netravali bicubic (B = C = 1/3) in nine
// bilinear taps, held inside the four texels nearest the sample. Mitchell is smooth with only small lobes, and the
// hold takes even those out, so no value ever passes its neighbours: no bright halo on a bevel or a glyph, and no
// dark ring beside one. The filter is linear wherever it is not held, so a blink or a fade comes through in
// proportion. size is the sheet in texels.
inline constexpr const char* kTitleUpscaleGlsl = R"(
        vec2 mitchell_near(vec2 x) {
            return ((7.0 * x - 12.0) * x * x + 16.0 / 3.0) / 6.0;
        }
        vec2 mitchell_far(vec2 x) {
            return (((-7.0 / 3.0) * x + 12.0) * x * x - 20.0 * x + 32.0 / 3.0) / 6.0;
        }
        vec4 title_upscale(sampler2D tex, vec2 uv, vec2 size) {
            vec2 pos = uv * size - 0.5;
            vec2 base = floor(pos);
            vec2 f = pos - base;
            vec2 w0 = mitchell_far(1.0 + f);
            vec2 w1 = mitchell_near(f);
            vec2 w2 = mitchell_near(1.0 - f);
            vec2 w3 = mitchell_far(2.0 - f);
            vec2 w12 = w1 + w2;
            vec2 t0 = (base - 0.5) / size;
            vec2 t3 = (base + 2.5) / size;
            vec2 t12 = (base + 0.5 + w2 / w12) / size;
            vec4 c = vec4(0.0);
            c += textureLod(tex, vec2(t0.x, t0.y), 0.0) * w0.x * w0.y;
            c += textureLod(tex, vec2(t12.x, t0.y), 0.0) * w12.x * w0.y;
            c += textureLod(tex, vec2(t3.x, t0.y), 0.0) * w3.x * w0.y;
            c += textureLod(tex, vec2(t0.x, t12.y), 0.0) * w0.x * w12.y;
            c += textureLod(tex, vec2(t12.x, t12.y), 0.0) * w12.x * w12.y;
            c += textureLod(tex, vec2(t3.x, t12.y), 0.0) * w3.x * w12.y;
            c += textureLod(tex, vec2(t0.x, t3.y), 0.0) * w0.x * w3.y;
            c += textureLod(tex, vec2(t12.x, t3.y), 0.0) * w12.x * w3.y;
            c += textureLod(tex, vec2(t3.x, t3.y), 0.0) * w3.x * w3.y;
            ivec2 last = textureSize(tex, 0) - 1;
            ivec2 i0 = clamp(ivec2(base), ivec2(0), last);
            ivec2 i1 = clamp(ivec2(base) + 1, ivec2(0), last);
            vec4 a = texelFetch(tex, i0, 0), b = texelFetch(tex, ivec2(i1.x, i0.y), 0);
            vec4 d = texelFetch(tex, ivec2(i0.x, i1.y), 0), e = texelFetch(tex, i1, 0);
            return clamp(c, min(min(a, b), min(d, e)), max(max(a, b), max(d, e)));
        }
)";

// Where the logo and the prompt stand, in fractions of the window. The logo's ink is `logo_height` tall with its centre
// `logo_centre` down. The prompt's ink centre is `prompt_centre` down, low in the calm dark of the bottom fade. Both
// are centred across. The logo's ink is never wider than `max_width` of the window, so a narrow window draws both
// smaller. Both are drawn at the logo's scale, so the prompt keeps the size the game gave it beside the logo.
struct TitleLayoutSpec {
    float logo_height, logo_centre, prompt_centre, max_width;
};
inline constexpr TitleLayoutSpec kTitleLayout{0.355f, 0.435f, 0.855f, 0.84f};
static_assert(kTitleLayout.logo_centre + kTitleLayout.logo_height * 0.5f <= kTitleVignette.bottom_start + 0.02f,
              "the logo stands in the clear middle, above the bottom fade");
static_assert(kTitleLayout.prompt_centre > kTitleVignette.bottom_start && kTitleLayout.prompt_centre < 0.95f,
              "the prompt rests low in the bottom fade, inside the window");

// The window pixels per menu row the logo is drawn at in a 1920x1080 window. The shadows are given in window pixels
// at that size and scale with the logo.
inline constexpr float kTitleScaleAt1080 = kTitleLayout.logo_height * 1080.0f / (float)kTitleLogoInk.Height();

// The drop shadow under a lifted sprite, in window pixels at 1080p (kTitleScaleAt1080): offset right and down, its
// blur radius, and its strength.
struct TitleShadow {
    float dx, dy, radius, strength;
};
// The logo's is a tight restrained contact shadow, so the logo sits on the stone with no dark soot round it.
inline constexpr TitleShadow kTitleLogoShadow{2.0f, 4.0f, 5.0f, 0.30f};
// The prompt's is a subtle dark edge under its glyphs.
inline constexpr TitleShadow kTitlePromptShadow{2.9f, 4.8f, 3.4f, 0.90f};

// A box of the art drawn at window pixels: x, y from the top left, w x h.
struct TitleSprite {
    float x, y, w, h;
};
struct TitleLayout {
    TitleSprite logo, prompt;
    float scale = 0.0f; // window pixels per menu row
};

// Where the logo and the prompt land in a width x height window. A menu pixel keeps its display aspect
// (kTitlePixelAspect), so neither sprite is ever stretched, and both lie whole inside the window at every aspect.
inline TitleLayout PlanTitleLayout(uint32_t width, uint32_t height, const TitleLayoutSpec& spec = kTitleLayout)
{
    if (!width || !height)
        return {};
    const float w = (float)width, h = (float)height;
    const float by_height = spec.logo_height * h / (float)kTitleLogoInk.Height();
    const float by_width = spec.max_width * w / ((float)kTitleLogoInk.Width() * kTitlePixelAspect);
    const float sy = std::min(by_height, by_width), sx = sy * kTitlePixelAspect;
    const auto place = [&](const TitleArtRect& box, const TitleArtRect& ink, float centre) {
        const float cx = (float)(ink.x0 + ink.x1) * 0.5f, cy = (float)(ink.y0 + ink.y1) * 0.5f;
        return TitleSprite{w * 0.5f - (cx - (float)box.x0) * sx, centre * h - (cy - (float)box.y0) * sy,
                           (float)box.Width() * sx, (float)box.Height() * sy};
    };
    return {place(kTitleLogoBox, kTitleLogoInk, spec.logo_centre),
            place(kTitlePromptBox, kTitlePromptInk, spec.prompt_centre), sy};
}

// The sheet the compose lifts the two sprites onto, one texel per menu pixel: the logo's box at the top left and the
// prompt's below it. kTitleSheetPad clear texels surround each, so the blurred lookups of one sprite's shadow never
// reach the other or the sheet's edge.
inline constexpr uint32_t kTitleSheetPad = 16;
struct TitleSheet {
    MenuArea logo, prompt; // where each box lands on the sheet
    uint32_t width = 0, height = 0;
};

inline constexpr TitleSheet PlanTitleSheet()
{
    constexpr uint32_t pad = kTitleSheetPad;
    return {{pad, pad, kTitleLogoBox.Width(), kTitleLogoBox.Height()},
            {pad, 2 * pad + kTitleLogoBox.Height(), kTitlePromptBox.Width(), kTitlePromptBox.Height()},
            2 * pad + std::max(kTitleLogoBox.Width(), kTitlePromptBox.Width()),
            3 * pad + kTitleLogoBox.Height() + kTitlePromptBox.Height()};
}

// The procedural shadow over a frontend backdrop: full brightness in the middle, darkening only near the window's own
// edges by `strength`, within `band` of the shorter window side. It is measured in pixels, so the band is equally wide
// on all four edges at every aspect: no stretched ellipse on ultrawide or portrait, and a corner darkens no more than
// `strength`. Symmetric across both axes. kBackdropShadowGlsl is its GLSL twin.
struct BackdropShadowShape {
    float strength, band;
};
// Menu pages take a light shadow behind their widgets. The Title takes its vignette instead (kTitleVignette).
inline constexpr BackdropShadowShape kMenuBackdropShadow{0.16f, 0.34f};
static_assert(kMenuBackdropShadow.band > 0.0f && kMenuBackdropShadow.band <= 0.5f,
              "a band of at most half the short side keeps the window centre at full brightness");

inline float BackdropShadow(float win_x, float win_y, uint32_t width, uint32_t height, BackdropShadowShape shape)
{
    const float sx = (float)std::max(width, 1u), sy = (float)std::max(height, 1u);
    const float short_side = std::min(sx, sy);
    const auto lit = [&](float win, float size) {
        const float w = std::clamp(win, 0.0f, 1.0f);
        const float edge = std::min(w, 1.0f - w) * size / short_side;
        const float t = std::clamp(edge / std::max(shape.band, 1e-4f), 0.0f, 1.0f);
        return 1.0f - (1.0f - t) * (1.0f - t);
    };
    return 1.0f - shape.strength * (1.0f - lit(win_x, sx) * lit(win_y, sy));
}

// win is the normalised window position from the top left, extent the presented size in pixels and shape the
// (strength, band) of a BackdropShadowShape.
inline constexpr const char* kBackdropShadowGlsl = R"(
        float backdrop_shadow(vec2 win, vec2 extent, vec2 shape) {
            vec2 w = clamp(win, vec2(0.0), vec2(1.0));
            vec2 size = max(extent, vec2(1.0));
            vec2 edge = min(w, 1.0 - w) * size / min(size.x, size.y);
            vec2 t = clamp(edge / max(shape.y, 1e-4), 0.0, 1.0);
            vec2 lit = 1.0 - (1.0 - t) * (1.0 - t);
            return 1.0 - shape.x * (1.0 - lit.x * lit.y);
        }
)";

// The visible region of the copied rock in texture coordinates, measured from the top.
struct MenuCoverWindow {
    MenuCover visible; // The fraction of the texture shown on each axis.
    MenuCover center;  // The texture UV at the middle of the window.
};

// Normalized UV rectangle inside the copied rock texture (bottom-up framebuffer coordinates) that holds a 3D panel
// drawn before the rock strips (e.g. the Trial map arena preview). Empty when no panel overlaps the copied rock.
struct MenuUvRect {
    float u0 = 0.0f, v0 = 0.0f, u1 = 0.0f, v1 = 0.0f;
    bool Empty() const { return u1 <= u0 || v1 <= v0; }
};

// Locate `panel` inside `copied` in normalized [0, 1] UVs, padded by the filter's reach (kLinearFilterReach) so linear
// filtering along the hole boundary never blends a 3D preview texel into the zoomed rock cover. The menu cover
// shader (n64c_f3d.cpp) mirrors the rock across the hole's edges: it is the one implementation of that sampling.
inline MenuUvRect MenuCoverHole(const MenuArea& copied, const PanelArea& panel)
{
    if (panel.Empty() || !copied.width || !copied.height)
        return {};
    const float x0 = (float)panel.x0 - (float)copied.x;
    const float y0 = (float)panel.y0 - (float)copied.y;
    const float x1 = (float)panel.x1 - (float)copied.x;
    const float y1 = (float)panel.y1 - (float)copied.y;
    if (x1 <= 0.0f || x0 >= (float)copied.width || y1 <= 0.0f || y0 >= (float)copied.height)
        return {};
    constexpr float pad = kLinearFilterReach;
    const float u0 = std::clamp((x0 - pad) / (float)copied.width, 0.0f, 1.0f);
    const float v0 = std::clamp((y0 - pad) / (float)copied.height, 0.0f, 1.0f);
    const float u1 = std::clamp((x1 + pad) / (float)copied.width, 0.0f, 1.0f);
    const float v1 = std::clamp((y1 + pad) / (float)copied.height, 0.0f, 1.0f);
    return u1 > u0 && v1 > v0 ? MenuUvRect{u0, v0, u1, v1} : MenuUvRect{};
}

// What the rock cover leaves out of its zoom: `keep` is the 3D panel whose unzoomed pixels stay where the cartridge drew
// them (the cover discards its writes there), `hole` the same panel in the copied rock so no zoomed sample reads it.
struct MenuCoverCut {
    PanelArea keep;
    MenuUvRect hole;
};

// The menu rows of a surface height tall at the aspect scale k: where row 0 starts and how many pixels one row spans.
struct MenuRows {
    float origin, pitch;
};

inline MenuRows MenuRowsOf(uint32_t height, float k)
{
    const float ky = k > 0.0f && k < 1.0f ? 1.0f / k : 1.0f;
    const WideSpan vframe = WideFrameSpan(0.0f, (float)height, (float)height, ky);
    return {vframe.x, vframe.w / (float)kMenuHeight};
}

// A box of menu pixels (right and bottom exclusive) on a surface width x height wide drawn at the aspect scale k: the
// centred 4:3 frame across kMenuWidth menu columns, kMenuHeight menu rows down the surface, as MenuRockArea places the
// rock.
inline PanelArea MenuBoxArea(unsigned left, unsigned top, unsigned right, unsigned bottom, uint32_t width,
                             uint32_t height, float k)
{
    const float kx = std::max(k, 1.0f);
    const WideSpan frame = WideFrameSpan(0.0f, (float)width, (float)width, kx);
    const MenuRows rows = MenuRowsOf(height, k);
    const auto column = [&](unsigned c) { return (int32_t)std::lround(frame.x + frame.w * (float)c / (float)kMenuWidth); };
    const auto row = [&](unsigned r) { return (int32_t)std::lround(rows.origin + rows.pitch * (float)r); };
    return {column(left), row(top), column(right), row(bottom)};
}

// The console opening of `rock` (the box its inset glazes) on a surface width x height wide drawn at the aspect scale
// k, in the pixels a noted panel uses (MenuBoxArea). Empty when the rock has no inset.
inline PanelArea MenuOpeningArea(const MenuBackdrop& rock, uint32_t width, uint32_t height, float k)
{
    if (!rock.inset || rock.opening_right <= rock.opening_left || rock.opening_bottom <= rock.opening_top)
        return {};
    return MenuBoxArea(rock.opening_left, rock.opening_top, rock.opening_right, rock.opening_bottom, width, height, k);
}

// The metal console's lower left pane. The console's left bar art (N64C_MENU_FRAME_IMAGE_LEFT, drawn the full height of
// the surface under Enhanced Menus) frames the rock's console opening from column 17.9 to 84.1 and from row 128.9 down
// to its bottom rail at row 209.5, measured on a 2400x1080 capture of Pause Options. The inset's box ends at row 201, so
// a pane of that box alone leaves zoomed rock showing above the rail. The pane spans the whole opening and reaches one
// menu pixel or more under the metal on every side, so the rails hide its edges.
inline constexpr unsigned kConsolePaneBottom = 212;

// The pane's glass, as the console's upper left OPTIONS pane reads on the same capture: an odd menu row of dark amber
// (35, 24, 3) over an even one of near black (3, 3, 3), in 8 bit sRGB.
inline constexpr float kConsolePaneLit[3] = {35.0f / 255.0f, 24.0f / 255.0f, 3.0f / 255.0f};
inline constexpr float kConsolePaneDark[3] = {3.0f / 255.0f, 3.0f / 255.0f, 3.0f / 255.0f};

// The console pane of `rock` on a surface width x height wide at the aspect scale k. Empty when the page has none.
inline PanelArea MenuConsolePaneArea(const MenuBackdrop& rock, uint32_t width, uint32_t height, float k)
{
    if (!rock.console_pane || rock.opening_left == 0 || rock.opening_right <= rock.opening_left ||
        rock.opening_right >= kMenuWidth || rock.opening_top == 0 || rock.opening_top >= kConsolePaneBottom)
        return {};
    return MenuBoxArea(rock.opening_left - 1, rock.opening_top - 1, rock.opening_right + 1, kConsolePaneBottom, width,
                       height, k);
}

// What the task drew before the cover, for its cut: the panels its perspective draws noted (PanelArea), whether one of
// them was a whole-frame view, and whether the page's rock covers everything drawn before it (the page declares
// N64C_NEEDS_SOLID_BACKDROP).
struct MenuCoverBehind {
    PanelArea noted;
    bool whole_view = false;
    bool solid = false;
};

// The cut for a cover of `rock`, copied from `copied`, over what the task drew before it. No rock, no cover and nothing
// to cut. A solid page shows nothing drawn before its rock: a 3D view under it (the live match under a pause options
// page) is covered with the rest. A noted panel is the 3D box of a console opening (the Trial arena preview): whatever
// the cartridge drew over it before the cover, its inset included, stays in that box, under the console the page draws
// next in the 4:3 frame. The inset's tag says nothing of what shows through it. Whatever 3D is behind the rock shows
// through the console opening the inset glazes, so the opening stays in place too: the live match drawn as a
// whole-frame view, then in the view the pause options camera eases from the whole frame down to its box, which
// covers only part of the opening on the way. The cut keeps the box bounding both.
inline MenuCoverCut MenuCoverPanelCut(const MenuBackdrop& rock, const MenuArea& copied, const MenuCoverBehind& behind,
                                      const PanelArea& opening)
{
    if (!rock)
        return {};
    // An Enhanced Menus solid page's rock layer is whole rock (SolidBackdrop): its inset plugs the opening at the rock's
    // own opacity, so the cover zooms it as drawn, with no hole and no mirrored fill to show as a seam. With Enhanced
    // Menus off the inset keeps its own opacity: the opening is painted over and excluded from the samples.
    if (behind.solid)
        return rock.inset && !rock.plugged ? MenuCoverCut{{}, MenuCoverHole(copied, opening)} : MenuCoverCut{};
    if (behind.noted.Empty() && !behind.whole_view)
        return {};
    const PanelArea& noted = behind.noted;
    PanelArea keep = noted.Empty() ? opening : noted;
    if (!noted.Empty() && !opening.Empty())
        keep = {std::min(noted.x0, opening.x0), std::min(noted.y0, opening.y0), std::max(noted.x1, opening.x1),
                std::max(noted.y1, opening.y1)};
    return {keep, MenuCoverHole(copied, keep)};
}

// The part of a source rectangle (top left origin, whole pixels) that one uniform scale shows
// across a width x height destination with nothing left over. center_y positions vertical slack
// (0.5 centres it; >0.5 keeps lower prompts like Press Any Button visible on ultra-wide windows).
inline PresentRect CoverSource(const PresentRect& source, uint32_t width, uint32_t height, float center_y = 0.5f)
{
    const MenuCover keep = MenuCoverFraction(source.width, source.height, width, height);
    const uint32_t kept_width = std::clamp((uint32_t)std::lround(source.width * keep.x), 1u, std::max(1u, source.width));
    const uint32_t kept_height =
        std::clamp((uint32_t)std::lround(source.height * keep.y), 1u, std::max(1u, source.height));
    const uint32_t slack_y = source.height - std::min(kept_height, source.height);
    const float bias = std::clamp(center_y, 0.0f, 1.0f);
    return {source.x + (source.width - std::min(kept_width, source.width)) / 2,
            source.y + (uint32_t)std::lround(slack_y * bias), kept_width, kept_height};
}

// The size the rock zoom must cover. A menu surface's height is a multiple of the cartridge's 222 rows (1920x1110 at
// 16:9, 1440x1110 at 4:3) while presentation fits it to the window (or its centred 4:3 frame when both widescreen and
// enhanced menus are off). Cover that presented size so the Main Menu rock matches the Title's CoverSource at both
// 16:9 and 4:3; fall back to the surface only when no window size is known.
struct MenuCoverTargetSize {
    uint32_t width, height;
};

inline MenuCoverTargetSize MenuCoverTarget(bool widescreen, uint32_t window_width, uint32_t window_height,
                                           uint32_t surface_width, uint32_t surface_height, bool enhanced = true)
{
    if (!window_width || !window_height)
        return {surface_width, surface_height};
    const PresentRect fit = FitPresentation(window_width, window_height, widescreen, widescreen || enhanced, true);
    return {fit.width, fit.height};
}

inline MenuCoverWindow WallpaperCoverWindow(const MenuArea& area, uint32_t width, uint32_t height)
{
    if (!area.width || !area.height)
        return {{1.0f, 1.0f}, {0.5f, 0.5f}};
    const PresentRect kept = CoverSource({0, 0, area.width, area.height}, width, height, kMenuWallpaperBias);
    const float w = (float)area.width, h = (float)area.height;
    return {{kept.width / w, kept.height / h},
            {(kept.x + kept.width * 0.5f) / w, (kept.y + kept.height * 0.5f) / h}};
}

// One cover of a surface: where its rock is, what the zoom shows of it and leaves out, and the console pane it paints.
struct MenuCoverPass {
    MenuArea area{};          // the rock on the surface, copied out of it
    MenuCoverWindow window{}; // the part of the copy one cover zoom shows
    MenuCoverCut cut{};       // the 3D panel the zoom keeps in place and the hole its samples skip
    PanelArea pane{};         // the console's lower left pane painted over the zoom (empty: none)
    MenuRows rows{};          // the surface's menu rows, which the pane's scanlines follow
    PanelArea seam{};         // the inset's box in the copy, whose edges the copy bridges (empty: none)
    int seam_band = 0;        // the texels on each side of a seam edge that the bridge replaces
    MenuCoverTargetSize target{}; // presented size for the symmetric backdrop shadow
    uint32_t width = 0, height = 0;
    explicit operator bool() const { return width && height && area.width && area.height; }
};

// The inset is drawn into the rock's console opening as its own texture rectangle, magnified about five times, so the
// filter blends each edge of it, and the rock's edge around the opening, with what lies past them: a dark line one menu
// pixel wide round the box, which the cover zooms to the thin dark lines seen on the main menu (x 121 and 576 from y 630
// down on a 1920x1080 capture: columns 18 and 85, row 128) and under the Title. Where the copy keeps the opening as drawn
// (no hole is cut), the copy bridges those edges: half a menu pixel on each side of an edge, at least one texel, is
// replaced by the straight line between the texels just past it (F3dMenuCover). The box is returned in texels of the
// copy (empty when there is no opening or it misses the copy), and `band` the half width.
inline PanelArea MenuInsetSeam(const PanelArea& opening, const MenuArea& copied, const MenuRows& rows, int& band)
{
    band = 0;
    if (opening.Empty() || !copied.width || !copied.height)
        return {};
    const PanelArea seam{opening.x0 - (int32_t)copied.x, opening.y0 - (int32_t)copied.y,
                         opening.x1 - (int32_t)copied.x, opening.y1 - (int32_t)copied.y};
    if (seam.x1 <= 0 || seam.y1 <= 0 || seam.x0 >= (int32_t)copied.width || seam.y0 >= (int32_t)copied.height)
        return {};
    band = std::max(1, (int)std::lround(rows.pitch * 0.5f));
    return seam;
}

// The cover of `rock` on a surface width x height wide drawn at the aspect scale k, zoomed to cover `target` (the
// presented size, MenuCoverTarget), over what the task drew before it (`behind`). Empty when there is nothing to cover.
// F3dMenuCover (f3d_menu_cover.h) draws it.
inline MenuCoverPass PlanMenuCover(const MenuBackdrop& rock, uint32_t width, uint32_t height, float k,
                                   const MenuCoverTargetSize& target, const MenuCoverBehind& behind)
{
    MenuCoverPass pass;
    if (!rock || !width || !height)
        return pass;
    pass.area = MenuRockArea(rock, width, height, k);
    if (!pass.area.width || !pass.area.height)
        return pass;
    pass.width = width;
    pass.height = height;
    pass.target = target;
    pass.window = WallpaperCoverWindow(pass.area, target.width, target.height);
    const PanelArea opening = MenuOpeningArea(rock, width, height, k);
    pass.cut = MenuCoverPanelCut(rock, pass.area, behind, opening);
    pass.pane = MenuConsolePaneArea(rock, width, height, k);
    pass.rows = MenuRowsOf(height, k);
    if (pass.cut.hole.Empty())
        pass.seam = MenuInsetSeam(opening, pass.area, pass.rows, pass.seam_band);
    return pass;
}
// Native outer x edges (in [0..kMenuWidth]) of full-height metallic grey menu frame bars drawn in the current frame.
// -1 means no bar was drawn on that side.
struct MenuFrameEdges {
    int left = -1;
    int right = -1;
    size_t left_offset = 0;
    size_t right_offset = 0;
    float left_alpha = 1.0f;
    float right_alpha = 1.0f;
    bool Any() const { return left >= 0 || right >= 0; }
    void Note(bool right_side, int native_x, size_t offset = 0, float alpha = 1.0f)
    {
        if (native_x < 0)
            native_x = 0;
        if (native_x > (int)kMenuWidth)
            native_x = (int)kMenuWidth;
        const float clamped_alpha = std::clamp(alpha, 0.0f, 1.0f);
        if (!right_side) {
            left = left < 0 ? native_x : std::min(left, native_x);
            if (offset >= left_offset) {
                left_offset = offset;
                left_alpha = clamped_alpha;
            }
        } else {
            right = right < 0 ? native_x : std::max(right, native_x);
            if (offset >= right_offset) {
                right_offset = offset;
                right_alpha = clamped_alpha;
            }
        }
    }
    void Merge(const MenuFrameEdges& other)
    {
        if (other.left >= 0)
            Note(false, other.left, other.left_offset, other.left_alpha);
        if (other.right >= 0)
            Note(true, other.right, other.right_offset, other.right_alpha);
    }
    // Drop metallic frame edges drawn before an opaque overlay rock covered them.
    void DropBefore(size_t offset)
    {
        if (left >= 0 && left_offset < offset) {
            left = -1;
            left_offset = 0;
            left_alpha = 1.0f;
        }
        if (right >= 0 && right_offset < offset) {
            right = -1;
            right_offset = 0;
            right_alpha = 1.0f;
        }
    }
};

// An Enhanced Menus page whose rock covers everything drawn before it (N64C_NEEDS_SOLID_BACKDROP). The rock leaves its
// console opening open for a 3D view, and the inset is the piece of rock art that plugs it. On such a page the menu
// code draws the inset at the opacity of the rock it plugs (Widget_DrawImageWidget), so the rock layer the cover copies
// is whole rock: nothing of a parent page, an earlier frame or the paused match is in it, and no hole is cut from it.
// `after_rock` holds the metal frame bars drawn after the rock layer. With the console's left bar among them the
// opening is the console's lower left pane, which the cover paints over the zoomed rock (MenuConsolePaneArea). A
// frameless page shows the zoomed rock alone there.
inline MenuBackdrop SolidBackdrop(MenuBackdrop rock, const MenuFrameEdges& after_rock)
{
    rock.plugged = rock.inset;
    rock.console_pane = rock.inset && after_rock.left >= 0;
    return rock;
}

// The finished outer edge of a metallic console on a widescreen surface. Plain
// rock shows outside the centred 4:3 frame, then the frame as the cartridge draws it, then one of the side
// assets is composited over each reported bar. An asset is 400 x 1080 RGBA, straight alpha, for a 1920 x 1080 picture:
// 320 columns outside the frame and 80 over its edge. It holds the rock's darkening and the console's shadow, the cut
// corners with the rock painted in, the grip, the dark line and the glint. The left asset serves every metal frame
// menu. The right bar is wide on Character Select and Equipment Select (a screen that declares N64C_NEEDS_WIDE_RIGHT_BAR) and narrow elsewhere.
inline constexpr uint32_t kFrameAssetWidth = 400, kFrameAssetHeight = 1080;
inline constexpr uint32_t kFrameAssetOutside = 320, kFrameAssetInside = 80;
inline constexpr float kFrameFillAlpha = 0.38f; // Black over the rock beyond an asset, as the asset's own outside.

enum class MenuFrameAsset { Left, RightWide, RightNarrow };

inline bool MenuFrameWideRight(int owner)
{
    const N64cScreen* screen = n64c_screen_find(owner);
    return screen && (screen->needs & N64C_NEEDS_WIDE_RIGHT_BAR);
}

// Where one asset lies on the target in whole pixels (x may be negative on a 16:9 target, where the asset's outer
// columns lie off screen), and the columns beyond it that take the plain darkening of the same black.
struct MenuFrameSide {
    MenuFrameAsset asset = MenuFrameAsset::Left;
    int x = 0, w = 0;
    uint32_t fill_x = 0, fill_w = 0;
    float alpha = 1.0f;
    explicit operator bool() const { return w > 0 && alpha > 0.0f; }
};

struct MenuFrameSides {
    MenuFrameSide left, right;
    explicit operator bool() const { return bool(left) || bool(right); }
};

// The assets for a metallic-frame menu (page owner) on a width x height surface at aspect scale k. Empty at 4:3
// (k <= 1) or when no metallic edge was reported. Each asset covers the full height and scales with the 4:3 frame.
inline MenuFrameSides MenuFrameSidesFor(const MenuFrameEdges& edges, uint32_t width, uint32_t height, float k,
                                        int owner)
{
    MenuFrameSides out;
    if (!edges.Any() || width < 4 || !height || k <= 1.0f)
        return out;
    const WideSpan frame = WideFrameSpan(0.0f, (float)width, (float)width, k);
    if (frame.w <= 0.0f)
        return out;
    const float scale = frame.w / (float)(kFrameAssetHeight * 4 / 3);
    const int w = (int)std::lround(kFrameAssetWidth * scale);
    if (edges.left >= 0 && edges.left_alpha > 0.0f) {
        MenuFrameSide s;
        s.asset = MenuFrameAsset::Left;
        s.x = (int)std::lround(frame.x - kFrameAssetOutside * scale);
        s.w = w;
        s.fill_w = (uint32_t)std::clamp(s.x, 0, (int)width);
        s.alpha = edges.left_alpha;
        out.left = s;
    }
    if (edges.right >= 0 && edges.right_alpha > 0.0f) {
        MenuFrameSide s;
        s.asset = MenuFrameWideRight(owner) ? MenuFrameAsset::RightWide : MenuFrameAsset::RightNarrow;
        s.x = (int)std::lround(frame.x + frame.w - kFrameAssetInside * scale);
        s.w = w;
        s.fill_x = (uint32_t)std::clamp(s.x + s.w, 0, (int)width);
        s.fill_w = width - s.fill_x;
        s.alpha = edges.right_alpha;
        out.right = s;
    }
    return out;
}
} // namespace N64c
