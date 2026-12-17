// SPDX-License-Identifier: GPL-3.0-or-later
// The display apply on a real window and render target (SDL's offscreen video driver, software GL): a request changes
// the window's pixels and the size the game renders at, a refused one leaves both exactly as they were with the reason
// returned, and the options screen shows that reason and keeps the prior options. The host's apply here is the real
// n64c_f3d_display; only its config is a variable.
#include "n64c_f3d.h"
#if RAGE_NATIVE_SETTINGS
#include "fast3d/f3d_menu_theme.h"
#include "ui/n64c_hud.h"
#endif
#include "ui/n64c_menu.h"
#include "ui/n64c_menu_pointer.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#ifdef N64C_TEST_WINDOW_PLACEMENT
#include <SDL3/SDL.h>

static unsigned placement_attempts;
static bool refuse_resize;

// Drive the offscreen driver's desktop-mode event through SDL's own display state.
struct SDL_VideoDisplay;
extern "C" SDL_VideoDisplay* SDL_GetVideoDisplay(SDL_DisplayID);
extern "C" void SDL_SetDesktopDisplayMode(SDL_VideoDisplay*, const SDL_DisplayMode*);

extern "C" bool SDLCALL __wrap_SDL_SetWindowPosition(SDL_Window*, int, int)
{
    ++placement_attempts;
    return SDL_SetError("wayland cannot position non-popup windows");
}

extern "C" bool SDLCALL __real_SDL_SetWindowSize(SDL_Window*, int, int);
extern "C" bool SDLCALL __wrap_SDL_SetWindowSize(SDL_Window* window, int width, int height)
{
    if (refuse_resize) {
        refuse_resize = false;
        return SDL_SetError("test resize refusal");
    }
    return __real_SDL_SetWindowSize(window, width, height);
}
#endif

static void check(bool ok, const char* what)
{
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(EXIT_FAILURE);
    }
}

static N64cF3d* f3d;
static int records;
static N64cOptions stored;

static void expect_sizes(uint32_t window_w, uint32_t window_h, uint32_t render_w, uint32_t render_h, const char* what)
{
    uint32_t ww, wh, rw, rh;
    n64c_f3d_sizes(f3d, &ww, &wh, &rw, &rh);
    if (ww != window_w || wh != window_h || rw != render_w || rh != render_h) {
        std::fprintf(stderr, "FAIL: %s: window %ux%u render %ux%u, expected window %ux%u render %ux%u\n", what, ww, wh, rw, rh,
                     window_w, window_h, render_w, render_h);
        std::exit(EXIT_FAILURE);
    }
}

static bool host_load(void*, N64cOptions*) { return false; }
static bool host_request(void*, const N64cOptions* requested, N64cOptions* effective, char* error, size_t capacity)
{
    int scale = requested->display.render_scale;
    if (!n64c_f3d_display(f3d, requested->display.fullscreen, requested->display.width, requested->display.height, scale,
                          &scale, error, capacity))
        return false;
    uint32_t window_w, window_h, render_w, render_h;
    n64c_f3d_sizes(f3d, &window_w, &window_h, &render_w, &render_h);
    effective->display.width = window_w;
    effective->display.height = window_h;
    effective->display.render_scale = scale;
    stored = *effective;
    records++;
    return true;
}
static void host_observe(void*, const N64cOptions*) {}

static void tap(unsigned button)
{
    OSContPad pad = {};
    pad.button = (u16)button;
    n64c_menu_filter(&pad, 0);
    pad = {};
    n64c_menu_filter(&pad, 0);
}

#ifdef N64C_TEST_WINDOW_PLACEMENT
static void desktop(uint32_t width, uint32_t height)
{
    const auto display = SDL_GetPrimaryDisplay();
    const auto* previous = SDL_GetDesktopDisplayMode(display);
    check(previous && !previous->internal, "the offscreen mode has no driver data");
    auto mode = *previous;
    mode.w = (int)width;
    mode.h = (int)height;
    SDL_SetDesktopDisplayMode(SDL_GetVideoDisplay(display), &mode);
    check(n64c_f3d_events(f3d), "pump the SDL display events");
}

