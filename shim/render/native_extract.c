/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "render/native_extract.h"
#include <stdlib.h>
#include <string.h>

enum {
    OP_NOOP = 0x00, OP_VTX = 0x01, OP_MODIFYVTX = 0x02, OP_TRI1 = 0x05, OP_TRI2 = 0x06, OP_QUAD = 0x07,
    OP_MOVEWORD = 0xDB, OP_TEXTURE = 0xD7, OP_POPMTX = 0xD8, OP_GEOMETRYMODE = 0xD9, OP_MTX = 0xDA, OP_DL = 0xDE,
    OP_ENDDL = 0xDF,
    OP_SETOTHERMODE_L = 0xE2, OP_SETOTHERMODE_H = 0xE3, OP_SETSCISSOR = 0xED, OP_RDPSETOTHERMODE = 0xEF,
    OP_LOADTLUT = 0xF0, OP_SETTILESIZE = 0xF2, OP_LOADBLOCK = 0xF3, OP_LOADTILE = 0xF4, OP_SETTILE = 0xF5,
    OP_SETFILLCOLOR = 0xF7, OP_SETFOGCOLOR = 0xF8, OP_SETBLENDCOLOR = 0xF9, OP_SETPRIMCOLOR = 0xFA,
    OP_SETENVCOLOR = 0xFB, OP_SETCOMBINE = 0xFC, OP_SETTIMG = 0xFD,
    OP_REFUSED_TEXTURE = 0x100, OP_REFUSED_SHIFT = 0x101, OP_REFUSED_STATE = 0x102
};

enum {
    GEO_ZBUFFER = 0x1, GEO_CULL_FRONT = 0x200, GEO_CULL_BACK = 0x400, GEO_FOG = 0x10000, GEO_LIGHTING = 0x20000,
    GEO_TEXGEN = 0x40000, GEO_TEXGEN_LINEAR = 0x80000
};
enum { MTX_PUSH = 1, MTX_LOAD = 2, MTX_PROJECTION = 4 };
enum { OML_Z_CMP = 0x10, OML_Z_UPD = 0x20, OML_FORCE_BL = 0x4000 };

typedef float M4[4][4];

typedef struct {
    int16_t pos[3];
    int16_t uv[2];
    uint8_t rgba[4];
    uint8_t fog;      /* the fog factor the RSP stores in the alpha of a vertex loaded under G_FOG */
    bool fog_known;   /* the matrices were known when the vertex loaded, so fog holds */
    bool loaded;
} Slot;

typedef struct {
    uint32_t w0, w1;
    uint32_t tmem;
    uint32_t order;
    bool set;
} Load;

/* Everything that makes two triangles one draw. Zeroed before it is filled so memcmp compares it. */
typedef struct {
    uint32_t geo;
    uint32_t other_l, other_h;
    uint32_t combiner;
    R_TextureHandle texture;
    uint32_t tile_w1;
    float scale_s, scale_t;
    float model[16], projection[16];
    bool fog;           /* the blender mixes toward the fog colour by the vertex alpha */
    float fog_color[3];
} Key;

typedef struct {
    const N64cExtractHooks *hooks;
    Slot slots[32]; /* the RSP's vertex slots */
    M4 *mv;
    bool *mv_known;
    size_t mv_count, mv_capacity;
    M4 proj;
    bool proj_known;
    uint32_t geo, other_l, other_h, combine_w0, combine_w1;
    uint32_t tex_scale_s, tex_scale_t, tex_tile;
    int16_t fog_mul, fog_offset; /* G_MW_FOG, as the RSP holds them */
    uint8_t fog_rgba[4];         /* G_SETFOGCOLOR */
    uint32_t tile_w0[8], tile_w1[8], size_w0[8], size_w1[8];
    Load loads[8];
    uint32_t load_order;
    uint32_t timg_w0;
    uintptr_t timg_ptr;
    uint32_t tlut_w0;
    uintptr_t tlut_ptr;
    /* The last texture the resolver gave, kept until a command that defines a texture changes. Without it a mesh of
     * a thousand triangles would decode the same image a thousand times. */
    bool tex_cached;
    uint32_t tex_cached_tile, tex_cached_w, tex_cached_h;
    R_TextureHandle tex_cached_handle;
    /* The draw being built. */
    Key key;
    bool open;
    R_Vertex *vertices;
    uint32_t *indices;
    size_t vertex_count, vertex_capacity, index_capacity;
    N64cExtractMesh *out;
} Ex;

