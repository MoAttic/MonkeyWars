/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The one open UI archive of a native 64 bit run: read raw from the cartridge once, decoded once, owned on the native
 * heap until the next open. The game's menu loader (code/game FRONTEND) reads screens, strings and fonts through the
 * small C interface below, which hides the descriptor types from the 32 bit guest sources. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../core/n64c_internal.h"
#include "../debug/n64c_prof.h"
#include "../render/native_console.h"
#include "../render/native_ui.h"
#include "ui_archive.h"

uint8_t *n64c_ui_texture_rgba(unsigned texture, int *width, int *height);

static N64cUiArchive *g_archive;
static uint32_t g_rom; /* where the open archive starts on the cartridge */

void n64c_ui_close(void)
{
    n64c_ui_archive_free(g_archive);
    g_archive = NULL;
}

int n64c_ui_open(uint32_t rom, uint32_t bytes)
{
    uint8_t *raw;
    n64c_ui_close();
    if (!bytes || bytes > 0x1000000u) return 0;
    raw = malloc(bytes);
    if (!raw) return 0;
    N64C_ZONE(zone, "ui-archive-open");
    if (n64c_pi_read_raw(rom, raw, bytes) != 0) {
        N64C_ZONE_END(zone);
        free(raw);
        fprintf(stderr, "ui-archive: refused: cannot read %u bytes at ROM 0x%x\n", bytes, rom);
        return 0;
    }
    g_archive = n64c_ui_archive_decode(raw, bytes);
    g_rom = rom;
    N64C_ZONE_END(zone);
    free(raw);
    if (!g_archive) {
        fprintf(stderr, "ui-archive: refused: the archive at ROM 0x%x failed validation: %s\n", rom,
                n64c_ui_archive_refusal());
        return 0;
    }
    if (!n64c_native_console_texture_source)
        n64c_native_console_texture_source = n64c_ui_texture_rgba;
    fprintf(stderr, "ui-archive: decoded %u screens %u fonts %u textures %u languages, %zu native bytes\n",
            g_archive->screenCount, g_archive->fontCount, g_archive->textureCount, g_archive->languageCount,
            n64c_ui_archive_bytes(g_archive));
    return 1;
}

int n64c_ui_is_open(void) { return g_archive != NULL; }

uint32_t n64c_ui_screen_count(void) { return g_archive ? g_archive->screenCount : 0; }

int n64c_ui_screen_extent(uint32_t screen, int32_t *offset, int32_t *size)
{
    if (!g_archive || screen >= g_archive->screenCount) return 0;
    *offset = g_archive->screens[screen].offset;
    *size = g_archive->screens[screen].size;
    return 1;
}

int n64c_ui_emit_screen(uint32_t screen, void *dst, uint32_t bytes, uint32_t guestBase, N64cUiResolveRef resolve,
                        void *context)
{
    return g_archive && n64c_ui_screen_emit(g_archive, screen, dst, bytes, guestBase, resolve, context);
}

/* One language's text: a copy of its section and the number of strings in it. */
int n64c_ui_language(uint32_t language, const char **text, int32_t *textLen, int32_t *count)
{
    if (!g_archive || language >= g_archive->languageCount) return 0;
    *text = g_archive->languages[language].text;
    *textLen = g_archive->languages[language].textLen;
    *count = g_archive->languages[language].count;
    return 1;
}

int32_t n64c_ui_language_count(uint32_t language)
{
    return g_archive && language < g_archive->languageCount ? g_archive->languages[language].count : 0;
}

/* Texture n's static record (size, depth, data offsets). The guest table keeps only the runtime state. */
int n64c_ui_texture(uint32_t texture, int16_t *bitsPerPixel, int16_t *width, int16_t *height, int16_t *clutColors,
                    int32_t *imageOffset, int32_t *clutOffset)
{
    const N64cUiTexture *t;
    if (!g_archive || texture >= g_archive->textureCount) return 0;
    t = &g_archive->textures[texture];
    *bitsPerPixel = t->bitsPerPixel;
    *width = t->width;
    *height = t->height;
    *clutColors = t->clutColors;
    *imageOffset = t->imageOffset;
    *clutOffset = t->clutOffset;
    return 1;
}

/* Texture n as RGBA8 (malloc, the caller frees), read from the cartridge and decoded as the menu loader reads it: a
 * clear palette entry is a clear texel. NULL when the archive or the texture is not there. */