static const uint32_t image = 0x10000;

static void present_solid(uint32_t width, uint32_t height, const std::string& shot, bool wide, bool menu = false)
{
    constexpr uint32_t dl = 0x100;
    const auto coords = [](unsigned x, unsigned y) { return (x << 14) | (y << 2); };
    const unsigned native_width = menu ? 284 : 320, native_height = menu ? 222 : 240;
    const uint32_t commands[] = {
        0xed000000, coords(native_width, native_height),
        0xff100000 | (native_width - 1), image,
        0xed000000, coords(native_width, native_height),
        0xef300000, 0,
        0xf7000000, 0x00010001,
        0xf6000000 | coords(native_width - 1, native_height - 1), 0,
        0xef300000, 0,
        0xf7000000, 0xf801f801,
        0xf6000000 | coords(native_width - 1, menu ? 200 : native_height - 1), coords(0, menu ? 18 : 0),
        0xdf000000, 0,
    };
    std::vector<uint8_t> ram(256 * 1024);
    std::memcpy(ram.data() + dl, commands, sizeof commands);
    const N64cGfxMem mem{ram.data(), (uint32_t)ram.size() - 1, 0};
    N64cDlStats stats{};
#if RAGE_NATIVE_SETTINGS
    if (menu)
        n64c_menu_context_with_owner(N64C_MENU_MAIN, 24, 24, 24);
    else
        n64c_menu_context(N64C_MENU_PAUSE, -1);
#else
    n64c_menu_context(menu ? N64C_MENU_MAIN : N64C_MENU_PAUSE, menu ? 24 : -1);
#endif
    n64c_f3d_vi_scanout(f3d, {200, 10, 200, 240, 5, native_width, 3, {40, 600, 20 * 1024, 512}});
    n64c_f3d_widescreen(f3d, wide);
    check(n64c_f3d_run(f3d, &mem, dl, &stats) > 0 && !stats.bad, "draw the solid picture");
    n64c_f3d_window_shot(f3d, shot.c_str());
    check(n64c_f3d_present(f3d, image), "present the solid picture");
    FILE* input = std::fopen(shot.c_str(), "rb");
    unsigned w, h;
    check(input && std::fscanf(input, "P6\n%u %u\n255", &w, &h) == 2 && std::fgetc(input) == '\n' &&
          w == width && h == height, "capture the live drawable");
    std::vector<uint8_t> pixels((size_t)w * h * 3);
    check(std::fread(pixels.data(), 1, pixels.size(), input) == pixels.size(), "read the full window capture");
    std::fclose(input);
    std::remove(shot.c_str());
    const auto red = [&](unsigned x, unsigned y) { return pixels[((size_t)y * w + x) * 3] > 200; };
    check(red(w / 2, h / 2), "the picture contains the solid fill");
#if RAGE_NATIVE_SETTINGS
    const bool fill = wide;
#else
    const bool fill = false;
#endif
    for (unsigned x = 0; x < w; ++x)
        check(red(x, 0) == fill && red(x, h - 1) == fill, "top and bottom follow the VI presentation mode");
    for (unsigned y = 0; y < h; ++y)
        check(red(0, y) == fill && red(w - 1, y) == fill, "both sides follow the VI presentation mode");
    if (menu)
        return;
    const auto pointer = n64c_menu_pointer_map(N64C_POINTER_GAME,
        {(float)w / 2, (float)h / 2, N64C_POINTER_HOVER}, (int)w, (int)h);
    const auto rect = n64c_menu_pointer_rect(N64C_POINTER_GAME);
    check(std::fabs(pointer.x - 0.5f) < 0.01f && rect.y * (fill ? -1 : 1) > 0.0f &&
          (rect.height > 1.0f) == fill, "game pointer uses the presented picture rectangle");
    if (fill)
        check(std::fabs(pointer.y - 105.0f / 240) < 0.01f, "pointer follows the vertical VI source crop");
    uint32_t oracle[64 * 48];
    check(n64c_f3d_read(f3d, image, oracle, 64, 48, 0) &&
          oracle[0] == 0xff000000 && oracle[24 * 64] == 0xff000000 &&
          (oracle[24 * 64 + 32] & 0xff) > 200 && oracle[47 * 64 + 32] == 0xff000000,
          "CPU readback still has all of its VI margins");
}

