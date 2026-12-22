/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Authentic first-run missing-pack screen (cartridge "NO CONTROLLER PAK DETECTED" aesthetic) + SDL3 file dialog. */
#include "sys/sys_first_run.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_dialog.h>
#include <ctype.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "sys/sys_public.h"

enum { FR_W = 426, FR_H = 240 };

/* Minimal crisp 5x7 uppercase + digit + punctuation bitmap font (zero external asset dependency). */
static const uint8_t *glyph5x7(char ch)
{
    static const uint8_t k_blank[7] = {0, 0, 0, 0, 0, 0, 0};
    static const struct {
        char c;
        uint8_t rows[7];
    } k_font[] = {
        {'A', {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}},
        {'B', {0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E}},
        {'C', {0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E}},
        {'D', {0x1C, 0x12, 0x11, 0x11, 0x11, 0x12, 0x1C}},
        {'E', {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F}},
        {'F', {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10}},
        {'G', {0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F}},
        {'H', {0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}},
        {'I', {0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E}},
        {'J', {0x07, 0x02, 0x02, 0x02, 0x12, 0x12, 0x0C}},
        {'K', {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11}},
        {'L', {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F}},
        {'M', {0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11}},
        {'N', {0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11}},
        {'O', {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}},
        {'P', {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10}},
        {'Q', {0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D}},
        {'R', {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11}},
        {'S', {0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E}},
        {'T', {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04}},
        {'U', {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}},
        {'V', {0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04}},
        {'W', {0x11, 0x11, 0x11, 0x15, 0x15, 0x1B, 0x11}},
        {'X', {0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11}},
        {'Y', {0x11, 0x11, 0x0A, 0x04, 0x04, 0x04, 0x04}},
        {'Z', {0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F}},
        {'0', {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E}},
        {'1', {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E}},
        {'2', {0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F}},
        {'3', {0x1E, 0x01, 0x01, 0x0E, 0x01, 0x01, 0x1E}},
        {'4', {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02}},
        {'5', {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E}},
        {'6', {0x0E, 0x10, 0x1E, 0x11, 0x11, 0x11, 0x0E}},
        {'7', {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08}},
        {'8', {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E}},
        {'9', {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x01, 0x0E}},
        {'.', {0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x0C}},
        {',', {0x00, 0x00, 0x00, 0x00, 0x04, 0x04, 0x08}},
        {':', {0x00, 0x0C, 0x0C, 0x00, 0x0C, 0x0C, 0x00}},
        {'-', {0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00}},
        {'/', {0x01, 0x02, 0x02, 0x04, 0x08, 0x08, 0x10}},
        {'\\', {0x10, 0x08, 0x08, 0x04, 0x02, 0x02, 0x01}},
        {'_', {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1F}},
        {'!', {0x04, 0x04, 0x04, 0x04, 0x04, 0x00, 0x04}},
        {'(', {0x02, 0x04, 0x08, 0x08, 0x08, 0x04, 0x02}},
        {')', {0x08, 0x04, 0x02, 0x02, 0x02, 0x04, 0x08}},
    };
    const char up = (char)toupper((unsigned char)ch);
    for (size_t i = 0; i < sizeof k_font / sizeof k_font[0]; ++i)
        if (k_font[i].c == up) return k_font[i].rows;
    return k_blank;
}

static void put_px(uint8_t *rgba, int x, int y, uint8_t r, uint8_t g, uint8_t b, uint8_t a)
{
    if (x < 0 || x >= FR_W || y < 0 || y >= FR_H) return;
    uint8_t *p = rgba + ((size_t)y * FR_W + (size_t)x) * 4u;
    if (a == 255) {
        p[0] = r;
        p[1] = g;
        p[2] = b;
        p[3] = 255;
    } else {
        const unsigned inv = 255u - a;
        p[0] = (uint8_t)((r * a + p[0] * inv) / 255u);
        p[1] = (uint8_t)((g * a + p[1] * inv) / 255u);
        p[2] = (uint8_t)((b * a + p[2] * inv) / 255u);
        p[3] = 255;
    }
}