static void matrix_read(M4 m, const int32_t *a)
{
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j += 2) {
            const uint32_t hi = (uint32_t)a[i * 2 + j / 2], lo = (uint32_t)a[8 + i * 2 + j / 2];
            m[i][j] = (float)(int32_t)((hi & 0xFFFF0000u) | lo >> 16) / 65536.0f;
            m[i][j + 1] = (float)(int32_t)(hi << 16 | (lo & 0xFFFFu)) / 65536.0f;
        }
}

static void matrix_mul(M4 r, const M4 a, const M4 b)
{
    M4 t;
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++)
            t[i][j] = a[i][0] * b[0][j] + a[i][1] * b[1][j] + a[i][2] * b[2][j] + a[i][3] * b[3][j];
    memcpy(r, t, sizeof t);
}

/* Grows the array whose pointer lives at block (any pointer type) to hold need items. */
static bool grow(void *block, size_t *capacity, size_t need, size_t item)
{
    if (need <= *capacity)
        return true;
    size_t next = *capacity ? *capacity : 16;
    while (next < need)
        next *= 2;
    void *old;
    memcpy(&old, block, sizeof old);
    void *grown = realloc(old, next * item);
    if (!grown)
        return false;
    memcpy(block, &grown, sizeof grown);
    *capacity = next;
    return true;
}

/* The combiners this extractor models, by their G_SETCOMBINE words: texel times shade and shade alone. Any other word is
 * refused and the list stays guest GBI. The parity test found 0xFC127E24 / 0xFFFFF3F9 is not texel alone: it draws texel
 * rgb times shade rgb with the texel's alpha, which no native combiner mode is. */
static bool combiner_of(const Ex *e, uint32_t *mode, bool *textured)
{
    if (e->combine_w0 == 0xFC121824u && e->combine_w1 == 0xFF33FFFFu) {
        *mode = R_COMBINER_MODULATE;
        *textured = true;
    } else if (e->combine_w0 == 0xFCFFFFFFu && e->combine_w1 == 0xFFFE793Cu) {
        *mode = R_COMBINER_UNTEXTURED;
        *textured = false;
    } else
        return false;
    return true;
}

static R_Wrap wrap_of(uint32_t cm)
{
    return cm & 2u ? R_WRAP_CLAMP : cm & 1u ? R_WRAP_MIRROR : R_WRAP_REPEAT;
}

