/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The load time model converter (renderer/r_model_capture.h) on a model pack built by hand: the vertices a load takes, the
 * bone each keeps, triangles and double triangles, a texture coordinate change that leaves earlier triangles alone, the
 * packs it refuses, the fixed point matrix and the CPU pose. */
#include "renderer/r_model_capture.h"
#include "renderer/r_render.h"
#include "renderer/r_queue.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

static void check(int ok, const char *what) {
    if (!ok) {
        fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
}

static uint8_t pack[4096];
static size_t pack_at;

static void put_word(size_t at, int32_t v) { memcpy(pack + at, &v, 4); }

/* A pack of sections laid out one after another from offset begin, each 4 byte aligned. */
static size_t lay_pack(size_t begin, const uint8_t *const *sections, const size_t *sizes, int count) {
    size_t head = 4 + ((size_t)count + 1) * 4, at = (head + 3) & ~(size_t)3;
    put_word(begin, count);
    for (int i = 0; i < count; ++i) {
        put_word(begin + 4 + (size_t)i * 4, (int32_t)at);
        memcpy(pack + begin + at, sections[i], sizes[i]);
        at = (at + sizes[i] + 3) & ~(size_t)3;
    }
    put_word(begin + 4 + (size_t)count * 4, (int32_t)at);
    return at;
}

static void record(uint8_t *out, int16_t x, int16_t y, int16_t z, int16_t s, int16_t t, uint8_t shade) {
    memset(out, 0, 16);
    memcpy(out, &x, 2);
    memcpy(out + 2, &y, 2);
    memcpy(out + 4, &z, 2);
    memcpy(out + 8, &s, 2);
    memcpy(out + 10, &t, 2);
    out[12] = out[13] = out[14] = shade;
    out[15] = 255;
}

/* One model of one part: three records, bone 1, a triangle, a texture coordinate change of slot 1, a double triangle. */
static size_t build_model(const uint8_t *commands, size_t command_bytes, size_t records) {
    uint8_t vertices[8 + 16 * 4] = {0};
    for (size_t i = 0; i < records; ++i)
        record(vertices + 8 + i * 16, (int16_t)(i * 10), (int16_t)(i * 20), (int16_t)(i * 30), (int16_t)(i * 32), 0,
               (uint8_t)(i * 50));
    const uint8_t material[8] = {1, 2, 3, 4, 5, 6, 7, 8};
    uint8_t part[256], list[512];
    const uint8_t *part_sections[2] = {material, commands};
    const size_t part_sizes[2] = {sizeof material, command_bytes};
    memset(pack, 0, sizeof pack);
    const size_t part_bytes = lay_pack(0, part_sections, part_sizes, 2);
    memcpy(part, pack, part_bytes);
    memset(pack, 0, sizeof pack);
    const uint8_t *list_sections[1] = {part};
    const size_t list_sizes[1] = {part_bytes};
    const size_t list_bytes = lay_pack(0, list_sections, list_sizes, 1);
    memcpy(list, pack, list_bytes);
    memset(pack, 0, sizeof pack);
    const uint8_t bones[4] = {0};
    const uint8_t *sections[3] = {vertices, bones, list};
    const size_t sizes[3] = {8 + 16 * records, sizeof bones, list_bytes};
    pack_at = lay_pack(0, sections, sizes, 3);
    return pack_at;
}

static void test_decode(void) {
    const uint8_t commands[] = {
        0x40, 0x01,                         /* bone 1 */
        0x20, 0x03,                         /* load 3 records into slots 0, 1, 2 */
        0x80, 0x22,                         /* triangle 0 1 2 */
        0x61, 0x00, 0x40, 0x00, 0x80,       /* slot 1 st = 64, 128 */
        0x88, 0x20, 0x80, 0x22,             /* triangles 2 1 0 and 0 1 2 */
        0x00};
    const size_t bytes = build_model(commands, sizeof commands, 3);
    R_CaptureModel model = {0};
    check(R_CaptureModelDecode(pack, bytes, &model) == R_CAPTURE_MODEL_OK, "the model decodes");
    check(model.part_count == 1 && model.parts[0].material_bytes == 8 && model.parts[0].material[0] == 1,
          "the part keeps its material record");
    check(model.vertex_count == 4 && model.records_used == 3, "three loads and one changed copy");
    check(model.index_count == 9 && model.parts[0].index_count == 9, "three triangles");
    const uint32_t want[9] = {0, 1, 2, 2, 3, 0, 0, 3, 2};
    check(model.index_count == 9 && memcmp(model.indices, want, sizeof want) == 0,
          "triangles after the change use the changed copy and the one before keeps the loaded vertex");
    check(model.vertex_count == 4 && model.vertices[1].st[0] == 32 && model.vertices[1].st_final == 0 &&
              model.vertices[3].st[0] == 64 && model.vertices[3].st[1] == 128 && model.vertices[3].st_final == 1 &&
              model.vertices[3].pos[0] == 10,
          "the changed copy has the new st and the old position");
    check(model.bone_count == 2 && model.vertices[0].bone == 1 && model.vertices[3].bone == 1, "vertices keep their bone");
    R_CaptureModelFree(&model);
}

static void test_refusals(void) {
    R_CaptureModel model = {0};
    const uint8_t unloaded[] = {0x80, 0x22, 0x00};
    check(R_CaptureModelDecode(pack, build_model(unloaded, sizeof unloaded, 3), &model) == R_CAPTURE_MODEL_UNLOADED_SLOT &&
              model.vertices == NULL,
          "a triangle on an empty slot is refused and leaves nothing");
    const uint8_t past[] = {0x20, 0x04, 0x00};
    check(R_CaptureModelDecode(pack, build_model(past, sizeof past, 3), &model) == R_CAPTURE_MODEL_PAST_RECORDS,
          "a load past the records is refused");
    const uint8_t cut[] = {0x61, 0x00, 0x00};
    check(R_CaptureModelDecode(pack, build_model(cut, sizeof cut, 3), &model) == R_CAPTURE_MODEL_TRUNCATED,
          "a change that runs off its bytes is refused");
    check(R_CaptureModelDecode(pack, 6, &model) == R_CAPTURE_MODEL_BAD_PACK, "a pack too short for its offsets is refused");
}

static void test_matrix_and_skin(void) {
    uint32_t words[16] = {0};
    words[0] = 1u << 16;            /* m[0] = 1 */
    words[2] = 1u;                  /* m[5] = 1 */
    words[5] = 1u << 16;            /* m[10] = 1 */
    words[7] = 1u;                  /* m[15] = 1 */
    words[6] = 0xFFFDu << 16;       /* m[12] integer half -3 */
    words[8 + 6] = 0x8000u << 16;   /* m[12] fraction half 0.5 */
    uint8_t rec[64];
    memcpy(rec, words, sizeof rec);
    float m[16];
    R_CaptureModelMatrixFromFixed(rec, m);
    check(m[0] == 1.0f && m[5] == 1.0f && m[10] == 1.0f && m[15] == 1.0f && m[12] == -2.5f && m[1] == 0.0f,
          "the fixed point record is the matrix");
    R_CaptureModelVertex v[2] = {{{1, 2, 3}, {0, 0}, {0}, 0, 0, 0}, {{4, 5, 6}, {0, 0}, {0}, 7, 0, 1}};
    R_CaptureModel model = {0};
    model.vertices = v;
    model.vertex_count = 2;
    float out[2][3];
    float posed[1][16];
    memcpy(posed[0], m, sizeof m);
    check(R_CaptureModelSkin(&model, (const float (*)[16])posed, 1, out) == 2, "every vertex is posed");
    check(fabsf(out[0][0] + 1.5f) < 1e-6f && out[0][1] == 2.0f && out[0][2] == 3.0f, "a vertex moves by its bone");
    check(out[1][0] == 4.0f && out[1][1] == 5.0f && out[1][2] == 6.0f, "a bone past the frame's keeps the position");
}

/* A texture pack of one 2 by 2 frame of format and its palette (RGBA16 5551, big endian), count 0 palettes when none. */
static size_t build_texture(uint8_t format, const uint8_t *texels, size_t texel_bytes, const uint8_t *palette,
                            size_t palette_bytes) {
    static uint8_t frames[2048 + 64];
    uint8_t palettes[128];
    const uint8_t info[4] = {format, 0, 1, 1};
    memset(pack, 0, sizeof pack);
    const uint8_t *frame_sections[1] = {texels};
    const size_t frame_sizes[1] = {texel_bytes};
    const size_t frames_bytes = lay_pack(0, frame_sections, frame_sizes, 1);
    memcpy(frames, pack, frames_bytes);
    memset(pack, 0, sizeof pack);
    size_t palettes_bytes;
    if (palette) {
        const uint8_t *palette_sections[1] = {palette};
        const size_t palette_sizes[1] = {palette_bytes};
        palettes_bytes = lay_pack(0, palette_sections, palette_sizes, 1);
    } else {
        palettes_bytes = lay_pack(0, NULL, NULL, 0);
    }
    memcpy(palettes, pack, palettes_bytes);
    memset(pack, 0, sizeof pack);
    const uint8_t *sections[3] = {info, frames, palettes};
    const size_t sizes[3] = {sizeof info, frames_bytes, palettes_bytes};
    return lay_pack(0, sections, sizes, 3);
}

/* The faked texture lookup (R_CaptureModelSetTextureLookup): it keeps what it was handed and gives a 2 by 2 picture. */
static struct {
    unsigned calls;
    uint8_t info[4];
    uint8_t frame[64], palette[64];
    size_t frame_size, palette_size;
    bool had_palette;
} looked;

static bool fake_lookup(void *user, const uint8_t info[4], const uint8_t *frame, size_t frame_size, const uint8_t *palette,
                        size_t palette_size, uint32_t *width, uint32_t *height, uint8_t **rgba) {
    looked.calls++;
    memcpy(looked.info, info, 4);
    looked.frame_size = frame_size;
    memcpy(looked.frame, frame, frame_size < sizeof looked.frame ? frame_size : sizeof looked.frame);
    looked.had_palette = palette != NULL;
    looked.palette_size = palette ? palette_size : 0;
    if (palette)
        memcpy(looked.palette, palette, palette_size < sizeof looked.palette ? palette_size : sizeof looked.palette);
    if (user)
        return false; /* a lookup that has no picture for the frame */
    static const uint8_t picture[16] = {255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 9, 9, 9, 9};
    *rgba = malloc(sizeof picture);
    if (!*rgba)
        return false;
    memcpy(*rgba, picture, sizeof picture);
    *width = *height = 2;
    return true;
}

/* The material capture decodes no texture format: it hands the lookup the info, the frame and the palette the game holds
 * and registers the picture it gets back. */
static void test_texture_lookup(void) {
    uint8_t palette[32] = {0};
    palette[2] = 0xF8, palette[3] = 0x01;
    const uint8_t ci4[2] = {0x12, 0x21};
    static uint8_t texture[256];
    size_t bytes = build_texture(1, ci4, sizeof ci4, palette, sizeof palette);
    memcpy(texture, pack, bytes);
    R_CaptureMaterial m;
    R_CaptureModelSetTextureLookup(NULL, NULL);
    R_CaptureMaterialCombine(13);
    R_CaptureMaterialTexture(texture, 0, 0, 0u, 0u);
    check(!R_CaptureMaterialBuild(&m), "with no lookup a textured material does not build");
    R_CaptureModelSetTextureLookup(fake_lookup, (void *)1);
    check(!R_CaptureMaterialBuild(&m) && looked.calls == 1, "a lookup with no picture builds no material");
    R_CaptureModelSetTextureLookup(fake_lookup, NULL);
    check(R_CaptureMaterialBuild(&m) && looked.calls == 2, "the lookup's picture builds the material");
    /* lay_pack pads a section to a word: the lookup gets the section as the pack holds it */
    check(looked.info[0] == 1 && looked.info[2] == 1 && looked.info[3] == 1 && looked.frame_size >= sizeof ci4 &&
              !memcmp(looked.frame, ci4, sizeof ci4) && looked.had_palette && looked.palette_size >= sizeof palette &&
              !memcmp(looked.palette, palette, sizeof palette),
          "the lookup is handed the info, the frame and the palette as the game holds them");
    R_MaterialDef def;
    const R_Texture *image = R_MaterialFromHandle(m.material, &def) ? R_TextureFromHandle(def.texture) : NULL;
    check(image && image->width == 2 && image->rgba8[0] == 255 && image->rgba8[5] == 255 && m.tex.width == 2.0f,
          "the registered texture is the lookup's picture, as it gave it");
    check(R_CaptureMaterialBuild(&m) && looked.calls == 2, "a kept texture is not looked up again");
    /* a frame with no palette pack: the lookup gets none */
    const uint8_t rgba32[16] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
    static uint8_t direct[256];
    bytes = build_texture(2, rgba32, sizeof rgba32, NULL, 0);
    memcpy(direct, pack, bytes);
    R_CaptureMaterialTexture(direct, 0, 0, 0u, 0u);
    check(R_CaptureMaterialBuild(&m) && looked.calls == 3 && !looked.had_palette && looked.info[0] == 2,
          "a format with no palette is looked up with none");
    /* a rebuilt texture block with no closing offset: its palettes, the last section, run to the end of the pack */
    static uint8_t open[0x11000]; /* the open section is read up to 64 KiB past its start */
    bytes = build_texture(1, ci4, sizeof ci4, palette, sizeof palette);
    memcpy(open, pack, bytes);
    int32_t zero = 0;
    memcpy(open + 4 + 3 * 4, &zero, 4);
    R_CaptureMaterialTexture(open, 0, 0, 0u, 0u);
    check(R_CaptureMaterialBuild(&m) && looked.calls == 4 && looked.had_palette && looked.palette_size >= sizeof palette,
          "a pack with no closing offset still hands its frame and palette");
    /* a rebuilt block whose inner palette pack has a leftover word past the block where its closing offset would be */
    static uint8_t leftover[0x11000];
    bytes = build_texture(1, ci4, sizeof ci4, palette, sizeof palette);
    memcpy(leftover, pack, bytes);
    memcpy(leftover + 4 + 3 * 4, &zero, 4);
    int32_t palettes_at, stray = 0x7fff0000;
    memcpy(&palettes_at, leftover + 4 + 2 * 4, 4);
    memcpy(leftover + palettes_at + 8, &stray, 4); /* the inner pack's closing word: far past anything */
    R_CaptureMaterialTexture(leftover, 0, 0, 0u, 0u);
    check(R_CaptureMaterialBuild(&m) && looked.calls == 5 && looked.had_palette && looked.palette_size >= sizeof palette &&
              !memcmp(looked.palette, palette, sizeof palette),
          "a leftover word where a closing offset would be leaves the last section open");
    /* a small leftover there, one byte past the frame's start, would read as a one byte frame: the last frame runs on */
    static uint8_t small_left[0x11000];
    memcpy(small_left, leftover, sizeof small_left);
    int32_t frames_at, one_past;
    memcpy(&frames_at, small_left + 4 + 1 * 4, 4);
    memcpy(&one_past, small_left + frames_at + 4, 4);
    one_past += 1;
    memcpy(small_left + frames_at + 8, &one_past, 4);
    R_CaptureMaterialTexture(small_left, 0, 0, 0u, 0u);
    check(R_CaptureMaterialBuild(&m) && looked.calls == 6 && looked.frame_size >= sizeof ci4 &&
              !memcmp(looked.frame, ci4, sizeof ci4),
          "a small leftover word where a frame's closing offset would be still hands the whole frame");
}

static void test_part_draw(void) {
    const uint8_t commands[] = {0x20, 0x03, 0x80, 0x22, 0x61, 0x00, 0x40, 0x00, 0x80, 0x80, 0x22, 0x00};
    R_CaptureModel model = {0};
    check(R_CaptureModelDecode(pack, build_model(commands, sizeof commands, 3), &model) == R_CAPTURE_MODEL_OK,
          "the drawn model decodes");
    R_Vertex vertices[8];
    uint32_t indices[8];
    R_Draw draw;
    const R_CaptureTexFrame tex = {32.0f, 16.0f, 32768u, 65536u};
    check(R_CaptureModelPartDraw(&model, 0, NULL, &tex, 5, vertices, indices, &draw), "the part makes a draw");
    check(draw.vertex_count == 4 && draw.index_count == 6 && draw.material == 5 && draw.indices == indices &&
              indices[3] == 0 && indices[4] == 3 && indices[5] == 2,
          "the draw holds the part's triangles on the model's vertices");
    /* record 1: s = 32 (one texel) at half scale over 32 texels; the changed copy: s = 64 already scaled */
    check(fabsf(vertices[1].uv[0] - 0.5f / 32.0f) < 1e-7f && fabsf(vertices[3].uv[0] - 2.0f / 32.0f) < 1e-7f &&
              fabsf(vertices[3].uv[1] - 4.0f / 16.0f) < 1e-7f,
          "coordinates take the G_TEXTURE scale unless already scaled");
    check(vertices[2].position[0] == 20.0f && fabsf(vertices[2].color[0] - 100.0f / 255.0f) < 1e-6f,
          "positions and colours come from the records");
    check(!R_CaptureModelPartDraw(&model, 1, NULL, &tex, 5, vertices, indices, &draw), "a part past the model is refused");
    R_CaptureModelFree(&model);
}

static void test_kept(void) {
    static uint8_t packed[1024], expanded[1024];
    const uint8_t commands[] = {0x20, 0x03, 0x80, 0x22, 0x00};
    const size_t bytes = build_model(commands, sizeof commands, 3);
    memcpy(packed, pack, bytes);
    memcpy(expanded, pack, bytes); /* the expanded pack keeps the same sections here */
    R_CaptureModelReset();
    check(R_CaptureModelFind(expanded) == NULL, "nothing is kept before a load");
    check(R_CaptureModelRemember(packed, expanded), "a load keeps the model");
    const R_CaptureModel *m = R_CaptureModelFind(expanded);
    check(m && m->index_count == 3 && m->part_count == 1, "the draw finds the model by its expanded pack");
    check(m && m->parts[0].material >= expanded && m->parts[0].material < expanded + bytes,
          "the part material is the expanded record");
    memset(packed, 0, sizeof packed); /* the packed pack goes away after the load */
    check(R_CaptureModelFind(expanded) == m, "the mesh outlives the packed pack");
    expanded[40] ^= 0xFF; /* the resource cache reused the address for other bytes */
    check(R_CaptureModelFind(expanded) == NULL, "other bytes at the address find no stale mesh");
    check(!R_CaptureModelRemember(packed, expanded), "a pack that is no model keeps nothing");
    R_CaptureModelReset();
    check(R_CaptureModelCount() == 0, "the reset drops every model");
}

static void test_combine(void) {
    R_DrawState s;
    memset(&s, 0, sizeof s);
    check(R_CaptureModelCombineMode(13, &s) && s.combiner_mode == R_COMBINER_GUEST && s.two_cycle,
          "a modelled combine mode sets the legacy combiner");
    /* mode 13: TEXEL0, 0, SHADE, 0 then TEXEL0, 0, PRIMITIVE, 0; the second cycle passes COMBINED */
    check(s.combine[R_COMBINE_SLOT(0, 0, 0)] == R_CI_TEXEL && s.combine[R_COMBINE_SLOT(0, 0, 1)] == R_CI_ZERO &&
              s.combine[R_COMBINE_SLOT(0, 0, 2)] == R_CI_SHADE && s.combine[R_COMBINE_SLOT(0, 1, 2)] == R_CI_PRIM &&
              s.combine[R_COMBINE_SLOT(1, 0, 3)] == R_CI_COMBINED && s.combine[R_COMBINE_SLOT(1, 1, 3)] == R_CI_COMBINED,
          "the selectors follow the gDPSetCombineLERP order");
    check(R_CaptureModelCombineMode(8, &s) && s.combine[R_COMBINE_SLOT(1, 0, 2)] == R_CI_ENV_ALPHA,
          "the environment alpha input maps");
    check(R_CaptureModelCombineMode(5, &s) && s.combine[R_COMBINE_SLOT(0, 0, 3)] == R_CI_TEXEL &&
              s.combine[R_COMBINE_SLOT(0, 0, 2)] == R_CI_ZERO && s.combine[R_COMBINE_SLOT(1, 1, 3)] == R_CI_SHADE,
          "a detail texture mode takes its look at fraction 0, the texel");
    check(R_CaptureModelCombineMode(26, &s) && s.combine[R_COMBINE_SLOT(0, 0, 0)] == R_CI_ENV &&
              s.combine[R_COMBINE_SLOT(0, 0, 1)] == R_CI_PRIM && s.combine[R_COMBINE_SLOT(0, 0, 2)] == R_CI_TEXEL &&
              s.combine[R_COMBINE_SLOT(0, 0, 3)] == R_CI_PRIM && s.combine[R_COMBINE_SLOT(0, 1, 0)] == R_CI_TEXEL,
          "mode 26 blends the primitive toward the environment by the texel");
    check(R_CaptureModelCombineMode(27, &s) && s.combine[R_COMBINE_SLOT(0, 0, 0)] == R_CI_TEXEL &&
              s.combine[R_COMBINE_SLOT(0, 0, 2)] == R_CI_ENV && s.combine[R_COMBINE_SLOT(0, 1, 0)] == R_CI_TEXEL &&
              s.combine[R_COMBINE_SLOT(0, 1, 2)] == R_CI_ENV,
          "mode 27 tints the texel and its alpha by the environment");
    memset(&s, 0, sizeof s);
    check(!R_CaptureModelCombineMode(R_CAPTURE_MODEL_COMBINE_MODES, &s), "a mode past the table is refused");
}

static void test_render_mode(void) {
    R_DrawState s;
    memset(&s, 0, sizeof s);
    R_CaptureModelRenderMode(0x00000030u, true, &s); /* Z_CMP and Z_UPD, opaque z mode */
    check(s.depth_test && s.depth_write && s.blend_mode == R_BLEND_NONE, "an opaque surface tests and writes depth");
    R_CaptureModelRenderMode(0x00004830u, true, &s); /* translucent z mode (2) under FORCE_BL */
    check(s.depth_test && !s.depth_write && s.blend_mode == R_BLEND_ALPHA, "a translucent surface blends and keeps depth");
    R_CaptureModelRenderMode(0x00000030u, false, &s);
    check(!s.depth_test && !s.depth_write, "with the z buffer off nothing tests or writes");
}

static void test_material_capture(void) {
    R_CaptureMaterial m;
    R_CaptureMaterialBegin();
    check(!R_CaptureMaterialBuild(&m), "a capture with no combine mode is refused");
    uint8_t palette[32] = {0};
    palette[2] = 0xF8;
    palette[3] = 0x01;
    const uint8_t ci4[2] = {0x11, 0x11};
    static uint8_t texture[256];
    const size_t bytes = build_texture(1, ci4, sizeof ci4, palette, sizeof palette);
    memcpy(texture, pack, bytes);
    R_CaptureMaterialBegin();
    R_CaptureMaterialCombine(13);
    R_CaptureMaterialRender(0x00500000u, 0x00000030u);
    R_CaptureMaterialTexture(texture, 0, 0, 2u, 1u);
    R_CaptureMaterialScale(32768u, 65536u);
    R_CaptureMaterialPrim(255, 128, 0, 255);
    check(R_CaptureMaterialBuild(&m), "the game's choice builds a material");
    R_MaterialDef def;
    check(R_MaterialFromHandle(m.material, &def) && def.state.combiner_mode == R_COMBINER_GUEST &&
              def.texture != R_TEXTURE_NONE && def.state.sampler.wrap_u == R_WRAP_CLAMP &&
              def.state.sampler.wrap_v == R_WRAP_MIRROR && def.state.depth_write,
          "the material holds the combiner, the texture, the wraps and the depth");
    check(m.tex.width == 2.0f && m.tex.scale_s == 32768u && fabsf(m.prim[1] - 128.0f / 255.0f) < 1e-6f,
          "the texture frame and the colours come with it");
    R_CaptureMaterial again;
    check(R_CaptureMaterialBuild(&again) && again.material == m.material, "the same choice is the same material");
    R_CaptureMaterialCombine(R_CAPTURE_MODEL_COMBINE_MODES);
    check(!R_CaptureMaterialBuild(&again), "a combine mode past the table is refused");
    R_CaptureMaterialCombine(13);
    check(R_CaptureMaterialBuild(&again) && again.material == m.material, "a kept texture is reused");
    /* the command macros' reports: a render mode with no Z_CMP, then an opaque z buffered one, then the colours */
    R_CaptureOtherMode(0xE2u, 3u, 29u, 0x00504340u);
    check(R_CaptureMaterialBuild(&again) && R_MaterialFromHandle(again.material, &def) && !def.state.depth_test &&
              def.state.blend_mode == R_BLEND_ALPHA,
          "a render mode command with no Z_CMP draws over depth");
    R_CaptureOtherMode(0xE2u, 0u, 3u, 7u); /* the alpha compare bits leave the render mode alone */
    R_CaptureOtherMode(0xE3u, 20u, 2u, 0u); /* a high word command leaves it alone */
    check(R_CaptureMaterialBuild(&again) && R_MaterialFromHandle(again.material, &def) && !def.state.depth_test,
          "commands outside the render mode keep it");
    R_CaptureOtherMode(0xE2u, 3u, 29u, 0x00500030u);
    check(R_CaptureMaterialBuild(&again) && again.material == m.material, "a z buffered render mode command tests depth");
    R_CapturePrim(0x11223344u);
    R_CaptureEnv(0x55667788u);
    check(R_CaptureMaterialBuild(&again) && fabsf(again.prim[0] - 0x11 / 255.0f) < 1e-6f &&
              fabsf(again.prim[3] - 0x44 / 255.0f) < 1e-6f && fabsf(again.env[2] - 0x77 / 255.0f) < 1e-6f,
          "colour commands set the primitive and environment colours");
}

/* A stored draw's header and first vertices copied out, with the draw released: what the checks read. */
typedef struct {
    bool found;
    R_Draw draw;
    R_Vertex v[4];
} Stored;
static Stored take_stored(uint64_t id) {
    Stored s;
    memset(&s, 0, sizeof s);
    const R_Draw *d = id ? R_RenderDrawAcquire(id) : NULL;
    if (d) {
        s.found = true;
        s.draw = *d;
        for (size_t i = 0; i < 4 && i < d->vertex_count; ++i)
            s.v[i] = d->vertices[i];
        R_RenderDrawPut(id);
    }
    if (id)
        R_RenderRelease(id);
    return s;
}

/* A 64 byte fixed point record of the identity with x translated by tx whole units. */
static void identity_record(uint8_t out[64], int16_t tx) {
    uint32_t words[16] = {0};
    words[0] = 1u << 16;
    words[2] = 1u;
    words[5] = 1u << 16;
    words[7] = 1u;
    words[6] = (uint32_t)(uint16_t)tx << 16;
    memcpy(out, words, sizeof words);
}

static void test_submit_part(void) {
    static uint8_t packed[1024], expanded[1024];
    const uint8_t commands[] = {0x20, 0x03, 0x80, 0x22, 0x00};
    const size_t bytes = build_model(commands, sizeof commands, 3);
    memcpy(packed, pack, bytes);
    memcpy(expanded, pack, bytes);
    R_CaptureModelReset();
    R_CaptureViewReset();
    check(R_CaptureModelRemember(packed, expanded), "the submitted model is kept");
    R_CaptureMaterialUntextured();
    R_CaptureMaterialCombine(19); /* PRIMITIVE times SHADE, untextured */
    R_CaptureMaterialRender(0x00500000u, 0x00000030u);
    R_CaptureMaterialPrim(10, 20, 30, 255);
    uint8_t bone[64], projection[64];
    identity_record(bone, 5);
    identity_record(projection, 0);
    check(R_CaptureModelSubmitPart(expanded, 0, bone, 1, false, NULL) == 0, "no projection loaded draws nothing native");
    R_CaptureViewProjection(projection);
    check(R_CaptureModelSubmitPart(expanded, 0, bone, 1, false, NULL) == 0,
          "unset surface dimensions fail fast without 320x240 fallback");
    R_CaptureSurface(0, 240);
    check(R_CaptureModelSubmitPart(expanded, 0, bone, 1, false, NULL) == 0,
          "zero surface width fails fast");
    R_CaptureSurface(320, 0);
    check(R_CaptureModelSubmitPart(expanded, 0, bone, 1, false, NULL) == 0,
          "zero surface height fails fast");
    R_CaptureSurface(284, 222);
    check(R_CaptureModelSubmitPart(expanded, 0, bone, 1, true, NULL) == 0, "a lit part needs lights");
    check(R_CaptureModelSubmitPart(expanded, 1, bone, 1, false, NULL) == 0, "a part past the model is rejected");
    const uint64_t id = R_CaptureModelSubmitPart(expanded, 0, bone, 1, false, NULL);
    check(id != 0, "an unlit part on a loaded view is drawn natively");
    const Stored draw = take_stored(id);
    check(draw.found && draw.draw.ref_width == 284.0f * 4.0f && draw.draw.ref_height == 222.0f * 4.0f &&
              !draw.draw.fit_frame,
          "a gameplay draw carries explicit 284x222 surface dimensions and fit_frame false");
    /* Explicit 480x360 gameplay viewport and scissor never become a preview. */
    R_CaptureSurface(480, 360);
    const int16_t vp480[8] = {480 * 2, 360 * 2, 1023, 0, 480 * 2, 360 * 2, 0, 0};
    R_CaptureViewport(vp480);
    R_CaptureScissor(0, 0, (480 - 1) * 4, (360 - 1) * 4);
    const Stored gp480 = take_stored(R_CaptureModelSubmitPart(expanded, 0, bone, 1, false, NULL));
    check(gp480.found && gp480.draw.ref_width == 1920.0f && gp480.draw.ref_height == 1440.0f &&
              !gp480.draw.viewport.enabled && !gp480.draw.fit_frame,
          "a 480x360 gameplay draw keeps exact ref dimensions and fit_frame false");
    /* Explicit preview state flags only real menu preview draws. */
    R_CaptureSurface(284, 222);
    R_CaptureScissor(18 * 4, 15 * 4, 52 * 4, 94 * 4);
    R_CapturePreview(true);
    const Stored prev = take_stored(R_CaptureModelSubmitPart(expanded, 0, bone, 1, false, NULL));
    check(prev.found && prev.draw.fit_frame && prev.draw.scissor.enabled &&
              prev.draw.ref_width == 1136.0f && prev.draw.ref_height == 888.0f,
          "R_CapturePreview(true) marks menu preview draws explicitly");
    R_CapturePreview(false);
    const Stored after_prev = take_stored(R_CaptureModelSubmitPart(expanded, 0, bone, 1, false, NULL));
    check(after_prev.found && !after_prev.draw.fit_frame, "R_CapturePreview(false) clears preview flag");
    R_CaptureScissor(0, 0, 284 * 4, 222 * 4);
    R_CaptureSurface(320, 240);
    check(draw.found && draw.draw.vertex_count == 3 && draw.draw.index_count == 3 && draw.draw.override_colors &&
              fabsf(draw.draw.prim_color[1] - 20.0f / 255.0f) < 1e-6f,
          "the stored draw holds the part and the captured colours");
    check(draw.found && fabsf(draw.v[2].position[0] + draw.draw.model[12] - 25.0f) < 1e-3f && draw.v[2].position[1] == 40.0f &&
              draw.draw.model[12] == 5.0f,
          "the vertices are posed by the bone record");
    check(draw.found && draw.draw.projection[0] == 1.0f && draw.draw.projection[15] == 1.0f,
          "the projection is the captured one");
    /* lit: ambient 0.2 grey, a red light straight down z; record 1's colour bytes 50, 50, 50 are its normal */
    const uint8_t ambient[8] = {51, 51, 51, 0, 51, 51, 51, 0};
    const uint8_t directional[16] = {204, 0, 0, 0, 204, 0, 0, 0, 0, 0, 127, 0};
    R_CaptureMaterialLights(ambient, directional);
    const Stored lit = take_stored(R_CaptureModelSubmitPart(expanded, 0, bone, 1, true, NULL));
    const float want = 0.2f + 0.8f * 0.57735027f;
    check(lit.found && fabsf(lit.v[1].color[0] - want) < 1e-4f && fabsf(lit.v[1].color[1] - 0.2f) < 1e-4f &&
              fabsf(lit.v[0].color[0] - 0.2f) < 1e-4f,
          "a lit part is shaded by the ambient and the clamped cosine of its posed normal");
    R_CaptureMaterialLights(NULL, NULL);
    /* another vertex buffer: record 2 moved to x 100 with colour 7 */
    uint8_t base[8 + 16 * 3];
    memset(base, 0, sizeof base);
    for (int r = 0; r < 3; ++r)
        record(base + 8 + (size_t)r * 16u, (int16_t)(r == 2 ? 100 : r * 10), (int16_t)(r * 20), (int16_t)(r * 30), 0, 0,
               (uint8_t)(r == 2 ? 7 : r * 50));
    const Stored moved = take_stored(R_CaptureModelSubmitPart(expanded, 0, bone, 1, false, base));
    check(moved.found && fabsf(moved.v[2].position[0] + moved.draw.model[12] - 105.0f) < 1e-3f && fabsf(moved.v[2].color[0] - 7.0f / 255.0f) < 1e-6f &&
              fabsf(moved.v[1].position[0] + moved.draw.model[12] - 15.0f) < 1e-3f,
          "another vertex buffer gives the positions and colours of its records");
    const R_CaptureModel *kept_model = R_CaptureModelFind(expanded);
    check(kept_model && kept_model->parts[0].record != NULL, "the material batch retains its part header");
    /* loose vertex records, as a particle's quad: posed by the captured modelview */
    const uint16_t tri[3] = {0, 1, 2}, bad[3] = {0, 1, 3};
    check(R_CaptureModelSubmitVertices(base + 8, 3, tri, 3) == 0, "no modelview loaded draws no loose triangles");
    R_CaptureViewModelview(bone);
    const Stored loose = take_stored(R_CaptureModelSubmitVertices(base + 8, 3, tri, 3));
    check(loose.found && loose.draw.vertex_count == 3 && fabsf(loose.v[2].position[0] + loose.draw.model[12] - 105.0f) < 1e-3f,
          "loose vertex records are posed by the captured modelview");
    check(R_CaptureModelSubmitVertices(base + 8, 3, bad, 3) == 0, "an index past the records draws nothing");
    /* two rows under two matrices, as a ribbon segment: the second row's records follow the first row's indices */
    uint8_t far_bone[64];
    identity_record(far_bone, 1000);
    check(!R_CaptureRibbon(base + 8, base + 8, bone, far_bone, 1, false), "a ribbon needs two columns");
    const Stored loop = take_stored(R_CaptureRibbon(base + 8, base + 8, bone, far_bone, 3, true));
    check(loop.found && loop.draw.index_count == 18, "closed ribbon joins the last column to the first");
    const Stored ribbon = take_stored(R_CaptureRibbon(base + 8, base + 8, bone, far_bone, 3, false));
    check(ribbon.found && ribbon.draw.index_count == 12, "open ribbon leaves the last edge open");
    check(ribbon.found && ribbon.draw.vertex_count == 6 && fabsf(ribbon.v[0].position[0] + ribbon.draw.model[12] - 5.0f) < 1e-3f &&
              fabsf(ribbon.v[3].position[0] + ribbon.draw.model[12] - 1000.0f) < 1e-2f,
          "each run is posed by its own matrix");
    /* A material batch records a part once for each frame to draw. */
    static const char scene_key[1] = {0};
    R_CaptureReplayBegin(scene_key);
    if (kept_model)
        R_CaptureDrawPart(base, kept_model->parts[0].record, bone, 1, false, NULL);
    R_CaptureReplayEnd();
    for (unsigned frame = 1; frame <= 2; ++frame) {
        R_QueueBegin(base);
        R_QueueFrameTarget(1, frame, 320, 240);
        check(R_CaptureReplaySubmit(scene_key, base) == 1, "replay draws once per frame");
        R_Scene scene = {0};
        check(R_QueueTakeScene(base, &scene) && scene.items.count == 1 &&
              scene.items.items[0].kind == R_LIST_DRAW && scene.items.items[0].draw != 0,
              "the replay submitted a native draw to this scene");
        R_ListFree(&scene.items);
    }
    R_QueueReset();
    R_CaptureReplayBegin(scene_key);
    R_CaptureMaterialCombine(R_CAPTURE_MODEL_COMBINE_MODES); /* a mode past the table: not drawn natively */
    (void)R_CaptureModelSubmitPart(expanded, 0, bone, 1, false, NULL);
    R_CaptureMaterialCombine(19);
    R_CaptureReplayEnd();
    check(R_CaptureReplaySubmit(scene_key, base) == 0, "a replay with a part it cannot draw is rejected");
    R_CaptureModelReset();
    R_CaptureViewReset();
}

/* A pack address the game reuses: the first-by-address part lookup must never land on the dead generation. */
static void test_reused_address(void) {
    static uint8_t packed[1024], arena[4096];
    const uint8_t commands[] = {0x20, 0x03, 0x80, 0x22, 0x00};
    const size_t bytes = build_model(commands, sizeof commands, 3);
    memcpy(packed, pack, bytes);
    uint8_t *first = arena, *second = arena + 2048;
    R_CaptureModelReset();
    memcpy(first, pack, bytes);
    check(R_CaptureModelRemember(packed, first), "the first generation is kept");
    const R_CaptureModel *m = R_CaptureModelFind(first);
    const void *record = m ? m->parts[0].record : NULL, *found = NULL;
    uint32_t part = 9;
    check(record && R_CaptureModelFindPart(record, &found, &part) && found == first && part == 0,
          "a part record finds its current model");

    /* the pack is overwritten: its count word now reads above 4096 */
    const int32_t junk = 0x22598;
    memcpy(first, &junk, 4);
    found = NULL;
    check(!R_CaptureModelFindPart(record, &found, &part), "an overwritten pack's part is not found");
    check(R_CaptureModelCount() == 0, "the overwritten pack's model is dropped");

    /* a reload at another address covering the old record: the old generation must not shadow it */
    memcpy(first, pack, bytes);
    check(R_CaptureModelRemember(packed, first), "the old generation is kept again");
    memcpy(second, pack, bytes);
    memset(first, 0xA5, bytes); /* the first pack's memory is reused for other data */
    check(R_CaptureModelRemember(packed, second), "the reloaded pack is kept");
    const R_CaptureModel *n = R_CaptureModelFind(second);
    check(n && R_CaptureModelFindPart(n->parts[0].record, &found, &part) && found == second,
          "the reloaded pack's part is found at its own address");
    check(R_CaptureModelFind(first) == NULL && R_CaptureModelCount() == 1, "the dead generation is gone");

    /* a pack kept over the memory of another kept pack takes it over */
    memcpy(first, pack, bytes);
    check(R_CaptureModelRemember(packed, first), "a pack is kept at the first address");
    memcpy(second, pack, bytes);
    uint8_t *overlap = second + 16;
    memcpy(overlap, pack, bytes);
    check(R_CaptureModelRemember(packed, overlap), "a pack is kept over the second pack's memory");
    check(R_CaptureModelCount() == 2 && R_CaptureModelFind(overlap) != NULL, "the overlapped generation is dropped");
    R_CaptureModelReset();
}

int main(void) {
    test_reused_address();
    test_submit_part();
    test_render_mode();
    test_texture_lookup();
    test_material_capture();
    test_combine();
    test_kept();
    test_part_draw();
    test_decode();
    test_refusals();
    test_matrix_and_skin();
    if (failures)
        return 1;
    puts("native model: ok");
    return 0;
}