#if RAGE_NATIVE_SETTINGS
// Draws the solid frontend picture into the surface at address, with the screen owner set first.
static void draw_menu_surface(uint32_t address, int owner)
{
    constexpr uint32_t dl = 0x100;
    const auto coords = [](unsigned x, unsigned y) { return (x << 14) | (y << 2); };
    const unsigned w = 284, h = 222;
    const uint32_t commands[] = {
        0xed000000, coords(w, h),
        0xff100000 | (w - 1), address,
        0xed000000, coords(w, h),
        0xef300000, 0,
        0xf7000000, 0x00010001,
        0xf6000000 | coords(w - 1, h - 1), 0,
        0xef300000, 0,
        0xf7000000, 0xf801f801,
        0xf6000000 | coords(w - 1, 200), coords(0, 18),
        0xdf000000, 0,
    };
    std::vector<uint8_t> ram(512 * 1024);
    std::memcpy(ram.data() + dl, commands, sizeof commands);
    const N64cGfxMem mem{ram.data(), (uint32_t)ram.size() - 1, 0};
    N64cDlStats stats{};
    n64c_menu_context_with_owner(N64C_MENU_MAIN, owner, owner, owner);
    n64c_f3d_vi_scanout(f3d, {200, 10, 200, 240, 5, w, 3, {40, 600, 20 * 1024, 512}});
    n64c_f3d_widescreen(f3d, true);
    check(n64c_f3d_run(f3d, &mem, dl, &stats) > 0 && !stats.bad, "draw the frontend surface");
}

// True when every edge pixel of the presented surface is the red fill: the picture was zoomed over the whole window.
static bool presented_edges_red(uint32_t address, const std::string& shot)
{
    n64c_f3d_window_shot(f3d, shot.c_str());
    check(n64c_f3d_present(f3d, address), "present the frontend surface");
    FILE* input = std::fopen(shot.c_str(), "rb");
    unsigned w = 0, h = 0;
    check(input && std::fscanf(input, "P6\n%u %u\n255", &w, &h) == 2 && std::fgetc(input) == '\n', "capture the drawable");
    std::vector<uint8_t> pixels((size_t)w * h * 3);
    check(std::fread(pixels.data(), 1, pixels.size(), input) == pixels.size(), "read the capture");
    std::fclose(input);
    std::remove(shot.c_str());
    const auto red = [&](unsigned x, unsigned y) { return pixels[((size_t)y * w + x) * 3] > 200; };
    return red(0, 0) && red(w - 1, 0) && red(0, h - 1) && red(w - 1, h - 1) && red(0, h / 2) && red(w - 1, h / 2);
}

// A surface drawn as the Title keeps the Title's zoomed presentation after the owner moves on to the Main Menu, until a
// surface is drawn as the Main Menu: the window never shows the Title art unzoomed under the Main Menu's owner.
static void latched_presentation(const std::string& shot)
{
    const uint32_t title = 0x10000, main_menu = 0x30000;
    draw_menu_surface(title, 24);
    n64c_menu_context_with_owner(N64C_MENU_MAIN, 3, 3, 3);
    check(presented_edges_red(title, shot), "a surface drawn as the Title keeps the Title zoom after the owner is 3");
    draw_menu_surface(main_menu, 3);
    check(!presented_edges_red(main_menu, shot), "a surface drawn as the Main Menu is not zoomed as the Title");
    check(presented_edges_red(title, shot), "the Title surface still shows the Title zoom after the Main Menu drew");
}

