/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Host text for a declarative menu. See native_ui_text.h. */
#include "native_ui_text.h"
#include "native_console.h"
#include "native_font.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { GLYPH_FIRST = 0x21, GLYPH_LAST = 0x5f, GLYPH_COUNT = 128, STROKE_BLOCK = 4 };
enum { STROKE_W = N64C_CONSOLE_STROKE_COLS * STROKE_BLOCK, STROKE_H = N64C_CONSOLE_STROKE_ROWS * STROKE_BLOCK };

struct NativeUiText {
    R_MaterialHandle glyph[GLYPH_COUNT];
    bool built[GLYPH_COUNT];
    uint64_t epoch;
    bool have_epoch;
    int language;
};

bool native_ui_text_layout(size_t length, NativeUiTextBox box, int cell_w, int cell_h, int align,
                                NativeUiTextRun *run) {
    if (!run || length == 0 || cell_w <= 0 || cell_h <= 0 || !isfinite(box.x0) || !isfinite(box.y0) ||
        !isfinite(box.x1) || !isfinite(box.y1) || !(box.x1 > box.x0) || !(box.y1 > box.y0))
        return false;
    const float box_w = box.x1 - box.x0, box_h = box.y1 - box.y0;
    const float scale = box_h * NATIVE_UI_TEXT_CAPITAL / (float)cell_h;
    float aspect = NATIVE_UI_TEXT_ASPECT;
    float advance = (float)cell_w * scale * aspect * NATIVE_UI_TEXT_PITCH;
    const float total = advance * (float)length;
    if (total > box_w) {
        const float shrink = box_w / total;
        aspect *= shrink; /* squeezed across, the height stays */
        advance *= shrink;
    }
    const float width = advance * (float)length;
    run->scale = scale;
    run->aspect = aspect;
    run->advance = advance;
    run->glyph_h = scale * (float)cell_h;
    run->x0 = align == NATIVE_UI_TEXT_RIGHT ? box.x1 - width
              : align == NATIVE_UI_TEXT_CENTRE ? box.x0 + (box_w - width) * 0.5f
                                             : box.x0;
    run->y0 = box.y0 + (box_h - run->glyph_h) * 0.5f;
    return true;
}

/* A ROM glyph of the font cache under language: only the digits and capitals are read from it. */
typedef struct {
    int width, height;
    const uint8_t *texels;
} UiGlyph;

static bool rom_code(unsigned code) {
    return n64c_native_console_glyph_from_rom(code);
}

static bool rom_glyph(int language, unsigned code, UiGlyph *out) {
    N64cFontGlyph raw;
    if (!rom_code(code) || !n64c_native_font_glyph(language, code, &raw) || raw.width <= 0 || raw.height <= 0)
        return false;
    *out = (UiGlyph){raw.width, raw.height, raw.texels};
    return true;
}

bool native_ui_text_cell(int language, int *cell_w, int *cell_h) {
    int w = 0, h = 0;
    for (unsigned code = GLYPH_FIRST; code <= GLYPH_LAST; ++code) {
        UiGlyph glyph;
        if (rom_glyph(language, code, &glyph)) {
            if (glyph.width > w)
                w = glyph.width;
            if (glyph.height > h)
                h = glyph.height;
        }
    }
    if (w <= 0 || h <= 0)
        return false;
    if (cell_w)
        *cell_w = w;
    if (cell_h)
        *cell_h = h;
    return true;
}

NativeUiText *native_ui_text_open(void) {
    return calloc(1, sizeof(NativeUiText));
}

void native_ui_text_close(NativeUiText *text) {
    free(text);
}

static R_MaterialHandle material_of(uint32_t w, uint32_t h, const uint8_t *rgba) {
    const R_TextureHandle tex = R_RegisterTexture(w, h, rgba);
    if (tex == R_TEXTURE_NONE)
        return R_MATERIAL_NONE;
    R_MaterialDef def = R_MaterialDefault(tex);
    def.state.depth_test = false;
    def.state.depth_write = false;
    def.state.blend_mode = R_BLEND_ALPHA;
    def.state.sampler.wrap_u = R_WRAP_CLAMP;
    def.state.sampler.wrap_v = R_WRAP_CLAMP;
    def.state.sampler.filter = R_FILTER_LINEAR;
    return R_RegisterMaterial(&def);
}

/* One ROM glyph as white texels whose alpha is its 4 bit intensity, two texels a byte, the high nibble first. */
static bool build_rom(NativeUiText *text, int language, unsigned code) {
    UiGlyph glyph;
    if (!rom_glyph(language, code, &glyph))
        return false;
    const size_t texels = (size_t)glyph.width * (size_t)glyph.height;
    uint8_t *rgba = malloc(texels * 4u);
    if (!rgba)
        return false;
    for (size_t i = 0; i < texels; ++i) {
        const unsigned nibble = i & 1u ? glyph.texels[i >> 1] & 15u : (unsigned)glyph.texels[i >> 1] >> 4;
        memset(rgba + i * 4u, 255, 3);
        rgba[i * 4u + 3u] = (uint8_t)(nibble * 17u);
    }
    text->glyph[code] = material_of((uint32_t)glyph.width, (uint32_t)glyph.height, rgba);
    free(rgba);
    return text->glyph[code] != R_MATERIAL_NONE;
}