/* Closes the open draw: registers its material and stores a clone. */
static bool close_draw(Ex *e, R_TextureHandle texture, uint32_t combiner)
{
    if (!e->open || !e->vertex_count) {
        e->open = false;
        e->vertex_count = 0;
        return true;
    }
    R_MaterialDef def = R_MaterialDefault(texture);
    const bool zbuf = (e->key.geo & GEO_ZBUFFER) != 0;
    def.state.combiner_mode = combiner;
    def.state.depth_test = zbuf && (e->key.other_l & OML_Z_CMP);
    def.state.depth_write = zbuf && (e->key.other_l & OML_Z_UPD);
    def.state.cull_mode = (e->key.geo & GEO_CULL_BACK) ? R_CULL_BACK : (e->key.geo & GEO_CULL_FRONT) ? R_CULL_FRONT : R_CULL_NONE;
    def.state.blend_mode = (e->key.other_l & OML_FORCE_BL) ? R_BLEND_ALPHA : R_BLEND_NONE;
    def.state.alpha_compare = (e->key.other_l & 3u) == 1u ? R_ALPHA_COMPARE_THRESHOLD : R_ALPHA_COMPARE_NONE;
    def.state.alpha_cutoff = 0.5f;
    def.state.sampler.filter = (e->key.other_h >> 12 & 3u) ? R_FILTER_LINEAR : R_FILTER_NEAREST;
    def.state.sampler.wrap_u = wrap_of(e->key.tile_w1 >> 8 & 3u);
    def.state.sampler.wrap_v = wrap_of(e->key.tile_w1 >> 18 & 3u);
    const R_MaterialHandle material = R_RegisterMaterial(&def);
    bool ok = material != R_MATERIAL_NONE;
    if (ok) {
        R_NativeDraw d;
        R_NativeDrawInit(&d);
        memcpy(d.model, e->key.model, sizeof d.model);
        memcpy(d.projection, e->key.projection, sizeof d.projection);
        d.vertices = e->vertices;
        d.vertex_count = e->vertex_count;
        d.indices = e->indices;
        d.index_count = e->vertex_count;
        d.material = material;
        if (e->key.fog) {
            d.fog.enabled = true;
            d.fog.mode = R_FOG_VERTEX_FACTOR;
            memcpy(d.fog.color, e->key.fog_color, sizeof e->key.fog_color);
            d.fog.color[3] = 1.0f;
            d.fog.near_plane = 0.0f;
            d.fog.far_plane = 1.0f;
        }
        R_NativeDraw *copy = R_NativeDrawClone(&d);
        R_NativeDraw **grown = copy ? realloc(e->out->draws, (e->out->count + 1) * sizeof *grown) : NULL;
        if (grown) {
            e->out->draws = grown;
            grown[e->out->count++] = copy;
        } else {
            R_NativeDrawFree(copy);
            ok = false;
        }
    }
    e->open = false;
    e->vertex_count = 0;
    return ok;
}

static const Load *render_load(const Ex *e, uint32_t tile)
{
    const uint32_t tmem = e->tile_w0[tile] & 0x1FFu;
    const Load *best = NULL;
    for (int i = 0; i < 8; i++)
        if (e->loads[i].set && e->loads[i].tmem == tmem && (!best || e->loads[i].order > best->order))
            best = &e->loads[i];
    return best;
}

