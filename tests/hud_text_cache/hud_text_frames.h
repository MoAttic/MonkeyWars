/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Frames of a match full of text, for the test and the benchmark of the text cache: the real game text draw, HUD layer, font
 * layout and renderer HUD, and the real menu text. Two views of a split screen draw twelve lines each with their drop shadows. Most
 * lines stay, a clock changes ten times a second, a ticker moves and a name fades. Only the resource cache and the window are
 * replaced (--wrap). R_FramePass gives every pass to Frames_Digest first, so two builds can be compared quad by quad.
 */
#ifndef HUD_TEXT_FRAMES_H
#define HUD_TEXT_FRAMES_H

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "TYPES.H"
#include "COMMON/FONT_STYLE_AND_GLYPH_OPERATIONS.H"
#include "ONSCRN/HUD_DRAW.H"
#include "motech/status.h"
#include "qcommon/com_format.h"
#include "qcommon/com_hash.h"
#include "renderer/r_font.h"
#include "renderer/r_hud.h"
#include "renderer/r_plugin.h"
#include "test_check.h"
#include "ui/ui_text.h"

extern s32 g_creditsTextDrawingEnabled, g_hudReferenceViewportWidth, g_hudReferenceViewportHeight;
extern void Onscrn_DrawTextF(void *text, f32 x, f32 y, s32 alpha, s32 centred, s32 shadow, f32 scaleX, f32 scaleY);

enum { FRAMES_W = 1920, FRAMES_H = 1080, FRAMES_VIEWS = 2, FRAMES_CELL = 20, FRAMES_LINE = 128 };

static bool frames_digesting;
static uint64_t frames_digest = COM_FNV64_OFFSET;
static UI_Font frames_font;

/* ---- what stands in ---- */

void *wrap_Scene_StartWorldEffect(void *world, int32_t id, int32_t flags, int32_t extra) __asm__("__wrap_Scene_StartWorldEffect");
void *wrap_Scene_StartWorldEffect(void *world, int32_t id, int32_t flags, int32_t extra) {
    static int font;
    (void)world, (void)id, (void)flags, (void)extra;
    return &font;
}
void wrap_Cache_UnlockResource(void *cache, void *resource) __asm__("__wrap_Cache_UnlockResource");
void wrap_Cache_UnlockResource(void *cache, void *resource) { (void)cache, (void)resource; }
bool wrap_Sys_SetRenderSize(uint32_t width, uint32_t height) __asm__("__wrap_Sys_SetRenderSize");
bool wrap_Sys_SetRenderSize(uint32_t width, uint32_t height) { return width == 0 && height == 0; }
bool wrap_Sys_RenderTargetSize(uint32_t *width, uint32_t *height) __asm__("__wrap_Sys_RenderTargetSize");
bool wrap_Sys_RenderTargetSize(uint32_t *width, uint32_t *height) {
    *width = FRAMES_W;
    *height = FRAMES_H;
    return true;
}

/** Takes bytes into the digest. */
static void frames_take(const void *bytes, size_t size) { frames_digest = Com_Fnv64Bytes(frames_digest, bytes, size); }

int real_R_FramePass(const R_Pass *pass) __asm__("__real_R_FramePass");
int wrap_R_FramePass(const R_Pass *pass) __asm__("__wrap_R_FramePass");
int wrap_R_FramePass(const R_Pass *pass) {
    if (frames_digesting && pass->has_mesh) {
        const R_Mesh *mesh = &pass->mesh;
        for (size_t i = 0; i < mesh->vertex_count; ++i) {
            frames_take(mesh->vertices[i].position, sizeof mesh->vertices[i].position);
            frames_take(mesh->vertices[i].color, sizeof mesh->vertices[i].color);
            frames_take(mesh->vertices[i].uv, sizeof mesh->vertices[i].uv);
        }
        frames_take(mesh->indices, mesh->index_count * sizeof *mesh->indices);
        for (size_t i = 0; i < mesh->batch_count; ++i) {
            const R_Batch *batch = &mesh->batches[i];
            const R_Texture *texture = &mesh->textures[mesh->materials[batch->material_index].texture_index];
            frames_take(&batch->index_count, sizeof batch->index_count);
            frames_take(&pass->draw_states[batch->draw_state_index].glyph_shadow_strength, sizeof(float));
            frames_take(texture->rgba8, (size_t)texture->width * texture->height * 4u);
        }
    }
    return real_R_FramePass(pass);
}

