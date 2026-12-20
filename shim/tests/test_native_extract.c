/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The host side mesh extractor (render/native_extract.h) on faked translated lists: one triangle becomes one native
 * draw with the model and projection the list loaded, the state the list set splits draws, and a list the extractor
 * does not model is refused by its opcode so the game keeps drawing it as guest GBI. */
#include "render/native_extract.h"
#include "render/native_texture.h"
#include "gfx/n64c_dl.h"
#include "gfx/n64c_dl_tags.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

static void check(int cond, const char *msg)
{
    if (!cond) {
        fprintf(stderr, "FAIL: %s\n", msg);
        failures++;
    }
}

typedef struct {
    uintptr_t words[256];
    size_t count;
} List;

static void emit(List *l, uint32_t w0, uintptr_t w1)
{
    l->words[l->count * 2] = w0;
    l->words[l->count * 2 + 1] = w1;
    l->count++;
}

/* Fixed point Mtx as the walker hands it on: 16 words, integer halves first, fraction halves after. */
static void fixed_set(int32_t a[16], int i, int j, float value)
{
    const int32_t f = (int32_t)lroundf(value * 65536.0f);
    const int hi = i * 2 + j / 2, lo = 8 + i * 2 + j / 2;
    if (j % 2 == 0) {
        a[hi] |= (int32_t)((uint32_t)f & 0xFFFF0000u);
        a[lo] |= (int32_t)(((uint32_t)f & 0xFFFFu) << 16);
    } else {
        a[hi] |= (int32_t)((uint32_t)f >> 16 & 0xFFFFu);
        a[lo] |= (int32_t)((uint32_t)f & 0xFFFFu);
    }
}

static void fixed_identity(int32_t a[16], float tx)
{
    memset(a, 0, 16 * sizeof a[0]);
    for (int i = 0; i < 4; i++)
        fixed_set(a, i, i, 1.0f);
    fixed_set(a, 3, 0, tx);
}

static void vertex(unsigned char *rec, int16_t x, int16_t y, int16_t z, int16_t u, int16_t v, uint8_t r, uint8_t g,
                   uint8_t b, uint8_t a)
{
    const int16_t f[8] = {x, y, z, 0, u, v, 0, 0};
    memcpy(rec, f, sizeof f);
    rec[12] = r;
    rec[13] = g;
    rec[14] = b;
    rec[15] = a;
}

enum { GEO_Z_SHADE_CULL_BACK = 0x1 | 0x4 | 0x400 };
/* G_MTX carries its parameter byte xor G_MTX_PUSH (F3DEX2). Load into the projection, load into the modelview. */
enum { MTX_PROJECTION_LOAD = 0x06, MTX_MODELVIEW_LOAD = 0x02 };
#define MTX(params) (0xDA000000u | (((params) ^ 1u) & 0xFFu))

static void state(List *l, uint32_t geo, uint32_t combine_w0, uint32_t combine_w1)
{
    emit(l, 0xD9000000u | 0x00FFFFFFu, geo);
    emit(l, 0xEF000000u, 0x10 | 0x20);
    emit(l, 0xFC000000u | (combine_w0 & 0xFFFFFFu), combine_w1);
}

static uint32_t refused_op;
static int resolves;

static R_TextureHandle resolver(void *user, const N64cExtractTex *tex, uint32_t *w, uint32_t *h)
{
    uint8_t texels[8 * 8 * 4];
    (void)user;
    (void)tex;
    resolves++;
    memset(texels, 0x80, sizeof texels);
    *w = 8;
    *h = 8;
    return R_RegisterTexture(8, 8, texels);
}

static void flat_triangle_becomes_one_draw(void)
{
    int32_t proj[16], mv[16];
    unsigned char verts[48];
    List l = {0};
    fixed_identity(proj, 0.0f);
    fixed_identity(mv, 10.0f);
    vertex(verts, 0, 0, 0, 0, 0, 255, 0, 0, 255);
    vertex(verts + 16, 100, 0, 0, 0, 0, 0, 255, 0, 255);
    vertex(verts + 32, 0, 100, 0, 0, 0, 0, 0, 255, 255);
    emit(&l, MTX(MTX_PROJECTION_LOAD), (uintptr_t)proj);
    state(&l, GEO_Z_SHADE_CULL_BACK, 0xFCFFFFFFu, 0xFFFE793Cu);
    emit(&l, MTX(MTX_MODELVIEW_LOAD), (uintptr_t)mv);
    emit(&l, 0x01000000u | 3u << 12 | 3u << 1, (uintptr_t)verts);
    emit(&l, 0x05000000u | 0u << 16 | 2u << 8 | 4u, 0);
    emit(&l, 0xDF000000u, 0);
    N64cExtractMesh mesh;
    refused_op = 0;
    check(n64c_extract_mesh(l.words, l.count, NULL, &mesh, &refused_op), "a flat triangle extracts");
    if (mesh.count != 1)
        return;
    const R_NativeDraw *d = mesh.draws[0];
    check(d->vertex_count == 3 && d->index_count == 3, "three vertices, three indices");
    check(d->vertices[1].position[0] == 100.0f && d->vertices[2].position[1] == 100.0f, "object positions kept");
    check(d->vertices[0].color[0] == 1.0f && d->vertices[1].color[1] == 1.0f, "vertex colours kept");
    check(d->model[12] == 10.0f && d->model[0] == 1.0f, "the modelview is the model matrix");
    check(d->projection[0] == 1.0f && d->projection[5] == 1.0f, "the projection is kept");
    R_MaterialDef def;
    check(R_MaterialFromHandle(d->material, &def), "the draw has a material");
    check(def.texture == R_TEXTURE_NONE && def.state.combiner_mode == R_COMBINER_UNTEXTURED, "shade only is untextured");
    check(def.state.depth_test && def.state.depth_write && def.state.cull_mode == R_CULL_BACK, "depth and cull follow the list");
    n64c_extract_mesh_free(&mesh);
}

static void state_change_splits_the_draw(void)
{
    int32_t proj[16], mv[16];
    unsigned char verts[48];
    List l = {0};
    fixed_identity(proj, 0.0f);
    fixed_identity(mv, 0.0f);
    for (int i = 0; i < 3; i++)
        vertex(verts + i * 16, (int16_t)(i * 10), (int16_t)(i * 5), 0, 0, 0, 255, 255, 255, 255);
    emit(&l, MTX(MTX_PROJECTION_LOAD), (uintptr_t)proj);
    emit(&l, MTX(MTX_MODELVIEW_LOAD), (uintptr_t)mv);
    state(&l, GEO_Z_SHADE_CULL_BACK, 0xFCFFFFFFu, 0xFFFE793Cu);
    emit(&l, 0x01000000u | 3u << 12 | 3u << 1, (uintptr_t)verts);
    emit(&l, 0x05000000u | 2u << 8 | 4u, 0);
    emit(&l, 0xD9000000u | 0x00FFFBFFu, 0); /* clear the back cull */
    emit(&l, 0x05000000u | 2u << 8 | 4u, 0);
    emit(&l, 0xDF000000u, 0);
    N64cExtractMesh mesh;
    check(n64c_extract_mesh(l.words, l.count, NULL, &mesh, NULL), "two runs extract");
    check(mesh.count == 2, "a cull change starts a second draw");
    R_MaterialDef a, b;
    if (mesh.count == 2 && R_MaterialFromHandle(mesh.draws[0]->material, &a) && R_MaterialFromHandle(mesh.draws[1]->material, &b))
        check(a.state.cull_mode == R_CULL_BACK && b.state.cull_mode == R_CULL_NONE, "each draw keeps its cull mode");
    n64c_extract_mesh_free(&mesh);
}

static void textured_triangle_asks_the_resolver(void)
{
    int32_t proj[16], mv[16];
    unsigned char verts[48];
    List l = {0};
    N64cExtractHooks hooks = {resolver, NULL, 0, 0, NULL};
    fixed_identity(proj, 0.0f);
    fixed_identity(mv, 0.0f);
    vertex(verts, 0, 0, 0, 0, 0, 255, 255, 255, 255);
    vertex(verts + 16, 10, 0, 0, 256, 0, 255, 255, 255, 255);
    vertex(verts + 32, 0, 10, 0, 0, 256, 255, 255, 255, 255);
    emit(&l, MTX(MTX_PROJECTION_LOAD), (uintptr_t)proj);
    emit(&l, MTX(MTX_MODELVIEW_LOAD), (uintptr_t)mv);
    state(&l, GEO_Z_SHADE_CULL_BACK, 0xFC121824u, 0xFF33FFFFu);
    emit(&l, 0xF5000000u, 0);                /* set tile 0 at tmem 0 */
    emit(&l, 0xF3000000u, 0);                /* load block into tile 0 */
    emit(&l, 0xD7000000u | 1u, 0xFFFFFFFFu); /* tile 0 on, full scale */
    emit(&l, 0x01000000u | 3u << 12 | 3u << 1, (uintptr_t)verts);
    emit(&l, 0x05000000u | 2u << 8 | 4u, 0);
    emit(&l, 0xDF000000u, 0);
    N64cExtractMesh mesh;
    resolves = 0;
    check(n64c_extract_mesh(l.words, l.count, &hooks, &mesh, &refused_op), "a textured triangle extracts");
    check(resolves == 1, "the resolver is asked once for the run");
    if (mesh.count == 1) {
        R_MaterialDef def;
        check(R_MaterialFromHandle(mesh.draws[0]->material, &def) && def.texture != R_TEXTURE_NONE &&
                  def.state.combiner_mode == R_COMBINER_MODULATE,
              "texel times shade is a textured modulate material");
        check(fabsf(mesh.draws[0]->vertices[1].uv[0] - 1.0f) < 0.01f && fabsf(mesh.draws[0]->vertices[2].uv[1] - 1.0f) < 0.01f,
              "texel coordinates become 0 to 1");
    }
    n64c_extract_mesh_free(&mesh);
    /* No resolver: the textured list stays guest. */
    check(!n64c_extract_mesh(l.words, l.count, NULL, &mesh, &refused_op) && refused_op == 0x101, "no resolver refuses a textured list");
}

/* One textured triangle on an 8 by 8 texture whose tile carries the given G_SETTILE word 1. Vertex 1 sits at texel
 * 8 across and vertex 2 at texel 8 down, so no shift reads 1.0 on each axis. */