/* A stroke glyph: each of the 5 by 7 dots a solid block of texels, so the filter leaves a clean edge. */
static bool build_stroke(NativeUiText *text, unsigned code) {
    const uint8_t *rows = n64c_native_console_stroke_rows(code);
    if (!rows)
        return false;
    uint8_t rgba[STROKE_W * STROKE_H * 4];
    memset(rgba, 255, sizeof rgba);
    for (int y = 0; y < STROKE_H; ++y)
        for (int x = 0; x < STROKE_W; ++x) {
            const int dot = (rows[y / STROKE_BLOCK] >> (N64C_CONSOLE_STROKE_COLS - 1 - x / STROKE_BLOCK)) & 1;
            rgba[((size_t)y * STROKE_W + (size_t)x) * 4u + 3u] = dot ? 255 : 0;
        }
    text->glyph[code] = material_of(STROKE_W, STROKE_H, rgba);
    return text->glyph[code] != R_MATERIAL_NONE;
}

bool native_ui_text_emit(NativeUiText *text, const char *line, NativeUiTextBox box, int align, const float color[4],
                              int language, float target_w, float target_h, NativeUiSink sink, void *user,
                              int *missing) {
    if (missing)
        *missing = 0;
    if (!text || !line || !color || !sink || !(target_w > 0.0f) || !(target_h > 0.0f))
        return false;
    const uint64_t epoch = R_RegistryEpoch();
    if (!text->have_epoch || text->epoch != epoch || text->language != language) {
        text->have_epoch = true;
        text->epoch = epoch;
        text->language = language;
        memset(text->built, 0, sizeof text->built);
    }
    const size_t length = strlen(line);
    int cell_w, cell_h;
    NativeUiTextRun run;
    if (length == 0 || !native_ui_text_cell(language, &cell_w, &cell_h))
        return true; /* nothing to say, or the font cache is still cold and the text follows */
    if (!native_ui_text_layout(length, box, cell_w, cell_h, align, &run))
        return true;
    /* A letter is as wide as its own glyph is at the capital height, so a narrow letter takes less room than a wide one
     * and no glyph is stretched to a common cell. The line is squeezed across when it is wider than its box. */
    float *advance = malloc(length * 2u * sizeof *advance);
    R_Quad *quads = malloc(length * sizeof *quads);
    if (!advance || !quads) {
        free(advance);
        free(quads);
        return false;
    }
    float *left = advance + length;
    const float gap = run.glyph_h * NATIVE_UI_TEXT_GAP;
    float total = 0.0f;
    for (size_t i = 0; i < length; ++i) {
        unsigned char c = (unsigned char)line[i];
        UiGlyph glyph;
        if (c >= 'a' && c <= 'z')
            c = (unsigned char)(c - 'a' + 'A');
        if (rom_glyph(language, c, &glyph))
            advance[i] = (float)glyph.width / (float)glyph.height * run.glyph_h * NATIVE_UI_TEXT_ASPECT;
        else if (!rom_code(c) && n64c_native_console_stroke_rows(c))
            advance[i] = run.glyph_h * (float)STROKE_W / (float)STROKE_H;
        else
            advance[i] = run.glyph_h * NATIVE_UI_TEXT_SPACE;
        total += advance[i] + (i + 1 < length ? gap : 0.0f);
    }
    const float box_w = box.x1 - box.x0;
    const float squeeze = total > box_w ? box_w / total : 1.0f;
    float x = align == NATIVE_UI_TEXT_RIGHT    ? box.x1 - total * squeeze
              : align == NATIVE_UI_TEXT_CENTRE ? box.x0 + (box_w - total * squeeze) * 0.5f
                                               : box.x0;
    for (size_t i = 0; i < length; ++i) {
        left[i] = x;
        x += (advance[i] + gap) * squeeze;
    }
    bool ok = true;
    for (unsigned code = GLYPH_FIRST; code <= GLYPH_LAST && ok; ++code) {
        const bool rom = rom_code(code);
        size_t count = 0;
        for (size_t i = 0; i < length; ++i) {
            unsigned char c = (unsigned char)line[i];
            if (c >= 'a' && c <= 'z')
                c = (unsigned char)(c - 'a' + 'A');
            if (c != code)
                continue;
            if (!text->built[code])
                text->built[code] = rom ? build_rom(text, language, code) : build_stroke(text, code);
            if (!text->built[code]) {
                if (missing)
                    ++*missing;
                continue;
            }
            float src_w = (float)STROKE_W, src_h = (float)STROKE_H;
            if (rom) {
                UiGlyph glyph;
                if (!rom_glyph(language, code, &glyph))
                    continue;
                src_w = (float)glyph.width;
                src_h = (float)glyph.height;
            }
            R_Quad *q = &quads[count++];
            memset(q, 0, sizeof *q);
            q->x = left[i];
            q->y = run.y0;
            q->width = advance[i] * squeeze;
            q->height = run.glyph_h;
            q->src_width = src_w;
            q->src_height = src_h;
            memcpy(q->color, color, sizeof q->color);
        }
        if (count) {
            R_NativeDraw *draw = R_NativeDrawFromQuads(quads, count, text->glyph[code], target_w, target_h, NULL);
            if (draw)
                ok = sink(user, draw); /* a draw the renderer refuses is left out, not the line */
        }
    }
    free(advance);
    free(quads);
    return ok;
}