// End-to-end Title rock composition + SetN64_DrawColorRectangle fade regression on phone (2400x1080)
// and portrait (540x960) windows: outer rock pillars/margins must fade in lockstep with the center Title
// across 1.0 (full bright), 0.5 (half fade), and 0.0 (full black hold frame) with zero black bars and zero pops.
static void title_fade_pipeline(const char* settings, uint32_t width, uint32_t height)
{
    const N64cF3dConfig config{nullptr, settings, width, height, 284, 222, 1, 1, 0};
    f3d = n64c_f3d_open(&config);
    check(f3d != nullptr, "open offscreen drawable for title fade pipeline");
    const std::string shot = std::string(settings) + ".titlefade.ppm";

    constexpr uint32_t dl = 0x100;
    const auto coords = [](unsigned x, unsigned y) { return (x << 14) | (y << 2); };
    const unsigned nw = 284, nh = 222;
    // SetN64_DrawColorRectangle GBI sequence: G_CYC_1CYCLE, G_RM_XLU_SURF (0x00504340), combine PRIMITIVE,
    // G_SETPRIMCOLOR(0, 0, 0, alpha), G_FILLRECT(0, 0, nw, nh).
    // widget_alpha models Title image widget alpha fade (args.alpha in Widget_DrawImageWidget): the synthetic rock
    // capture draws opaque and records widget_alpha, draw_menu_cover clears fb to black so the Title art blends cleanly
    // against black (avoiding double-blend 2a - a^2 vs a mismatch between center and phone pillars).
    const auto run_title_frame = [&](uint8_t fade_alpha, bool double_pass, uint8_t widget_alpha = 255) {
        std::vector<uint32_t> cmds;
        const auto push = [&](uint32_t w0, uint32_t w1) {
            cmds.push_back(w0);
            cmds.push_back(w1);
        };
        push(0xed000000, coords(nw - 1, nh - 1));
        push(0xff100000 | (nw - 1), image);
        push(0xed000000, coords(nw - 1, nh - 1));
        // Clear full framebuffer to black (G_RDPSETOTHERMODE: G_CYC_FILL, G_RM_NOOP).
        push(0xef300000, 0);
        push(0xf7000000, 0x00010001);
        push(0xf6000000 | coords(nw - 1, nh - 1), 0);
        const size_t menu_begin_bytes = cmds.size() * 4;
        // Draw tagged clean rock (rows 18..201) at full opacity bright red (R=255, G=0, B=0 -> 0xf801f801).
        const size_t rock_begin_bytes = cmds.size() * 4;
        push(0xef300000, 0);
        push(0xf7000000, 0xf801f801);
        push(0xf6000000 | coords(nw - 1, 200), coords(0, 18));
        const size_t rock_end_bytes = cmds.size() * 4;
        // Draw Title foreground art in the center with widget_alpha (blended onto fb via G_RM_XLU_SURF).
        if (widget_alpha == 255) {
            push(0xef300000, 0);
            push(0xf7000000, 0xf801f801);
            push(0xf6000000 | coords(nw - 1, 200), coords(0, 18));
        } else if (widget_alpha > 0) {
            push(0xe7000000, 0);
            push(0xef000000, 0x00504340u);
            push(0xfcffffff, 0xfffdf6fbu);
            push(0xfa000000, 0xff000000u | (uint32_t)widget_alpha); // red with widget_alpha
            push(0xf6000000 | coords(nw, 201), coords(0, 18));
        }
        const size_t menu_end_bytes = cmds.size() * 4;
        // Emit SetN64_DrawColorRectangle black fade overlay(s) after menu section.
        const auto push_fade = [&]() {
            if (fade_alpha == 0)
                return;
            push(0xe7000000, 0);                    // G_RDPPIPESYNC
            push(0xef000000, 0x00504340u);          // G_RDPSETOTHERMODE: G_CYC_1CYCLE, G_RM_XLU_SURF (preset 19)
            push(0xfcffffff, 0xfffdf6fbu);          // G_SETCOMBINE(0,0,0,PRIMITIVE, 0,0,0,PRIMITIVE)
            push(0xfa000000, (uint32_t)fade_alpha); // G_SETPRIMCOLOR(0, 0, 0, fade_alpha)
            push(0xf6000000 | coords(nw, nh), coords(0, 0));
        };
        push_fade();
        if (double_pass)
            push_fade();
        push(0xdf000000, 0); // G_ENDDL

        std::vector<uint8_t> ram(256 * 1024);
        std::memcpy(ram.data() + dl, cmds.data(), cmds.size() * sizeof(uint32_t));
        const uint8_t* root = ram.data() + dl;
        n64c_menu_context_with_owner(N64C_MENU_MAIN, 24, 24, 24);
        n64c_f3d_menu_section(root, root + menu_begin_bytes, 1);
        n64c_f3d_menu_art(root + rock_begin_bytes, root + rock_end_bytes, N64C_MENU_ART_ROCK_IMAGE, 18, 201, 0, 284,
                          (int)widget_alpha);
        n64c_f3d_menu_section(root, root + menu_end_bytes, 0);
        n64c_f3d_vi_scanout(f3d, {200, 10, 200, 240, 5, nw, 3, {40, 600, 20 * 1024, 512}});
        n64c_f3d_widescreen(f3d, true);
        const N64cGfxMem mem{ram.data(), (uint32_t)ram.size() - 1, 0};
        N64cDlStats stats{};
        check(n64c_f3d_run(f3d, &mem, dl, &stats) > 0 && !stats.bad, "run title fade display list");
        n64c_f3d_window_shot(f3d, shot.c_str());
        check(n64c_f3d_present(f3d, image), "present title fade surface");

        FILE* input = std::fopen(shot.c_str(), "rb");
        unsigned w = 0, h = 0;
        check(input && std::fscanf(input, "P6\n%u %u\n255", &w, &h) == 2 && std::fgetc(input) == '\n' &&
                  w == width && h == height,
              "capture title fade output");
        std::vector<uint8_t> pixels((size_t)w * h * 3);
        check(std::fread(pixels.data(), 1, pixels.size(), input) == pixels.size(), "read title fade pixels");
        std::fclose(input);
        std::remove(shot.c_str());
        return pixels;
    };

    const auto red_at = [&](const std::vector<uint8_t>& px, uint32_t x, uint32_t y) -> int {
        return (int)px[((size_t)y * width + x) * 3];
    };

    // 1. Full brightness (alpha=0): the rock fills the window edge to edge, graded to calm stone (kTitleRockGrade),
    // with no side bars, under the smooth vignette (kTitleVignette): dim at the top and bottom rows, never solid black.
    const uint32_t upper = height * 3 / 10;
    const auto bright = run_title_frame(0, true);
    const int b_tl = red_at(bright, 8, 8);
    const int b_br = red_at(bright, width - 9, height - 9);
    const int b_edge = red_at(bright, 8, height / 2);
    const int b_top = red_at(bright, width / 2, upper);
    const int b_center = red_at(bright, width / 2, height / 2);
    const float stone = 255.0f * N64c::TitleGradeColor(1.0f, 0.0f, 0.0f, N64c::kTitleRockGrade)[0];
    const auto lit = [&](uint32_t x, uint32_t y) {
        const float shade = N64c::TitleVignetteShade((x + 0.5f) / width, (y + 0.5f) / height, width, height);
        return (int)std::lround(stone * shade);
    };
    const auto near_lit = [&](int got, uint32_t x, uint32_t y) { return std::abs(got - lit(x, y)) <= 3; };
    check(near_lit(b_center, width / 2, height / 2) && near_lit(b_edge, 8, height / 2) &&
              near_lit(red_at(bright, width - 9, height / 2), width - 9, height / 2) &&
              near_lit(b_top, width / 2, upper) && b_tl > 0 && b_br > 0 && b_tl < b_center / 3 && b_br < b_center / 3,
          "full brightness title fills the window with graded stone edge to edge under a smooth vignette");

    const auto scaled_ok = [](int got, int full, double factor) -> bool {
        const int expected = (int)(full * factor + 0.5);
        return std::abs(got - expected) <= 6;
    };
    const int center_lit = lit(width / 2, height / 2);

    // 2. Partial fade (alpha=128, single pass -> ~50%): outer rock and center must fade in lockstep.
    const auto half = run_title_frame(128, false);
    const int half_edge = red_at(half, 8, height / 2);
    const int half_top = red_at(half, width / 2, upper);
    const int half_center = red_at(half, width / 2, height / 2);
    check(scaled_ok(half_center, center_lit, 0.5) && scaled_ok(half_edge, b_edge, 0.5) &&
              scaled_ok(half_top, b_top, 0.5) && scaled_ok(half_center, b_center, 0.5),
          "partial single-pass title fade matches outer rock and center brightness");

    // 3. Double-pass fade (alpha=128 twice -> ~25%): matches SetN64_DrawSessionFade + SetN64_BuildAndSubmitSessionFrame.
    const auto quarter = run_title_frame(128, true);
    const int q_edge = red_at(quarter, 8, height / 2);
    const int q_top = red_at(quarter, width / 2, upper);
    const int q_center = red_at(quarter, width / 2, height / 2);
    check(scaled_ok(q_center, center_lit, 0.25) && scaled_ok(q_edge, b_edge, 0.25) &&
              scaled_ok(q_top, b_top, 0.25) && scaled_ok(q_center, b_center, 0.25),
          "double-pass title fade matches outer rock and center brightness");

    // 4. Widget-alpha fade (widget_alpha=128, no RDP fade): outer rock and center must both be ~50% (no 0.75 double-blend).
    const auto widget_half = run_title_frame(0, false, 128);
    const int wh_edge = red_at(widget_half, 8, height / 2);
    const int wh_top = red_at(widget_half, width / 2, upper);
    const int wh_center = red_at(widget_half, width / 2, height / 2);
    check(scaled_ok(wh_center, center_lit, 0.5) && scaled_ok(wh_edge, b_edge, 0.5) &&
              scaled_ok(wh_top, b_top, 0.5) && scaled_ok(wh_center, b_center, 0.5),
          "widget-alpha title fade matches outer rock and center without double-blend");

    // 5. Combined widget-alpha (128) + session RDP fade (128) -> ~25% across outer rock and center.
    const auto combined = run_title_frame(128, false, 128);
    const int c_edge = red_at(combined, 8, height / 2);
    const int c_top = red_at(combined, width / 2, upper);
    const int c_center = red_at(combined, width / 2, height / 2);
    check(scaled_ok(c_center, center_lit, 0.25) && scaled_ok(c_edge, b_edge, 0.25) &&
              scaled_ok(c_top, b_top, 0.25) && scaled_ok(c_center, b_center, 0.25),
          "combined widget-alpha and session fade matches outer rock and center");

    // 6. Full black hold frame (alpha=255): every pixel across outer rock and center must be exact 0.
    const auto black = run_title_frame(255, true);
    bool any_lit = false;
    for (uint8_t v : black) {
        if (v != 0) {
            any_lit = true;
            break;
        }
    }
    check(!any_lit, "full black title fade frame has zero lit rock pixels anywhere in the window");

    n64c_f3d_close(f3d);
}
#endif

