/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The prepack screen: native resolution SDF text with no missing glyph, smooth coverage, and keyboard, mouse and gamepad input. */
#include <stdlib.h>
#include <string.h>

#include "motech/font.h"
#include "sys/sys_prepack.h"
#include "test_check.h"

static const SysPrepackScreen k_rom_screen = {
    .title = "MonkeyWars needs your game data",
    .body = "No Turok Rage Wars pack is installed yet. Choose your ROM file to extract it now, "
            "or drop your ROM files into your roms folder:\nThen start the game again.",
    .detail = "/home/player/.local/share/MonkeyWars/with/a/very/long/path/that/must/wrap/or/break/roms",
    .notice = "This ROM is not a supported dump (checksum mismatch).",
    .primary = "Select ROM",
    .secondary = "Quit",
    .hint = "Enter, click or A to select    Esc or B to quit",
};

static void render_native(uint32_t w, uint32_t h, const SysPrepackScreen *screen, uint8_t **out, SysPrepackFrame *frame) {
    uint8_t *rgba = malloc((size_t)w * h * 4u);
    Test_Check(rgba != nullptr, "frame buffer allocates");
    memset(rgba, 0xCD, (size_t)w * h * 4u);
    const SysPrepackInput input = {.focus = 0, .hover = -1};
    char err[256];
    const bool ok = Sys_PrepackRender(rgba, w, h, screen, &input, frame, err, sizeof err);
    if (!ok)
        (void)fprintf(stderr, "render %ux%u: %s\n", w, h, err);
    Test_Check(ok, "the screen renders at the native size");
    *out = rgba;
}

static size_t count_ink(const char *s) {
    size_t n = 0;
    for (; s && *s; ++s)
        if (*s != ' ' && *s != '\n')
            ++n;
    return n;
}

static bool in_bounds(SysPrepackRect r, uint32_t w, uint32_t h) {
    return r.x >= 0 && r.y >= 0 && r.w > 0 && r.h > 0 && (uint32_t)(r.x + r.w) <= w && (uint32_t)(r.y + r.h) <= h;
}

static void test_sdf_alpha(void) {
    for (int step = 1; step <= 20; ++step) {
        const float size = 12.0f * (float)step; /* 12 to 240 pixels */
        const float range = motech_font_sdf_range(size);
        Test_Check(range > 0.0f, "the field range is positive");
        const float per_pixel = 127.0f / range; /* sample units per screen pixel */
        Test_Check(Sys_PrepackSdfAlpha(128.0f, range) > 0.499f && Sys_PrepackSdfAlpha(128.0f, range) < 0.501f,
                   "the glyph edge is half covered");
        Test_Check(Sys_PrepackSdfAlpha(128.0f - 0.5f * per_pixel, range) <= 0.001f, "half a pixel outside is clear");
        Test_Check(Sys_PrepackSdfAlpha(128.0f + 0.5f * per_pixel, range) >= 0.999f, "half a pixel inside is solid");
        Test_Check(Sys_PrepackSdfAlpha(255.0f, range) == 1.0f && Sys_PrepackSdfAlpha(0.0f, range) == 0.0f,
                   "the field ends are solid and clear");
        float prev = 0.0f;
        for (int v = 0; v <= 255; ++v) {
            const float a = Sys_PrepackSdfAlpha((float)v, range);
            Test_Check(a >= prev && a >= 0.0f && a <= 1.0f, "coverage rises smoothly with the sample");
            prev = a;
        }
    }
}

static void test_ascii(void) {
    char out[32];
    Sys_PrepackAscii(out, sizeof out, "a\xC3\xA9" "b\tc\nd");
    Test_Check(strcmp(out, "a??b c\nd") == 0, "bytes without a glyph become a question mark");
    Sys_PrepackAscii(out, 4, "abcdef");
    Test_Check(strcmp(out, "abc") == 0, "the copy is cut at the capacity");
}