static bool frames_target(uint32_t *width, uint32_t *height) { return wrap_Sys_RenderTargetSize(width, height); }
static bool frames_resize(uint32_t width, uint32_t height) { return (void)width, (void)height, true; }
static bool frames_update(const R_Mesh *resources, size_t keep) { return (void)resources, (void)keep, true; }
static bool frames_render(const R_CommandList *commands) { return commands != nullptr; }
static bool frames_present(void) { return true; }
static bool frames_capture(unsigned char **rgb, uint32_t *width, uint32_t *height) {
    return (void)rgb, (void)width, (void)height, false;
}
static void frames_free(unsigned char *rgb) { (void)rgb; }

/** Takes a quad of the menu text. */
static int frames_quad(void *self, const MoTechQuad *quad) {
    (void)self;
    if (frames_digesting) {
        frames_take(&quad->dst, sizeof quad->dst);
        frames_take(&quad->src, sizeof quad->src);
        frames_take(&quad->color, sizeof quad->color);
    }
    return MOTECH_OK;
}
static const MoTechRendererApi frames_renderer = {.draw_quad = frames_quad};

/* ---- the start ---- */

/** Hands the glyphs of both match fonts to the font cache, each with an image of its own. */
static void frames_glyphs(void) {
    for (int language = 0; language <= 1; ++language)
        for (unsigned code = '!'; code <= 0xFF; ++code) {
            if ((language == 0 ? g_fontAlternateGlyphLookup : g_fontGlyphLookup)[code] == 255)
                continue;
            const int width = language == 0 ? 24 : 12, height = language == 0 ? 24 : 16;
            uint8_t texels[24 * 24 / 2];
            for (size_t i = 0; i < sizeof texels; ++i)
                texels[i] = (uint8_t)(i * 31u + code * 7u + (unsigned)language);
            R_FontRememberCell(language, code, texels, width, height, width);
        }
}

/** Binds the renderer and both fonts. The cartridge fonts have capitals, digits, marks and É. */
static void frames_start(void) {
    static R_HostSys sys; /* the renderer keeps its address */
    sys = (R_HostSys){.present = frames_present,
                           .capture_to_memory = frames_capture,
                           .free_capture = frames_free,
                           .render_target_size = frames_target,
                           .update_resources = frames_update,
                           .render = frames_render,
                           .set_render_size = frames_resize};
    Test_Check(R_PluginBind(&sys, false) == MOTECH_OK, "the platform binds");
    g_hudReferenceViewportWidth = 480;
    g_hudReferenceViewportHeight = 360;
    for (unsigned code = 0; code < 256; ++code) {
        const bool drawn = (code >= '!' && code <= '`') || code == 0xC9;
        g_fontGlyphLookup[code] = g_fontAlternateGlyphLookup[code] = drawn ? (u8)(code - '!') : 255;
    }
    frames_glyphs();
    static uint8_t rgba[16 * (FRAMES_CELL + 2 * UI_FONT_GUTTER) * 6 * (FRAMES_CELL + 2 * UI_FONT_GUTTER) * 4];
    static MoTechImage atlas;
    atlas = (MoTechImage){16 * (FRAMES_CELL + 2 * UI_FONT_GUTTER), 6 * (FRAMES_CELL + 2 * UI_FONT_GUTTER), rgba};
    UI_FontMetrics metrics = {.letter_spacing = 1, .line_height = FRAMES_CELL, .bank_count = 1};
    for (unsigned i = 0; i < UI_FONT_COUNT; ++i)
        metrics.widths[i] = (int8_t)(8 + i % 11);
    Test_Check(UI_FontInit(&frames_font, &(const MoTechImage *){&atlas}, &metrics) == MOTECH_OK, "the menu font binds");
}