static bool triangle(Ex *e, const uint32_t pick[3], uint32_t *op_out)
{
    uint32_t combiner = 0;
    bool textured = false;
    /* Fog: the blender's first source is the fog colour (G_BL_CLR_FOG) and the vertex alpha is the factor, which is
     * the RSP's fog factor under G_FOG. A fog geometry bit without that blender, or the blend colour as the source, is
     * a state the native draw does not have. */
    const uint32_t blend_source = e->other_l >> 30;
    const bool geo_fog = (e->geo & GEO_FOG) != 0;
    if ((e->geo & (GEO_LIGHTING | GEO_TEXGEN | GEO_TEXGEN_LINEAR)) || !combiner_of(e, &combiner, &textured) ||
        !e->proj_known || !e->mv_known[e->mv_count - 1] || blend_source == 2u || (geo_fog && blend_source != 3u)) {
        *op_out = OP_REFUSED_STATE;
        return false;
    }
    if (geo_fog)
        for (int k = 0; k < 3; k++)
            if (!e->slots[pick[k] & 31u].fog_known) {
                *op_out = OP_REFUSED_STATE;
                return false;
            }
    R_TextureHandle texture = R_TEXTURE_NONE;
    uint32_t tex_w = 1, tex_h = 1;
    float uls = 0.0f, ult = 0.0f;
    const uint32_t tile = e->tex_tile & 7u;
    if (textured) {
        const Load *load = render_load(e, tile);
        /* A tile shift scales the coordinates by a power of two: not modelled, so the list stays guest. */
        if (!load || !e->hooks || !e->hooks->resolve_texture || (e->tile_w1[tile] & 0xFu) || (e->tile_w1[tile] >> 10 & 0xFu)) {
            *op_out = OP_REFUSED_SHIFT;
            return false;
        }
        N64cExtractTex tex = {e->tile_w0[tile], e->tile_w1[tile], e->size_w0[tile], e->size_w1[tile], load->w0, load->w1,
                              e->timg_w0, e->timg_ptr, e->tlut_w0, e->tlut_ptr};
        if (e->tex_cached && e->tex_cached_tile == tile) {
            texture = e->tex_cached_handle;
            tex_w = e->tex_cached_w;
            tex_h = e->tex_cached_h;
        } else {
            texture = e->hooks->resolve_texture(e->hooks->user, &tex, &tex_w, &tex_h);
            if (texture == R_TEXTURE_NONE || !tex_w || !tex_h) {
                *op_out = OP_REFUSED_TEXTURE;
                return false;
            }
            e->tex_cached = true;
            e->tex_cached_tile = tile;
            e->tex_cached_handle = texture;
            e->tex_cached_w = tex_w;
            e->tex_cached_h = tex_h;
        }
        uls = (float)(e->size_w0[tile] >> 12 & 0xFFFu) / 4.0f;
        ult = (float)(e->size_w0[tile] & 0xFFFu) / 4.0f;
    }
    Key key;
    memset(&key, 0, sizeof key);
    key.geo = e->geo & (GEO_ZBUFFER | GEO_CULL_FRONT | GEO_CULL_BACK);
    key.other_l = e->other_l & (OML_Z_CMP | OML_Z_UPD | OML_FORCE_BL | 3u);
    key.other_h = e->other_h & (3u << 12);
    key.combiner = combiner;
    key.texture = texture;
    key.tile_w1 = textured ? e->tile_w1[tile] : 0;
    key.scale_s = (float)e->tex_scale_s / 65536.0f;
    key.scale_t = (float)e->tex_scale_t / 65536.0f;
    key.fog = blend_source == 3u;
    if (key.fog)
        for (int c = 0; c < 3; c++)
            key.fog_color[c] = (float)e->fog_rgba[c] / 255.0f;
    /* The N64 multiplies a row vector, so the row major arrays are the column major matrices of the native draw. */
    memcpy(key.model, e->mv[e->mv_count - 1], sizeof key.model);
    memcpy(key.projection, e->proj, sizeof key.projection);
    if (e->open && memcmp(&key, &e->key, sizeof key) != 0 && !close_draw(e, e->key.texture, e->key.combiner)) {
        *op_out = OP_REFUSED_STATE;
        return false;
    }
    if (!e->open) {
        e->key = key;
        e->open = true;
    }
    if (!grow((void **)&e->vertices, &e->vertex_capacity, e->vertex_count + 3, sizeof *e->vertices) ||
        !grow((void **)&e->indices, &e->index_capacity, e->vertex_count + 3, sizeof *e->indices)) {
        *op_out = OP_REFUSED_STATE;
        return false;
    }
    for (int k = 0; k < 3; k++) {
        const Slot *s = &e->slots[pick[k] & 31u];
        R_Vertex *v = &e->vertices[e->vertex_count];
        v->position[0] = s->pos[0];
        v->position[1] = s->pos[1];
        v->position[2] = s->pos[2];
        for (int c = 0; c < 4; c++)
            v->color[c] = (float)s->rgba[c] / 255.0f;
        if (geo_fog)
            v->color[3] = (float)s->fog / 255.0f;
        /* Quirk (old N64 and Fast3D emulation, carried for parity): the interpreter adds half a texel to the coordinates
         * of a triangle whose list asks for a linear filter. */
        const float half = (key.other_h >> 12 & 3u) ? 0.5f : 0.0f;
        v->uv[0] = ((float)s->uv[0] / 32.0f * key.scale_s - uls + half) / (float)tex_w;
        v->uv[1] = ((float)s->uv[1] / 32.0f * key.scale_t - ult + half) / (float)tex_h;
        e->indices[e->vertex_count] = (uint32_t)e->vertex_count;
        e->vertex_count++;
    }
    return true;
}