static void test_layout_native(uint32_t w, uint32_t h) {
    uint8_t *rgba;
    SysPrepackFrame frame;
    render_native(w, h, &k_rom_screen, &rgba, &frame);

    const size_t expected = count_ink(k_rom_screen.title) + count_ink(k_rom_screen.body) + count_ink(k_rom_screen.detail) +
                            count_ink(k_rom_screen.notice) + count_ink(k_rom_screen.primary) +
                            count_ink(k_rom_screen.secondary) + count_ink(k_rom_screen.hint);
    Test_Check(frame.glyphs_expected == expected, "every character with ink is counted");
    Test_Check(frame.glyphs_drawn == expected, "every glyph of every string is drawn, none missing");
    Test_Check(frame.button_count == 2, "two buttons");
    Test_Check(in_bounds(frame.button[0], w, h) && in_bounds(frame.button[1], w, h), "buttons sit inside the frame");
    Test_Check(frame.button[0].x + frame.button[0].w <= frame.button[1].x, "buttons do not overlap");
    Test_Check(Sys_PrepackHit(&frame, (float)frame.button[0].x + 2.0f, (float)frame.button[0].y + 2.0f) == 0 &&
                   Sys_PrepackHit(&frame, (float)frame.button[1].x + 2.0f, (float)frame.button[1].y + 2.0f) == 1 &&
                   Sys_PrepackHit(&frame, 1.0f, 1.0f) == -1,
               "hit testing finds each button");

    /* The backdrop is dark obsidian with a gradient and every pixel is opaque. */
    const uint8_t *top = rgba + ((size_t)3u * w + 3u) * 4u;
    const uint8_t *bottom = rgba + ((size_t)(h - 4u) * w + 3u) * 4u;
    Test_Check(top[3] == 255 && bottom[3] == 255, "pixels are opaque");
    Test_Check(top[0] < 40 && top[1] < 40 && top[2] < 48 && bottom[0] < 24 && bottom[2] < 24, "the backdrop is dark");
    Test_Check(top[0] > bottom[0] && top[2] > bottom[2], "the backdrop is a gradient");

    /* Gold accent: the focused button is filled gold. */
    const SysPrepackRect b = frame.button[0];
    const uint8_t *fill = rgba + ((size_t)(b.y + 8) * w + (size_t)(b.x + b.w / 2)) * 4u;
    Test_Check(fill[0] > 190 && fill[1] > 140 && fill[2] < 120, "the focused button is gold");

    /* Antialiasing is one pixel wide: few edge pixels compared with solid text pixels, at any size. */
    size_t solid = 0, partial = 0;
    const SysPrepackRect t = {0, 0, (int)w, (int)(h / 3)};
    for (int y = t.y; y < t.y + t.h; ++y) {
        for (int x = t.x; x < t.x + t.w; ++x) {
            const uint8_t *p = rgba + ((size_t)y * w + (size_t)x) * 4u;
            if (p[0] > 225 && p[1] > 220 && p[2] > 205)
                ++solid;
            else if (p[0] > 100 && p[0] <= 225 && p[1] > 90)
                ++partial;
        }
    }
    Test_Check(solid > 400, "the title has solid ink");
    Test_Check(partial * 100 < solid * 55, "edges are a thin ramp, not a blur");
    free(rgba);
}

static void test_fails_fast(void) {
    char err[256];
    uint8_t *rgba = malloc((size_t)320u * 200u * 4u);
    Test_Check(rgba != nullptr, "buffer allocates");
    SysPrepackFrame frame;
    const SysPrepackInput input = {.focus = 0, .hover = -1};
    SysPrepackScreen bad = k_rom_screen;
    bad.title = "Caf\xC3\xA9";
    Test_Check(!Sys_PrepackRender(rgba, 320, 200, &bad, &input, &frame, err, sizeof err) && strstr(err, "no glyph"),
               "a byte without a glyph is refused, not replaced");
    Test_Check(!Sys_PrepackRender(rgba, 8, 8, &k_rom_screen, &input, &frame, err, sizeof err), "a tiny frame is refused");
    bad = k_rom_screen;
    bad.title = nullptr;
    Test_Check(!Sys_PrepackRender(rgba, 320, 200, &bad, &input, &frame, err, sizeof err), "a missing title is refused");
    free(rgba);
}

