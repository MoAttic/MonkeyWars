/* SPDX-License-Identifier: GPL-3.0-or-later */
/* r_translate: RSP-addressed display lists -> host-pointer copies (see r_translate.h).
 * Command encodings are the public F3DEX2 GBI ones (n64brew wiki "F3DEX2"): opcode in bits 24-31 of
 * word 0; G_VTX count in bits 12-19; G_MOVEMEM length ((bits 19-23) + 1) * 8 and index in bits 0-7;
 * G_MOVEWORD index in bits 16-23 and offset in bits 0-15; G_DL no-push flag in bit 16; G_BRANCH_Z
 * takes its target from the preceding G_RDPHALF_1; G_SETTIMG size in bits 19-20, width - 1 in
 * bits 0-11; load commands carry 10.2 tile coordinates; G_MTX parameters are stored with G_MTX_PUSH
 * inverted; G_LINE3D vertex indices (times two) in bits 16-23 and 8-15 and the width in bits 0-7. */
#include "r_translate.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum {
    OP_NOOP = 0x00, OP_VTX = 0x01, OP_MODIFYVTX = 0x02, OP_BRANCH_Z = 0x04, OP_TRI1 = 0x05, OP_LINE3D = 0x08, OP_FIRST_SP = 0xD3,
    OP_DMA_IO = 0xD6, OP_POPMTX = 0xD8, OP_GEOMETRYMODE = 0xD9, OP_MTX = 0xDA, OP_MOVEWORD = 0xDB,
    OP_MOVEMEM = 0xDC, OP_LOAD_UCODE = 0xDD, OP_DL = 0xDE, OP_ENDDL = 0xDF, OP_RDPHALF_1 = 0xE1,
    OP_SETOTHERMODE_H = 0xE3, OP_TEXRECT = 0xE4, OP_TEXRECTFLIP = 0xE5, OP_SETSCISSOR = 0xED, OP_RDPSETOTHERMODE = 0xEF,
    OP_LOADTLUT = 0xF0, OP_LOADBLOCK = 0xF3, OP_LOADTILE = 0xF4, OP_SETTIMG = 0xFD, OP_SETZIMG = 0xFE,
    OP_SETCIMG = 0xFF, OP_SETTILE = 0xF5, OP_FILLRECT = 0xF6, OP_TEXTURE = 0xD7,
    OP_SETFILLCOLOR = 0xF7, OP_SETPRIMCOLOR = 0xFA, OP_SETENVCOLOR = 0xFB,
    OP_INVALIDATE_TEXTURE = 0x34, /* Fast3D extension, generated here only */
};
enum { MW_SEGMENT = 0x06 };
enum { MV_MMTX = 2, MV_PMTX = 6, MV_VIEWPORT = 8, MV_MATRIX = 14 };
enum { MAX_DEPTH = 64, SIZ_16B = 2 };
#define MTX_PUSH 1u
#define MTX_LOAD 2u
#define MTX_PROJECTION 4u
#define CULL_FRONT 0x200u
#define CULL_BACK 0x400u
#define CULL_BOTH 0x600u
#define LIGHTING 0x20000u
enum { MWO_RGBA = 0x10, MWO_ST = 0x14, MWO_XYSCREEN = 0x18, MWO_ZSCREEN = 0x1C };
/* Modelview stack depth and vertex slots of the host renderer (Fast3D: 11 and 64); lines use the
 * last four slots, past the 32 vertices of the RSP microcode. */
enum { MV_STACK = 11, VERTICES = 64, LINE_SLOT = VERTICES - 4, P_CHAIN = 16 };

typedef float M4[4][4];
/* One RSP vertex slot: the record G_VTX loaded and what G_MODIFYVTX changed since. */
typedef struct {
    unsigned char rec[16];   /* host-layout Vtx: ob[3], flag, tc[2], cn[4] (zero when never loaded) */
    float clip[4];
    float screen[2];         /* G_MWO_POINT_XYSCREEN, pixels */
    float zndc;              /* G_MWO_POINT_ZSCREEN, as NDC depth */
    uint32_t rgba, st;       /* G_MWO_POINT_RGBA (0xRRGGBBAA), G_MWO_POINT_ST */
    uint8_t loaded, clip_known, screen_set, z_set, rgba_set, st_set;
} Slot;
/* What the RSP holds when a G_LINE3D or G_MODIFYVTX runs (see r_translate.h). */
typedef struct {
    M4 mv[MV_STACK], p;
    uint8_t mv_known[MV_STACK];
    int mv_size, p_known, p_count;     /* p_count: projection commands since the load, -1 when too many */
    uintptr_t p_cmds[P_CHAIN][2];
    float vp_scale[3], vp_trans[3];    /* x, y in pixels; z in screen depth units */
    int vp_known;
    Slot vtx[VERTICES];
    uint32_t mode, mode_known;         /* geometry mode bits and which of them are known */
} Geo;

struct R_TranslateBlock {
    R_TranslateBlock *next;
    size_t size, used;
    _Alignas(8) unsigned char data[];
};

/* Keep stable renderer cache addresses for unchanged converted pixels. A task may
 * reference every view it creates, so only entries unused since reset can be
 * recycled. Overflow uses the ordinary task arena. The retained pool is bounded
 * to 2 MiB of source and converted pixels, independent of frame count. */
enum { TEXTURE_VIEWS = 256, TMEM_BYTES = 4096 };
struct R_TranslateTexture {
    R_TranslateTexture *next;
    uint32_t physical, bytes, line;
    int used, replay;
    _Alignas(8) uint8_t pixels[TMEM_BYTES], source[TMEM_BYTES];
};

/* LOADBLOCK with zero DXT leaves the RDP's odd-row word layout in TMEM. Fast3D
 * skips TMEM and imports linear images, so resolve that layout against the tile
 * used by the draw (which may be set before or after the load). */
typedef struct {
    uint32_t image, load[2], tile[2], physical, bytes;
} TextureBlock;
typedef struct {
    uint32_t tile[8][2];
    TextureBlock block[512]; /* one possible starting address per 64-bit TMEM word */
    uint32_t draw_tile, enabled;
} TextureState;

typedef struct {
    const R_GuestMem *mem;
    R_TranslateArena *arena;
    R_TranslateStats *stats;
    uint32_t seg[16];
    /* Texture image of the latest G_SETTIMG (replay copies grow to the furthest load). */
    uintptr_t *timg_cmd;
    uint32_t timg_phys, timg_width, timg_siz, timg_bytes;
    int failed;
    int color_image_seen;
    /* The RDP state carried across lists and frames (R_TranslateArena): read from the arena when a walk starts and written
     * back when it ends, so the walk of a branch's other path, which restores the whole context, restores it too. */
    uint32_t other_mode_h, scissor_lry, zimg_phys;
    int zimg_known;
    const R_TranslateHooks *hooks;
    Geo geo;
    TextureState textures;
    int cimg_depth; /* the colour image is the depth image */
} Ctx;