uint8_t *n64c_ui_texture_rgba(unsigned texture, int *width, int *height)
{
    if (!g_archive || texture >= g_archive->textureCount) return NULL;
    const N64cUiTexture *t = &g_archive->textures[texture];
    const int type = t->bitsPerPixel == 4 ? N64C_UI_CI4 : t->bitsPerPixel == 8 ? N64C_UI_CI8 : t->bitsPerPixel == 16 ? N64C_UI_RGBA16 : 0;
    if (!type || t->width <= 0 || t->height <= 0) return NULL;
    const size_t stride = type == N64C_UI_CI4 ? ((size_t)t->width + 15u) & ~(size_t)15u
                          : type == N64C_UI_CI8 ? ((size_t)t->width + 7u) & ~(size_t)7u
                                                : ((size_t)t->width + 3u) & ~(size_t)3u;
    const size_t bytes = stride * (size_t)t->height * (size_t)t->bitsPerPixel / 8u;
    const size_t palette_bytes = type == N64C_UI_RGBA16 ? 0 : (size_t)(t->clutColors > 0 ? t->clutColors : 0) * 2u;
    if (type != N64C_UI_RGBA16 && !palette_bytes) return NULL;
    uint8_t *pixels = malloc(bytes + palette_bytes);
    if (!pixels) return NULL;
    uint8_t *palette = pixels + bytes;
    uint8_t *rgba = NULL;
    if (n64c_pi_read_raw(g_rom + (uint32_t)g_archive->header.textureData + (uint32_t)t->imageOffset, pixels, (uint32_t)bytes) == 0 &&
        (!palette_bytes || n64c_pi_read_raw(g_rom + (uint32_t)g_archive->header.textureData + (uint32_t)t->clutOffset, palette, (uint32_t)palette_bytes) == 0))
        rgba = n64c_native_ui_decode(pixels, palette_bytes ? palette : NULL, type, t->width, t->height, (int)stride, t->height, true, false);
    free(pixels);
    if (rgba) {
        *width = t->width;
        *height = t->height;
    }
    return rgba;
}

/* Glyph g of font f: the height and the advance (PhysicalWidth, the record's third byte) the text metrics read. */
int n64c_ui_glyph_metrics(uint32_t font, uint32_t glyph, int *height, int *physicalWidth)
{
    if (!g_archive || font >= g_archive->fontCount || glyph >= N64C_UI_GLYPHS) return 0;
    *height = g_archive->fonts[font].glyphs[glyph].height;
    *physicalWidth = g_archive->fonts[font].glyphs[glyph].offsetX;
    return 1;
}

/* Texture n's pixel width and height. */
int n64c_ui_texture_size(uint32_t texture, int16_t *width, int16_t *height)
{
    if (!g_archive || texture >= g_archive->textureCount) return 0;
    *width = g_archive->textures[texture].width;
    *height = g_archive->textures[texture].height;
    return 1;
}

uint32_t n64c_ui_font_count(void) { return g_archive ? g_archive->fontCount : 0; }

/* Font n: its glyph records as the guest holds them (8 bytes: bitmap offset word, width, height, offsets) in dst
 * (96 records) and its palette block (bitmapCount * stride bytes, copied when clut is not NULL and fits). */
int n64c_ui_font_glyphs(uint32_t font, uint8_t *dst96x8)
{
    const N64cUiFont *f;
    if (!g_archive || font >= g_archive->fontCount) return 0;
    f = &g_archive->fonts[font];
    for (int g = 0; g < N64C_UI_GLYPHS; g++) {
        uint8_t *p = dst96x8 + 8 * g;
        memcpy(p, &f->glyphs[g].bitmap, 4);
        p[4] = (uint8_t)f->glyphs[g].width;
        p[5] = (uint8_t)f->glyphs[g].height;
        p[6] = (uint8_t)f->glyphs[g].offsetX;
        p[7] = (uint8_t)f->glyphs[g].offsetY;
    }
    return 1;
}

const uint8_t *n64c_ui_font_clut(uint32_t font, int32_t *stride, int32_t *count)
{
    if (!g_archive || font >= g_archive->fontCount) return NULL;
    *stride = g_archive->fonts[font].clutStride;
    *count = g_archive->fonts[font].bitmapCount;
    return g_archive->fonts[font].clut;
}