static bool shifted_uv(uint32_t tile_w1, float uv1[2], float uv2[2])
{
    int32_t proj[16], mv[16];
    unsigned char verts[48];
    List l = {0};
    N64cExtractHooks hooks = {resolver, NULL, 0, 0, NULL};
    N64cExtractMesh mesh;
    fixed_identity(proj, 0.0f);
    fixed_identity(mv, 0.0f);
    vertex(verts, 0, 0, 0, 0, 0, 255, 255, 255, 255);
    vertex(verts + 16, 10, 0, 0, 256, 0, 255, 255, 255, 255);
    vertex(verts + 32, 0, 10, 0, 0, 256, 255, 255, 255, 255);
    emit(&l, MTX(MTX_PROJECTION_LOAD), (uintptr_t)proj);
    emit(&l, MTX(MTX_MODELVIEW_LOAD), (uintptr_t)mv);
    state(&l, GEO_Z_SHADE_CULL_BACK, 0xFC121824u, 0xFF33FFFFu);
    emit(&l, 0xF5000000u, tile_w1);
    emit(&l, 0xF3000000u, 0);
    emit(&l, 0xD7000000u | 1u, 0xFFFFFFFFu);
    emit(&l, 0x01000000u | 3u << 12 | 3u << 1, (uintptr_t)verts);
    emit(&l, 0x05000000u | 2u << 8 | 4u, 0);
    emit(&l, 0xDF000000u, 0);
    refused_op = 0;
    const bool ok = n64c_extract_mesh(l.words, l.count, &hooks, &mesh, &refused_op) && mesh.count == 1;
    if (ok) {
        uv1[0] = mesh.draws[0]->vertices[1].uv[0];
        uv1[1] = mesh.draws[0]->vertices[1].uv[1];
        uv2[0] = mesh.draws[0]->vertices[2].uv[0];
        uv2[1] = mesh.draws[0]->vertices[2].uv[1];
    }
    n64c_extract_mesh_free(&mesh);
    return ok;
}

/* A tile shift scales the coordinate by a power of two before the tile origin: 0 to 10 shift right, 11 to 15 left. */
static void tile_shift_scales_the_coordinates(void)
{
    float a[2], b[2];
    check(shifted_uv(0, a, b) && fabsf(a[0] - 1.0f) < 0.001f && fabsf(b[1] - 1.0f) < 0.001f, "no shift keeps the coordinates");
    check(shifted_uv(1u, a, b) && fabsf(a[0] - 0.5f) < 0.001f && fabsf(b[1] - 1.0f) < 0.001f, "shift s one halves s only");
    check(shifted_uv(2u << 10, a, b) && fabsf(a[0] - 1.0f) < 0.001f && fabsf(b[1] - 0.25f) < 0.001f,
          "shift t two quarters t only");
    check(shifted_uv(15u, a, b) && fabsf(a[0] - 2.0f) < 0.001f, "shift s fifteen doubles s");
    check(shifted_uv(11u | 14u << 10, a, b) && fabsf(a[0] - 32.0f) < 0.001f && fabsf(b[1] - 4.0f) < 0.001f,
          "shift eleven is 32 times and shift fourteen is 4 times");
    check(shifted_uv(10u | 10u << 10, a, b) && fabsf(a[0] - 1.0f / 1024.0f) < 0.00001f && fabsf(b[1] - 1.0f / 1024.0f) < 0.00001f,
          "shift ten divides by 1024");
}

/* One textured triangle whose tile carries tile_w1 and whose other mode low word is other_l, under the geometry mode geo.
 * Answers the material the extractor made for it. */
static bool material_of(uint32_t geo, uint32_t tile_w1, uint32_t other_l, R_MaterialDef *def)
{
    int32_t proj[16], mv[16];
    unsigned char verts[48];
    List l = {0};
    N64cExtractHooks hooks = {resolver, NULL, 0, 0, NULL};
    N64cExtractMesh mesh;
    fixed_identity(proj, 0.0f);
    fixed_identity(mv, 0.0f);
    vertex(verts, 0, 0, 0, 0, 0, 255, 255, 255, 255);
    vertex(verts + 16, 10, 0, 0, 256, 0, 255, 255, 255, 255);
    vertex(verts + 32, 0, 10, 0, 0, 256, 255, 255, 255, 255);
    emit(&l, MTX(MTX_PROJECTION_LOAD), (uintptr_t)proj);
    emit(&l, MTX(MTX_MODELVIEW_LOAD), (uintptr_t)mv);
    state(&l, geo, 0xFC121824u, 0xFF33FFFFu);
    emit(&l, 0xEF000000u, other_l);
    emit(&l, 0xF5000000u, tile_w1);
    emit(&l, 0xF3000000u, 0);
    emit(&l, 0xD7000000u | 1u, 0xFFFFFFFFu);
    emit(&l, 0x01000000u | 3u << 12 | 3u << 1, (uintptr_t)verts);
    emit(&l, 0x05000000u | 2u << 8 | 4u, 0);
    emit(&l, 0xDF000000u, 0);
    refused_op = 0;
    const bool ok = n64c_extract_mesh(l.words, l.count, &hooks, &mesh, &refused_op) && mesh.count == 1 &&
                    R_MaterialFromHandle(mesh.draws[0]->material, def);
    n64c_extract_mesh_free(&mesh);
    return ok;
}

/* The sampler wraps by the tile mask, as the RDP does: a mask of 0 clamps whatever the clamp and mirror bits say. This
 * is the Shotgun viewmodel and Map 32 middle pillar mapping, whose tiles carry a mask of 0 with the wrap bits clear. */
static void tile_mask_zero_clamps(void)
{
    R_MaterialDef def;
    const uint32_t z = 0x20000000u | 0x10u | 0x20u; /* Z_CMP and Z_UPD */
    check(material_of(GEO_Z_SHADE_CULL_BACK, 0, z, &def) && def.state.sampler.wrap_u == R_WRAP_CLAMP &&
              def.state.sampler.wrap_v == R_WRAP_CLAMP,
          "mask 0 with no wrap bits clamps both axes");
    check(material_of(GEO_Z_SHADE_CULL_BACK, 1u << 8 | 1u << 18, z, &def) && def.state.sampler.wrap_u == R_WRAP_CLAMP &&
              def.state.sampler.wrap_v == R_WRAP_CLAMP,
          "mask 0 with the mirror bit still clamps");
    check(material_of(GEO_Z_SHADE_CULL_BACK, 2u << 8 | 2u << 18, z, &def) && def.state.sampler.wrap_u == R_WRAP_CLAMP &&
              def.state.sampler.wrap_v == R_WRAP_CLAMP,
          "mask 0 with the clamp bit clamps");
    check(material_of(GEO_Z_SHADE_CULL_BACK, 3u << 4 | 3u << 14, z, &def) && def.state.sampler.wrap_u == R_WRAP_REPEAT &&
              def.state.sampler.wrap_v == R_WRAP_REPEAT,
          "a mask with no wrap bits repeats");
    check(material_of(GEO_Z_SHADE_CULL_BACK, 3u << 4 | 3u << 14 | 1u << 8 | 1u << 18, z, &def) &&
              def.state.sampler.wrap_u == R_WRAP_MIRROR && def.state.sampler.wrap_v == R_WRAP_MIRROR,
          "a mask with the mirror bit mirrors");
    check(material_of(GEO_Z_SHADE_CULL_BACK, 3u << 4 | 3u << 14 | 2u << 8 | 2u << 18, z, &def) &&
              def.state.sampler.wrap_u == R_WRAP_CLAMP && def.state.sampler.wrap_v == R_WRAP_CLAMP,
          "a mask with the clamp bit clamps");
    check(material_of(GEO_Z_SHADE_CULL_BACK, 3u << 4 | 1u << 18, z, &def) && def.state.sampler.wrap_u == R_WRAP_REPEAT &&
              def.state.sampler.wrap_v == R_WRAP_CLAMP,
          "the two axes decide on their own masks");
}

/* A translucent or decal surface leaves depth alone, so a see through platform (Map 26 Retaliation) no longer walls off
 * what lies behind it. The z mode bits are 10 and 11, the update bit is 5. */
static void translucent_surfaces_do_not_write_depth(void)
{
    R_MaterialDef def;
    const uint32_t cmp = 0x10u, upd = 0x20u, blend = 0x4000u;
    check(material_of(GEO_Z_SHADE_CULL_BACK, 0, cmp | upd, &def) && def.state.depth_test && def.state.depth_write,
          "opaque z mode writes depth");
    check(material_of(GEO_Z_SHADE_CULL_BACK, 0, cmp | upd | 1u << 10, &def) && def.state.depth_write,
          "interpenetrating z mode writes depth");
    check(material_of(GEO_Z_SHADE_CULL_BACK, 0, cmp | upd | blend | 2u << 10, &def) && def.state.depth_test &&
              !def.state.depth_write && def.state.blend_mode == R_BLEND_ALPHA,
          "translucent z mode blends, tests depth and writes none");
    check(material_of(GEO_Z_SHADE_CULL_BACK, 0, cmp | upd | 3u << 10, &def) && def.state.depth_test && !def.state.depth_write,
          "decal z mode writes no depth");
    check(material_of(GEO_Z_SHADE_CULL_BACK, 0, cmp, &def) && def.state.depth_test && !def.state.depth_write,
          "no update bit writes no depth");
    check(material_of(GEO_Z_SHADE_CULL_BACK & ~1u, 0, cmp | upd, &def) && !def.state.depth_test && !def.state.depth_write,
          "no z buffer geometry bit tests and writes nothing");
    /* A change of z mode alone splits the draw: two triangles, two materials. */
    R_MaterialDef a, b;
    check(material_of(GEO_Z_SHADE_CULL_BACK, 0, cmp | upd, &a) && material_of(GEO_Z_SHADE_CULL_BACK, 0, cmp | upd | 2u << 10, &b) &&
              a.state.depth_write != b.state.depth_write,
          "the z mode is part of the draw key");
}

/* The production resolver: a 2 by 2 white image in every format decodes to the same content, so one handle, and a
 * different image gets another. A tile is SETTILE word 0 (format, size, line), the box is SETTILESIZE. */
static R_TextureHandle resolve_image(uint32_t fmt, uint32_t siz, uint32_t line, const void *texels, const void *tlut,
                                     uint32_t other_h, uint32_t *w, uint32_t *h)
{
    N64cExtractTex t = {0};
    t.tile_w0 = fmt << 21 | siz << 19 | line << 9;
    t.size_w1 = 1u << 14 | 1u << 2; /* lrs 4, lrt 4 in quarter texels: a 2 by 2 box */
    t.size_w0 = 0;
    t.load_w0 = 0xF3000000u;
    t.timg_ptr = (uintptr_t)texels;
    t.timg_w0 = 0xFD000000u | siz << 19;
    t.tlut_w0 = tlut ? 0xF0000000u : 0;
    t.tlut_ptr = (uintptr_t)tlut;
    t.tlut_w1 = 255u << 14;
    t.tlut_tmem = 256;
    t.other_h = other_h;
    return n64c_native_resolve_texture(NULL, &t, w, h);
}