static bool loaded(const Ex *e, const uint32_t pick[3])
{
    for (int k = 0; k < 3; k++)
        if (!e->slots[pick[k] & 31u].loaded)
            return false;
    return true;
}

void n64c_extract_mesh_free(N64cExtractMesh *mesh)
{
    if (!mesh)
        return;
    for (size_t i = 0; i < mesh->count; i++)
        R_NativeDrawFree(mesh->draws[i]);
    free(mesh->draws);
    mesh->draws = NULL;
    mesh->count = 0;
}

bool n64c_extract_mesh(const uintptr_t *pairs, size_t count, const N64cExtractHooks *hooks, N64cExtractMesh *mesh,
                       uint32_t *unsupported_op)
{
    if (unsupported_op)
        *unsupported_op = 0;
    if (!mesh)
        return false;
    mesh->draws = NULL;
    mesh->count = 0;
    if (!pairs)
        return false;
    Ex *e = calloc(1, sizeof *e);
    if (!e)
        return false;
    e->hooks = hooks;
    e->out = mesh;
    e->geo = 0;
    uint32_t op = 0;
    bool ok = grow((void **)&e->mv, &e->mv_capacity, 1, sizeof *e->mv);
    if (ok) {
        e->mv_known = calloc(e->mv_capacity, sizeof *e->mv_known);
        ok = e->mv_known != NULL;
        e->mv_count = 1;
    }
    /* A call into another list pushes where to come back to. The pushed lists are the translator's own, each ends at its
     * G_ENDDL, and the stack grows with the nesting (no fixed depth). */
    typedef struct {
        const uintptr_t *pairs;
        size_t next, count;
    } Return;
    Return *calls = NULL;
    size_t call_count = 0, call_capacity = 0;
    const uintptr_t *cur = pairs;
    size_t cur_count = count;
    for (size_t i = 0; ok; i++) {
        if (i >= cur_count || (uint32_t)(cur[i * 2] >> 24) == OP_ENDDL) {
            if (!call_count)
                break;
            call_count--;
            cur = calls[call_count].pairs;
            cur_count = calls[call_count].count;
            i = calls[call_count].next - 1; /* the loop adds one */
            continue;
        }
        const uint32_t w0 = (uint32_t)cur[i * 2], w1 = (uint32_t)cur[i * 2 + 1];
        op = w0 >> 24;
        switch (op) {
        case OP_DL: {
            const uintptr_t *callee = (const uintptr_t *)cur[i * 2 + 1];
            if (!callee) {
                ok = false;
                break;
            }
            if (!(w0 >> 16 & 1)) { /* a call comes back, a branch does not */
                ok = grow((void **)&calls, &call_capacity, call_count + 1, sizeof *calls);
                if (!ok)
                    break;
                calls[call_count++] = (Return){cur, i + 1, cur_count};
            }
            cur = callee;
            cur_count = SIZE_MAX;
            i = (size_t)-1; /* the loop adds one */
            break;
        }
        case OP_NOOP:
        case 0xE6: case 0xE7: case 0xE8: case 0xE9: /* load, pipe, tile and full syncs */
        case OP_SETSCISSOR: case OP_SETFILLCOLOR: case OP_SETBLENDCOLOR: case OP_SETPRIMCOLOR:
        case OP_SETENVCOLOR:
            break;
        case OP_SETFOGCOLOR:
            for (int c = 0; c < 4; c++)
                e->fog_rgba[c] = (uint8_t)(w1 >> (24 - 8 * c));
            break;
        case OP_MOVEWORD: {
            const uint32_t index = w0 >> 16 & 0xFFu;
            if (index == 0x08u) { /* G_MW_FOG */
                e->fog_mul = (int16_t)(w1 >> 16);
                e->fog_offset = (int16_t)w1;
            } else if (index != 0x02u && index != 0x06u && index != 0x0Eu) { /* only the light count, a segment, perspnorm */
                ok = false;
            }
            break;
        }
        case OP_VTX: {
            const uint32_t n = w0 >> 12 & 0xFFu, end = w0 >> 1 & 0x7Fu;
            const unsigned char *rec = (const unsigned char *)cur[i * 2 + 1];
            if (!rec || n > end || end > 32u) {
                ok = false;
                break;
            }
            for (uint32_t k = 0; k < n; k++) {
                int16_t f[8];
                Slot *s = &e->slots[end - n + k];
                memcpy(f, rec + k * 16, sizeof f);
                s->pos[0] = f[0];
                s->pos[1] = f[1];
                s->pos[2] = f[2];
                s->uv[0] = f[4];
                s->uv[1] = f[5];
                memcpy(s->rgba, rec + k * 16 + 12, 4);
                s->loaded = true;
                s->fog_known = false;
                if ((e->geo & GEO_FOG) && e->proj_known && e->mv_known[e->mv_count - 1]) {
                    /* Quirk (old N64 and Fast3D emulation, carried for parity): the fog factor is depth over w, scaled
                     * and offset, clamped, then cut (not rounded) to a byte. */
                    M4 mp;
                    matrix_mul(mp, e->mv[e->mv_count - 1], e->proj);
                    const float x = f[0], y = f[1], z = f[2];
                    float zc = x * mp[0][2] + y * mp[1][2] + z * mp[2][2] + mp[3][2];
                    float w = x * mp[0][3] + y * mp[1][3] + z * mp[2][3] + mp[3][3];
                    if (w == 0.0f)
                        w = 0.001f;
                    float winv = 1.0f / w;
                    if (winv < 0.0f)
                        winv = 32767.0f;
                    float fog = zc * winv * (float)e->fog_mul + (float)e->fog_offset;
                    fog = fog < 0.0f ? 0.0f : fog > 255.0f ? 255.0f : fog;
                    s->fog = (uint8_t)fog;
                    s->fog_known = true;
                }
            }
            break;
        }
        case OP_MODIFYVTX: {
            /* The walker keeps one G_MODIFYVTX in the list: the texture coordinates a native vertex takes after its
             * reload (G_MWO_POINT_ST 0x14, the slot times two in the low half, s then t in the operand). The walker
             * turns the position and colour forms into vertex loads, so any other form here is not modelled. */
            const uint32_t slot = (w0 & 0xFFFFu) / 2u;
            if ((w0 >> 16 & 0xFFu) != 0x14u || slot >= 32u || !e->slots[slot].loaded) {
                ok = false;
                break;
            }
            e->slots[slot].uv[0] = (int16_t)(w1 >> 16);
            e->slots[slot].uv[1] = (int16_t)(w1 & 0xFFFFu);
            break;
        }
        case OP_TRI1:
        case OP_TRI2:
        case OP_QUAD: {
            const uint32_t a[3] = {(w0 >> 16 & 0xFFu) / 2, (w0 >> 8 & 0xFFu) / 2, (w0 & 0xFFu) / 2};
            const uint32_t b[3] = {(w1 >> 16 & 0xFFu) / 2, (w1 >> 8 & 0xFFu) / 2, (w1 & 0xFFu) / 2};
            if (!loaded(e, a) || (op != OP_TRI1 && !loaded(e, b))) {
                ok = false;
                break;
            }
            ok = triangle(e, a, &op) && (op == OP_TRI1 || triangle(e, b, &op));
            if (!ok && op != OP_REFUSED_TEXTURE && op != OP_REFUSED_SHIFT && op != OP_REFUSED_STATE)
                op = w0 >> 24;
            break;
        }
        case OP_GEOMETRYMODE:
            /* Quirk (old N64, carried): the word keeps every bit its mask does not clear, so a cull or fog bit one list
             * set stays set for the next list until a mask clears it. */
            e->geo = (e->geo & w0) | w1;
            break;
        case OP_TEXTURE:
            e->tex_tile = w0 >> 8 & 7u;
            e->tex_scale_s = w1 >> 16;
            e->tex_scale_t = w1 & 0xFFFFu;
            break;
        case OP_MTX: {
            const uint32_t params = (w0 & 0xFFu) ^ MTX_PUSH;
            M4 m;
            if (!cur[i * 2 + 1]) {
                ok = false;
                break;
            }
            matrix_read(m, (const int32_t *)cur[i * 2 + 1]);
            if (params & MTX_PROJECTION) {
                if (params & MTX_LOAD) {
                    memcpy(e->proj, m, sizeof m);
                    e->proj_known = true;
                } else if (e->proj_known)
                    matrix_mul(e->proj, m, e->proj);
                else
                    ok = false;
                break;
            }
            if (params & MTX_PUSH) {
                ok = grow((void **)&e->mv, &e->mv_capacity, e->mv_count + 1, sizeof *e->mv);
                if (ok) {
                    bool *known = realloc(e->mv_known, e->mv_capacity * sizeof *known);
                    ok = known != NULL;
                    if (ok) {
                        e->mv_known = known;
                        memcpy(e->mv[e->mv_count], e->mv[e->mv_count - 1], sizeof(M4));
                        e->mv_known[e->mv_count] = e->mv_known[e->mv_count - 1];
                        e->mv_count++;
                    }
                }
                if (!ok)
                    break;
            }
            if (params & MTX_LOAD) {
                memcpy(e->mv[e->mv_count - 1], m, sizeof m);
                e->mv_known[e->mv_count - 1] = true;
            } else if (e->mv_known[e->mv_count - 1])
                matrix_mul(e->mv[e->mv_count - 1], m, e->mv[e->mv_count - 1]);
            else
                ok = false;
            break;
        }
        case OP_POPMTX: {
            size_t pops = w1 / 64u;
            while (pops-- && e->mv_count > 1)
                e->mv_count--;
            break;
        }
        case OP_SETOTHERMODE_L:
        case OP_SETOTHERMODE_H: {
            const uint32_t len = (w0 & 0xFFu) + 1u, shift = 32u - (w0 >> 8 & 0xFFu) - len;
            const uint32_t mask = (len >= 32u ? 0xFFFFFFFFu : ((1u << len) - 1u)) << shift;
            uint32_t *mode = op == OP_SETOTHERMODE_L ? &e->other_l : &e->other_h;
            *mode = (*mode & ~mask) | (w1 & mask);
            break;
        }
        case OP_RDPSETOTHERMODE:
            e->other_h = w0 & 0xFFFFFFu;
            e->other_l = w1;
            break;
        case OP_SETCOMBINE:
            e->combine_w0 = w0;
            e->combine_w1 = w1;
            break;
        case OP_SETTIMG:
            e->timg_w0 = w0;
            e->timg_ptr = cur[i * 2 + 1];
            e->tex_cached = false;
            break;
        case OP_SETTILE:
            e->tile_w0[w1 >> 24 & 7u] = w0;
            e->tile_w1[w1 >> 24 & 7u] = w1;
            e->tex_cached = false;
            break;
        case OP_SETTILESIZE:
            e->size_w0[w1 >> 24 & 7u] = w0;
            e->size_w1[w1 >> 24 & 7u] = w1;
            e->tex_cached = false;
            break;
        case OP_LOADBLOCK:
        case OP_LOADTILE: {
            const uint32_t tile = w1 >> 24 & 7u;
            e->loads[tile] = (Load){w0, w1, e->tile_w0[tile] & 0x1FFu, ++e->load_order, true};
            e->tex_cached = false;
            break;
        }
        case OP_LOADTLUT:
            e->tlut_w0 = w0;
            e->tlut_ptr = e->timg_ptr;
            e->tex_cached = false;
            break;
        default:
            ok = false;
            break;
        }
    }
    if (ok)
        ok = close_draw(e, e->key.texture, e->key.combiner);
    if (!ok) {
        if (unsupported_op)
            *unsupported_op = op;
        n64c_extract_mesh_free(mesh);
    }
    free(calls);
    free(e->vertices);
    free(e->indices);
    free(e->mv);
    free(e->mv_known);
    free(e);
    return ok;
}