static void display_events()
{
    char error[160] = "";
    int scale;
    desktop(1920, 1080);
    expect_sizes(640, 480, 480, 360, "a windowed window keeps its size on a desktop mode change");
    check(n64c_f3d_display(f3d, N64C_WIN_BORDERLESS, 640, 480, 100, &scale, error, sizeof error),
          "enter borderless");
    desktop(1920, 936);
    expect_sizes(1920, 936, 1920, 936, "borderless follows the new desktop mode");

    check(n64c_f3d_display(f3d, N64C_WIN_FULLSCREEN, 640, 480, 100, &scale, error, sizeof error),
          "enter desktop fullscreen");
    desktop(1280, 720);
    expect_sizes(1280, 720, 1280, 720, "fullscreen follows the new desktop mode");
    char text[640];
    int line, text_scale;
    check(n64c_menu_text(text, sizeof text, &line, &text_scale) > 0 &&
          std::strstr(text, "RESOLUTION  1280x720"), "Video Options displays the new drawable");

    int count = 0;
    SDL_Window** windows = SDL_GetWindows(&count);
    check(windows && count == 1, "find the live offscreen window");
    check(SDL_SetWindowSize(windows[0], 1600, 900), "receive a window resize independently of the display mode");
    SDL_free(windows);
    check(n64c_f3d_events(f3d), "pump the window resize");
    expect_sizes(1600, 900, 1600, 900, "the compositor's drawable takes precedence");
}