static void production_resolver_decodes_the_formats(void)
{
    static const uint8_t white16[16] = {0xFF, 0xFF, 0xFF, 0xFF, 0, 0, 0, 0, 0xFF, 0xFF, 0xFF, 0xFF, 0, 0, 0, 0};
    static const uint8_t white8[16] = {0xFF, 0xFF, 0, 0, 0, 0, 0, 0, 0xFF, 0xFF, 0, 0, 0, 0, 0, 0};
    static const uint8_t index8[16] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
    static const uint8_t pal[512] = {0xFF, 0xFF};
    static const uint8_t dark16[16] = {0, 1, 0, 1, 0, 0, 0, 0, 0, 1, 0, 1, 0, 0, 0, 0};
    static const uint8_t four[16] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
    uint32_t w = 0, h = 0, w2 = 0, h2 = 0;
    const R_TextureHandle ref = resolve_image(0, 2, 1, white16, NULL, 0, &w, &h);
    check(ref != R_TEXTURE_NONE && w == 2 && h == 2, "an RGBA16 image decodes to its box");
    check(resolve_image(4, 1, 1, white8, NULL, 0, &w2, &h2) == ref, "I8 white is the same image as RGBA16 white");
    check(resolve_image(3, 2, 1, white16, NULL, 0, &w2, &h2) == ref, "IA16 white is the same image as RGBA16 white");
    check(resolve_image(2, 1, 1, index8, pal, 0, &w2, &h2) == ref, "CI8 through an RGBA16 palette decodes");
    check(resolve_image(3, 1, 1, white8, NULL, 0, &w2, &h2) == ref, "IA8 white is the same image as RGBA16 white");
    check(resolve_image(4, 0, 1, four, NULL, 0, &w2, &h2) == ref, "I4 white is the same image as RGBA16 white");
    check(resolve_image(0, 2, 1, dark16, NULL, 0, &w2, &h2) != ref, "a different image is a different texture");
    check(resolve_image(1, 2, 1, white16, NULL, 0, &w2, &h2) == R_TEXTURE_NONE, "YUV is refused");
    check(resolve_image(2, 1, 1, index8, NULL, 0, &w2, &h2) == R_TEXTURE_NONE, "CI with no palette is refused");
}

/* G_TEXTURE scale words: one half and (almost) one in 0.16 fixed point. */
enum { TEXSCALE_HALF = 0x8000u, TEXSCALE_ONE = 0xFFFFu };
#define TEXTURE_CMD(scale) (0xD7000000u | 1u), ((uintptr_t)(scale) << 16 | (scale))

/* The RSP scales texture coordinates when a vertex loads. A viewmodel loads its vertices under one G_TEXTURE and may set
 * another before a triangle: the triangle reads the scale its vertices loaded under, not the one in force when it draws.
 * Vertex 1 sits at s 256 (8 texels) on the 8 texel image, so scale one gives u 1.0 and scale one half gives u 0.5. */
static void texture_scale_applies_at_vertex_load(void)
{
    int32_t proj[16], mv[16];
    unsigned char verts[48];
    List l = {0};
    N64cExtractHooks hooks = {resolver, NULL, 0, 0, NULL};
    N64cExtractMesh mesh;
    fixed_identity(proj, 0.0f);
    fixed_identity(mv, 0.0f);
    vertex(verts, 0, 0, 0, 0, 0, 255, 255, 255, 255);
    vertex(verts + 16, 10, 0, 0, 256, 0, 255, 255, 255, 255);
    vertex(verts + 32, 0, 10, 0, 0, 256, 255, 255, 255, 255);
    emit(&l, MTX(MTX_PROJECTION_LOAD), (uintptr_t)proj);
    emit(&l, MTX(MTX_MODELVIEW_LOAD), (uintptr_t)mv);
    state(&l, GEO_Z_SHADE_CULL_BACK, 0xFC121824u, 0xFF33FFFFu);
    emit(&l, 0xF5000000u, 0);
    emit(&l, 0xF3000000u, 0);
    emit(&l, TEXTURE_CMD(TEXSCALE_HALF));
    emit(&l, 0x01000000u | 3u << 12 | 3u << 1, (uintptr_t)verts);
    emit(&l, TEXTURE_CMD(TEXSCALE_ONE)); /* a later scale: the loaded vertices keep the half */
    emit(&l, 0x05000000u | 2u << 8 | 4u, 0);
    emit(&l, 0x01000000u | 3u << 12 | 3u << 1, (uintptr_t)verts); /* loaded again under scale one */
    emit(&l, 0x05000000u | 2u << 8 | 4u, 0);
    emit(&l, 0xDF000000u, 0);
    refused_op = 0;
    check(n64c_extract_mesh(l.words, l.count, &hooks, &mesh, &refused_op), "a list that changes the scale extracts");
    const R_NativeDraw *d = mesh.count ? mesh.draws[0] : NULL;
    check(d && d->vertex_count == 6, "a scale change alone does not split the draw");
    if (d && d->vertex_count == 6) {
        check(fabsf(d->vertices[1].uv[0] - 0.5f) < 0.001f && fabsf(d->vertices[2].uv[1] - 0.5f) < 0.001f,
              "vertices loaded under scale one half keep it after a later G_TEXTURE");
        check(fabsf(d->vertices[4].uv[0] - 1.0f) < 0.001f && fabsf(d->vertices[5].uv[1] - 1.0f) < 0.001f,
              "vertices loaded under scale one take it");
    }
    n64c_extract_mesh_free(&mesh);
    check(n64c_extract_scaled_st(256, TEXSCALE_HALF) == 128.0f, "the scaled coordinate keeps the s10.5 units");
    check(n64c_extract_scaled_st(-256, TEXSCALE_HALF) == -128.0f, "a negative coordinate scales by the same factor");
}

/* The image a tile shows along one axis. A repeating or mirrored tile repeats every 2 to the mask texels, so a box wider
 * than that is cut to the period. A clamped tile or one with mask 0 shows its box. */
static void tile_extent_follows_the_mask(void)
{
    enum { CM_WRAP = 0u, CM_MIRROR = 1u, CM_CLAMP = 2u, MASK_32 = 5u, MASK_NONE = 0u };
    check(n64c_extract_tile_extent(64, MASK_32, CM_WRAP) == 32u, "a 64 texel box with mask 5 repeats every 32");
    check(n64c_extract_tile_extent(64, MASK_32, CM_MIRROR) == 32u, "a mirrored tile has the same period");
    check(n64c_extract_tile_extent(32, MASK_32, CM_WRAP) == 32u, "a box equal to the period is the period");
    check(n64c_extract_tile_extent(16, MASK_32, CM_WRAP) == 16u, "a box narrower than the period is read whole");
    check(n64c_extract_tile_extent(64, MASK_32, CM_CLAMP) == 64u, "a clamped tile shows its box");
    check(n64c_extract_tile_extent(64, MASK_NONE, CM_WRAP) == 64u, "mask 0 shows the box");

    /* The resolver decodes the period: a 4 texel wide RGBA16 box on a tile with mask 1 is 2 texels wide. */
    static const uint8_t row[16] = {0xFF, 0xFF, 0, 1, 0xFF, 0xFF, 0, 1, 0xFF, 0xFF, 0, 1, 0xFF, 0xFF, 0, 1};
    N64cExtractTex t = {0};
    uint32_t w = 0, h = 0;
    t.tile_w0 = 0u << 21 | 2u << 19 | 1u << 9;
    t.tile_w1 = 1u << 4;                /* masks 1, wrap */
    t.size_w1 = 12u << 12 | 0u;         /* lrs 3 texels (quarter texels 12), lrt 0: a 4 by 1 box */
    t.load_w0 = 0xF3000000u;
    t.timg_ptr = (uintptr_t)row;
    t.timg_w0 = 0xFD000000u | 2u << 19;
    check(n64c_native_resolve_texture(NULL, &t, &w, &h) != R_TEXTURE_NONE && w == 2u && h == 1u,
          "the resolver decodes the mask period of a box wider than it");
}

/* A tile load takes a window of the image, and the render tile's upper left is the window's first texel: the RDP takes
 * it off every coordinate. A tile that starts at texel 2, 1 of the image shows the image from 2, 1 (not from 4, 2). */
static void tile_load_window_starts_at_the_load_origin(void)
{
    uint8_t image[8 * 3];
    for (int i = 0; i < 24; i++)
        image[i] = (uint8_t)((i / 8) * 16 + i % 8);
    N64cExtractTex t = {0};
    uint32_t w = 0, h = 0;
    t.tile_w0 = 4u << 21 | 1u << 19 | 1u << 9; /* I8 */
    t.size_w0 = 8u << 12 | 4u;                  /* uls 2, ult 1 */
    t.size_w1 = 12u << 12 | 8u;                 /* lrs 3, lrt 2: a 2 by 2 box */
    t.load_w0 = 0xF4000000u | 8u << 12 | 4u;    /* G_LOADTILE from texel 2, 1 */
    t.timg_ptr = (uintptr_t)image;
    t.timg_w0 = 0xFD000000u | 1u << 19 | 7u;    /* 8 bit units, 8 wide */
    const R_TextureHandle handle = n64c_native_resolve_texture(NULL, &t, &w, &h);
    const R_Texture *tex = handle == R_TEXTURE_NONE ? NULL : R_TextureFromHandle(handle);
    check(tex && w == 2 && h == 2 && tex->rgba8[0] == 0x12 && tex->rgba8[4] == 0x13 && tex->rgba8[8] == 0x22 &&
              tex->rgba8[12] == 0x23,
          "a tile at the load's corner shows the image from the load's corner");
    /* A 4 bit tile loaded through 8 bit units: the load names bytes, so byte 1 is texel 2. */
    static const uint8_t nibbles[8] = {0x01, 0x23, 0x45, 0x67, 0x89, 0xAB, 0xCD, 0xEF};
    N64cExtractTex n = {0};
    n.tile_w0 = 4u << 21 | 0u << 19 | 1u << 9; /* I4 */
    n.size_w0 = 8u << 12 | 4u;
    n.size_w1 = 12u << 12 | 4u; /* two texels, one row */
    n.load_w0 = 0xF4000000u | 4u << 12 | 4u; /* byte 1, row 1 */
    n.timg_ptr = (uintptr_t)nibbles;
    n.timg_w0 = 0xFD000000u | 1u << 19 | 3u; /* 8 bit units, 4 wide: 8 nibbles a row */
    const R_TextureHandle nh = n64c_native_resolve_texture(NULL, &n, &w, &h);
    const R_Texture *nt = nh == R_TEXTURE_NONE ? NULL : R_TextureFromHandle(nh);
    check(nt && w == 2 && h == 1 && nt->rgba8[0] == 0xAA && nt->rgba8[4] == 0xBB,
          "a 4 bit tile loaded in 8 bit units starts two texels in for each byte of the load");
    /* A block load starts at its own texel and rows are the tile's line apart. */
    N64cExtractTex b = {0};
    b.tile_w0 = 4u << 21 | 1u << 19 | 1u << 9;
    b.size_w1 = 4u << 12 | 4u; /* 2 by 2 */
    b.load_w0 = 0xF3000000u | 8u << 12; /* from texel 8 */
    b.timg_ptr = (uintptr_t)image;
    b.timg_w0 = 0xFD000000u | 1u << 19;
    const R_TextureHandle bh = n64c_native_resolve_texture(NULL, &b, &w, &h);
    const R_Texture *bt = bh == R_TEXTURE_NONE ? NULL : R_TextureFromHandle(bh);
    check(bt && w == 2 && h == 2 && bt->rgba8[0] == 0x10 && bt->rgba8[4] == 0x11 && bt->rgba8[8] == 0x20,
          "a block load starts at its first texel and takes a row from each line");
}