static void test_notice_and_small(void) {
    SysPrepackScreen notice = {
        .title = "Your extracted game data is damaged",
        .body = "The game data is damaged (CRC mismatch).\n\nDrop your ROM into the roms folder again.",
        .primary = "Close",
        .hint = "Enter, click or A to close",
        .error = true,
    };
    const uint32_t sizes[][2] = {{640, 360}, {1280, 720}, {1920, 1080}, {2560, 1440}, {3840, 2160}, {800, 1280}};
    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; ++i) {
        uint8_t *rgba;
        SysPrepackFrame frame;
        render_native(sizes[i][0], sizes[i][1], &notice, &rgba, &frame);
        Test_Check(frame.button_count == 1 && in_bounds(frame.button[0], sizes[i][0], sizes[i][1]),
                   "a notice has one button inside the frame");
        Test_Check(frame.glyphs_drawn == frame.glyphs_expected, "no glyph is missing at this size");
        free(rgba);
    }
}

static void test_rom_loader(void) {
    const SysPrepackScreen loader = {
        .rom_loader = true,
        .detail = "/home/player/.local/share/MonkeyWars/roms",
        .notice = "This ROM is not a supported dump (checksum mismatch).",
        .hint = "Enter, click or A to select    Esc or B to quit",
    };
    const uint32_t sizes[][2] = {{640, 360}, {1280, 720}, {1920, 1080}, {3840, 2160}, {800, 1280}};
    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; ++i) {
        const uint32_t w = sizes[i][0], h = sizes[i][1];
        uint8_t *rgba;
        SysPrepackFrame frame;
        render_native(w, h, &loader, &rgba, &frame);
        Test_Check(frame.glyphs_drawn == frame.glyphs_expected && frame.glyphs_drawn > 100, "the whole screen is drawn");
        Test_Check(frame.button_count == 1 && Sys_PrepackHit(&frame, 1.0f, 1.0f) == 0 &&
                       Sys_PrepackHit(&frame, (float)w - 1.0f, (float)h - 1.0f) == 0,
                   "the whole window selects");
        Test_Check(rgba[0] == 0 && rgba[1] == 0 && rgba[2] == 0 && rgba[3] == 255, "the screen is black");

        uint8_t *dark = malloc((size_t)w * h * 4u);
        Test_Check(dark != nullptr, "buffer allocates");
        const SysPrepackInput hidden = {.hover = -1, .cursor_hidden = true};
        char err[256];
        Test_Check(Sys_PrepackRender(dark, w, h, &loader, &hidden, &frame, err, sizeof err), "the dark half draws");
        Test_Check(memcmp(rgba, dark, (size_t)w * h * 4u) != 0, "the cursor blinks");
        free(dark);
        free(rgba);
    }
}

static SDL_Event key(SDL_Keycode k) {
    SDL_Event e;
    memset(&e, 0, sizeof e);
    e.type = SDL_EVENT_KEY_DOWN;
    e.key.key = k;
    return e;
}

static SDL_Event pad(SDL_GamepadButton b) {
    SDL_Event e;
    memset(&e, 0, sizeof e);
    e.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN;
    e.gbutton.button = (Uint8)b;
    return e;
}