static void fill_rect(uint8_t *rgba, int x, int y, int w, int h, uint8_t r, uint8_t g, uint8_t b, uint8_t a)
{
    for (int py = y; py < y + h; ++py)
        for (int px = x; px < x + w; ++px) put_px(rgba, px, py, r, g, b, a);
}

static void draw_centered(uint8_t *rgba, int y, int scale, const char *text, uint8_t r, uint8_t g, uint8_t b)
{
    if (!text || !text[0]) return;
    const size_t len = strlen(text);
    const int adv = 6 * scale;
    int x = (FR_W - (int)len * adv) / 2;
    for (size_t i = 0; i < len; ++i) {
        const uint8_t *rows = glyph5x7(text[i]);
        for (int ry = 0; ry < 7; ++ry) {
            for (int rx = 0; rx < 5; ++rx) {
                if ((rows[ry] & (1u << (4 - rx))) == 0) continue;
                fill_rect(rgba, x + rx * scale + 1, y + ry * scale + 1, scale, scale, 0, 0, 0, 200);
                fill_rect(rgba, x + rx * scale, y + ry * scale, scale, scale, r, g, b, 255);
            }
        }
        x += adv;
    }
}

/* Renders an authentic cartridge "NO CONTROLLER PAK DETECTED" style panel onto a 426x240 RGBA surface. */
static void render_missing_pack_frame(uint8_t *rgba, const char *user_dir, const char *notice, uint64_t ticks_ms)
{
    /* Deep textured stone-steel backdrop with subtle scanlines. */
    for (int y = 0; y < FR_H; ++y) {
        const int scan = (y & 1) ? -5 : 0;
        const int grad = (y * 16) / FR_H;
        for (int x = 0; x < FR_W; ++x) {
            const int v = 18 + grad + scan;
            const uint8_t c = (uint8_t)(v < 0 ? 0 : v);
            put_px(rgba, x, y, c, (uint8_t)(c + 3), (uint8_t)(c + 6), 255);
        }
    }

    /* Centred CRT steel glass panel with amber rim matching mwui_theme.c. */
    const int px = 34, py = 36, pw = FR_W - 68, ph = FR_H - 72;
    fill_rect(rgba, px + 4, py + 4, pw, ph, 0, 0, 0, 170);
    fill_rect(rgba, px, py, pw, ph, 18, 24, 30, 240);
    /* Outer amber rim + inner steel bevel. */
    fill_rect(rgba, px, py, pw, 2, 218, 152, 34, 255);
    fill_rect(rgba, px, py + ph - 2, pw, 2, 218, 152, 34, 255);
    fill_rect(rgba, px, py, 2, ph, 218, 152, 34, 255);
    fill_rect(rgba, px + pw - 2, py, 2, ph, 218, 152, 34, 255);
    fill_rect(rgba, px + 4, py + 4, pw - 8, 1, 78, 92, 108, 255);
    fill_rect(rgba, px + 4, py + ph - 5, pw - 8, 1, 78, 92, 108, 255);

    draw_centered(rgba, py + 18, 2, "NO RAGE WARS DATA DETECTED", 255, 208, 64);
    fill_rect(rgba, px + 24, py + 38, pw - 48, 1, 160, 112, 32, 255);

    draw_centered(rgba, py + 52, 1, "NO TUROK RAGE WARS PACK IS INSTALLED YET.", 208, 140, 38);
    draw_centered(rgba, py + 66, 1, "SELECT YOUR N64 ROM FILE TO EXTRACT IT NOW", 184, 178, 166);
    draw_centered(rgba, py + 78, 1, "OR DROP ROMS INTO YOUR ROMS FOLDER:", 184, 178, 166);

    char path_line[64] = "";
    if (user_dir && user_dir[0]) {
        const size_t n = strlen(user_dir);
        if (n > 46u)
            snprintf(path_line, sizeof path_line, "...%s/ROMS", user_dir + n - 43u);
        else
            snprintf(path_line, sizeof path_line, "%s/ROMS", user_dir);
        draw_centered(rgba, py + 92, 1, path_line, 184, 178, 166);
    }

    if (notice && notice[0]) {
        char clipped[56];
        snprintf(clipped, sizeof clipped, "%.55s", notice);
        draw_centered(rgba, py + 112, 1, clipped, 240, 110, 90);
    }

    /* Gently pulsing authentic gold prompt. */
    const bool bright = ((ticks_ms / 450u) & 1u) == 0u;
    draw_centered(rgba, py + 136, 1, "PRESS ANY BUTTON TO SELECT ROM", bright ? 255 : 208, bright ? 216 : 148,
                  bright ? 80 : 40);
}