/* A light record the translator could not resolve is no reason to stop covering a list that does not use lights. */
static void unresolved_light_record_is_skipped(void)
{
    int32_t proj[16], mv[16];
    unsigned char verts[48];
    List l = {0};
    N64cExtractMesh mesh;
    fixed_identity(proj, 0.0f);
    fixed_identity(mv, 0.0f);
    for (int i = 0; i < 3; i++)
        vertex(verts + i * 16, (int16_t)(i * 8), 0, 0, 0, 0, 100, 150, 200, 255);
    emit(&l, MTX(MTX_PROJECTION_LOAD), (uintptr_t)proj);
    emit(&l, MTX(MTX_MODELVIEW_LOAD), (uintptr_t)mv);
    state(&l, GEO_Z_SHADE_CULL_BACK, 0xFCFFFFFFu, 0xFFFE793Cu);
    emit(&l, 0xDC080E0Au, 0); /* the fallout word, light slot two, no record */
    emit(&l, 0x01000000u | 3u << 12 | 3u << 1, (uintptr_t)verts);
    emit(&l, 0x05000000u | 2u << 8 | 4u, 0);
    emit(&l, 0xDF000000u, 0);
    refused_op = 0;
    check(n64c_extract_mesh(l.words, l.count, NULL, &mesh, &refused_op) && mesh.count == 1,
          "a light move with no record leaves an unlit list covered");
    n64c_extract_mesh_free(&mesh);
}

/* The one G_MODIFYVTX the walker leaves in a list sets the texture coordinates of a loaded vertex. */
static void modify_vertex_sets_texture_coordinates(void)
{
    int32_t proj[16], mv[16];
    unsigned char verts[48];
    List l = {0};
    N64cExtractHooks hooks = {resolver, NULL, 0, 0, NULL};
    fixed_identity(proj, 0.0f);
    fixed_identity(mv, 0.0f);
    vertex(verts, 0, 0, 0, 0, 0, 255, 255, 255, 255);
    vertex(verts + 16, 10, 0, 0, 256, 0, 255, 255, 255, 255);
    vertex(verts + 32, 0, 10, 0, 0, 256, 255, 255, 255, 255);
    emit(&l, MTX(MTX_PROJECTION_LOAD), (uintptr_t)proj);
    emit(&l, MTX(MTX_MODELVIEW_LOAD), (uintptr_t)mv);
    state(&l, GEO_Z_SHADE_CULL_BACK, 0xFC121824u, 0xFF33FFFFu);
    emit(&l, 0xF5000000u, 0);
    emit(&l, 0xF3000000u, 0);
    emit(&l, 0xD7000000u | 1u, 0xFFFFFFFFu);
    emit(&l, 0x01000000u | 3u << 12 | 3u << 1, (uintptr_t)verts);
    emit(&l, 0x02000000u | 0x14u << 16 | 1u * 2u, 512u << 16 | 128u); /* slot 1: s 512, t 128 */
    emit(&l, 0x05000000u | 2u << 8 | 4u, 0);
    emit(&l, 0xDF000000u, 0);
    N64cExtractMesh mesh;
    check(n64c_extract_mesh(l.words, l.count, &hooks, &mesh, &refused_op) && mesh.count == 1,
          "a list with a modify vertex extracts");
    if (mesh.count == 1)
        check(fabsf(mesh.draws[0]->vertices[1].uv[0] - 2.0f) < 0.01f && fabsf(mesh.draws[0]->vertices[1].uv[1] - 0.5f) < 0.01f,
              "the modify vertex replaces the texture coordinates of its slot");
    n64c_extract_mesh_free(&mesh);
    List bad = {0};
    emit(&bad, 0x02000000u | 0x10u << 16 | 2u, 0xFFFFFFFFu); /* a colour form the walker should have turned into a load */
    emit(&bad, 0xDF000000u, 0);
    check(!n64c_extract_mesh(bad.words, bad.count, NULL, &mesh, &refused_op) && refused_op == 0x02,
          "a modify vertex of another kind is refused by opcode");
}

static void lists_it_does_not_model_are_refused(void)
{
    int32_t proj[16], mv[16];
    unsigned char verts[48];
    List l = {0};
    fixed_identity(proj, 0.0f);
    fixed_identity(mv, 0.0f);
    for (int i = 0; i < 3; i++)
        vertex(verts + i * 16, (int16_t)i, 0, 0, 0, 0, 255, 255, 255, 255);
    emit(&l, MTX(MTX_PROJECTION_LOAD), (uintptr_t)proj);
    emit(&l, MTX(MTX_MODELVIEW_LOAD), (uintptr_t)mv);
    state(&l, GEO_Z_SHADE_CULL_BACK | 0x20000u, 0xFCFFFFFFu, 0xFFFE793Cu); /* lighting on */
    emit(&l, 0x01000000u | 3u << 12 | 3u << 1, (uintptr_t)verts);
    emit(&l, 0x05000000u | 2u << 8 | 4u, 0);
    N64cExtractMesh mesh;
    check(!n64c_extract_mesh(l.words, l.count, NULL, &mesh, &refused_op) && refused_op == 0x102 && mesh.count == 0,
          "a lit triangle is refused by state");
    List call = {0};
    emit(&call, 0xDE000000u, 0);
    check(!n64c_extract_mesh(call.words, call.count, NULL, &mesh, &refused_op) && refused_op == 0xDE,
          "a call into no list is refused by opcode");
    List unknown = {0};
    emit(&unknown, 0x05000000u | 2u << 8 | 4u, 0);
    check(!n64c_extract_mesh(unknown.words, unknown.count, NULL, &mesh, &refused_op), "a triangle of unloaded vertices is refused");
}

/* A static room is a list that calls the lists of its parts. The state a caller set holds in the callee, and a callee's
 * vertices and matrices hold after it returns. A branch does not return. */
static void calls_into_other_lists_are_followed(void)
{
    int32_t proj[16], mv[16];
    unsigned char verts[48];
    List part = {0}, inner = {0}, room = {0}, branched = {0}, after = {0};
    fixed_identity(proj, 0.0f);
    fixed_identity(mv, 0.0f);
    for (int i = 0; i < 3; i++)
        vertex(verts + i * 16, (int16_t)i, 0, 0, 0, 0, 255, 255, 255, 255);
    /* inner: the vertices. part: calls inner, then draws. */
    emit(&inner, 0x01000000u | 3u << 12 | 3u << 1, (uintptr_t)verts);
    emit(&inner, 0xDF000000u, 0);
    emit(&part, 0xDE000000u, (uintptr_t)inner.words);
    emit(&part, 0x05000000u | 2u << 8 | 4u, 0);
    emit(&part, 0xDF000000u, 0);
    emit(&room, MTX(MTX_PROJECTION_LOAD), (uintptr_t)proj);
    emit(&room, MTX(MTX_MODELVIEW_LOAD), (uintptr_t)mv);
    state(&room, GEO_Z_SHADE_CULL_BACK, 0xFCFFFFFFu, 0xFFFE793Cu);
    emit(&room, 0xDE000000u, (uintptr_t)part.words); /* a call: comes back */
    emit(&room, 0x05000000u | 2u << 8 | 4u, 0);       /* the vertices are still loaded */
    emit(&room, 0xDF000000u, 0);
    N64cExtractMesh mesh;
    check(n64c_extract_mesh(room.words, room.count, NULL, &mesh, &refused_op) && mesh.count == 1 &&
              mesh.draws[0]->vertex_count == 6,
          "a call into a list that calls a list extracts one draw of two triangles");
    n64c_extract_mesh_free(&mesh);
    /* A branch ends the caller: the triangle after it never runs. */
    emit(&branched, MTX(MTX_PROJECTION_LOAD), (uintptr_t)proj);
    emit(&branched, MTX(MTX_MODELVIEW_LOAD), (uintptr_t)mv);
    state(&branched, GEO_Z_SHADE_CULL_BACK, 0xFCFFFFFFu, 0xFFFE793Cu);
    emit(&branched, 0xDE010000u, (uintptr_t)part.words);
    emit(&branched, 0x05000000u | 2u << 8 | 4u, 0);
    emit(&branched, 0xDF000000u, 0);
    check(n64c_extract_mesh(branched.words, branched.count, NULL, &mesh, &refused_op) && mesh.count == 1 &&
              mesh.draws[0]->vertex_count == 3,
          "a branch does not return to the commands after it");
    n64c_extract_mesh_free(&mesh);
    /* A callee that holds a command the extractor refuses refuses the whole list. */
    emit(&after, 0xDE000000u, (uintptr_t)inner.words);
    emit(&after, 0xBC000000u, 0); /* G_MOVEWORD, which this extractor does not model here */
    emit(&after, 0xDF000000u, 0);
    check(!n64c_extract_mesh(after.words, after.count, NULL, &mesh, &refused_op) && mesh.count == 0,
          "an unmodelled command after a call refuses the list");
}

/* The ordered rewrite: modelled triangles become one native draw, the rest of the root stays, and the originals stay. */
static void *rw_blocks[64];
static size_t rw_blocks_used;
static uint64_t rw_next_id = 1;
static size_t rw_vertices;

static void *rw_alloc(void *user, size_t bytes)
{
    (void)user;
    void *p = malloc(bytes);
    if (p && rw_blocks_used < 64)
        rw_blocks[rw_blocks_used++] = p;
    return p;
}

static uint64_t rw_submit(void *user, const R_NativeDraw *draw)
{
    (void)user;
    rw_vertices += draw->vertex_count;
    return rw_next_id++;
}