static void *arena_alloc(R_TranslateArena *a, size_t bytes)
{
    bytes = (bytes + 7) & ~(size_t)7;
    for (;;) {
        R_TranslateBlock *b = a->cur;
        if (b && b->size - b->used >= bytes) {
            void *p = b->data + b->used;
            b->used += bytes;
            a->used += bytes;
            return p;
        }
        if (b && b->next) { /* reuse a block kept by R_TranslateArenaReset */
            a->cur = b->next;
            a->cur->used = 0;
            continue;
        }
        size_t size = bytes > (1u << 18u) ? bytes : (1u << 18u);
        R_TranslateBlock *n = malloc(sizeof *n + size);
        if (!n)
            return NULL;
        n->next = NULL;
        n->size = size;
        n->used = 0;
        if (b)
            b->next = n;
        else
            a->blocks = n;
        a->cur = n;
    }
}

void R_TranslateArenaReset(R_TranslateArena *a)
{
    a->cur = a->blocks;
    if (a->cur)
        a->cur->used = 0;
    a->used = 0;
    for (R_TranslateTexture *t = a->textures; t; t = t->next)
        t->used = 0;
}

void R_TranslateArenaFree(R_TranslateArena *a)
{
    for (R_TranslateBlock *b = a->blocks, *n; b; b = n) {
        n = b->next;
        free(b);
    }
    for (R_TranslateTexture *t = a->textures, *n; t; t = n) {
        n = t->next;
        free(t);
    }
    *a = (R_TranslateArena){0};
}

/* RSP address -> physical address: segment of bits 24-27 plus the 24-bit offset (KSEG bits drop).
 * A replay image mirrors addresses past its end, as the capturing host and n64c_gfx do. */
static uint32_t physical(const Ctx *c, uint32_t a)
{
    uint32_t phys = (c->seg[(a >> 24u) & 0x0Fu] + (a & 0x00FFFFFFu)) & 0x1FFFFFFFu;
    return c->mem->replay ? phys & c->mem->mask : phys;
}

static int in_memory(const Ctx *c, uint32_t phys, uint32_t bytes)
{
    if (!c->mem->base && !c->mem->replay)
        return 1; /* native pointers: RDRAM is mapped at KSEG0 */
    return phys <= c->mem->mask && bytes <= c->mem->mask + 1 - phys;
}

/* Where the record at phys can be read in host layout without conversion. */
static const unsigned char *host(const Ctx *c, uint32_t phys)
{
    if (c->mem->base)
        return c->mem->base + phys;
    return (const unsigned char *)(uintptr_t)(0x80000000u + phys);
}

static uint32_t word_at(const Ctx *c, uint32_t phys)
{
    uint32_t w;
    memcpy(&w, host(c, phys), 4);
    return w;
}

static uint32_t rot16(uint32_t w) { return w << 16u | w >> 16u; }
static uint32_t swap32(uint32_t w) { return __builtin_bswap32(w); }
static uint32_t keep(uint32_t w) { return w; }

static void convert_words(Ctx *c, unsigned char *out, uint32_t start, uint32_t count,
                          uint32_t (*const *convert)(uint32_t), uint32_t period)
{
    for (uint32_t i = 0; i < count; ++i) {
        const uint32_t word = convert[i % period](word_at(c, start + i * 4));
        memcpy(out + (size_t)i * 4, &word, sizeof word);
    }
}

/* Host-layout copy of a replay record: each 32-bit word converted by convert[i % period]. */
static const void *convert_copy(Ctx *c, uint32_t phys, uint32_t bytes, uint32_t (*const *convert)(uint32_t),
                                uint32_t period)
{
    uint32_t start = phys & ~3u, words = (phys - start + bytes + 3) / 4;
    unsigned char *out = arena_alloc(c->arena, (size_t)words * 4);
    if (!out) {
        c->failed = 1;
        return NULL;
    }
    convert_words(c, out, start, words, convert, period);
    return out + (phys - start);
}

static uint32_t (*const vertex_words[4])(uint32_t) = {rot16, rot16, rot16, swap32};
static uint32_t (*const halfword_words[1])(uint32_t) = {rot16};
static uint32_t (*const byte_words[1])(uint32_t) = {swap32};
static uint32_t (*const plain_words[1])(uint32_t) = {keep};

/* Host pointer for an operand of bytes length (0 when it lies outside memory); replay records are
 * converted by their word pattern. */
static uintptr_t operand(Ctx *c, uint32_t a, uint32_t bytes, uint32_t (*const *convert)(uint32_t), uint32_t period)
{
    uint32_t phys = physical(c, a);
    if (!in_memory(c, phys, bytes ? bytes : 1)) {
        c->stats->bad++;
        return 0;
    }
    if (convert && convert != plain_words) {
        if (c->mem->replay) return (uintptr_t)convert_copy(c, phys, bytes, convert, period);
    }
    return (uintptr_t)host(c, phys);
}

/* Replay texture images: make the copy of the latest G_SETTIMG reach texel end (exclusive). */
static void texture_reach(Ctx *c, uint32_t texels, uint32_t siz)
{
    if (!c->mem->replay || !c->timg_cmd)
        return;
    uint32_t bytes = siz == 0 ? (texels + 1) / 2 : texels << (siz - 1);
    if (bytes <= c->timg_bytes)
        return;
    if (!in_memory(c, c->timg_phys, bytes)) {
        c->stats->bad++;
        return;
    }
    const void *copy = convert_copy(c, c->timg_phys, bytes, byte_words, 1);
    if (!copy)
        return;
    c->timg_cmd[1] = (uintptr_t)copy;
    c->timg_bytes = bytes;
}

/* Record every texture load so a later linear load cannot reuse a zero-DXT
 * descriptor. Only the zero-DXT layout needs an adapter: nonzero DXT performs
 * the odd-row word swap on load, cancelling the swap during sampling. */
static void texture_load(Ctx *c, uint32_t w0, uint32_t w1)
{
    const uint32_t tile = w1 >> 24u & 7u;
    const uint32_t *descriptor = c->textures.tile[tile];
    const uint32_t tmem = descriptor[0] & 511u;
    TextureBlock *block = &c->textures.block[tmem];
    *block = (TextureBlock){0};
    if (w0 >> 24u != OP_LOADBLOCK || (w1 & 4095u) || (w0 & 0xFFFFFFu) ||
        !c->timg_cmd || c->timg_siz == 3)
        return;
    const uint32_t texels = (w1 >> 12u & 4095u) + 1;
    uint32_t bytes = c->timg_siz ? texels << (c->timg_siz - 1) : (texels + 1) / 2;
    bytes = (bytes + 7) & ~7u; /* RDP transfers complete 64-bit words */
    if (bytes > 4096 || !in_memory(c, c->timg_phys, bytes)) {
        c->stats->bad++;
        return;
    }
    *block = (TextureBlock){(uint32_t)c->timg_cmd[0], {w0, w1},
                           {descriptor[0], descriptor[1]}, c->timg_phys, bytes};
}