/* ---- Native OS file picker (SDL_ShowOpenFileDialog) ---- */

typedef struct {
    atomic_bool done;
    bool ok;
    char path[4096];
} PickState;

static void SDLCALL on_dialog_done(void *userdata, const char *const *filelist, int filter)
{
    (void)filter;
    PickState *st = (PickState *)userdata;
    if (filelist && filelist[0] && filelist[0][0]) {
        snprintf(st->path, sizeof st->path, "%s", filelist[0]);
        st->ok = true;
    } else {
        st->ok = false;
    }
    atomic_store(&st->done, true);
}

static bool pick_file_dialog(const SDL_DialogFileFilter *filters, int filter_count, char *out_path, size_t out_cap)
{
    if (!out_path || !out_cap) return false;
    out_path[0] = '\0';

    PickState st = {0};
    atomic_store(&st.done, false);
    SDL_ShowOpenFileDialog(on_dialog_done, &st, Sys_Window(), filters, filter_count, nullptr, false);

    while (!atomic_load(&st.done)) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_EVENT_QUIT) return false;
        }
        SDL_Delay(10);
    }
    if (!st.ok || !st.path[0]) return false;
    snprintf(out_path, out_cap, "%s", st.path);
    return true;
}

bool Sys_PickRomDialog(char *out_path, size_t out_cap)
{
    static const SDL_DialogFileFilter filters[] = {
        {"N64 ROMs", "z64;v64;n64;rom;bin;zip"},
        {"All files", "*"},
    };
    return pick_file_dialog(filters, 2, out_path, out_cap);
}

bool Sys_PickControllerPakDialog(char *out_path, size_t out_cap)
{
    static const SDL_DialogFileFilter filters[] = {
        {"N64 Controller Pak", "mpk;pak;n64;dex"},
        {"All files", "*"},
    };
    return pick_file_dialog(filters, 2, out_path, out_cap);
}

bool Sys_FirstRunPromptRom(const char *user_dir, const char *initial_notice, Sys_FirstRunImportFn import_fn, void *ctx)
{
    if (!import_fn) return false;
    uint8_t *rgba = calloc((size_t)FR_W * FR_H, 4u);
    if (!rgba) return false;

    char notice[512] = "";
    if (initial_notice && initial_notice[0]) snprintf(notice, sizeof notice, "%s", initial_notice);

    bool installed = false;
    bool quit = false;
    while (!installed && !quit) {
        render_missing_pack_frame(rgba, user_dir, notice, SDL_GetTicks());
        (void)Sys_VideoPresentRgba(rgba, FR_W, FR_H);

        bool trigger_pick = false;
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_EVENT_QUIT || ev.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) {
                quit = true;
                break;
            }
            if (ev.type == SDL_EVENT_KEY_DOWN) {
                if (ev.key.key == SDLK_ESCAPE) {
                    quit = true;
                    break;
                }
                trigger_pick = true;
            } else if (ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN || ev.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
                trigger_pick = true;
            }
        }
        if (quit) break;

        if (trigger_pick) {
            char picked[4096] = "";
            if (Sys_PickRomDialog(picked, sizeof picked)) {
                char err[512] = "";
                if (import_fn(picked, err, sizeof err, ctx)) {
                    installed = true;
                    break;
                }
                snprintf(notice, sizeof notice, "%s", err[0] ? err : "UNRECOGNIZED OR UNSUPPORTED ROM");
            }
        } else {
            SDL_Delay(16);
        }
    }

    free(rgba);
    return installed;
}