static void rewrite_swaps_modelled_triangles_and_keeps_the_rest(void)
{
    int32_t proj[16], mv[16];
    unsigned char verts[48];
    List part = {0}, room = {0}, untouched = {0};
    fixed_identity(proj, 0.0f);
    fixed_identity(mv, 0.0f);
    for (int i = 0; i < 3; i++)
        vertex(verts + i * 16, (int16_t)i, 0, 0, 0, 0, 255, 255, 255, 255);
    emit(&part, 0x05000000u | 2u << 8 | 4u, 0); /* covered, inside a call */
    emit(&part, 0xDF000000u, 0);
    emit(&room, MTX(MTX_PROJECTION_LOAD), (uintptr_t)proj);
    emit(&room, MTX(MTX_MODELVIEW_LOAD), (uintptr_t)mv);
    state(&room, GEO_Z_SHADE_CULL_BACK, 0xFCFFFFFFu, 0xFFFE793Cu);
    emit(&room, 0x01000000u | 3u << 12 | 3u << 1, (uintptr_t)verts);
    const size_t first_tri = room.count;
    emit(&room, 0x05000000u | 2u << 8 | 4u, 0);          /* covered, first of the run */
    const size_t rect = room.count;
    emit(&room, 0xE4000000u, 0);                          /* a texture rectangle ends the run, covering goes on */
    const size_t call = room.count;
    emit(&room, 0xDE000000u, (uintptr_t)part.words);     /* a call of a list with a covered triangle */
    emit(&room, 0xF6000000u, 0);                          /* a fill rectangle ends that run */
    /* a combiner that reads texel one: not modelled */
    state(&room, GEO_Z_SHADE_CULL_BACK, 0xFC000000u | 2u << 20 | 4u << 15 | 2u << 12 | 4u << 9 | 2u << 5 | 4u, 0xFFFFFFFFu);
    const size_t kept_tri = room.count;
    emit(&room, 0x05000000u | 2u << 8 | 4u, 0);          /* refused, stays guest */
    emit(&room, 0xDF000000u, 0);
    memcpy(&untouched, &room, sizeof room);
    List part_before = part;
    rw_blocks_used = 0;
    rw_next_id = 1;
    rw_vertices = 0;
    const N64cExtractRewrite rw = {rw_alloc, rw_submit, NULL, NULL};
    N64cRewriteStats stats;
    const uintptr_t *out = n64c_extract_rewrite(room.words, NULL, &rw, &stats);
    check(out != NULL && out != room.words, "a root with modelled triangles is rewritten into a copy");
    check(stats.draws == 2 && stats.covered == 2 && stats.kept == 1,
          "two draws cover two triangle commands and one stays guest");
    check(rw_vertices == 6, "each covered triangle is in a draw");
    check(memcmp(&untouched, &room, sizeof room) == 0 && memcmp(&part_before, &part, sizeof part) == 0,
          "the lists the guest wrote do not change");
    if (out) {
        check(out[first_tri * 2] == N64C_DL_MARKER && (out[first_tri * 2 + 1] & N64C_DL_DRAW_BITS) == N64C_DL_DRAW_BITS &&
                  (out[first_tri * 2 + 1] & N64C_DL_DRAW_ID_MAX) == 1u,
              "the first covered triangle becomes the tag of draw one");
        const uintptr_t *callee = (const uintptr_t *)out[call * 2 + 1];
        check(callee != NULL && callee != part.words, "a call points at a copy of its list");
        check(callee && callee[0] == N64C_DL_MARKER && (callee[1] & N64C_DL_DRAW_ID_MAX) == 2u,
              "the triangle inside the call is its own draw, since a texture rectangle ended the run before it");
        check((uint32_t)(out[kept_tri * 2] >> 24) == 0x05u, "a triangle the extractor refuses stays a guest triangle");
        check((uint32_t)(out[rect * 2] >> 24) == 0xE4u, "a texture rectangle stays in the list");
    }
    for (size_t i = 0; i < rw_blocks_used; i++)
        free(rw_blocks[i]);
    /* A list with no modelled triangle is left alone. */
    List none = {0};
    emit(&none, 0xE4000000u, 0);
    emit(&none, 0xDF000000u, 0);
    rw_blocks_used = 0;
    check(n64c_extract_rewrite(none.words, NULL, &rw, &stats) == NULL && stats.draws == 0, "nothing to cover keeps the root");
    for (size_t i = 0; i < rw_blocks_used; i++)
        free(rw_blocks[i]);
}

static void a_thousand_triangles_have_no_cap(void)
{
    enum { N = 5000 };
    int32_t proj[16], mv[16];
    unsigned char verts[48];
    uintptr_t *words = calloc((size_t)N * 2 * 2 + 64, sizeof *words);
    List head = {0};
    fixed_identity(proj, 0.0f);
    fixed_identity(mv, 0.0f);
    for (int i = 0; i < 3; i++)
        vertex(verts + i * 16, (int16_t)i, 0, 0, 0, 0, 255, 255, 255, 255);
    emit(&head, MTX(MTX_PROJECTION_LOAD), (uintptr_t)proj);
    emit(&head, MTX(MTX_MODELVIEW_LOAD), (uintptr_t)mv);
    state(&head, GEO_Z_SHADE_CULL_BACK, 0xFCFFFFFFu, 0xFFFE793Cu);
    emit(&head, 0x01000000u | 3u << 12 | 3u << 1, (uintptr_t)verts);
    size_t n = head.count;
    memcpy(words, head.words, head.count * 2 * sizeof *words);
    for (int i = 0; i < N; i++) {
        words[n * 2] = 0x05000000u | 2u << 8 | 4u;
        words[n * 2 + 1] = 0;
        n++;
    }
    N64cExtractMesh mesh;
    check(n64c_extract_mesh(words, n, NULL, &mesh, NULL) && mesh.count == 1 && mesh.draws[0]->vertex_count == 3u * N,
          "five thousand triangles make one draw of fifteen thousand vertices");
    n64c_extract_mesh_free(&mesh);
    free(words);
}

/* F3DEX2 light records: colour, pad, copy, pad, direction (signed bytes), pad. */
static void light_record(unsigned char *rec, uint8_t r, uint8_t g, uint8_t b, int8_t dx, int8_t dy, int8_t dz)
{
    memset(rec, 0, 16);
    rec[0] = rec[4] = r;
    rec[1] = rec[5] = g;
    rec[2] = rec[6] = b;
    rec[8] = (uint8_t)dx;
    rec[9] = (uint8_t)dy;
    rec[10] = (uint8_t)dz;
}

/* G_MOVEMEM of one light: slot n counted from 0, the ambient slot is the one after the last directional light. */
static void emit_light(List *l, unsigned slot, const unsigned char *rec)
{
    emit(l, 0xDC000000u | 1u << 19 | ((slot * 24u + 48u) / 8u) << 8 | 0x0Au, (uintptr_t)rec);
}

static void emit_numlights(List *l, unsigned n)
{
    emit(l, 0xDB000000u | 2u << 16, n * 24u);
}

/* One lit triangle whose three vertices carry the same normal. mv is the modelview. */
static bool lit_list(List *l, const int32_t mv[16], const int32_t proj[16], const unsigned char *verts,
                     const unsigned char *amb, const unsigned char *dir)
{
    emit(l, MTX(MTX_PROJECTION_LOAD), (uintptr_t)proj);
    emit(l, MTX(MTX_MODELVIEW_LOAD), (uintptr_t)mv);
    state(l, GEO_Z_SHADE_CULL_BACK | 0x20000u, 0xFCFFFFFFu, 0xFFFE793Cu);
    emit_numlights(l, 1);
    emit_light(l, 0, dir);
    emit_light(l, 1, amb);
    emit(l, 0x01000000u | 3u << 12 | 3u << 1, (uintptr_t)verts);
    emit(l, 0x05000000u | 2u << 8 | 4u, 0);
    emit(l, 0xDF000000u, 0);
    return true;
}

static void lit_actor_bakes_the_gbi_lights(void)
{
    int32_t proj[16], mv[16], flip[16];
    unsigned char verts[48], amb[16], dir[16];
    fixed_identity(proj, 0.0f);
    fixed_identity(mv, 0.0f);
    memset(flip, 0, sizeof flip);
    fixed_set(flip, 0, 0, 1.0f);
    fixed_set(flip, 1, 1, -1.0f);
    fixed_set(flip, 2, 2, -1.0f);
    fixed_set(flip, 3, 3, 1.0f);
    light_record(amb, 64, 64, 64, 0, 0, 0);
    light_record(dir, 255, 128, 0, 0, 0, 127); /* shines toward +z */
    for (int i = 0; i < 3; i++)
        vertex(verts + i * 16, (int16_t)(i * 4), 0, 0, 0, 0, 0, 0, 127, 200); /* normal +z, alpha 200 */
    List l = {0};
    lit_list(&l, mv, proj, verts, amb, dir);
    N64cExtractMesh mesh;
    check(n64c_extract_mesh(l.words, l.count, NULL, &mesh, &refused_op), "a lit triangle with lights extracts");
    if (mesh.count == 1) {
        const R_NativeDraw *d = mesh.draws[0];
        check(d->lit && d->normals != NULL, "a lit list makes a lit draw with normals");
        check(d->normals && fabsf(d->normals[0][2] - 1.0f) < 1e-3f && fabsf(d->normals[0][0]) < 1e-3f, "the normal is unit length");
        check(fabsf(d->vertices[0].color[0] - 1.0f) < 0.01f, "ambient plus a facing light clamps red to one");
        check(fabsf(d->vertices[0].color[1] - (64.0f + 128.0f) / 255.0f) < 0.01f, "green is ambient plus half the light");
        check(fabsf(d->vertices[0].color[2] - 64.0f / 255.0f) < 0.01f, "blue is ambient only");
        check(fabsf(d->vertices[0].color[3] - 200.0f / 255.0f) < 0.01f, "alpha stays the vertex alpha");
    } else
        check(0, "one lit draw");
    n64c_extract_mesh_free(&mesh);

    /* The pose matrix turns the normal away from the light: only the ambient is left. */
    List p = {0};
    lit_list(&p, flip, proj, verts, amb, dir);
    check(n64c_extract_mesh(p.words, p.count, NULL, &mesh, &refused_op), "a posed lit triangle extracts");
    if (mesh.count == 1) {
        check(fabsf(mesh.draws[0]->vertices[0].color[0] - 64.0f / 255.0f) < 0.01f &&
                  fabsf(mesh.draws[0]->vertices[0].color[1] - 64.0f / 255.0f) < 0.01f,
              "a pose that faces the normal away leaves ambient light");
        check(mesh.draws[0]->model[5] == -1.0f, "the pose matrix is the draw model matrix");
    } else
        check(0, "one posed lit draw");
    n64c_extract_mesh_free(&mesh);

    /* Lighting on with no lights loaded fails closed at the vertices. */
    List none = {0};
    emit(&none, MTX(MTX_PROJECTION_LOAD), (uintptr_t)proj);
    emit(&none, MTX(MTX_MODELVIEW_LOAD), (uintptr_t)mv);
    state(&none, GEO_Z_SHADE_CULL_BACK | 0x20000u, 0xFCFFFFFFu, 0xFFFE793Cu);
    emit(&none, 0x01000000u | 3u << 12 | 3u << 1, (uintptr_t)verts);
    emit(&none, 0x05000000u | 2u << 8 | 4u, 0);
    check(!n64c_extract_mesh(none.words, none.count, NULL, &mesh, &refused_op) && refused_op == 0x102, "lighting without lights is refused by state");
}