static void presentation(const char* settings, uint32_t height)
{
    // The offscreen driver resizes SDL's window state, but its EGL surface
    // keeps the size it had at creation.
    const N64cF3dConfig config{nullptr, settings, 1920, height, 320, 240, 1, 1, 0};
    f3d = n64c_f3d_open(&config);
    check(f3d, "open an offscreen drawable at the capture size");
    const std::string shot = std::string(settings) + ".ppm";
    present_solid(1920, height, shot, true);
    present_solid(1920, height, shot, false);
#if RAGE_NATIVE_SETTINGS
    present_solid(1920, height, shot, true, true);
    latched_presentation(shot);
#endif
    n64c_f3d_close(f3d);
}
#endif

int main(int argc, char** argv)
{
    check(argc == 2, "usage: test_display SETTINGS_JSON");
    const N64cF3dConfig config = {nullptr, argv[1], 640, 480, 284, 222, 1, 1, 0};
    f3d = n64c_f3d_open(&config);
    check(f3d != nullptr, "the offscreen window opens");
    expect_sizes(640, 480, 640, 480, "start");

    char error[160] = "";
    int effective = 0;
#ifdef N64C_TEST_WINDOW_PLACEMENT
    const unsigned before_placement = placement_attempts;
#endif
    const bool applied = n64c_f3d_display(f3d, 0, 800, 600, 50, &effective, error, sizeof error);
    if (!applied) std::fprintf(stderr, "apply error: %s\n", error);
    check(applied && effective == 50, "a display change applies");
    expect_sizes(800, 600, 400, 300, "after the change the window and the render target are the new size");

#ifdef N64C_TEST_WINDOW_PLACEMENT
    check(placement_attempts == before_placement + 1, "a refused position does not restore the prior size");
    refuse_resize = true;
    check(!n64c_f3d_display(f3d, 0, 1024, 768, 100, &effective, error, sizeof error), "a refused resize fails the apply");
    check(std::strstr(error, "test resize refusal") != nullptr, "the resize error is preserved");
    check(!std::strstr(error, "Restore window"), "restoration tolerates the refused position");
    check(placement_attempts == before_placement + 2, "restoration requests placement once");
    expect_sizes(800, 600, 400, 300, "restoration preserves the prior size and scale");
#endif

    // An invalid scale leaves both the window and render size intact.
    error[0] = 0;
    check(!n64c_f3d_display(f3d, 0, 1024, 768, 10, &effective, error, sizeof error), "a refused scale fails the apply");
    check(std::strstr(error, "render scale 10%") != nullptr, "the reason is returned");
    expect_sizes(800, 600, 400, 300, "a refused apply rolls the window and the render target back");
    error[0] = 0;
    check(!n64c_f3d_display(f3d, 7, 1024, 768, 100, &effective, error, sizeof error) && std::strstr(error, "window mode 7"),
          "an unknown window mode is refused with its reason");
    expect_sizes(800, 600, 400, 300, "and changes nothing");
    check(n64c_f3d_display(f3d, 0, 640, 480, 100, &effective, error, sizeof error) && effective == 100, "back to the start");
    expect_sizes(640, 480, 640, 480, "start again");

    check(n64c_settings_bind(nullptr, host_load, host_request, host_observe), "the host binds");
    N64cOptions options;
    n64c_options_default(&options);
    const N64cPresentationCaps caps = {1, 1, 60};
    n64c_menu_configure(&options, 0, &caps);
    n64c_menu_context(N64C_MENU_PAUSE, -1);
    OSContPad pad = {};
    pad.button = 0x0020 | 0x0010; // L+R opens
    n64c_menu_filter(&pad, 0);
    pad = {};
    n64c_menu_filter(&pad, 0);
    check(n64c_menu_is_open(), "the screen opens");
    tap(0x0400);
    tap(0x0400); // resolution
    tap(0x0100); // the actual drawable is read-only
    N64cOptions now;
    check(n64c_menu_take(&now) == 0 && records == 0, "the readout never applies a window mode");
    char text[640];
    int line, scale;
    check(n64c_menu_text(text, sizeof text, &line, &scale) > 0 && std::strstr(text, "RESOLUTION  640x480") != nullptr,
          "the window's current drawable is shown");
    tap(0x0400); // render scale
    tap(0x0200);
    check((n64c_menu_take(&now) & N64C_DO_SCALE) && now.display.render_scale == 75 && records == 1,
          "the render scale applies in the running window");
    expect_sizes(640, 480, 480, 360, "the native window size stays fixed at 75 percent");
#ifdef N64C_TEST_WINDOW_PLACEMENT
    display_events();
#endif
    n64c_settings_unbind();

    // A restart: the window closes, a new one opens at the defaults, and the stored choices (the settings the game keeps)
    // put it back to the same window and render size.
    check(stored.display.render_scale == 75 && stored.display.width == 640 && stored.display.height == 480,
          "the stored options hold the changed render scale and window choice");
    const N64cDisplaySettings kept = stored.display;
    n64c_f3d_close(f3d);
    f3d = n64c_f3d_open(&config);
    check(f3d != nullptr, "the window opens again");
    expect_sizes(640, 480, 640, 480, "a new start begins at the defaults");
    int restored = 0;
    check(n64c_f3d_display(f3d, kept.fullscreen, kept.width, kept.height, kept.render_scale, &restored, error, sizeof error) &&
              restored == 75,
          "the stored choices apply on the next start");
    expect_sizes(640, 480, 480, 360, "the render scale reads the same after the restart");
    stored.display.width = 800;
    stored.display.height = 600;
    const N64cDisplaySettings window = stored.display;
    check(n64c_f3d_display(f3d, N64C_WIN_WINDOWED, window.width, window.height, window.render_scale, &restored, error,
                           sizeof error) && restored == 75,
          "a changed window size applies");
    n64c_f3d_close(f3d);
    f3d = n64c_f3d_open(&config);
    check(f3d != nullptr, "the window opens a second time");
    check(n64c_f3d_display(f3d, N64C_WIN_WINDOWED, window.width, window.height, window.render_scale, &restored, error,
                           sizeof error) && restored == 75,
          "the stored window choice applies on the next start");
    expect_sizes(800, 600, 600, 450, "the window choice and render scale read the same after the restart");
    n64c_f3d_close(f3d);
#ifdef N64C_TEST_WINDOW_PLACEMENT
    presentation(argv[1], 1080);
    presentation(argv[1], 936);
#if RAGE_NATIVE_SETTINGS
    title_fade_pipeline(argv[1], 2400, 1080);
    title_fade_pipeline(argv[1], 540, 960);
#endif
#endif
    std::puts("display ok");
    return 0;
}