static void test_input(void) {
    uint8_t *rgba;
    SysPrepackFrame frame;
    render_native(1920, 1080, &k_rom_screen, &rgba, &frame);
    free(rgba);
    SysPrepackInput in = {.focus = 0, .hover = -1};

    SDL_Event e = key(SDLK_RETURN);
    Test_Check(Sys_PrepackEvent(&e, &frame, &in, 1, 1) == SYS_PREPACK_PRIMARY, "Enter selects");
    e = key(SDLK_SPACE);
    Test_Check(Sys_PrepackEvent(&e, &frame, &in, 1, 1) == SYS_PREPACK_PRIMARY, "Space selects");
    e = key(SDLK_ESCAPE);
    Test_Check(Sys_PrepackEvent(&e, &frame, &in, 1, 1) == SYS_PREPACK_CANCEL, "Escape quits");
    e = key(SDLK_TAB);
    Test_Check(Sys_PrepackEvent(&e, &frame, &in, 1, 1) == SYS_PREPACK_REDRAW && in.focus == 1, "Tab moves the focus");
    e = key(SDLK_RETURN);
    Test_Check(Sys_PrepackEvent(&e, &frame, &in, 1, 1) == SYS_PREPACK_SECONDARY, "Enter on the second button quits");
    e = key(SDLK_RETURN);
    e.key.repeat = true;
    Test_Check(Sys_PrepackEvent(&e, &frame, &in, 1, 1) == SYS_PREPACK_NONE, "a held key does not repeat");

    in.focus = 0;
    e = pad(SDL_GAMEPAD_BUTTON_SOUTH);
    Test_Check(Sys_PrepackEvent(&e, &frame, &in, 1, 1) == SYS_PREPACK_PRIMARY, "A selects");
    e = pad(SDL_GAMEPAD_BUTTON_DPAD_RIGHT);
    Test_Check(Sys_PrepackEvent(&e, &frame, &in, 1, 1) == SYS_PREPACK_REDRAW && in.focus == 1, "the d-pad moves the focus");
    e = pad(SDL_GAMEPAD_BUTTON_EAST);
    Test_Check(Sys_PrepackEvent(&e, &frame, &in, 1, 1) == SYS_PREPACK_CANCEL, "B quits");
    e = pad(SDL_GAMEPAD_BUTTON_BACK);
    Test_Check(Sys_PrepackEvent(&e, &frame, &in, 1, 1) == SYS_PREPACK_CANCEL, "Back quits");

    memset(&e, 0, sizeof e);
    e.type = SDL_EVENT_GAMEPAD_AXIS_MOTION;
    e.gaxis.axis = SDL_GAMEPAD_AXIS_LEFTX;
    e.gaxis.value = 30000;
    in.focus = 0;
    Test_Check(Sys_PrepackEvent(&e, &frame, &in, 1, 1) == SYS_PREPACK_REDRAW && in.focus == 1, "a stick push moves the focus");
    Test_Check(Sys_PrepackEvent(&e, &frame, &in, 1, 1) == SYS_PREPACK_NONE, "a held stick moves it once");
    e.gaxis.value = 0;
    (void)Sys_PrepackEvent(&e, &frame, &in, 1, 1);
    e.gaxis.value = -30000;
    Test_Check(Sys_PrepackEvent(&e, &frame, &in, 1, 1) == SYS_PREPACK_REDRAW && in.focus == 0, "the stick moves it back");

    /* Mouse in window units that are half the pixel size, as on a 2x display. */
    memset(&e, 0, sizeof e);
    e.type = SDL_EVENT_MOUSE_MOTION;
    e.motion.x = ((float)frame.button[1].x + 5.0f) / 2.0f;
    e.motion.y = ((float)frame.button[1].y + 5.0f) / 2.0f;
    Test_Check(Sys_PrepackEvent(&e, &frame, &in, 2, 2) == SYS_PREPACK_REDRAW && in.hover == 1 && in.focus == 1,
               "hover finds the button in native pixels");
    memset(&e, 0, sizeof e);
    e.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    e.button.button = SDL_BUTTON_LEFT;
    e.button.x = ((float)frame.button[0].x + 5.0f) / 2.0f;
    e.button.y = ((float)frame.button[0].y + 5.0f) / 2.0f;
    Test_Check(Sys_PrepackEvent(&e, &frame, &in, 2, 2) == SYS_PREPACK_PRIMARY, "a click on Select ROM selects");
    e.button.x = 1.0f;
    e.button.y = 1.0f;
    Test_Check(Sys_PrepackEvent(&e, &frame, &in, 2, 2) == SYS_PREPACK_NONE, "a click outside does nothing");
    e.button.x = ((float)frame.button[1].x + 5.0f) / 2.0f;
    e.button.y = ((float)frame.button[1].y + 5.0f) / 2.0f;
    Test_Check(Sys_PrepackEvent(&e, &frame, &in, 2, 2) == SYS_PREPACK_SECONDARY, "a click on Quit quits");
    memset(&e, 0, sizeof e);
    e.type = SDL_EVENT_WINDOW_CLOSE_REQUESTED;
    Test_Check(Sys_PrepackEvent(&e, &frame, &in, 1, 1) == SYS_PREPACK_CANCEL, "closing the window quits");
}

int main(void) {
    test_sdf_alpha();
    test_ascii();
    test_layout_native(1920, 1080);
    test_layout_native(3840, 2160);
    test_notice_and_small();
    test_fails_fast();
    test_rom_loader();
    test_input();
    puts("prepack: ok");
    return 0;
}