/* Fog and lighting together: the vertex keeps its lit rgb and the alpha carries the fog factor. */
static void lit_and_fogged(void)
{
    int32_t proj[16], mv[16];
    unsigned char verts[48], amb[16], dir[16];
    fixed_identity(proj, 0.0f);
    fixed_identity(mv, 0.0f);
    light_record(amb, 64, 64, 64, 0, 0, 0);
    light_record(dir, 255, 128, 0, 0, 0, 127);
    for (int i = 0; i < 3; i++)
        vertex(verts + i * 16, (int16_t)(i * 4), 0, 0, 0, 0, 0, 0, 127, 200);
    List l = {0};
    emit(&l, MTX(MTX_PROJECTION_LOAD), (uintptr_t)proj);
    emit(&l, MTX(MTX_MODELVIEW_LOAD), (uintptr_t)mv);
    state(&l, GEO_Z_SHADE_CULL_BACK | 0x20000u | 0x10000u, 0xFCFFFFFFu, 0xFFFE793Cu);
    emit(&l, 0xEF000000u, 0xC0000000u | 0x10 | 0x20); /* the blender takes the fog colour first */
    emit(&l, 0xDB000000u | 8u << 16, 0u << 16 | 100u); /* fog multiplier 0, offset 100 */
    emit_numlights(&l, 1);
    emit_light(&l, 0, dir);
    emit_light(&l, 1, amb);
    emit(&l, 0x01000000u | 3u << 12 | 3u << 1, (uintptr_t)verts);
    emit(&l, 0x05000000u | 2u << 8 | 4u, 0);
    emit(&l, 0xDF000000u, 0);
    N64cExtractMesh mesh;
    check(n64c_extract_mesh(l.words, l.count, NULL, &mesh, &refused_op), "a lit and fogged triangle extracts");
    if (mesh.count == 1) {
        const R_NativeDraw *d = mesh.draws[0];
        check(d->lit && d->fog.enabled, "the draw is lit and fogged");
        check(fabsf(d->vertices[0].color[0] - 1.0f) < 0.01f, "the rgb stays lit");
        check(fabsf(d->vertices[0].color[3] - 100.0f / 255.0f) < 0.01f, "the alpha is the fog factor");
    } else
        check(0, "one lit fogged draw");
    n64c_extract_mesh_free(&mesh);
}

/* The fog bit with a blender that does not mix the fog colour: the fog factor still lands in the vertex alpha, which a
 * combiner that reads the shade alpha shows, and nothing is fogged. */
static void fog_bit_without_the_fog_blender(void)
{
    int32_t proj[16], mv[16];
    unsigned char verts[48];
    fixed_identity(proj, 0.0f);
    fixed_identity(mv, 0.0f);
    for (int i = 0; i < 3; i++)
        vertex(verts + i * 16, (int16_t)(i * 4), 0, 0, 0, 0, 255, 255, 255, 200);
    List l = {0};
    emit(&l, MTX(MTX_PROJECTION_LOAD), (uintptr_t)proj);
    emit(&l, MTX(MTX_MODELVIEW_LOAD), (uintptr_t)mv);
    state(&l, GEO_Z_SHADE_CULL_BACK | 0x10000u, 0xFCFFFFFFu, 0xFFFE793Cu); /* the blender keeps its default */
    emit(&l, 0xDB000000u | 8u << 16, 0u << 16 | 100u);
    emit(&l, 0x01000000u | 3u << 12 | 3u << 1, (uintptr_t)verts);
    emit(&l, 0x05000000u | 2u << 8 | 4u, 0);
    emit(&l, 0xDF000000u, 0);
    N64cExtractMesh mesh;
    check(n64c_extract_mesh(l.words, l.count, NULL, &mesh, &refused_op), "the fog bit with another blender extracts");
    if (mesh.count == 1) {
        check(!mesh.draws[0]->fog.enabled, "nothing is fogged without the fog blender");
        check(fabsf(mesh.draws[0]->vertices[0].color[3] - 100.0f / 255.0f) < 0.01f,
              "a combiner that reads the shade alpha sees the fog factor");
    } else
        check(0, "one draw");
    n64c_extract_mesh_free(&mesh);
}

/* One textured triangle under the fog geometry bit with a fog factor of 100, a green fog colour, an opaque white primitive
 * colour and the given combiner words and other mode low word. */
static bool fogged_textured(uint32_t cw0, uint32_t cw1, uint32_t other_l, bool *fogged, float rgb[3], float *alpha)
{
    int32_t proj[16], mv[16];
    unsigned char verts[48];
    List l = {0};
    N64cExtractHooks hooks = {resolver, NULL, 0, 0, NULL};
    N64cExtractMesh mesh;
    fixed_identity(proj, 0.0f);
    fixed_identity(mv, 0.0f);
    for (int i = 0; i < 3; i++)
        vertex(verts + i * 16, (int16_t)(i * 4), 0, 0, 0, 0, 255, 255, 255, 200);
    emit(&l, MTX(MTX_PROJECTION_LOAD), (uintptr_t)proj);
    emit(&l, MTX(MTX_MODELVIEW_LOAD), (uintptr_t)mv);
    state(&l, GEO_Z_SHADE_CULL_BACK | 0x10000u, cw0, cw1);
    emit(&l, 0xEF000000u, other_l);
    emit(&l, 0xF8000000u, 0x00FF00FFu); /* fog colour green */
    emit(&l, 0xFA000000u, 0xFFFFFFFFu); /* primitive colour white, alpha 255 */
    emit(&l, 0xDB000000u | 8u << 16, 0u << 16 | 100u);
    emit(&l, 0xF5000000u, 0);
    emit(&l, 0xF3000000u, 0);
    emit(&l, 0xD7000000u | 1u, 0xFFFFFFFFu);
    emit(&l, 0x01000000u | 3u << 12 | 3u << 1, (uintptr_t)verts);
    emit(&l, 0x05000000u | 2u << 8 | 4u, 0);
    emit(&l, 0xDF000000u, 0);
    const bool ok = n64c_extract_mesh(l.words, l.count, &hooks, &mesh, &refused_op) && mesh.count == 1;
    if (ok) {
        *fogged = mesh.draws[0]->fog.enabled;
        for (int c = 0; c < 3; c++)
            rgb[c] = mesh.draws[0]->vertices[0].color[c];
        *alpha = mesh.draws[0]->vertices[0].color[3];
    }
    n64c_extract_mesh_free(&mesh);
    return ok;
}

/* A surface that blends with the frame (the force blend bit) under the fog blender keeps its combiner alpha, because the
 * vertex factor fog would take the alpha and draw it opaque (the Map 26 energy field was a solid cube). It is fogged on
 * the CPU instead: the fog colour is mixed into the vertex colour by the factor. */
static void a_fogged_translucent_surface_keeps_its_alpha(void)
{
    bool fogged = false;
    float rgb[3] = {0}, alpha = -1.0f;
    const float f = 100.0f / 255.0f;
    const uint32_t fog_cmp = 0xC0000000u | 0x10;
    /* The world word: the alpha is the texel times the primitive alpha (255), and never reads the shade alpha. */
    check(fogged_textured(0xFC309661u, 0x552EFF7Fu, fog_cmp | 0x20, &fogged, rgb, &alpha) && fogged && fabsf(alpha - f) < 0.01f,
          "an opaque surface under the fog blender keeps the vertex factor fog");
    check(fogged_textured(0xFC309661u, 0x552EFF7Fu, fog_cmp | 0x4000, &fogged, rgb, &alpha) && !fogged &&
              fabsf(alpha - 1.0f) < 0.01f && fabsf(rgb[0] - (1.0f - f)) < 0.01f && fabsf(rgb[1] - 1.0f) < 0.01f &&
              fabsf(rgb[2] - (1.0f - f)) < 0.01f,
          "a blended surface under the fog blender keeps its alpha and takes the fog in its colour");
    check(fogged_textured(0xFC309661u, 0x552EFF7Fu, 0x10 | 0x4000, &fogged, rgb, &alpha) && !fogged &&
              fabsf(alpha - 1.0f) < 0.01f && fabsf(rgb[0] - 1.0f) < 0.01f,
          "a blended surface without the fog blender is not fogged and not tinted");
    /* A combiner that reads the shade alpha means the fog factor on purpose: it stays the alpha. */
    check(fogged_textured(0xFCFFFFFFu, 0xFFFE793Cu, fog_cmp | 0x4000, &fogged, rgb, &alpha) && !fogged &&
              fabsf(alpha - f) < 0.01f,
          "a blended surface that reads the shade alpha sees the fog factor");
}

/* The interpreter files a light by whole number division of its offset by 24, so a late light sent at offset 112 is light
 * 2. Texture generation under lighting makes the coordinates from the normal against the two look at vectors. */
static void lit_texgen_and_a_late_ambient(void)
{
    int32_t proj[16], mv[16];
    unsigned char verts[48], amb[16], dir[16], off[16], lx[16], ly[16];
    N64cExtractHooks hooks = {resolver, NULL, 0, 0, NULL};
    N64cExtractMesh mesh;
    List l = {0};
    fixed_identity(proj, 0.0f);
    fixed_identity(mv, 0.0f);
    light_record(off, 0, 0, 0, 0, 0, 0);
    light_record(amb, 64, 64, 64, 0, 0, 0);
    light_record(dir, 255, 128, 0, 0, 0, 127);
    light_record(lx, 0, 0, 0, 127, 0, 0);
    light_record(ly, 0, 0, 0, 0, 127, 0);
    for (int i = 0; i < 3; i++)
        vertex(verts + i * 16, (int16_t)(i * 4), 0, 0, 0, 0, 0, 0, 127, 255);
    emit(&l, MTX(MTX_PROJECTION_LOAD), (uintptr_t)proj);
    emit(&l, MTX(MTX_MODELVIEW_LOAD), (uintptr_t)mv);
    state(&l, GEO_Z_SHADE_CULL_BACK | 0x20000u | 0x40000u, 0xFC121824u, 0xFF33FFFFu);
    emit(&l, 0xF5000000u, 0);
    emit(&l, 0xF3000000u, 0);
    emit(&l, 0xD7000000u | 1u, 0x01000100u); /* tile 0 on, scale 0x100 in s and t */
    emit(&l, 0xDC000000u | 1u << 19 | 0u << 8 | 0x0Au, (uintptr_t)lx);  /* look at X at offset 0 */
    emit(&l, 0xDC000000u | 1u << 19 | 3u << 8 | 0x0Au, (uintptr_t)ly);  /* look at Y at offset 24 */
    emit_numlights(&l, 2);
    emit_light(&l, 0, dir);
    emit_light(&l, 1, off);
    emit(&l, 0xDC000000u | 1u << 19 | 14u << 8 | 0x0Au, (uintptr_t)amb); /* the ambient light at offset 112, slot 2 */
    emit(&l, 0x01000000u | 3u << 12 | 3u << 1, (uintptr_t)verts);
    emit(&l, 0x05000000u | 2u << 8 | 4u, 0);
    emit(&l, 0xDF000000u, 0);
    check(n64c_extract_mesh(l.words, l.count, &hooks, &mesh, &refused_op), "a texture generating lit triangle extracts");
    if (mesh.count == 1) {
        const R_NativeDraw *d = mesh.draws[0];
        check(fabsf(d->vertices[0].color[0] - 1.0f) < 0.01f && fabsf(d->vertices[0].color[1] - 192.0f / 255.0f) < 0.01f,
              "the ambient light at offset 112 and the light before it light the vertex");
        check(fabsf(d->vertices[0].uv[0] - 0.25f) < 0.01f && fabsf(d->vertices[0].uv[1] - 0.25f) < 0.01f,
              "a normal square to both look at vectors maps to a quarter of the scaled texture");
    } else
        check(0, "one texture generating draw");
    n64c_extract_mesh_free(&mesh);
}