/* ---- the frames ---- */

/** Writes a line of a frame. */
#define frames_line(line, ...) Test_Check(Com_Format(line, FRAMES_LINE, __VA_ARGS__), "a line fits")

/** Draws the match text of one frame. */
static void frames_match(int frame, int language) {
    static const char *const names[] = {"CYCLOPS", "Ren\xC3\xA9", "LORD OF THE DEAD", "ADON", "MISHAP"};
    char line[FRAMES_LINE];
    g_creditsTextDrawingEnabled = language;
    g_tutorialStatusBars.envR = 255;
    g_tutorialStatusBars.envG = 200;
    g_tutorialStatusBars.envB = 40;
    g_tutorialStatusBars.width = g_tutorialStatusBars.height = language == 0 ? 0.5f : 1.0f;
    Hud_FrameOpen();
    for (int view = 0; view < FRAMES_VIEWS; ++view) {
        const float top = (float)view * 180.0f;
        Hud_PanelBegin(FRAMES_VIEWS, view, 0.0f, top, 480.0f, 180.0f);
        for (int row = 0; row < 5; ++row) {
            frames_line(line, "%d. %s", row + 1, names[row]);
            Onscrn_DrawTextF(line, 20.0f, top + 20.0f + 12.0f * (float)row, 255, 0, 1, 0.5f, 0.5f);
            frames_line(line, "%d", 25 - 3 * row + frame / 97);
            Onscrn_DrawTextF(line, 200.0f, top + 20.0f + 12.0f * (float)row, 255, 0, 1, 0.5f, 0.5f);
        }
        const int tenths = frame / 6;
        frames_line(line, "TIME %d:%02d.%d", tenths / 600, tenths / 10 % 60, tenths % 10);
        Onscrn_DrawTextF(line, 240.0f, top + 4.0f, 255, 1, 1, 0.5f, 0.5f);
        frames_line(line, "%s FRAGGED %s", names[view], names[view + 2]);
        Onscrn_DrawTextF(line, 300.0f - 0.37f * (float)(frame % 200), top + 160.0f, 255 - frame % 64, 0, 1, 0.5f, 0.5f);
        Hud_PanelEnd(FRAMES_VIEWS);
    }
    Hud_FrameDiscard();
}

/** Draws the menu text of one frame: each line is measured and drawn, and the chosen one breathes. */
static void frames_menu(int frame) {
    static const char *const lines[] = {"Resume the match", "Options", "Caf\xC3\xA9 rules \xE2\x80\xA6", "Time limit", "10 minutes",
                                        "Frag limit",       "25",      "Weapons",                          "All",        "Arena",
                                        "The Lost Land",    "Players", "4 of 16",                          "Leave"};
    for (size_t i = 0; i < sizeof lines / sizeof lines[0]; ++i) {
        const float height = i == 3 ? 40.0f + (float)(frame % 30) * 0.1f : 40.0f, top = 50.0f * (float)i;
        const float width = UI_TextMeasure(&frames_font, lines[i], height);
        Test_Check(width > 0.0f, "a menu line has a width");
        const int status = UI_TextEmit(&frames_font, &frames_renderer, lines[i], (UI_TextBox){0.0f, top, 1900.0f, top + height},
                                       UI_TEXT_CENTRE, (MoTechColor){255, 255, 255, 255});
        Test_Check(status == MOTECH_OK, "a menu line draws");
    }
}

/** Digests the frames of both fonts. */
static uint64_t frames_digest_of(int first, int count) {
    frames_digest = COM_FNV64_OFFSET;
    frames_digesting = true;
    for (int frame = first; frame < first + count; ++frame) {
        frames_match(frame, frame % 2);
        frames_menu(frame);
    }
    frames_digesting = false;
    return frames_digest;
}

#endif