/* Return an immutable view for this task. Content equality, rather than a guest
 * pointer alone, detects writes between draws and tasks. Comparing complete
 * source bytes and their byte order handles replay and changed source mappings
 * without converting unchanged images on every draw. */
static uint8_t *texture_view(Ctx *c, const TextureBlock *block, uint32_t line, int *changed)
{
    const uint8_t *source = host(c, block->physical);
    R_TranslateTexture *spare = NULL;
    uint32_t count = 0;
    for (R_TranslateTexture *t = c->arena->textures; t; t = t->next) {
        count++;
        if (t->physical == block->physical && t->bytes == block->bytes && t->line == line &&
            t->replay == c->mem->replay && !memcmp(t->source, source, block->bytes)) {
            t->used = 1;
            *changed = 0;
            return t->pixels;
        }
        if (!t->used)
            spare = t;
    }
    if (!spare && count < TEXTURE_VIEWS) {
        spare = malloc(sizeof *spare);
        if (spare) {
            spare->next = c->arena->textures;
            c->arena->textures = spare;
        }
    }
    uint8_t *linear;
    if (spare) {
        spare->physical = block->physical;
        spare->bytes = block->bytes;
        spare->line = line;
        spare->used = 1;
        spare->replay = c->mem->replay;
        memcpy(spare->source, source, block->bytes);
        source = spare->source;
        linear = spare->pixels;
    } else {
        linear = arena_alloc(c->arena, block->bytes);
    }
    if (linear) {
        for (uint32_t word = 0; word < block->bytes; word += 8) {
            const uint32_t swap = ((word / line & 1u) ? 4u : 0u) | (c->mem->replay ? 3u : 0u);
            for (uint32_t byte = 0; byte < 8; byte++)
                linear[word + byte] = source[word + (byte ^ swap)];
        }
    }
    *changed = 1; /* new/recycled addresses may still be cached by the renderer */
    return linear;
}

/* Prefix the draw with linear views of any zero-DXT blocks it samples. Never
 * rewrite game RAM or the original SETTIMG: one source can feed several loads,
 * palettes and differently sized tiles. Restoring the load tile and image keeps
 * later commands independent of the adapter. Unchanged views retain their cache
 * keys; only new or recycled private addresses need invalidation. */
static int texture_draw(Ctx *c, uintptr_t *draw, uint32_t count, uint32_t tile, int second)
{
    uintptr_t prefix[24];
    uint32_t words = 0;
    for (uint32_t unit = 0; unit < (second ? 2u : 1u); unit++) {
        const uint32_t *descriptor = c->textures.tile[(tile + unit) & 7u];
        const uint32_t line = (descriptor[0] >> 9u & 511u) * 8;
        const TextureBlock *block = &c->textures.block[descriptor[0] & 511u];
        if (!block->bytes || !line || line >= block->bytes || (descriptor[0] >> 19u & 3u) == 3)
            continue;
        int changed;
        uint8_t *linear = texture_view(c, block, line, &changed);
        if (!linear) {
            c->failed = 1;
            return 0;
        }
        const uint32_t load_tile = block->load[1] >> 24u & 7u;
        if (changed) {
            prefix[words++] = (uintptr_t)OP_INVALIDATE_TEXTURE << 24u;
            prefix[words++] = (uintptr_t)linear;
        }
        prefix[words++] = block->tile[0];
        prefix[words++] = block->tile[1];
        prefix[words++] = block->image;
        prefix[words++] = (uintptr_t)linear;
        prefix[words++] = block->load[0];
        prefix[words++] = block->load[1];
        prefix[words++] = c->textures.tile[load_tile][0];
        prefix[words++] = c->textures.tile[load_tile][1];
        prefix[words++] = c->timg_cmd ? c->timg_cmd[0] : block->image;
        prefix[words++] = c->timg_cmd ? c->timg_cmd[1] : (uintptr_t)host(c, block->physical);
    }
    if (!words)
        return 0;
    uintptr_t *list = arena_alloc(c->arena, (words + count * 2 + 2) * sizeof *list);
    if (!list) {
        c->failed = 1;
        return 0;
    }
    memcpy(list, prefix, words * sizeof *list);
    memcpy(list + words, draw, (size_t)count * 2 * sizeof *list);
    list[words + count * 2] = (uintptr_t)OP_ENDDL << 24u;
    list[words + count * 2 + 1] = 0;
    draw[0] = (uintptr_t)OP_DL << 24u;
    draw[1] = (uintptr_t)list;
    return 1;
}

static const uintptr_t *translate(Ctx *c, uint32_t dl, int depth);