static void combiner_words(uint32_t w0, uint32_t w1, bool textured_list, uint8_t prim[4], bool *extracted, R_MaterialDef *def,
                           float color[4])
{
    int32_t proj[16], mv[16];
    unsigned char verts[48];
    List l = {0};
    N64cExtractHooks hooks = {resolver, NULL, 0, 0, NULL};
    N64cExtractMesh mesh;
    fixed_identity(proj, 0.0f);
    fixed_identity(mv, 0.0f);
    for (int i = 0; i < 3; i++)
        vertex(verts + i * 16, (int16_t)(i * 8), 0, 0, 0, 0, 100, 150, 200, 255);
    emit(&l, MTX(MTX_PROJECTION_LOAD), (uintptr_t)proj);
    emit(&l, MTX(MTX_MODELVIEW_LOAD), (uintptr_t)mv);
    emit(&l, 0xFA000000u, (uint32_t)prim[0] << 24 | (uint32_t)prim[1] << 16 | (uint32_t)prim[2] << 8 | prim[3]);
    state(&l, GEO_Z_SHADE_CULL_BACK, w0, w1);
    if (textured_list) {
        emit(&l, 0xF5000000u, 0);
        emit(&l, 0xF3000000u, 0);
        emit(&l, 0xD7000000u | 1u, 0xFFFFFFFFu);
    }
    emit(&l, 0x01000000u | 3u << 12 | 3u << 1, (uintptr_t)verts);
    emit(&l, 0x05000000u | 2u << 8 | 4u, 0);
    emit(&l, 0xDF000000u, 0);
    *extracted = n64c_extract_mesh(l.words, l.count, &hooks, &mesh, &refused_op);
    if (*extracted && mesh.count == 1) {
        R_MaterialFromHandle(mesh.draws[0]->material, def);
        memcpy(color, mesh.draws[0]->vertices[0].color, 4 * sizeof(float));
    } else if (*extracted)
        *extracted = false;
    n64c_extract_mesh_free(&mesh);
}

/* The blend word with a primitive colour that moves one step per triangle through 250 values: the rewritten images a fade
 * makes are bounded by the 64 levels, not by the steps, and asking again makes none. */
static size_t fade_textures(unsigned pass)
{
    int32_t proj[16], mv[16];
    unsigned char verts[48];
    List l = {0};
    N64cExtractHooks hooks = {resolver, NULL, 0, 0, NULL};
    N64cExtractMesh mesh;
    fixed_identity(proj, 0.0f);
    fixed_identity(mv, 0.0f);
    for (int i = 0; i < 3; i++)
        vertex(verts + i * 16, (int16_t)(i * 8), 0, 0, 0, 0, 100, 150, 200, 255);
    emit(&l, MTX(MTX_PROJECTION_LOAD), (uintptr_t)proj);
    emit(&l, MTX(MTX_MODELVIEW_LOAD), (uintptr_t)mv);
    state(&l, GEO_Z_SHADE_CULL_BACK, 0xFC309661u, 0x552EFF7Fu);
    emit(&l, 0xF5000000u, 0);
    emit(&l, 0xF3000000u, 0);
    emit(&l, 0xD7000000u | 1u, 0xFFFFFFFFu);
    emit(&l, 0x01000000u | 3u << 12 | 3u << 1, (uintptr_t)verts);
    for (unsigned step = 0; step < 50; step++) {
        emit(&l, 0xFA000000u, (uint32_t)(pass * 50u + step) << 24 | 0x00203080u);
        emit(&l, 0x05000000u | 2u << 8 | 4u, 0);
    }
    emit(&l, 0xDF000000u, 0);
    const size_t before = R_RegistryTextureCount();
    refused_op = 0;
    check(n64c_extract_mesh(l.words, l.count, &hooks, &mesh, &refused_op), "a fading blend extracts");
    n64c_extract_mesh_free(&mesh);
    return R_RegistryTextureCount() - before;
}

static void a_fading_colour_makes_a_bounded_set_of_textures(void)
{
    size_t total = 0;
    for (unsigned pass = 0; pass < 5; pass++)
        total += fade_textures(pass);
    check(total > 16 && total <= 66, "a fade through 250 colours registers about 64 images, not 250");
    size_t again = 0;
    for (unsigned pass = 0; pass < 5; pass++)
        again += fade_textures(pass);
    check(again == 0, "the same fade again registers no image");
}

/* Texel times shade, then a second cycle that fades toward the environment colour by the environment alpha. At alpha zero
 * the second cycle passes the first on and at 255 the result is the environment colour. In between the first pass draws
 * texel times shade and a second pass blends the environment colour at that alpha over it. */
static size_t fade_draws;
static R_MaterialDef fade_over_def;
static float fade_over_color[4];

static bool fade_tail_extracts(uint32_t env, R_MaterialDef *def, float color[4])
{
    int32_t proj[16], mv[16];
    unsigned char verts[48];
    List l = {0};
    N64cExtractHooks hooks = {resolver, NULL, 0, 0, NULL};
    N64cExtractMesh mesh;
    fixed_identity(proj, 0.0f);
    fixed_identity(mv, 0.0f);
    for (int i = 0; i < 3; i++)
        vertex(verts + i * 16, (int16_t)(i * 8), 0, 0, 0, 0, 100, 150, 200, 255);
    emit(&l, MTX(MTX_PROJECTION_LOAD), (uintptr_t)proj);
    emit(&l, MTX(MTX_MODELVIEW_LOAD), (uintptr_t)mv);
    emit(&l, 0xFB000000u, env);
    emit(&l, 0xFA000000u, 0xFFFFFFFFu);
    state(&l, GEO_Z_SHADE_CULL_BACK, 0xFC127EACu, 0xF0FFF238u);
    emit(&l, 0xF5000000u, 0);
    emit(&l, 0xF3000000u, 0);
    emit(&l, 0xD7000000u | 1u, 0xFFFFFFFFu);
    emit(&l, 0x01000000u | 3u << 12 | 3u << 1, (uintptr_t)verts);
    emit(&l, 0x05000000u | 2u << 8 | 4u, 0);
    emit(&l, 0xDF000000u, 0);
    bool ok = n64c_extract_mesh(l.words, l.count, &hooks, &mesh, &refused_op) && mesh.count >= 1;
    fade_draws = ok ? mesh.count : 0;
    if (ok) {
        R_MaterialFromHandle(mesh.draws[0]->material, def);
        memcpy(color, mesh.draws[0]->vertices[0].color, 4 * sizeof(float));
    }
    if (ok && mesh.count == 2) {
        R_MaterialFromHandle(mesh.draws[1]->material, &fade_over_def);
        memcpy(fade_over_color, mesh.draws[1]->vertices[0].color, sizeof fade_over_color);
    }
    n64c_extract_mesh_free(&mesh);
    return ok;
}

static void a_fade_tail_extracts_at_its_ends(void)
{
    R_MaterialDef def;
    float c[4];
    check(fade_tail_extracts(0x112233FFu & ~0xFFu, &def, c) && def.state.combiner_mode == R_COMBINER_MODULATE &&
              fabsf(c[0] - 100.0f / 255.0f) < 0.01f,
          "a fade tail with environment alpha zero is texel times shade");
    check(fade_tail_extracts(0x112233FFu, &def, c) && def.state.combiner_mode == R_COMBINER_MODULATE &&
              fabsf(c[0] - 17.0f / 255.0f) < 0.01f && fabsf(c[2] - 51.0f / 255.0f) < 0.01f,
          "a fade tail with environment alpha 255 draws the environment colour with the texel alpha");
    check(fade_tail_extracts(0x11223380u, &def, c) && fade_draws == 2 && def.state.combiner_mode == R_COMBINER_MODULATE &&
              def.state.blend_mode == R_BLEND_NONE && fabsf(c[0] - 100.0f / 255.0f * (1.0f - 128.0f / 255.0f)) < 0.01f,
          "a fade tail with a middle environment alpha draws texel times shade scaled by one minus the alpha first");
    check(fade_draws == 2 && fade_over_def.state.blend_mode == R_BLEND_ADDITIVE && !fade_over_def.state.depth_write &&
              fabsf(fade_over_color[0] - 17.0f / 255.0f) < 0.01f && fabsf(fade_over_color[3] - 128.0f / 255.0f) < 0.01f,
          "and a second pass adds the environment colour at the environment alpha");
}

static void more_combiners_extract(void)
{
    uint8_t prim[4] = {255, 0, 51, 128};
    bool ok;
    R_MaterialDef def;
    float c[4];
    /* texel times shade rgb with the texel alpha: modulate with the vertex alpha forced to one */
    combiner_words(0xFC127E24u, 0xFFFFF3F9u, true, prim, &ok, &def, c);
    check(ok && def.state.combiner_mode == R_COMBINER_MODULATE && c[3] == 1.0f && fabsf(c[0] - 100.0f / 255.0f) < 0.01f,
          "texel times shade rgb with texel alpha is modulate with alpha one");
    /* texel times primitive colour: modulate with the primitive colour in the vertices */
    combiner_words(0xFC121824u | 0x0u, 0xFF33FFFFu, true, prim, &ok, &def, c);
    check(ok && def.state.combiner_mode == R_COMBINER_MODULATE, "texel times shade still modulates");
    /* (TEXEL0 - 0) * PRIM + 0 for rgb and alpha */
    combiner_words(0xFC000000u | 1u << 20 | 3u << 15 | 1u << 12 | 3u << 9 | 1u << 5 | 3u,
                   0xFu << 28 | 0xFu << 24 | 1u << 21 | 3u << 18 | 7u << 15 | 7u << 12 | 7u << 9 | 7u << 6 | 7u << 3 | 7u,
                   true, prim, &ok, &def, c);
    check(ok && def.state.combiner_mode == R_COMBINER_MODULATE && fabsf(c[0] - 1.0f) < 0.01f && fabsf(c[1]) < 0.01f &&
              fabsf(c[2] - 0.2f) < 0.01f && fabsf(c[3] - 128.0f / 255.0f) < 0.01f,
          "texel times primitive colour bakes the primitive colour into the vertices");
    /* shade only with the primitive alpha is untextured; primitive only rgb */
    combiner_words(0xFCFFFFFFu, 0xFFFE793Cu, false, prim, &ok, &def, c);
    check(ok && def.state.combiner_mode == R_COMBINER_UNTEXTURED && fabsf(c[0] - 100.0f / 255.0f) < 0.01f, "shade only is untextured");
    /* The word the real lists use in two cycle mode: texel times shade, texel alpha times primitive alpha, and a second
     * cycle that only passes the first on. */
    combiner_words(0xFC1217FFu, 0xFFFFFE38u, true, prim, &ok, &def, c);
    check(ok && def.state.combiner_mode == R_COMBINER_MODULATE && fabsf(c[0] - 100.0f / 255.0f) < 0.01f &&
              fabsf(c[3] - 128.0f / 255.0f) < 0.01f,
          "a two cycle equation with a passing second cycle is modulate with the primitive alpha");
    /* Black rgb with texel alpha times primitive alpha, the word of a shadow: modulate with black vertices. */
    combiner_words(0xFCFF97FFu, 0xFFFFFE38u, true, prim, &ok, &def, c);
    check(ok && def.state.combiner_mode == R_COMBINER_MODULATE && c[0] == 0.0f && c[1] == 0.0f && c[2] == 0.0f &&
              fabsf(c[3] - 128.0f / 255.0f) < 0.01f,
          "black rgb with a texel alpha is modulate with black vertices");
    /* Texel rgb with the texel alpha times primitive alpha, and a second cycle that multiplies the alpha by the
     * environment alpha: texture only, with both constants multiplied into the vertex alpha. */
    prim[3] = 128;
    combiner_words(0xFCFF97FFu, 0xFF14FE3Fu, true, prim, &ok, &def, c);
    check(ok && def.state.combiner_mode == R_COMBINER_TEXTURE_ONLY && c[3] == 0.0f,
          "texel with a primitive times environment alpha is texture only, the unset environment alpha makes it zero");
    /* The world word: texel blends environment to primitive colour, alpha is texel times primitive alpha. The constants
     * go into the texture, so the vertices are white and carry the primitive alpha. */
    prim[3] = 128;
    combiner_words(0xFC309661u, 0x552EFF7Fu, true, prim, &ok, &def, c);
    check(ok && def.state.combiner_mode == R_COMBINER_MODULATE && c[0] == 1.0f && c[1] == 1.0f && c[2] == 1.0f &&
              fabsf(c[3] - 128.0f / 255.0f) < 0.01f,
          "a texel blend of environment and primitive colour is modulate with white vertices");
    combiner_words(0xFC3097FFu, 0x5FFEFE38u, true, prim, &ok, &def, c);
    check(ok && def.state.combiner_mode == R_COMBINER_MODULATE, "the two cycle form of the blend passes its second cycle");
    /* TEXEL1 is not modelled and stays guest */
    combiner_words(0xFC000000u | 2u << 20 | 4u << 15 | 2u << 12 | 4u << 9 | 2u << 5 | 4u, 0xFFFFFFFFu, true, prim, &ok, &def, c);
    check(!ok && refused_op == 0x102, "a combiner reading texel one is refused by state");
}

static void viewport_list(List *l, const int16_t vp[8], const int32_t proj[16], const int32_t mv[16], const unsigned char *verts)
{
    emit(l, 0xDC000000u | 1u << 19 | 0x08u, (uintptr_t)vp);
    emit(l, MTX(MTX_PROJECTION_LOAD), (uintptr_t)proj);
    emit(l, MTX(MTX_MODELVIEW_LOAD), (uintptr_t)mv);
    state(l, GEO_Z_SHADE_CULL_BACK, 0xFCFFFFFFu, 0xFFFE793Cu);
    emit(l, 0x01000000u | 3u << 12 | 3u << 1, (uintptr_t)verts);
    emit(l, 0x05000000u | 2u << 8 | 4u, 0);
    emit(l, 0xDF000000u, 0);
}

static void viewport_movemem(void)
{
    int32_t proj[16], mv[16];
    unsigned char verts[48];
    N64cExtractMesh mesh;
    fixed_identity(proj, 0.0f);
    fixed_identity(mv, 0.0f);
    for (int i = 0; i < 3; i++)
        vertex(verts + i * 16, (int16_t)(i * 10), 0, 0, 0, 0, 255, 255, 255, 255);
    const int16_t sub[8] = {320, -240, 511, 0, 400, 300, 511, 0}; /* a box of 160 by 120 pixels at 20, 15 */
    List a = {0};
    viewport_list(&a, sub, proj, mv, verts);
    check(n64c_extract_mesh(a.words, a.count, NULL, &mesh, &refused_op), "a viewport list extracts");
    if (mesh.count == 1) {
        const R_NativeDraw *d = mesh.draws[0];
        check(d->viewport.enabled && d->ref_width == 1280.0f && d->ref_height == 960.0f, "the viewport is in the design space");
        check(d->viewport.x == 80.0f && d->viewport.y == 60.0f && d->viewport.width == 640.0f && d->viewport.height == 480.0f,
              "the viewport box is centre minus half size, a negative y scale is the same box");
        check(d->viewport.min_depth == 0.0f && d->viewport.max_depth == 1.0f, "the full depth range");
    } else
        check(0, "one viewport draw");
    n64c_extract_mesh_free(&mesh);
    const int16_t full[8] = {640, 480, 511, 0, 640, 480, 511, 0};
    List b = {0};
    viewport_list(&b, full, proj, mv, verts);
    check(n64c_extract_mesh(b.words, b.count, NULL, &mesh, &refused_op) && mesh.count == 1 && !mesh.draws[0]->viewport.enabled,
          "a whole screen viewport is no viewport");
    n64c_extract_mesh_free(&mesh);
    /* The real lists: depth scale 1023 and translate 0, on a guest screen of 284 by 222 that the caller names. */
    const N64cExtractHooks screen = {NULL, NULL, 284u, 222u, NULL};
    const int16_t real_full[8] = {568, 444, 1023, 0, 568, 444, 0, 0};
    List c = {0};
    viewport_list(&c, real_full, proj, mv, verts);
    check(n64c_extract_mesh(c.words, c.count, &screen, &mesh, &refused_op) && mesh.count == 1 && !mesh.draws[0]->viewport.enabled,
          "a whole screen viewport with the real depth words is no viewport");
    n64c_extract_mesh_free(&mesh);
    const int16_t real_half[8] = {284, 444, 1023, 0, 852, 444, 0, 0}; /* the right half of the screen */
    List d = {0};
    viewport_list(&d, real_half, proj, mv, verts);
    check(n64c_extract_mesh(d.words, d.count, &screen, &mesh, &refused_op) && mesh.count == 1, "a half screen viewport extracts");
    if (mesh.count == 1) {
        const R_NativeDraw *r = mesh.draws[0];
        check(r->ref_width == 1136.0f && r->ref_height == 888.0f, "the design space is the named screen in quarter pixels");
        check(r->viewport.enabled && r->viewport.x == 568.0f && r->viewport.width == 568.0f && r->viewport.height == 888.0f,
              "the half screen box keeps its fraction of the screen");
    }
    n64c_extract_mesh_free(&mesh);
}

static void per_draw_scissor(void)
{
    int32_t proj[16], mv[16];
    unsigned char verts[48];
    List l = {0};
    N64cExtractMesh mesh;
    fixed_identity(proj, 0.0f);
    fixed_identity(mv, 0.0f);
    for (int i = 0; i < 3; i++)
        vertex(verts + i * 16, (int16_t)(i * 10), 0, 0, 0, 0, 255, 255, 255, 255);
    emit(&l, MTX(MTX_PROJECTION_LOAD), (uintptr_t)proj);
    emit(&l, MTX(MTX_MODELVIEW_LOAD), (uintptr_t)mv);
    state(&l, GEO_Z_SHADE_CULL_BACK, 0xFCFFFFFFu, 0xFFFE793Cu);
    emit(&l, 0x01000000u | 3u << 12 | 3u << 1, (uintptr_t)verts);
    emit(&l, 0xED000000u | (40u * 4u) << 12 | (30u * 4u), 200u * 4u << 12 | 150u * 4u); /* 40,30 to 200,150 */
    emit(&l, 0x05000000u | 2u << 8 | 4u, 0);
    emit(&l, 0xED000000u, 320u * 4u << 12 | 240u * 4u); /* the whole screen */
    emit(&l, 0x05000000u | 2u << 8 | 4u, 0);
    emit(&l, 0xED000000u | (10u * 4u + 1u) << 12 | 5u, 100u * 4u << 12 | 50u * 4u); /* quarter pixel kept */
    emit(&l, 0x05000000u | 2u << 8 | 4u, 0);
    emit(&l, 0xED000000u | 50u << 12 | 50u, 50u << 12 | 90u); /* empty: draws nothing */
    emit(&l, 0x05000000u | 2u << 8 | 4u, 0);
    emit(&l, 0xDF000000u, 0);
    check(n64c_extract_mesh(l.words, l.count, NULL, &mesh, &refused_op), "scissored runs extract");
    check(mesh.count == 3, "each scissor change starts a draw and an empty scissor draws nothing");
    if (mesh.count == 3) {
        const R_NativeDraw *a = mesh.draws[0], *b = mesh.draws[1], *c = mesh.draws[2];
        check(a->scissor.enabled && a->ref_width == 1280.0f && a->ref_height == 960.0f && !a->viewport.enabled,
              "a scissor is in a fixed design space and the viewport is off");
        check(a->scissor.x == 160 && a->scissor.y == 120 && a->scissor.width == 640 && a->scissor.height == 480, "first scissor box");
        check(!b->scissor.enabled, "a whole screen scissor is no scissor, so widescreen is not clipped");
        check(c->scissor.enabled && c->scissor.x == 41 && c->scissor.width == 400 - 41, "a quarter pixel edge survives");
    }
    n64c_extract_mesh_free(&mesh);
}

int main(void)
{
    R_RegistryClear();
    lit_actor_bakes_the_gbi_lights();
    lit_and_fogged();
    fog_bit_without_the_fog_blender();
    lit_texgen_and_a_late_ambient();
    more_combiners_extract();
    a_fading_colour_makes_a_bounded_set_of_textures();
    a_fade_tail_extracts_at_its_ends();
    viewport_movemem();
    per_draw_scissor();
    flat_triangle_becomes_one_draw();
    state_change_splits_the_draw();
    textured_triangle_asks_the_resolver();
    modify_vertex_sets_texture_coordinates();
    tile_shift_scales_the_coordinates();
    texture_scale_applies_at_vertex_load();
    tile_extent_follows_the_mask();
    unresolved_light_record_is_skipped();
    production_resolver_decodes_the_formats();
    tile_load_window_starts_at_the_load_origin();
    lists_it_does_not_model_are_refused();
    a_fogged_translucent_surface_keeps_its_alpha();
    tile_mask_zero_clamps();
    translucent_surfaces_do_not_write_depth();
    calls_into_other_lists_are_followed();
    rewrite_swaps_modelled_triangles_and_keeps_the_rest();
    a_thousand_triangles_have_no_cap();
    if (failures)
        return 1;
    printf("native_extract: all checks passed\n");
    return 0;
}