/* Fixed-point Mtx (16.16, integer halves then fraction halves, row-major pairs) as the renderer reads it. */
static void matrix_read(M4 m, const int32_t *a)
{
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j += 2) {
            uint32_t hi = (uint32_t)a[i * 2 + j / 2], lo = (uint32_t)a[8 + i * 2 + j / 2];
            m[i][j] = (float)(int32_t)((hi & 0xFFFF0000u) | lo >> 16u) / 65536.0f;
            m[i][j + 1] = (float)(int32_t)(hi << 16u | (lo & 0xFFFFu)) / 65536.0f;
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

static void geo_matrix(Geo *g, const uintptr_t *cmd)
{
    const uint32_t params = ((uint32_t)cmd[0] & 0xFFu) ^ MTX_PUSH;
    M4 m;
    matrix_read(m, (const int32_t *)cmd[1]);
    if (params & MTX_PROJECTION) {
        if (params & MTX_LOAD) {
            memcpy(g->p, m, sizeof m);
            g->p_known = 1;
            g->p_count = 0;
        } else
            matrix_mul(g->p, m, g->p);
        if (g->p_count >= 0 && g->p_count < P_CHAIN) {
            g->p_cmds[g->p_count][0] = cmd[0];
            g->p_cmds[g->p_count][1] = cmd[1];
            g->p_count++;
        } else
            g->p_count = -1;
        return;
    }
    if ((params & MTX_PUSH) && g->mv_size < MV_STACK) {
        g->mv_size++;
        memcpy(g->mv[g->mv_size - 1], g->mv[g->mv_size - 2], sizeof m);
        g->mv_known[g->mv_size - 1] = g->mv_known[g->mv_size - 2];
    }
    if (g->mv_size == 0)
        g->mv_size = 1;
    if (params & MTX_LOAD) {
        memcpy(g->mv[g->mv_size - 1], m, sizeof m);
        g->mv_known[g->mv_size - 1] = 1;
    } else
        matrix_mul(g->mv[g->mv_size - 1], m, g->mv[g->mv_size - 1]);
}

/* Clip-space positions of the vertices a G_VTX loads (rows: x' = x * m[0] + y * m[1] + z * m[2] + m[3]). */
static void geo_vertices(Geo *g, uint32_t w0, const unsigned char *rec)
{
    const uint32_t n = w0 >> 12u & 0xFFu, end = w0 >> 1u & 0x7Fu;
    const int known = g->p_known && g->mv_size > 0 && g->mv_known[g->mv_size - 1];
    M4 mp;
    if (known)
        matrix_mul(mp, g->mv[g->mv_size - 1], g->p);
    for (uint32_t i = 0, slot = end - n; i < n && slot < VERTICES; i++, slot++) {
        Slot *v = &g->vtx[slot];
        *v = (Slot){0};
        if (!rec)
            continue;
        memcpy(v->rec, rec + (size_t)i * 16, 16);
        v->loaded = 1;
        v->clip_known = (uint8_t)known;
        int16_t ob[3];
        memcpy(ob, v->rec, sizeof ob);
        for (int k = 0; known && k < 4; k++)
            v->clip[k] = (float)ob[0] * mp[0][k] + (float)ob[1] * mp[1][k] + (float)ob[2] * mp[2][k] + mp[3][k];
    }
}

/* Clip-space position of a slot (a screen position set by G_MODIFYVTX has w = 1); 0 when unknown. */
static int slot_clip(const Geo *g, const Slot *v, float out[4])
{
    if (v->z_set && !v->screen_set) { /* depth set, position from the load */
        if (!v->clip_known || v->clip[3] == 0)
            return 0;
        out[0] = v->clip[0] / v->clip[3];
        out[1] = v->clip[1] / v->clip[3];
        out[2] = v->zndc;
        out[3] = 1;
        return 1;
    }
    if (v->screen_set) {
        if (g->vp_scale[0] == 0 || g->vp_scale[1] == 0)
            return 0;
        const float z = v->z_set ? v->zndc : v->clip_known && v->clip[3] != 0 ? v->clip[2] / v->clip[3] : 0;
        out[0] = (v->screen[0] - g->vp_trans[0]) / g->vp_scale[0];
        out[1] = (g->vp_trans[1] - v->screen[1]) / g->vp_scale[1];
        out[2] = z;
        out[3] = 1;
        return 1;
    }
    memcpy(out, v->clip, sizeof v->clip);
    return v->clip_known;
}

/* Cut the segment a-b to the side of a clip plane where w + s * z >= 0 (s = 1 near, -1 far). */
static int clip_to_plane(float a[4], float b[4], float s)
{
    const float da = a[3] + s * a[2], db = b[3] + s * b[2];
    if (da < 0 && db < 0)
        return 0;
    float *out = da < 0 ? a : db < 0 ? b : NULL;
    if (out) {
        const float t = da / (da - db);
        for (int k = 0; k < 4; k++)
            out[k] = a[k] + t * (b[k] - a[k]);
    }
    return 1;
}

static int16_t ndc_unit(float v)
{
    const float u = roundf(v * 16384.0f);
    return (int16_t)(u > 32767.0f ? 32767.0f : u < -32767.0f ? -32767.0f : u);
}

/* Vertex record for a slot placed at NDC position (x, y, z), with the colour G_MODIFYVTX set. */
static void ndc_record(unsigned char out[16], const Slot *v, float x, float y, float z)
{
    const int16_t ob[3] = {ndc_unit(x), ndc_unit(y), ndc_unit(z)};
    memcpy(out, v->rec, 16);
    memcpy(out, ob, sizeof ob);
    if (v->rgba_set)
        for (int k = 0; k < 4; k++)
            out[12 + k] = (unsigned char)(v->rgba >> (24u - 8u * (unsigned)k));
}

/* Modelview and projection that turn vertex positions in 1/16384 units into normalized device
 * coordinates: diag(2^-7, 2^-7, 2^-7, 1) each, exact in 16.16. */
static const int32_t ndc_scale[16] = {0, 0, 0, 0, 0, 0, 0, 1, 0x02000000, 0, 0x00000200, 0, 0, 0x02000000, 0, 0};

/* Generated lists that load vertices placed in NDC: prologue, the caller's commands, epilogue. */
typedef struct {
    uintptr_t *out;
    size_t n, cap;
    uint32_t lift; /* geometry mode bits cleared for the vertices and set again after */
} Emit;

static void emit(Emit *e, uintptr_t w0, uintptr_t w1)
{
    if (e->n < e->cap) {
        e->out[e->n * 2] = w0;
        e->out[e->n * 2 + 1] = w1;
        e->n++;
    }
}

/* NULL when the state the epilogue restores is unknown. */
static int ndc_begin(Ctx *c, Emit *e, uint32_t extra, uint32_t lift)
{
    const Geo *g = &c->geo;
    if (!g->vp_known || g->p_count <= 0 || g->mv_size >= MV_STACK || g->vp_scale[0] == 0 || g->vp_scale[1] == 0)
        return 0;
    e->cap = 6 + P_CHAIN + extra;
    e->n = 0;
    e->lift = lift & g->mode & g->mode_known;
    e->out = arena_alloc(c->arena, (size_t)e->cap * 2 * sizeof *e->out);
    if (!e->out) {
        c->failed = 1;
        return 0;
    }
    emit(e, (uint32_t)OP_MTX << 24u | 0x38u << 16u | ((MTX_LOAD | MTX_PUSH) ^ MTX_PUSH), (uintptr_t)ndc_scale);
    emit(e, (uint32_t)OP_MTX << 24u | 0x38u << 16u | ((MTX_PROJECTION | MTX_LOAD) ^ MTX_PUSH), (uintptr_t)ndc_scale);
    if (e->lift)
        emit(e, (uint32_t)OP_GEOMETRYMODE << 24u | (~e->lift & 0xFFFFFFu), 0);
    return 1;
}

static const uintptr_t *ndc_end(Ctx *c, Emit *e)
{
    const Geo *g = &c->geo;
    if (e->lift)
        emit(e, (uint32_t)OP_GEOMETRYMODE << 24u | 0xFFFFFFu, e->lift);
    emit(e, (uint32_t)OP_POPMTX << 24u | 0x38u << 16u | 2u, 64);
    for (int k = 0; k < g->p_count; k++)
        emit(e, g->p_cmds[k][0], g->p_cmds[k][1]);
    emit(e, (uint32_t)OP_ENDDL << 24u, 0);
    c->stats->generated += (uint32_t)e->n;
    return e->out;
}

/* G_MODIFYVTX (ST stays with the renderer): sets what the command changes in its slot. Returns the slot when the
 * slot needs reloading, VERTICES when there is nothing to load (ST, a slot past the game's, a depth with no viewport). */
static uint32_t modify_apply(Ctx *c, uint32_t w0, uint32_t w1)
{
    Geo *g = &c->geo;
    const uint32_t where = w0 >> 16u & 0xFFu, slot = (w0 & 0xFFFFu) / 2;
    if (where == MWO_ST) { /* the renderer keeps texture coordinates itself */
        if (slot < VERTICES) {
            g->vtx[slot].st = w1;
            g->vtx[slot].st_set = 1;
        }
        return VERTICES;
    }
    if ((where != MWO_RGBA && where != MWO_XYSCREEN && where != MWO_ZSCREEN) || slot >= LINE_SLOT)
        return VERTICES;
    Slot *v = &g->vtx[slot];
    if (where == MWO_RGBA) {
        v->rgba = w1;
        v->rgba_set = 1;
    } else if (where == MWO_ZSCREEN) { /* 16.16 screen depth in viewport z units */
        if (g->vp_scale[2] == 0)
            return VERTICES;
        v->zndc = ((float)(int32_t)w1 / 65536.0f - g->vp_trans[2]) / g->vp_scale[2];
        v->z_set = 1;
    } else { /* XYSCREEN: s13.2 x in the high half, y in the low half */
        v->screen[0] = (float)(int16_t)(w1 >> 16u) / 4.0f;
        v->screen[1] = (float)(int16_t)(w1 & 0xFFFFu) / 4.0f;
        v->screen_set = 1;
    }
    return slot;
}

/* The list that reloads the slots in touched (one bit each) at the position and colour they hold, one load per slot.
 * A run of G_MODIFYVTX with no draw between them needs no more: the loads between were never drawn. Slots with a colour
 * load with lighting lifted, the others as they are. NULL when no slot can be loaded. */
static const uintptr_t *modify_run_list(Ctx *c, uint64_t touched, uint64_t *loaded_slots)
{
    Geo *g = &c->geo;
    *loaded_slots = 0;
    if (!g->vp_known)
        return NULL;
    uint32_t count = 0;
    int coloured = 0;
    for (uint32_t s = 0; s < LINE_SLOT; s++)
        if (touched >> s & 1u) {
            count++;
            if (g->vtx[s].rgba_set)
                coloured = 1;
        }
    Emit e;
    if (!count || !ndc_begin(c, &e, 2 * count + 1, coloured ? LIGHTING : 0))
        return NULL;
    unsigned char *recs = arena_alloc(c->arena, 16 * (size_t)count);
    if (!recs) {
        c->failed = 1;
        return NULL;
    }
    uint32_t loaded = 0, next = 0;
    int lighting_back = 0;
    for (int pass = 0; pass < 2; pass++) { /* the coloured slots under the lifted lighting, then the others */
        if (pass == 1 && e.lift && !lighting_back) {
            emit(&e, (uint32_t)OP_GEOMETRYMODE << 24u | 0xFFFFFFu, e.lift);
            lighting_back = 1;
        }
        for (uint32_t s = 0; s < LINE_SLOT; s++) {
            Slot *v = &g->vtx[s];
            float p[4];
            if (!(touched >> s & 1u) || (pass == 0) != (v->rgba_set != 0) || !slot_clip(g, v, p) || p[3] <= 1e-6f)
                continue;
            unsigned char *rec = recs + 16 * (size_t)next++;
            ndc_record(rec, v, p[0] / p[3], p[1] / p[3], p[2] / p[3]);
            emit(&e, (uint32_t)OP_VTX << 24u | 1u << 12u | (s + 1) << 1u, (uintptr_t)rec);
            if (v->st_set)
                emit(&e, (uint32_t)OP_MODIFYVTX << 24u | (uint32_t)MWO_ST << 16u | s * 2, v->st);
            *loaded_slots |= UINT64_C(1) << s;
            loaded++;
        }
    }
    return loaded ? ndc_end(c, &e) : NULL;
}

/* The two-triangle list that draws G_LINE3D w0, or NULL (line dropped). */
static const uintptr_t *line_list(Ctx *c, uint32_t w0)
{
    Geo *g = &c->geo;
    const uint32_t i0 = (w0 >> 16u & 0xFFu) / 2, i1 = (w0 >> 8u & 0xFFu) / 2;
    float a[4], b[4];
    if (i0 >= LINE_SLOT || i1 >= LINE_SLOT || !g->vp_known || !slot_clip(g, &g->vtx[i0], a) ||
        !slot_clip(g, &g->vtx[i1], b))
        return NULL;
    if (!clip_to_plane(a, b, 1) || !clip_to_plane(a, b, -1) || a[3] <= 1e-6f || b[3] <= 1e-6f)
        return NULL;
    const Slot *ends[2] = {&g->vtx[i0], &g->vtx[i1]};
    Emit e;
    if (!ndc_begin(c, &e, 10, ends[0]->rgba_set || ends[1]->rgba_set ? LIGHTING : 0))
        return NULL;
    const float an[3] = {a[0] / a[3], a[1] / a[3], a[2] / a[3]}, bn[3] = {b[0] / b[3], b[1] / b[3], b[2] / b[3]};
    /* screen pixels: x = ndc x * scale + trans, y = trans - ndc y * scale */
    float dx = (bn[0] - an[0]) * g->vp_scale[0], dy = -(bn[1] - an[1]) * g->vp_scale[1];
    const float len = sqrtf(dx * dx + dy * dy), half = (1.5f + (float)(w0 & 0xFFu) * 0.5f) / 2;
    if (len < 1e-6f) {
        dx = 1;
        dy = 0;
    } else {
        dx /= len;
        dy /= len;
    }
    const float off[2] = {-dy * half / g->vp_scale[0], -dx * half / g->vp_scale[1]}; /* normal, in NDC */
    const float *end[2] = {an, bn};
    unsigned char *vtx = arena_alloc(c->arena, (size_t)4 * 16);
    if (!vtx) {
        c->failed = 1;
        return NULL;
    }
    float q[4][2];
    for (int k = 0; k < 4; k++) { /* 0, 1: first end +- normal; 2, 3: second end */
        const float *p = end[k / 2], s = (unsigned)k & 1u ? -1.0f : 1.0f;
        q[k][0] = p[0] + s * off[0];
        q[k][1] = p[1] + s * off[1];
        ndc_record(vtx + (size_t)k * 16, ends[k / 2], q[k][0], q[k][1], p[2]);
    }
    emit(&e, (uint32_t)OP_VTX << 24u | 4u << 12u | (uint32_t)VERTICES << 1u, (uintptr_t)vtx);
    for (int k = 0; k < 4; k++)
        if (ends[k / 2]->st_set)
            emit(&e, (uint32_t)OP_MODIFYVTX << 24u | (uint32_t)MWO_ST << 16u | (uint32_t)(LINE_SLOT + k) * 2,
                 ends[k / 2]->st);
    /* Lines are not culled: face the viewer under the cull mode in force, or lift a known CULL_BOTH. */
    const uint32_t cull = g->mode & g->mode_known & CULL_BOTH;
    const float facing = cull == CULL_FRONT ? 1.0f : -1.0f; /* sign of the renderer's cross product */
    if (cull == CULL_BOTH)
        emit(&e, (uint32_t)OP_GEOMETRYMODE << 24u | (~(uint32_t)CULL_BOTH & 0xFFFFFFu), 0);
    static const int tris[2][3] = {{0, 1, 2}, {1, 3, 2}};
    for (int t = 0; t < 2; t++) {
        int v1 = tris[t][0], v2 = tris[t][1], v3 = tris[t][2];
        const float cross =
            (q[v1][0] - q[v2][0]) * (q[v3][1] - q[v2][1]) - (q[v1][1] - q[v2][1]) * (q[v3][0] - q[v2][0]);
        if (cross * facing < 0) {
            const int swap = v2;
            v2 = v3;
            v3 = swap;
        }
        emit(&e, (uint32_t)OP_TRI1 << 24u | (uint32_t)(LINE_SLOT + v1) * 2u << 16u | (uint32_t)(LINE_SLOT + v2) * 2u << 8u |
                     (uint32_t)(LINE_SLOT + v3) * 2,
             0);
    }
    if (cull == CULL_BOTH)
        emit(&e, (uint32_t)OP_GEOMETRYMODE << 24u | 0xFFFFFFu, CULL_BOTH);
    return ndc_end(c, &e);
}

/* A two-command list: the colour image command and the renderer's own command after it. */
static const uintptr_t *color_image_list(Ctx *c, const uintptr_t *cmd, uint32_t phys)
{
    uintptr_t extra[2] = {0, 0};
    const uint32_t rows = (c->scissor_lry + 3) / 4, height = rows + (rows & 1u);
    const uint32_t width = ((uint32_t)cmd[0] & 0xFFFu) + 1;
    if (!c->hooks || !c->hooks->color_image || (c->zimg_known && phys == c->zimg_phys) ||
        !c->hooks->color_image(c->hooks->user, phys, width, height, extra))
        return NULL;
    uintptr_t *out = arena_alloc(c->arena, (size_t)3 * 2 * sizeof *out);
    if (!out) {
        c->failed = 1;
        return NULL;
    }
    out[0] = cmd[0];
    out[1] = cmd[1];
    out[2] = extra[0];
    out[3] = extra[1];
    out[4] = (uintptr_t)OP_ENDDL << 24u;
    out[5] = 0;
    c->color_image_seen = 1;
    return out;
}

/* Commands whose second word is an address the renderer dereferences. */
static int addressed(uint32_t op)
{
    return op == OP_VTX || op == OP_MTX || op == OP_MOVEMEM || op == OP_DMA_IO || op == OP_SETTIMG ||
           op == OP_SETZIMG || op == OP_SETCIMG;
}

/* Number of commands the RSP runs in the list at phys before it ends or branches away; *ends is
 * cleared when memory or the command limit cuts the list first. */
static uint32_t list_length(Ctx *c, uint32_t phys, int *ends)
{
    uint32_t n = 0;
    *ends = 0;
    while (n < R_TRANSLATE_MAX_COMMANDS && in_memory(c, phys + n * 8, 8)) {
        uint32_t w0 = word_at(c, phys + n * 8);
        n++;
        if ((w0 >> 24u) == OP_ENDDL || ((w0 >> 24u) == OP_DL && (w0 >> 16u & 1u))) {
            *ends = 1;
            break;
        }
    }
    return n;
}

/* G_SETOTHERMODE_H and G_RDPSETOTHERMODE as the RDP keeps them between lists. */
static void other_mode_h(Ctx *c, uint32_t w0, uint32_t w1)
{
    if ((w0 >> 24u) == OP_RDPSETOTHERMODE) {
        c->other_mode_h = w0 & 0xFFFFFFu;
        return;
    }
    const int len = (int)(w0 & 0xFFu) + 1, shift = 32 - len - (int)(w0 >> 8u & 0xFFu);
    if (len > 32 || shift < 0 || shift + len > 32)
        return;
    const uint32_t mask = (uint32_t)(((uint64_t)1u << (unsigned)len) - 1u) << (unsigned)shift;
    c->other_mode_h = (c->other_mode_h & ~mask) | (w1 & mask);
}

/* The first of count markers (ascending by address) at or after phys. A frame of n views has some markers and some
 * lists per view, so every list scanning the markers from the first would cost the square of the view count. */
static const R_TranslateMarker *first_marker_at(const R_TranslateMarker *markers, size_t count, uint32_t phys)
{
    while (count > 0) {
        const size_t half = count / 2;
        if (markers[half].phys < phys) {
            markers += half + 1;
            count -= half + 1;
        } else {
            count = half;
        }
    }
    return markers;
}

static const uintptr_t *translate(Ctx *c, uint32_t dl, int depth)
{
    uint32_t phys = physical(c, dl);
    if (depth > MAX_DEPTH || !in_memory(c, phys, 8) || c->stats->commands >= R_TRANSLATE_MAX_COMMANDS) {
        c->stats->bad++;
        return NULL;
    }
    int ends;
    uint32_t n = list_length(c, phys, &ends);
    size_t slots = (size_t)n + 1;
    const R_TranslateMarker *markers = NULL;
    size_t marker_count = 0, marked = 0;
    if (c->hooks && c->hooks->marker_count) {
        const R_TranslateMarker *end = c->hooks->markers + c->hooks->marker_count;
        markers = first_marker_at(c->hooks->markers, c->hooks->marker_count, phys);
        marker_count = (size_t)(first_marker_at(markers, (size_t)(end - markers), phys + n * 8) - markers);
        slots += marker_count;
    }
    uintptr_t *out = arena_alloc(c->arena, slots * 2 * sizeof *out);
    if (!out) {
        c->failed = 1;
        return NULL;
    }
    c->stats->lists++;
    uint32_t i = 0, modify_skip = 0;
    uint64_t run_loaded = 0; /* the slots the list of the current modify run loads */
    for (; i < n && !c->failed; i++) {
        uint32_t w0 = word_at(c, phys + i * 8), w1 = word_at(c, phys + i * 8 + 4);
        uintptr_t *cmd = out + (size_t)i * 2;
        cmd += marked * 2;
        /* Never let a marker landing inside a multi-word command (such as a 3-word TEXRECT) stall later markers. */
        while (marked < marker_count && markers[marked].phys < phys + i * 8) {
            *cmd++ = (uintptr_t)OP_NOOP << 24u;
            *cmd++ = 0;
            marked++;
        }
        while (marked < marker_count && markers[marked].phys == phys + i * 8) {
            uintptr_t m0 = markers[marked].w0, m1 = markers[marked].w1;
            *cmd++ = m0;
            *cmd++ = m1;
            marked++;
        }
        cmd[0] = w0;
        cmd[1] = w1;
        c->stats->commands++;
        c->stats->by_op[w0 >> 24u]++;
        const uint32_t op = w0 >> 24u;
        if (!c->color_image_seen &&
            ((op >= OP_TRI1 && op <= OP_LINE3D) || op == OP_TEXRECT || op == OP_TEXRECTFLIP || op == OP_FILLRECT)) {
            c->stats->draws_before_color_image = 1;
            if (!c->cimg_depth)
                c->stats->writes_inherited_color = 1;
        }
        switch (w0 >> 24u) {
        case OP_VTX:
            cmd[1] = operand(c, w1, (w0 >> 12u & 0xFFu) * 16, vertex_words, 4);
            geo_vertices(&c->geo, w0, (const unsigned char *)cmd[1]);
            break;
        case OP_MTX: {
            const uint32_t mtx_phys = physical(c, w1);
            const uintptr_t guest_addr = in_memory(c, mtx_phys, 64) ? (uintptr_t)host(c, mtx_phys) : 0;
            cmd[1] = operand(c, w1, 64, plain_words, 1);
            if (cmd[1]) {
                geo_matrix(&c->geo, cmd);
                if (c->hooks && c->hooks->matrix_bound)
                    c->hooks->matrix_bound(c->hooks->user, cmd, guest_addr);
            }
            break;
        }
        case OP_NOOP:
            /* The game marks the held weapon's commands in its own list for viewmodel dynamic lighting. */
            if (w1 == R_TAG_WEAPON_BEGIN || w1 == R_TAG_WEAPON_END) {
                cmd[0] = R_TRANSLATE_MARKER;
                cmd[1] = w1 == R_TAG_WEAPON_BEGIN ? R_TRANSLATE_WEAPON_BEGIN : R_TRANSLATE_WEAPON_END;
            } else if (sizeof(uintptr_t) >= 8 && (R_TagIsFillColor(w1) || R_TagIsFillRect(w1))) {
                /* A native colour fill: the renderer decodes its colour and rectangle from the two markers. */
                cmd[0] = R_TRANSLATE_MARKER;
                cmd[1] = (uintptr_t)(R_TagIsFillColor(w1) ? R_TagFillColorMarker(w0, w1)
                                                               : R_TagFillRectMarker(w0, w1));
            } else if (sizeof(uintptr_t) >= 8 && R_TagIsTexrect(w1)) {
                /* One part of a native textured rectangle: the renderer gathers the four parts of a packet. */
                cmd[0] = R_TRANSLATE_MARKER;
                cmd[1] = (uintptr_t)R_TagTexrectMarker(w0, w1);
            }
            if (sizeof(uintptr_t) >= 8 && R_TagIsDraw(w1)) {
                /* A native draw held by id: the renderer draws it here. */
                cmd[0] = R_TRANSLATE_MARKER;
                cmd[1] = (uintptr_t)R_TagDrawMarker(w0, w1);
            }
            break;
        case OP_POPMTX:
            for (uint32_t k = w1 / 64; k-- && c->geo.mv_size > 0;)
                c->geo.mv_size--;
            break;
        case OP_GEOMETRYMODE:
            c->geo.mode = (c->geo.mode & w0) | w1;
            c->geo.mode_known |= (~w0 & 0xFFFFFFu) | w1;
            break;
        case OP_MODIFYVTX: {
            const uint32_t where = w0 >> 16u & 0xFFu, slot_of = (w0 & 0xFFFFu) / 2;
            const int st_only = where == MWO_ST && !(slot_of < VERTICES && (run_loaded >> slot_of & 1u));
            if (modify_skip) { /* part of the run the first command reloaded */
                modify_skip--;
                if (st_only) /* the run's list did not load this slot, so its texture coordinates stay in the list */
                    break;
                cmd[0] = (uintptr_t)OP_NOOP << 24u;
                cmd[1] = 0;
                break;
            }
            if (where == MWO_ST) { /* at the start of a run: kept for the renderer, which sets it on the loaded vertex */
                modify_apply(c, w0, w1);
                break;
            }
            /* A run of G_MODIFYVTX with no draw between them reloads each slot once, as the last of them left it. A
             * walk of the run is one reload per slot. */
            uint32_t run = 1;
            while (i + run < n && (word_at(c, phys + (i + run) * 8) >> 24u) == OP_MODIFYVTX)
                run++;
            uint64_t touched = 0, wanted = 0;
            for (uint32_t k = 0; k < run; k++) {
                const uint32_t rw0 = k ? word_at(c, phys + (i + k) * 8) : w0;
                const uint32_t rw1 = k ? word_at(c, phys + (i + k) * 8 + 4) : w1;
                const uint32_t slot = modify_apply(c, rw0, rw1);
                if (slot < VERTICES)
                    touched |= UINT64_C(1) << slot;
                if ((rw0 >> 16u & 0xFFu) != MWO_ST) /* ST is the renderer's own and counts for neither */
                    wanted += 1;
            }
            uint64_t loaded_slots = 0;
            const uintptr_t *list = modify_run_list(c, touched, &loaded_slots);
            cmd[0] = (uintptr_t)(list ? OP_DL : OP_NOOP) << 24u;
            cmd[1] = (uintptr_t)list;
            uint64_t done = 0;
            for (uint32_t k = 0; k < run; k++) {
                const uint32_t rw0 = k ? word_at(c, phys + (i + k) * 8) : w0;
                const uint32_t slot = (rw0 & 0xFFFFu) / 2;
                done += (rw0 >> 16u & 0xFFu) != MWO_ST && slot < VERTICES && (loaded_slots >> slot & 1u);
            }
            c->stats->modifies += (uint32_t)done;
            c->stats->modifies_dropped += (uint32_t)(wanted - done);
            modify_skip = run - 1;
            run_loaded = loaded_slots;
            break;
        }
        case OP_LINE3D: {
            const uintptr_t *list = line_list(c, w0);
            cmd[0] = (uintptr_t)(list ? OP_DL : OP_NOOP) << 24u;
            cmd[1] = (uintptr_t)list;
            c->stats->lines += list != NULL;
            c->stats->lines_dropped += list == NULL;
            break;
        }
        case OP_MOVEMEM: {
            uint32_t len = ((w0 >> 19u & 0x1Fu) + 1) * 8, index = w0 & 0xFFu;
            if (index == MV_MMTX || index == MV_PMTX || index == MV_MATRIX)
                cmd[1] = operand(c, w1, len, plain_words, 1);
            else if (index == MV_VIEWPORT) {
                cmd[1] = operand(c, w1, len, halfword_words, 1);
                if (cmd[1]) { /* Vp: scale[4] then trans[4], in quarter pixels */
                    int16_t vp[8];
                    memcpy(vp, (const void *)cmd[1], sizeof vp);
                    c->geo.vp_scale[0] = (float)vp[0] / 4.0f;
                    c->geo.vp_scale[1] = (float)vp[1] / 4.0f;
                    c->geo.vp_trans[0] = (float)vp[4] / 4.0f;
                    c->geo.vp_trans[1] = (float)vp[5] / 4.0f;
                    c->geo.vp_scale[2] = vp[2];
                    c->geo.vp_trans[2] = vp[6];
                    c->geo.vp_known = 1;
                }
            } else
                cmd[1] = operand(c, w1, len, byte_words, 1);
            break;
        }
        case OP_MOVEWORD:
            if ((w0 >> 16u & 0xFFu) == MW_SEGMENT)
                c->seg[(w0 & 0xFFFFu) / 4u & 0x0Fu] = w1 & 0x1FFFFFFFu;
            break;
        case OP_DMA_IO:
            cmd[1] = operand(c, w1, 8, plain_words, 1);
            break;
        case OP_LOAD_UCODE:
            cmd[0] = (uintptr_t)OP_NOOP << 24u;
            cmd[1] = 0;
            c->stats->ucode_loads++;
            break;
        case OP_DL: {
            const uintptr_t *callee = translate(c, w1, depth + 1);
            if (callee)
                cmd[1] = (uintptr_t)callee;
            else { /* unresolved: end here rather than hand the renderer a raw address */
                cmd[0] = (uintptr_t)OP_ENDDL << 24u;
                cmd[1] = 0;
            }
            break;
        }
        case OP_RDPHALF_1:
            if (i + 1 < n && word_at(c, phys + (i + 1) * 8) >> 24u == OP_BRANCH_Z) {
                Ctx *saved = malloc(sizeof *saved); /* the fall-through path keeps its state */
                if (!saved) {
                    c->failed = 1;
                    break;
                }
                *saved = *c;
                const uintptr_t *target = translate(c, w1, depth + 1);
                const int branch_failed = c->failed;
                *c = *saved;
                if (branch_failed)
                    c->failed = 1;
                free(saved);
                if (target)
                    cmd[1] = (uintptr_t)target;
            }
            break;
        case OP_SETTIMG:
            cmd[1] = operand(c, w1, 0, NULL, 1);
            c->timg_cmd = cmd;
            c->timg_phys = physical(c, w1);
            c->timg_width = (w0 & 0xFFFu) + 1;
            c->timg_siz = w0 >> 19u & 3u;
            c->timg_bytes = 0;
            break;
        case OP_SETTILE:
            c->textures.tile[w1 >> 24u & 7u][0] = w0;
            c->textures.tile[w1 >> 24u & 7u][1] = w1;
            break;
        case OP_TEXTURE:
            c->textures.draw_tile = w0 >> 8u & 7u;
            c->textures.enabled = w0 & 255u;
            break;
        case OP_LOADBLOCK:
            texture_load(c, w0, w1);
            texture_reach(c, (w0 & 0xFFFu) * c->timg_width + (w1 >> 12u & 0xFFFu) + 1, c->timg_siz);
            break;
        case OP_LOADTILE:
            texture_load(c, w0, w1);
            texture_reach(c, ((w1 & 0xFFFu) >> 2u) * c->timg_width + ((w1 >> 12u & 0xFFFu) >> 2u) + 1, c->timg_siz);
            break;
        case OP_LOADTLUT:
            texture_load(c, w0, w1);
            texture_reach(c, ((w1 >> 12u & 0xFFFu) >> 2u) + 1, SIZ_16B);
            break;
        case OP_SETSCISSOR:
            c->scissor_lry = w1 & 0xFFFu;
            break;
        case OP_SETOTHERMODE_H:
        case OP_RDPSETOTHERMODE:
            other_mode_h(c, w0, w1);
            break;
        case OP_TEXRECT:
        case OP_TEXRECTFLIP: {
            if (i + 2 < n) {
                for (uint32_t half = 1; half < 3; half++) {
                    cmd[(size_t)half * 2] = word_at(c, phys + (i + half) * 8);
                    cmd[(size_t)half * 2 + 1] = word_at(c, phys + (i + half) * 8 + 4);
                }
                if (texture_draw(c, cmd, 3, w1 >> 24u & 7u, 0)) {
                    memset(cmd + 2, 0, 4 * sizeof *cmd);
                }
                c->stats->commands += 2;
                i += 2;
            }
            break;
        }
        case OP_SETZIMG:
            cmd[1] = operand(c, w1, 0, NULL, 1);
            c->zimg_phys = physical(c, w1);
            c->zimg_known = 1;
            break;
        case OP_SETCIMG: {
            cmd[1] = operand(c, w1, 0, NULL, 1);
            c->cimg_depth = c->zimg_known && physical(c, w1) == c->zimg_phys;
            const uintptr_t *list = cmd[1] ? color_image_list(c, cmd, physical(c, w1)) : NULL;
            if (list) {
                cmd[0] = (uintptr_t)OP_DL << 24u;
                cmd[1] = (uintptr_t)list;
            }
            break;
        }
        default:
            if ((w0 >> 24u) > OP_LINE3D && (w0 >> 24u) < OP_FIRST_SP) {
                if (!c->stats->unknown++)
                    c->stats->unknown_op = w0 >> 24u;
                /* These are not N64 commands. Host renderers use this range for extensions
                 * with host-pointer operands; never let malformed game data invoke them. */
                c->stats->bad++;
                cmd[0] = (uintptr_t)OP_ENDDL << 24u;
                cmd[1] = 0;
                return out;
            }
            break;
        }
        if ((w0 >> 24u == OP_TRI1 || w0 >> 24u == 0x06 || w0 >> 24u == 0x07 || w0 >> 24u == OP_LINE3D) &&
            c->textures.enabled)
            texture_draw(c, cmd, 1, c->textures.draw_tile, (c->other_mode_h >> 20u & 3u) == 1);
        if (cmd[1] == 0 && w1 != 0 && addressed(w0 >> 24u)) { /* never hand the renderer a raw address */
            cmd[0] = (uintptr_t)OP_NOOP << 24u;
            cmd[1] = 0;
        }
    }
    /* The copy always ends in G_ENDDL: after a branch away it is never reached; after a cut the
     * renderer stops where the RSP would have read past memory. */
    i += marked;
    out[(size_t)i * 2] = (uintptr_t)OP_ENDDL << 24u;
    out[(size_t)i * 2 + 1] = 0;
    c->stats->bad += !ends;
    return out;
}

static const uintptr_t *translate_root(const R_GuestMem *mem, uint32_t dl, R_TranslateArena *arena, R_TranslateStats *stats,
                                       const R_TranslateHooks *hooks)
{
    Ctx *c = calloc(1, sizeof *c);
    *stats = (R_TranslateStats){0};
    if (!c)
        return NULL;
    *c = (Ctx){.mem = mem, .arena = arena, .stats = stats, .hooks = hooks,
               .other_mode_h = arena->other_mode_h, .scissor_lry = arena->scissor_lry,
               .zimg_phys = arena->zimg_phys, .zimg_known = arena->zimg_known};
    c->geo.mv_size = 1; /* the renderer resets its stack to one entry per frame */
    const uintptr_t *root = translate(c, dl, 0);
    const int failed = c->failed;
    arena->other_mode_h = c->other_mode_h;
    arena->scissor_lry = c->scissor_lry;
    arena->zimg_phys = c->zimg_phys;
    arena->zimg_known = c->zimg_known;
    free(c);
    return failed ? NULL : root;
}

const uintptr_t *R_Translate(const R_GuestMem *mem, uint32_t dl, R_TranslateArena *arena, R_TranslateStats *stats,
                                   const R_TranslateHooks *hooks)
{
    return translate_root(mem, dl, arena, stats, hooks);
}
