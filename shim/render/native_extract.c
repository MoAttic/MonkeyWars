/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "render/native_extract.h"
#include "gfx/n64c_dl.h"
#include "gfx/n64c_dl_tags.h"
#include <pthread.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>

enum {
    OP_NOOP = 0x00, OP_VTX = 0x01, OP_MODIFYVTX = 0x02, OP_TRI1 = 0x05, OP_TRI2 = 0x06, OP_QUAD = 0x07,
    OP_MOVEWORD = 0xDB, OP_MOVEMEM = 0xDC, OP_TEXTURE = 0xD7, OP_POPMTX = 0xD8, OP_GEOMETRYMODE = 0xD9, OP_MTX = 0xDA,
    OP_DL = 0xDE, OP_ENDDL = 0xDF,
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
/* A vertex texture coordinate is s10.5: this many units make one texel. */
enum { ST_FRACTION_BITS = 5 };
#define ST_TEXEL_UNITS ((float)(1u << ST_FRACTION_BITS))
enum { OML_Z_CMP = 0x10, OML_Z_UPD = 0x20, OML_ZMODE_SHIFT = 10, OML_ZMODE = 0xC00, OML_FORCE_BL = 0x4000 };

typedef float M4[4][4];

typedef struct {
    int16_t pos[3];
    /* The texture coordinates after the G_TEXTURE scale in force when the vertex loaded, in the s10.5 units of the
     * vertex. The RSP scales them in its vertex transform, so a later G_TEXTURE leaves a loaded vertex as it was. */
    float st[2];
    uint8_t rgba[4];
    uint8_t fog;      /* the fog factor the RSP stores in the alpha of a vertex loaded under G_FOG */
    bool fog_known;   /* the matrices were known when the vertex loaded, so fog holds */
    float normal[3]; /* unit object space normal of a vertex loaded under lighting */
    bool has_normal;
    bool has_texgen;      /* the texture coordinates below came from texture generation */
    int32_t tg_s, tg_t;   /* generated coordinates, after the texture scale, in the units of the vertex ones */
    bool loaded;
    uint32_t snap; /* the modelview the RSP held when the vertex loaded (Ex.snaps): a skinned model loads each bone's vertices
                    * under that bone's matrix, and a triangle may join vertices of two bones */
} Slot;

/* One F3DEX2 light: colour and a direction in the space the list's modelview writes. */
typedef struct {
    uint8_t color[3];
    int8_t dir[3];
    bool set;
} Light;

/* Where a combiner input comes from once primitive and environment colour are folded into the vertices. */
enum { SRC_ZERO, SRC_ONE, SRC_TEXEL, SRC_SHADE, SRC_PRIM, SRC_ENV, SRC_BAD, SRC_TEXEL_A, SRC_PRIM_SHADE, SRC_ENV_SHADE };
/* A combiner that needs the texture rewritten once on the CPU: the lerp of environment to primitive by the texel, or the
 * texel alpha alone over white rgb. Plain texel arithmetic, so frame rate and resolution never enter. */
enum { BAKE_NONE, BAKE_LERP, BAKE_WHITE };
/* The shape a combiner equation reduces to. */
enum { RK_T, RK_V, RK_TV, RK_DECAL, RK_LERP };
typedef struct {
    int kind, src, src2; /* src2 is the colour a RK_LERP starts from */
} Reduced;
typedef struct {
    bool lerp;              /* rgb is a blend from lerp_lo to lerp_hi by the texel, baked into the texture */
    int lerp_hi, lerp_lo;   /* SRC_PRIM or SRC_ENV */
    uint32_t mode;
    int rgb_src, alpha_src; /* what fills the vertex colour rgb and alpha */
    int alpha_mul;          /* a second constant the alpha is multiplied by (a second cycle), SRC_ONE when none */
    int bake;               /* BAKE_*: how the texture is rewritten before the draw */
    bool n64;               /* the draw runs the programmable R_COMBINER_N64 (texel times shade faded toward env by env alpha) */
    /* A second cycle that fades the first toward a constant by the constant's alpha, with a middle alpha: the first cycle
     * draws as usual and a second pass over the same triangles blends the constant at that alpha. fade_rgba is the
     * constant, 0xRRGGBBAA, its alpha the blend factor. */
    bool fade;
    uint32_t fade_rgba;
} Combiner;

typedef struct {
    uint32_t w0, w1;
    uint32_t tmem;
    uint32_t order;
    bool set;
    uint32_t timg_w0;   /* the G_SETTIMG in effect when the load ran: later ones name other images */
    uintptr_t timg_ptr;
} Load;

/* Everything that makes two triangles one draw. Zeroed before it is filled so memcmp compares it. */
typedef struct {
    uint32_t geo;
    uint32_t other_l, other_h;
    uint32_t combiner;
    uint32_t scissor_on, sx0, sy0, sx1, sy1; /* quarter pixels of the 320 by 240 screen */
    uint32_t viewport_on;
    int32_t vx, vy;
    uint32_t vw, vh; /* the viewport box in the same quarter pixels */
    R_TextureHandle texture;
    uint32_t tile_w1;
    float model[16], projection[16];
    uint32_t fade_rgba;           /* the fade overlay's colour and factor, zero when the draw has none */
    R_TextureHandle fade_texture; /* the overlay's texture: the source image with white rgb */
    bool fog;           /* the blender mixes toward the fog colour by the vertex alpha */
    bool weapon;        /* the draw is the first person weapon's */
    float fog_color[3];
    uint64_t model_factors, projection_factors; /* hashes of the engine tracked factors of the matrices, 0 when none move */
    bool n64;                /* R_COMBINER_N64 with the constants below */
    uint32_t prim, env;
} Key;

/* The factors a matrix is the product of, newest first (see R_NativeInterpFactor). */
typedef struct {
    R_NativeInterpFactor *f;
    size_t n, cap;
} FactorList;

/* A modelview as it stood when vertices loaded under it, with the factors it is the product of. */
typedef struct {
    M4 m;
    bool known;
    FactorList f;
} MvSnap;

typedef struct {
    const N64cExtractHooks *hooks;
    Slot slots[32]; /* the RSP's vertex slots */
    M4 *mv;
    FactorList *mvf; /* parallel to mv */
    FactorList projf;
    /* The factors the open draw was started with, kept for its close. open_moved is set when any of them moves. */
    R_NativeInterpFactor *open_mf, *open_pf;
    size_t open_mn, open_pn;
    size_t open_mf_capacity, open_pf_capacity; /* the buffers above are kept between draws and only grow */
    bool open_moved;
    bool *mv_known;
    size_t mv_count, mv_capacity;
    /* The modelviews vertices loaded under, one per distinct matrix. cur_snap is the one the top of the stack makes while
     * snap_valid holds, and any change of the top clears it. */
    MvSnap *snaps;
    size_t snap_count, snap_capacity;
    uint32_t cur_snap;
    bool snap_valid;
    bool weapon; /* between the weapon begin and end tags: the first person weapon's draws take the viewmodel lights */
    M4 proj;
    bool proj_known;
    uint32_t geo, other_l, other_h, combine_w0, combine_w1;
    uint32_t prim, env;
    bool scissor_set;
    bool viewport_set;
    int16_t vp[8]; /* G_MOVEMEM viewport: scale x y z w then translate x y z w, in quarter pixels */
    uint32_t scissor_w0, scissor_w1;
    Light lookat[2]; /* the two look at vectors, X then Y */
    Light *lights;
    size_t light_count, light_capacity;
    uint32_t num_lights;
    bool num_lights_set;
    uint32_t tex_scale_s, tex_scale_t, tex_tile;
    int16_t fog_mul, fog_offset; /* G_MW_FOG, as the RSP holds them */
    uint8_t fog_rgba[4];         /* G_SETFOGCOLOR */
    uint32_t tile_w0[8], tile_w1[8], size_w0[8], size_w1[8];
    Load loads[8];
    uint32_t load_order;
    uint32_t timg_w0;
    uintptr_t timg_ptr;
    uint32_t tlut_w0, tlut_w1, tlut_tmem;
    uintptr_t tlut_ptr;
    /* The last texture the resolver gave, kept until a command that defines a texture changes. Without it a mesh of
     * a thousand triangles would decode the same image a thousand times. */
    bool tex_cached;
    uint32_t tex_cached_tile, tex_cached_w, tex_cached_h;
    R_TextureHandle tex_cached_handle;
    bool tex_cached_lerp;
    uint32_t tex_cached_hi, tex_cached_lo; /* the blend colours baked into the cached texture, 0xRRGGBB */
    /* The draw being built. */
    Key key;
    bool open;
    R_Vertex *vertices;
    uint32_t *indices;
    float (*normals)[3];
    R_Vertex *ov_vertices; /* the fade overlay's copy of the vertices, one per vertex, only while a fade draw is open */
    size_t ov_capacity;
    size_t vertex_count, vertex_capacity, index_capacity, normal_capacity;
    N64cExtractMesh *out;
    /* The ordered rewrite (n64c_extract_rewrite): the copies' commands the open draw covers, in order. */
    const N64cExtractRewrite *rw;
    N64cRewriteStats *rstats;
    uintptr_t **covered;
    size_t covered_count, covered_capacity;
    size_t appended; /* vertices ever appended, so a rollback can tell whether a triangle added any */
    uint32_t detail; /* why the last refused state was refused (see triangle) */
    int16_t bad_viewport[8];
    bool bad_viewport_known;
    uint32_t bad_combine_w0, bad_combine_w1;
    bool poisoned;
} Ex;

static bool fl_reserve(FactorList *l, size_t need)
{
    if (need <= l->cap)
        return true;
    size_t next = l->cap ? l->cap : 2;
    while (next < need)
        next *= 2;
    R_NativeInterpFactor *grown = realloc(l->f, next * sizeof *grown);
    if (!grown)
        return false;
    l->f = grown;
    l->cap = next;
    return true;
}

/* The list becomes the one factor f. */
static bool fl_set(FactorList *l, const R_NativeInterpFactor *f)
{
    if (!fl_reserve(l, 1))
        return false;
    l->f[0] = *f;
    l->n = 1;
    return true;
}

/* f is multiplied on the left of what the list holds, as matrix_mul(r, m, cur) does. */
static bool fl_prepend(FactorList *l, const R_NativeInterpFactor *f)
{
    if (!fl_reserve(l, l->n + 1))
        return false;
    memmove(l->f + 1, l->f, l->n * sizeof *l->f);
    l->f[0] = *f;
    l->n++;
    return true;
}

static bool fl_copy(FactorList *dst, const FactorList *src)
{
    if (!fl_reserve(dst, src->n ? src->n : 1))
        return false;
    memcpy(dst->f, src->f, src->n * sizeof *src->f);
    dst->n = src->n;
    return true;
}

static bool fl_moved(const FactorList *l)
{
    for (size_t i = 0; i < l->n; i++)
        if (l->f[i].moved)
            return true;
    return false;
}

static uint64_t fl_hash(const FactorList *l, uint64_t h)
{
    for (size_t i = 0; i < l->n; i++) {
        const unsigned char *p = (const unsigned char *)&l->f[i];
        for (size_t k = 0; k < sizeof l->f[i]; k++)
            h = (h ^ p[k]) * 1099511628211ull;
    }
    return h;
}

/* The factor a matrix operand makes: the engine's published sample when the hook knows the matrix, else the matrix itself
 * held still. */
static void factor_of(const Ex *e, const void *operand, const M4 m, R_NativeInterpFactor *out)
{
    memset(out, 0, sizeof *out);
    if (e->hooks && e->hooks->matrix_sample && e->hooks->matrix_sample(e->hooks->user, operand, out) && out->moved)
        return;
    memset(out, 0, sizeof *out);
    memcpy(out->prev, m, sizeof out->prev);
    memcpy(out->curr, m, sizeof out->curr);
}

/* The guest screen the scissor and viewport are measured on, in pixels. */
static uint32_t screen_w(const Ex *e)
{
    return e->hooks && e->hooks->screen_width ? e->hooks->screen_width : 320u;
}

static uint32_t screen_h(const Ex *e)
{
    return e->hooks && e->hooks->screen_height ? e->hooks->screen_height : 240u;
}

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

/* The snapshot of the modelview the RSP holds now, for a vertex that loads under it. A vertex keeps the matrix it loaded
 * under because the RSP transforms it at load: a skinned model loads one bone's vertices, pushes the next bone's matrix,
 * loads those, and draws triangles over both. A matrix equal to the last snapshot's, with nothing moving, shares it. */
static bool snap_current(Ex *e, uint32_t *out)
{
    if (!e->snap_valid) {
        const size_t top = e->mv_count - 1;
        const MvSnap *last = e->snap_count ? &e->snaps[e->snap_count - 1] : NULL;
        if (last && last->known == e->mv_known[top] && !fl_moved(&last->f) && !fl_moved(&e->mvf[top]) &&
            memcmp(last->m, e->mv[top], sizeof(M4)) == 0) {
            e->cur_snap = (uint32_t)(e->snap_count - 1);
        } else {
            if (e->snap_count >= UINT32_MAX ||
                !grow((void **)&e->snaps, &e->snap_capacity, e->snap_count + 1, sizeof *e->snaps))
                return false;
            MvSnap *s = &e->snaps[e->snap_count];
            memset(s, 0, sizeof *s);
            memcpy(s->m, e->mv[top], sizeof(M4));
            s->known = e->mv_known[top];
            if (!fl_copy(&s->f, &e->mvf[top])) {
                free(s->f.f);
                return false;
            }
            e->cur_snap = (uint32_t)e->snap_count++;
        }
        e->snap_valid = true;
    }
    *out = e->cur_snap;
    return true;
}

/* The combiners this extractor models, by their G_SETCOMBINE words: texel times shade and shade alone. Any other word is
 * refused and the list stays guest GBI. The parity test found 0xFC127E24 / 0xFFFFF3F9 is not texel alone: it draws texel
 * rgb times shade rgb with the texel's alpha, which no native combiner mode is. */
static int src_of(uint32_t code, char slot, bool alpha)
{
    if (alpha) {
        static const int abd[8] = {SRC_BAD, SRC_TEXEL, SRC_BAD, SRC_PRIM, SRC_SHADE, SRC_ENV, SRC_ONE, SRC_ZERO};
        static const int cc[8] = {SRC_BAD, SRC_TEXEL, SRC_BAD, SRC_PRIM, SRC_SHADE, SRC_ENV, SRC_BAD, SRC_ZERO};
        return (slot == 'c' ? cc : abd)[code & 7u];
    }
    switch (slot) {
    case 'a':
        return code >= 8 ? SRC_ZERO : code == 1 ? SRC_TEXEL : code == 3 ? SRC_PRIM : code == 4 ? SRC_SHADE
               : code == 5 ? SRC_ENV : code == 6 ? SRC_ONE : SRC_BAD;
    case 'b':
        return code >= 8 ? SRC_ZERO : code == 1 ? SRC_TEXEL : code == 3 ? SRC_PRIM : code == 4 ? SRC_SHADE
               : code == 5 ? SRC_ENV : SRC_BAD;
    case 'c':
        return code >= 16 ? SRC_ZERO : code == 1 ? SRC_TEXEL : code == 3 ? SRC_PRIM : code == 4 ? SRC_SHADE
               : code == 5 ? SRC_ENV : code == 8 ? SRC_TEXEL_A : SRC_BAD;
    default:
        return code == 7 ? SRC_ZERO : code == 1 ? SRC_TEXEL : code == 3 ? SRC_PRIM : code == 4 ? SRC_SHADE
               : code == 5 ? SRC_ENV : code == 6 ? SRC_ONE : SRC_BAD;
    }
}

static bool vertex_src(int s)
{
    return s == SRC_ONE || s == SRC_SHADE || s == SRC_PRIM || s == SRC_ENV;
}

/* Reduces (a - b) * c + d to one shape. Primitive, environment and one are folded into the vertex colour. */
static bool reduce(int a, int b, int c, int d, Reduced *out)
{
    if (a == SRC_BAD || b == SRC_BAD || c == SRC_BAD || d == SRC_BAD)
        return false;
    int x, y;
    if (a == b) {
        x = d;
        y = SRC_ONE;
    } else if (b == SRC_ZERO && d == SRC_ZERO) {
        x = a;
        y = c;
    } else if (a == SRC_TEXEL && c == SRC_TEXEL_A && b == d && vertex_src(b)) {
        out->kind = RK_DECAL;
        out->src = b;
        return true;
    } else if (c == SRC_TEXEL && d == b && (a == SRC_PRIM || a == SRC_ENV) && (b == SRC_PRIM || b == SRC_ENV)) {
        /* (A - B) * TEXEL + B with constant A and B: a blend from B to A by the texel */
        out->kind = RK_LERP;
        out->src = a;
        out->src2 = b;
        return true;
    } else
        return false;
    if (x == SRC_TEXEL_A || y == SRC_TEXEL_A)
        return false;
    if (x == SRC_ZERO || y == SRC_ZERO) { /* a product with zero, or the constant zero: black, or no alpha */
        out->kind = RK_V;
        out->src = SRC_ZERO;
        return true;
    }
    if (x == SRC_ONE) {
        x = y;
        y = SRC_ONE;
    }
    if (x == SRC_TEXEL && y == SRC_TEXEL)
        return false;
    if (x == SRC_TEXEL || y == SRC_TEXEL) {
        const int v = x == SRC_TEXEL ? y : x;
        out->kind = v == SRC_ONE ? RK_T : RK_TV;
        out->src = v;
        return true;
    }
    if (y != SRC_ONE) {
        /* Two vertex colours multiplied: shade times primitive or environment is still one colour per vertex, because
         * the constant folds into the shade the vertices carry. Any other pair is not modelled. */
        const bool x_shade = x == SRC_SHADE, y_shade = y == SRC_SHADE;
        const int other = x_shade ? y : x;
        if (x_shade == y_shade || (other != SRC_PRIM && other != SRC_ENV))
            return false;
        out->kind = RK_V;
        out->src = other == SRC_PRIM ? SRC_PRIM_SHADE : SRC_ENV_SHADE;
        return true;
    }
    out->kind = RK_V;
    out->src = x;
    return true;
}

static bool combiner_of(const Ex *e, Combiner *out)
{
    const uint32_t w0 = e->combine_w0, w1 = e->combine_w1;
    const uint32_t a0 = w0 >> 20 & 15u, c0 = w0 >> 15 & 31u, aa0 = w0 >> 12 & 7u, ac0 = w0 >> 9 & 7u;
    const uint32_t a1 = w0 >> 5 & 15u, c1 = w0 & 31u;
    const uint32_t b0 = w1 >> 28 & 15u, b1 = w1 >> 24 & 15u, aa1 = w1 >> 21 & 7u, ac1 = w1 >> 18 & 7u;
    const uint32_t d0 = w1 >> 15 & 7u, ab0 = w1 >> 12 & 7u, ad0 = w1 >> 9 & 7u;
    const uint32_t d1 = w1 >> 6 & 7u, ab1 = w1 >> 3 & 7u, ad1 = w1 & 7u;
    /* One cycle lists repeat the equation in both cycles. Two cycle lists often put the equation in the first cycle
     * and pass it on in the second: (zero - zero) * c + COMBINED, for rgb and for alpha. Either shape is one equation.
     * A real second cycle (a blend of two equations) is not modelled. */
    const bool same = a0 == a1 && b0 == b1 && c0 == c1 && d0 == d1 && aa0 == aa1 && ab0 == ab1 && ac0 == ac1 && ad0 == ad1;
    const bool rgb_cancels = (a1 == b1 && a1 <= 6u) || (a1 >= 8u && b1 >= 8u);
    /* A second cycle that fades the first toward a constant by that constant's alpha, (CONST - COMBINED) * CONST_ALPHA +
     * COMBINED for rgb, the alpha passed. With the alpha at zero it passes the first cycle on, and at 255 the result is
     * the constant itself. Between, the constant would not be multiplied by the shade the way the first cycle is, so it
     * is not one native equation and stays guest. */
    const bool tail_env = a1 == 5u && c1 == 12u, tail_prim = a1 == 3u && c1 == 10u;
    const bool fades = (tail_env || tail_prim) && b1 == 0u && d1 == 0u && aa1 == ab1 && ad1 == 0u;
    const uint32_t fade_alpha = fades ? ((tail_env ? e->env : e->prim) & 0xFFu) : 0u;
    const bool fade_none = fades && fade_alpha == 0u, fade_full = fades && fade_alpha == 255u;
    const bool fade_mid = fades && !fade_none && !fade_full;
    const bool passes = (rgb_cancels && d1 == 0u && aa1 == ab1 && ad1 == 0u) || fade_none || fade_full || fade_mid;
    /* A second cycle that passes the rgb and multiplies the first cycle's alpha by a constant: (COMBINED - 0) * C + 0
     * with C the shade, primitive or environment alpha. */
    const bool multiplies = rgb_cancels && d1 == 0u && aa1 == 0u && ab1 == 7u && ad1 == 7u && ac1 >= 3u && ac1 <= 5u;
    out->alpha_mul = SRC_ONE;
    out->bake = BAKE_NONE;
    out->lerp = false;
    out->n64 = false;
    out->fade = false;
    out->fade_rgba = 0u;
    /* The actor and preview fade: (TEXEL * SHADE) mixed toward ENV by ENV alpha in the second cycle, alpha TEXEL * PRIM.
     * One cycle of the programmable combiner cannot hold it, so it runs as R_COMBINER_N64 in two cycles. The texture is
     * sampled as it is and the vertices carry the shade. Pure per pixel arithmetic: no frame or resolution term. */
    if (w0 == 0xFC1216ACu && w1 == 0xF0FFFE38u) {
        out->mode = R_COMBINER_N64;
        out->rgb_src = SRC_SHADE;
        out->alpha_src = SRC_ONE;
        out->n64 = true;
        return true;
    }
    out->fade = fade_mid;
    out->fade_rgba = fade_mid ? (tail_env ? e->env : e->prim) : 0u;
    /* The environment to primitive lerp by the texel, (PRIM - ENV) * TEXEL + ENV for rgb and TEXEL * PRIM for alpha, in the
     * first cycle. The second cycle passes it on, repeats it, or multiplies the rgb by the shade. The texture is
     * rewritten to that result once (lerp is affine, so filtering the result equals the lerp of the filtered texel) and
     * the draw is texel alone, or texel times shade. */
    if (a0 == 3u && b0 == 5u && c0 == 1u && d0 == 5u && aa0 == 1u && ab0 == 7u && ac0 == 3u && ad0 == 7u) {
        const bool shades = a1 == 0u && b1 >= 8u && c1 == 4u && d1 == 7u && aa1 == ab1 && ad1 == 0u;
        if (!same && !passes && !shades)
            return false;
        out->mode = R_COMBINER_MODULATE;
        out->rgb_src = shades ? SRC_SHADE : SRC_ONE;
        out->alpha_src = SRC_PRIM;
        out->bake = BAKE_LERP;
        return true;
    }
    if (!same && !passes && !multiplies)
        return false;
    if (!same && !passes)
        out->alpha_mul = src_of(ac1, 'c', true);
    Reduced rgb, al;
    if (fade_full) {
        rgb = (Reduced){RK_V, tail_env ? SRC_ENV : SRC_PRIM, 0};
    } else if (!reduce(src_of(a0, 'a', false), src_of(b0, 'b', false), src_of(c0, 'c', false), src_of(d0, 'd', false),
                       &rgb)) {
        return false;
    }
    if (!reduce(src_of(aa0, 'a', true), src_of(ab0, 'b', true), src_of(ac0, 'c', true), src_of(ad0, 'd', true), &al) ||
        al.kind == RK_DECAL || al.kind == RK_LERP)
        return false;
    out->lerp = false;
    out->rgb_src = rgb.src;
    out->alpha_src = al.src;
    if (rgb.kind == RK_TV && (al.kind == RK_TV || al.kind == RK_T)) {
        out->mode = R_COMBINER_MODULATE;
        if (al.kind == RK_T)
            out->alpha_src = SRC_ONE;
    } else if (rgb.kind == RK_V && rgb.src == SRC_ZERO && (al.kind == RK_TV || al.kind == RK_T)) {
        /* Black rgb with a texel alpha (a shadow): modulate with black in the vertices keeps the texel alpha. */
        out->mode = R_COMBINER_MODULATE;
        if (al.kind == RK_T)
            out->alpha_src = SRC_ONE;
    } else if (rgb.kind == RK_V && (al.kind == RK_TV || al.kind == RK_T)) {
        /* A vertex colour for rgb with the texel's alpha (times the vertex alpha): the texture keeps its alpha over white,
         * and modulate gives vertex rgb times white with the texel alpha. */
        out->mode = R_COMBINER_MODULATE;
        out->bake = BAKE_WHITE;
        if (al.kind == RK_T)
            out->alpha_src = SRC_ONE;
    } else if (rgb.kind == RK_V && al.kind == RK_V)
        out->mode = R_COMBINER_UNTEXTURED;
    else if (rgb.kind == RK_T && (al.kind == RK_TV || al.kind == RK_T)) {
        out->mode = R_COMBINER_TEXTURE_ONLY;
        if (al.kind == RK_T)
            out->alpha_src = SRC_ONE;
    } else if (rgb.kind == RK_LERP && (al.kind == RK_TV || al.kind == RK_T)) {
        /* The constants fold into the texture, so the vertices are white and the texel alpha is the alpha. */
        out->mode = R_COMBINER_MODULATE;
        out->lerp = true;
        out->lerp_hi = rgb.src;
        out->lerp_lo = rgb.src2;
        out->rgb_src = SRC_ONE;
        if (al.kind == RK_T)
            out->alpha_src = SRC_ONE;
    } else if (rgb.kind == RK_DECAL && al.kind == RK_V)
        out->mode = R_COMBINER_DECAL;
    else
        return false;
    return true;
}

/* One channel of a combiner source for a vertex whose shade in that channel is shade (0 to 255). */
static float src_value(const Ex *e, int src, uint8_t shade, int channel)
{
    switch (src) {
    case SRC_SHADE:
        return (float)shade / 255.0f;
    case SRC_PRIM:
        return (float)(e->prim >> (24 - 8 * channel) & 0xFFu) / 255.0f;
    case SRC_ENV:
        return (float)(e->env >> (24 - 8 * channel) & 0xFFu) / 255.0f;
    case SRC_PRIM_SHADE:
        return (float)shade / 255.0f * (float)(e->prim >> (24 - 8 * channel) & 0xFFu) / 255.0f;
    case SRC_ENV_SHADE:
        return (float)shade / 255.0f * (float)(e->env >> (24 - 8 * channel) & 0xFFu) / 255.0f;
    case SRC_ZERO:
        return 0.0f;
    default:
        return 1.0f;
    }
}

/* A light or look at direction in the space of the vertex: the direction (bytes over 127) through the current
 * modelview, normalised. This is what the interpreter does for every light (CalculateNormalDir), so the colours match
 * it. A zero direction stays zero. */
static void light_coeff(const Ex *e, const int8_t dir[3], float out[3])
{
    const M4 *m = &e->mv[e->mv_count - 1];
    const float d[3] = {dir[0] / 127.0f, dir[1] / 127.0f, dir[2] / 127.0f};
    for (int j = 0; j < 3; j++)
        out[j] = d[0] * (*m)[j][0] + d[1] * (*m)[j][1] + d[2] * (*m)[j][2];
    const float len = sqrtf(out[0] * out[0] + out[1] * out[1] + out[2] * out[2]);
    const float inv = (len > 0.0f ? 1.0f : 0.0f) / (len > 0.0f ? len : 1.0f);
    for (int j = 0; j < 3; j++)
        out[j] = out[j] * inv;
}

/* Lights one vertex at load time as the interpreter does. The vertex colour bytes are the normal. Each directional
 * light adds its colour times the dot product of the normal bytes and the light direction in vertex space, over 127,
 * on top of the ambient light, cut to whole numbers per light and clamped at 255. Alpha is untouched. Under texture
 * generation the same normal against the two look at vectors makes the texture coordinates (sphere map, or linear).
 * Pure geometry, so frame rate and resolution never enter. False when the lights, the look at vectors the texture
 * generation needs or the modelview are not known. */
static bool light_vertex(const Ex *e, Slot *s, const int8_t n8[3])
{
    const size_t n = e->num_lights;
    if (!e->num_lights_set || e->light_count <= n || !e->mv_known[e->mv_count - 1])
        return false;
    for (size_t i = 0; i <= n; i++)
        if (!e->lights[i].set)
            return false;
    const bool texgen = (e->geo & GEO_TEXGEN) != 0;
    if (texgen && (!e->lookat[0].set || !e->lookat[1].set))
        return false;
    int rgb[3] = {e->lights[n].color[0], e->lights[n].color[1], e->lights[n].color[2]};
    for (size_t i = 0; i < n; i++) {
        float coeff[3];
        light_coeff(e, e->lights[i].dir, coeff);
        const float intensity = ((float)n8[0] * coeff[0] + (float)n8[1] * coeff[1] + (float)n8[2] * coeff[2]) / 127.0f;
        if (intensity > 0.0f)
            for (int c = 0; c < 3; c++)
                rgb[c] = (int)((float)rgb[c] + intensity * (float)e->lights[i].color[c]);
    }
    for (int c = 0; c < 3; c++)
        s->rgba[c] = (uint8_t)(rgb[c] > 255 ? 255 : rgb[c] < 0 ? 0 : rgb[c]);
    const float len = sqrtf((float)n8[0] * n8[0] + (float)n8[1] * n8[1] + (float)n8[2] * n8[2]);
    const float inv = (len > 0.0f ? 1.0f : 0.0f) / (len > 0.0f ? len : 1.0f);
    for (int j = 0; j < 3; j++)
        s->normal[j] = (float)n8[j] * inv;
    s->has_normal = true;
    s->has_texgen = false;
    if (texgen) {
        float dot[2];
        for (int k = 0; k < 2; k++) {
            float coeff[3];
            light_coeff(e, e->lookat[k].dir, coeff);
            dot[k] = ((float)n8[0] * coeff[0] + (float)n8[1] * coeff[1] + (float)n8[2] * coeff[2]) / 127.0f;
            dot[k] = dot[k] < -1.0f ? -1.0f : dot[k] > 1.0f ? 1.0f : dot[k];
            dot[k] = (e->geo & GEO_TEXGEN_LINEAR) ? acosf(-dot[k]) * 0.159155f : (dot[k] + 1.0f) / 4.0f;
        }
        s->tg_s = (int32_t)(dot[0] * (float)e->tex_scale_s);
        s->tg_t = (int32_t)(dot[1] * (float)e->tex_scale_t);
        s->has_texgen = true;
    }
    return true;
}

/* The RDP wraps a coordinate only by the tile's mask: a mask of 0 leaves the coordinate unwrapped and the tile edge
 * holds, whatever the mirror bit says, so the sampler clamps. Otherwise the clamp bit clamps, then the mirror bit
 * mirrors, and the rest repeat. */
static R_Wrap wrap_of(uint32_t cm, uint32_t mask)
{
    return mask == 0u || (cm & 2u) ? R_WRAP_CLAMP : cm & 1u ? R_WRAP_MIRROR : R_WRAP_REPEAT;
}

/* Whether a draw under this other mode low word writes depth: the update bit, and only a surface of the opaque or
 * interpenetrating z mode (0 and 1). A translucent (2) or decal (3) surface tests depth and leaves it as it was, so a
 * see through platform does not wall off what lies behind it. */
static bool writes_depth(uint32_t other_l)
{
    return (other_l & OML_Z_UPD) && (other_l >> OML_ZMODE_SHIFT & 3u) < 2u;
}

/* Every rewrite made so far, by source image, kind and colours, shared by all roots and all frames. A root asks for the
 * same rewrite every frame, so it costs a table read and not a decode and a hash of the image. The registry keeps every
 * texture until it is cleared, so a colour that moved a little every frame would add an image per frame without end.
 * The colours the rewrite reads are therefore cut to 64 levels per channel (off by at most 2 of 255, inside the 3 of 255
 * the pixel parity test against the interpreter allows), which bounds the images a smooth fade can make to the levels it
 * passes through.
 * Plain integer steps, so frame rate and resolution never enter. The table is dropped with the registry. */
typedef struct {
    R_TextureHandle src, out;
    uint32_t prim, env, kind;
    bool used;
} BakeEntry;
static pthread_mutex_t bake_lock = PTHREAD_MUTEX_INITIALIZER;
static BakeEntry *bake_table;
static size_t bake_slots, bake_used;
static uint64_t bake_epoch;

static uint32_t bake_level(uint32_t v)
{
    return ((v >> 2) * 255u + 31u) / 63u;
}

static uint32_t bake_color(uint32_t rgba)
{
    return bake_level(rgba >> 24 & 0xFFu) << 24 | bake_level(rgba >> 16 & 0xFFu) << 16 | bake_level(rgba >> 8 & 0xFFu) << 8;
}

static size_t bake_hash(const BakeEntry *k)
{
    uint64_t h = 1469598103934665603ull;
    const uint32_t parts[4] = {k->src, k->prim, k->env, k->kind};
    for (int i = 0; i < 4; i++)
        h = (h ^ parts[i]) * 1099511628211ull;
    return (size_t)(h ^ h >> 29);
}

static bool bake_same(const BakeEntry *a, const BakeEntry *b)
{
    return a->src == b->src && a->prim == b->prim && a->env == b->env && a->kind == b->kind;
}

/* The slot of key k, or of the free slot it would take. Caller holds the lock and the table is not full. */
static size_t bake_find(const BakeEntry *k)
{
    size_t at = bake_hash(k) & (bake_slots - 1);
    while (bake_table[at].used && !bake_same(&bake_table[at], k))
        at = (at + 1) & (bake_slots - 1);
    return at;
}

static void bake_reset_if_cleared(void)
{
    if (bake_epoch != R_RegistryEpoch()) {
        free(bake_table);
        bake_table = NULL;
        bake_slots = bake_used = 0;
        bake_epoch = R_RegistryEpoch();
    }
}

static bool bake_lookup(const BakeEntry *k, R_TextureHandle *out)
{
    bool found = false;
    pthread_mutex_lock(&bake_lock);
    bake_reset_if_cleared();
    if (bake_slots) {
        const size_t at = bake_find(k);
        if (bake_table[at].used) {
            *out = bake_table[at].out;
            found = true;
        }
    }
    pthread_mutex_unlock(&bake_lock);
    return found;
}

static void bake_store(BakeEntry k)
{
    pthread_mutex_lock(&bake_lock);
    if (bake_epoch == R_RegistryEpoch() && k.out != R_TEXTURE_NONE) {
        if ((bake_used + 1) * 2 > bake_slots) {
            const size_t slots = bake_slots ? bake_slots * 2 : 64;
            BakeEntry *old = bake_table, *fresh = calloc(slots, sizeof *fresh);
            if (fresh) {
                const size_t old_slots = bake_slots;
                bake_table = fresh;
                bake_slots = slots;
                for (size_t i = 0; i < old_slots; i++)
                    if (old[i].used)
                        bake_table[bake_find(&old[i])] = old[i];
                free(old);
            }
        }
        if (bake_slots && (bake_used + 1) * 2 <= bake_slots) {
            k.used = true;
            bake_table[bake_find(&k)] = k;
            bake_used++;
        }
    }
    pthread_mutex_unlock(&bake_lock);
}

/* The texture a BAKE_* combiner draws with. BAKE_LERP: rgb is env + (prim - env) * texel with texel alpha preserved
 * so modulate carries primitive alpha in the vertices. BAKE_WHITE: white rgb with the texel alpha. Registered by
 * content and remembered by source and colours. R_TEXTURE_NONE when the source is gone or memory ran out. */
static R_TextureHandle bake_texture(Ex *e, R_TextureHandle src, int kind)
{
    const uint32_t prim = kind == BAKE_LERP ? bake_color(e->prim) : 0u;
    const uint32_t env = kind == BAKE_LERP ? bake_color(e->env) : 0u;
    const BakeEntry key = {src, R_TEXTURE_NONE, prim, env, (uint32_t)kind, false};
    R_TextureHandle known;
    if (bake_lookup(&key, &known))
        return known;
    const R_Texture *t = R_TextureFromHandle(src);
    if (!t || !t->rgba8 || !t->width || !t->height)
        return R_TEXTURE_NONE;
    const size_t texels = (size_t)t->width * t->height;
    uint8_t *px = malloc(texels * 4u);
    if (!px)
        return R_TEXTURE_NONE;
    for (size_t i = 0; i < texels; i++) {
        const uint8_t *in = t->rgba8 + i * 4u;
        uint8_t *o = px + i * 4u;
        if (kind == BAKE_LERP) {
            for (int c = 0; c < 3; c++) {
                const uint32_t p = prim >> (24 - 8 * c) & 0xFFu, v = env >> (24 - 8 * c) & 0xFFu;
                o[c] = (uint8_t)((v * (255u - in[c]) + p * in[c] + 127u) / 255u);
            }
            o[3] = in[3];
        } else {
            o[0] = o[1] = o[2] = 255;
            o[3] = in[3];
        }
    }
    const R_TextureHandle out = R_RegisterTexture(t->width, t->height, px);
    free(px);
    BakeEntry made = key;
    made.out = out;
    bake_store(made);
    return out;
}

/* Closes the open draw: registers its material and stores a clone. */
static bool close_draw(Ex *e, R_TextureHandle texture, uint32_t combiner)
{
    if (!e->open || !e->vertex_count) {
        e->open = false;
        e->vertex_count = 0;
        e->covered_count = 0;
        return true;
    }
    R_MaterialDef def = R_MaterialDefault(texture);
    const bool zbuf = (e->key.geo & GEO_ZBUFFER) != 0;
    def.state.combiner_mode = combiner;
    if (e->key.n64) {
        for (int c = 0; c < 4; c++) {
            def.state.prim_color[c] = (float)(e->key.prim >> (24 - 8 * c) & 0xFFu) / 255.0f;
            def.state.env_color[c] = (float)(e->key.env >> (24 - 8 * c) & 0xFFu) / 255.0f;
        }
        def.state.two_cycle = true;
        uint32_t *sel = def.state.combine;
        /* Cycle 0 rgb TEXEL * SHADE, alpha TEXEL * PRIM. Cycle 1 rgb (ENV - COMBINED) * ENV alpha + COMBINED, alpha passes. */
        sel[R_COMBINE_SLOT(0, 0, 0)] = R_CI_TEXEL;
        sel[R_COMBINE_SLOT(0, 0, 1)] = R_CI_ZERO;
        sel[R_COMBINE_SLOT(0, 0, 2)] = R_CI_SHADE;
        sel[R_COMBINE_SLOT(0, 0, 3)] = R_CI_ZERO;
        sel[R_COMBINE_SLOT(0, 1, 0)] = R_CI_TEXEL;
        sel[R_COMBINE_SLOT(0, 1, 1)] = R_CI_ZERO;
        sel[R_COMBINE_SLOT(0, 1, 2)] = R_CI_PRIM;
        sel[R_COMBINE_SLOT(0, 1, 3)] = R_CI_ZERO;
        sel[R_COMBINE_SLOT(1, 0, 0)] = R_CI_ENV;
        sel[R_COMBINE_SLOT(1, 0, 1)] = R_CI_COMBINED;
        sel[R_COMBINE_SLOT(1, 0, 2)] = R_CI_ENV_ALPHA;
        sel[R_COMBINE_SLOT(1, 0, 3)] = R_CI_COMBINED;
        sel[R_COMBINE_SLOT(1, 1, 0)] = R_CI_ZERO;
        sel[R_COMBINE_SLOT(1, 1, 1)] = R_CI_ZERO;
        sel[R_COMBINE_SLOT(1, 1, 2)] = R_CI_ZERO;
        sel[R_COMBINE_SLOT(1, 1, 3)] = R_CI_COMBINED;
    }
    def.state.depth_test = zbuf && (e->key.other_l & OML_Z_CMP);
    def.state.depth_write = zbuf && writes_depth(e->key.other_l);
    def.state.cull_mode = (e->key.geo & GEO_CULL_BACK) ? R_CULL_BACK : (e->key.geo & GEO_CULL_FRONT) ? R_CULL_FRONT : R_CULL_NONE;
    def.state.blend_mode = (e->key.other_l & OML_FORCE_BL) ? R_BLEND_ALPHA : R_BLEND_NONE;
    def.state.alpha_compare = (e->key.other_l & 3u) == 1u ? R_ALPHA_COMPARE_THRESHOLD : R_ALPHA_COMPARE_NONE;
    def.state.alpha_cutoff = 0.5f;
    def.state.sampler.filter = (e->key.other_h >> 12 & 3u) ? R_FILTER_LINEAR : R_FILTER_NEAREST;
    def.state.sampler.wrap_u = wrap_of(e->key.tile_w1 >> 8 & 3u, e->key.tile_w1 >> 4 & 0xFu);
    def.state.sampler.wrap_v = wrap_of(e->key.tile_w1 >> 18 & 3u, e->key.tile_w1 >> 14 & 0xFu);
    const R_MaterialHandle material = R_RegisterMaterial(&def);
    bool ok = material != R_MATERIAL_NONE;
    if (ok) {
        R_NativeDraw d;
        R_NativeDrawInit(&d);
        memcpy(d.model, e->key.model, sizeof d.model);
        memcpy(d.projection, e->key.projection, sizeof d.projection);
        if (e->open_moved) {
            d.model_factors = e->open_mf;
            d.model_factor_count = e->open_mn;
            d.projection_factors = e->open_pf;
            d.projection_factor_count = e->open_pn;
        }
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
        d.weapon = e->key.weapon;
        if (e->key.geo & GEO_LIGHTING) {
            d.normals = (const float(*)[3])e->normals;
            d.lit = true;
            /* The held weapon is shaded by every light of the frame, the viewmodel lights too (muzzle flash and the fill
             * that keeps it from turning black), and the rest of the scene by the world lights only. */
            d.weapon_pass = e->key.weapon;
        } else if (def.state.depth_test && def.state.depth_write) {
            /* Arena geometry carries its lighting in the vertex colours with F3DEX2 lighting off, so it has no normals.
             * A draw that tests and writes depth is solid world geometry: the build derives normals and the frame's
             * dynamic lights fall on it. Transparent particles and skyboxes do not write depth and stay as they are. */
            d.world_lit = true;
        }
        if (e->key.viewport_on) {
            d.ref_width = (float)(screen_w(e) * 4u);
            d.ref_height = (float)(screen_h(e) * 4u);
            d.viewport.x = (float)e->key.vx;
            d.viewport.y = (float)e->key.vy;
            d.viewport.width = (float)e->key.vw;
            d.viewport.height = (float)e->key.vh;
            d.viewport.min_depth = 0.0f;
            d.viewport.max_depth = 1.0f;
            d.viewport.enabled = true;
        }
        if (e->key.scissor_on) {
            /* The N64 scissor is in quarter pixels of the guest screen (320 by 240 unless the caller names another size).
             * The draw keeps it in that design space and the backend scales it to the surface, so the clip is the same
             * at any resolution. */
            d.ref_width = (float)(screen_w(e) * 4u);
            d.ref_height = (float)(screen_h(e) * 4u);
            d.scissor.x = (int32_t)e->key.sx0;
            d.scissor.y = (int32_t)e->key.sy0;
            d.scissor.width = e->key.sx1 - e->key.sx0;
            d.scissor.height = e->key.sy1 - e->key.sy0;
            d.scissor.enabled = true;
        }
        /* A fade draw has a second pass over the same triangles: the fade colour at the fade factor, blended over the first
         * pass. It tests depth at equal depth and writes none. */
        R_NativeDraw overlay = d;
        bool has_overlay = false;
        if (e->key.fade_rgba) {
            R_MaterialDef odef = def;
            odef.texture = e->key.fade_texture;
            odef.state.combiner_mode = e->key.fade_texture == R_TEXTURE_NONE ? R_COMBINER_UNTEXTURED : R_COMBINER_MODULATE;
            odef.state.depth_write = false;
            odef.state.blend_mode = R_BLEND_ADDITIVE;
            overlay.material = R_RegisterMaterial(&odef);
            overlay.vertices = e->ov_vertices;
            overlay.normals = NULL;
            overlay.lit = false;
            overlay.world_lit = false;
            has_overlay = overlay.material != R_MATERIAL_NONE;
            ok = has_overlay;
        }
        if (ok && e->rw) {
            /* The first covered command becomes the tag of the draw, the others no-ops. A draw the store refuses leaves
             * its commands to the guest. A fade draw has two tags, so its first command calls a list that holds both. */
            uintptr_t *pair = has_overlay && e->covered_count ? e->rw->alloc(e->rw->user, 6 * sizeof *pair) : NULL;
            const uint64_t id = e->covered_count ? e->rw->submit(e->rw->user, &d) : 0;
            if (id && has_overlay && pair) {
                const uint64_t over = e->rw->submit(e->rw->user, &overlay);
                pair[0] = N64C_DL_MARKER;
                pair[1] = (uintptr_t)(N64C_DL_DRAW_BITS | (id & N64C_DL_DRAW_ID_MAX));
                if (over) {
                    pair[2] = N64C_DL_MARKER;
                    pair[3] = (uintptr_t)(N64C_DL_DRAW_BITS | (over & N64C_DL_DRAW_ID_MAX));
                    pair[4] = (uintptr_t)OP_ENDDL << 24;
                    pair[5] = 0;
                } else {
                    pair[2] = (uintptr_t)OP_ENDDL << 24;
                    pair[3] = 0;
                }
                e->covered[0][0] = (uintptr_t)OP_DL << 24;
                e->covered[0][1] = (uintptr_t)pair;
                for (size_t k = 1; k < e->covered_count; k++) {
                    e->covered[k][0] = (uintptr_t)OP_NOOP << 24;
                    e->covered[k][1] = 0;
                }
                e->rstats->draws += over ? 2u : 1u;
                e->rstats->covered += e->covered_count;
            } else if (id) {
                e->covered[0][0] = N64C_DL_MARKER;
                e->covered[0][1] = (uintptr_t)(N64C_DL_DRAW_BITS | (id & N64C_DL_DRAW_ID_MAX));
                for (size_t k = 1; k < e->covered_count; k++) {
                    e->covered[k][0] = (uintptr_t)OP_NOOP << 24;
                    e->covered[k][1] = 0;
                }
                e->rstats->draws++;
                e->rstats->covered += e->covered_count;
            } else {
                e->rstats->kept += e->covered_count;
            }
        } else if (ok) {
            for (int pass = 0; pass < (has_overlay ? 2 : 1) && ok; pass++) {
                R_NativeDraw *copy = R_NativeDrawClone(pass ? &overlay : &d);
                R_NativeDraw **grown = copy ? realloc(e->out->draws, (e->out->count + 1) * sizeof *grown) : NULL;
                if (grown) {
                    e->out->draws = grown;
                    grown[e->out->count++] = copy;
                } else {
                    R_NativeDrawFree(copy);
                    ok = false;
                }
            }
        }
    }
    e->open = false;
    e->vertex_count = 0;
    e->covered_count = 0;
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

/* The scale a G_SETTILE shift (4 bits) puts on a texture coordinate, applied before the tile origin is taken off: 0 to 10
 * shift right by that many places, 11 to 15 shift left by 16 minus the value. Always a power of two, so exact in a float,
 * and a pure ratio of coordinates, so frame rate and resolution never enter. */
static float shift_scale(uint32_t shift)
{
    return shift <= 10u ? 1.0f / (float)(1u << shift) : (float)(1u << (16u - shift));
}

static bool triangle(Ex *e, const uint32_t pick[3], uint32_t *op_out)
{
    Combiner comb;
    const uint32_t ref_w = screen_w(e) * 4u, ref_h = screen_h(e) * 4u; /* the design space, in quarter pixels */
    uint32_t sx0 = 0, sy0 = 0, sx1 = 0, sy1 = 0, scissor_on = 0;
    if (e->scissor_set) {
        sx0 = e->scissor_w0 >> 12 & 0xFFFu;
        sy0 = e->scissor_w0 & 0xFFFu;
        sx1 = e->scissor_w1 >> 12 & 0xFFFu;
        sy1 = e->scissor_w1 & 0xFFFu;
        if (sx1 <= sx0 || sy1 <= sy0)
            return true; /* nothing can land inside an empty scissor */
        /* A scissor that covers the whole screen is no scissor, so a wide picture is not clipped to four by three. */
        scissor_on = !(sx0 == 0 && sy0 == 0 && sx1 >= ref_w && sy1 >= ref_h);
        if (!scissor_on)
            sx0 = sy0 = sx1 = sy1 = 0;
    }
    /* The viewport box, in the same quarter pixel design space as the scissor. The y scale may be negative (the matrix
     * flips). The depth scale and translate are not read: the interpreter takes depth from the clip space and the real
     * lists use scale 1023 and translate 0. A box over the whole screen is no viewport. */
    uint32_t viewport_on = 0;
    int32_t vx = 0, vy = 0;
    uint32_t vw = 0, vh = 0;
    if (e->viewport_set) {
        const int32_t sx = e->vp[0] < 0 ? -e->vp[0] : e->vp[0], sy = e->vp[1] < 0 ? -e->vp[1] : e->vp[1];
        if (sx <= 0 || sy <= 0) {
            e->detail = 8u; /* a viewport that is not the plain scale and translate the native draw takes */
            e->bad_viewport_known = true;
            for (int c = 0; c < 8; c++)
                e->bad_viewport[c] = (int16_t)e->vp[c];
            *op_out = OP_REFUSED_STATE;
            return false;
        }
        vx = e->vp[4] - sx;
        vy = e->vp[5] - sy;
        vw = (uint32_t)(2 * sx);
        vh = (uint32_t)(2 * sy);
        viewport_on = !(vx == 0 && vy == 0 && vw == ref_w && vh == ref_h);
        if (!viewport_on)
            vx = vy = 0, vw = vh = 0;
    }
    /* Fog: the blender's first source is the fog colour (G_BL_CLR_FOG) and the vertex alpha is the factor, which is
     * the RSP's fog factor under G_FOG. A fog geometry bit without that blender, or the blend colour as the source, is
     * a state the native draw does not have. */
    const uint32_t blend_source = e->other_l >> 30;
    const bool geo_fog = (e->geo & GEO_FOG) != 0;
    /* Why a state is refused is counted for the rewrite's report: 1 texture generation, 2 a combiner not modelled,
     * 3 no projection yet, 4 no modelview yet, 5 the blend colour as the blender source, 6 fog without the fog blender. */
    /* Each vertex is in the object space of the modelview it loaded under (Slot.snap). The three of a triangle usually
     * share one, and then the draw is batched under it with its interpolation factors. A skinned joint joins vertices of
     * two bones: those triangles take every vertex through its own modelview into the shared view space and draw under
     * an identity model, so no bone's matrix tears the others. */
    const MvSnap *sn[3];
    bool mv_ok = true;
    for (int k = 0; k < 3; k++) {
        sn[k] = &e->snaps[e->slots[pick[k] & 31u].snap];
        mv_ok = mv_ok && sn[k]->known;
    }
    const bool skinned = sn[1] != sn[0] || sn[2] != sn[0];
    e->detail = !combiner_of(e, &comb)                          ? 2u
                : !e->proj_known                                ? 3u
                : !mv_ok                                        ? 4u
                : blend_source == 2u                            ? 5u
                : (comb.fade && blend_source == 3u)             ? 2u /* the fade pass would fight the fog factor in alpha */
                                                                : 0u;
    if (e->detail) {
        if (e->detail == 2u) {
            e->bad_combine_w0 = e->combine_w0;
            e->bad_combine_w1 = e->combine_w1;
        }
        *op_out = OP_REFUSED_STATE;
        return false;
    }
    /* Under G_FOG the RSP puts the fog factor in the vertex alpha. It matters when the blender mixes toward the fog colour,
     * or when the combiner reads the shade alpha. A fog bit with another blender and a combiner that does not read shade
     * alpha leaves the factor unused, and the triangle draws as if unfogged (quirk of old N64 lists, carried for parity:
     * many lists leave the bit set across blenders). */
    /* A surface that blends with the frame (the force blend bit) takes its translucency from the combiner alpha in the
     * second blender cycle. The vertex factor fog consumes the vertex alpha and draws the surface opaque, which turned
     * the Map 26 energy field into a solid cube. That surface keeps its combiner alpha and the fog colour is mixed into
     * its vertex colour on the CPU (fog_premix), so it is still fogged and stays translucent. */
    const bool alpha_reads_shade =
        comb.alpha_src == SRC_SHADE || comb.alpha_src == SRC_PRIM_SHADE || comb.alpha_src == SRC_ENV_SHADE;
    const bool fog_premix = geo_fog && blend_source == 3u && (e->other_l & OML_FORCE_BL);
    const bool fog_alpha = geo_fog && ((blend_source == 3u && !fog_premix) || alpha_reads_shade);
    if (fog_alpha || fog_premix)
        for (int k = 0; k < 3; k++)
            if (!e->slots[pick[k] & 31u].fog_known) {
                e->detail = 7u; /* fog with a vertex loaded before the matrices were known */
                *op_out = OP_REFUSED_STATE;
                return false;
            }
    /* Texture generation only acts under lighting, as in the interpreter. */
    const bool texgen = (e->geo & GEO_TEXGEN) && (e->geo & GEO_LIGHTING);
    if (e->geo & GEO_LIGHTING) {
        for (int k = 0; k < 3; k++) {
            if (!e->slots[pick[k] & 31u].has_normal) {
                e->detail = 7u; /* lighting with a vertex that was loaded unlit */
                *op_out = OP_REFUSED_STATE;
                return false;
            }
            if (texgen && !e->slots[pick[k] & 31u].has_texgen) {
                e->detail = 1u; /* texture generation with a vertex loaded without it, or without look at vectors */
                *op_out = OP_REFUSED_STATE;
                return false;
            }
        }
    }
    const uint32_t combiner = comb.mode;
    const bool textured = comb.mode != R_COMBINER_UNTEXTURED;
    R_TextureHandle texture = R_TEXTURE_NONE, fade_texture = R_TEXTURE_NONE;
    uint32_t tex_w = 1, tex_h = 1;
    float uls = 0.0f, ult = 0.0f, shift_s = 1.0f, shift_t = 1.0f;
    const uint32_t tile = e->tex_tile & 7u;
    if (textured) {
        const Load *load = render_load(e, tile);
        if (!load || !e->hooks || !e->hooks->resolve_texture) {
            e->detail = !load ? 11u : 12u; /* 11 no load into the tile's tmem, 12 no texture hook */
            *op_out = OP_REFUSED_SHIFT;
            return false;
        }
        N64cExtractTex tex = {e->tile_w0[tile], e->tile_w1[tile], e->size_w0[tile], e->size_w1[tile], load->w0, load->w1,
                              load->timg_w0, load->timg_ptr, e->tlut_w0, e->tlut_ptr, e->tlut_w1, e->tlut_tmem, e->other_h, 0, {0}, {0}};
        uint32_t lerp_hi = 0, lerp_lo = 0;
        if (comb.lerp) {
            lerp_hi = (comb.lerp_hi == SRC_PRIM ? e->prim : e->env) >> 8 & 0xFFFFFFu;
            lerp_lo = (comb.lerp_lo == SRC_PRIM ? e->prim : e->env) >> 8 & 0xFFFFFFu;
            tex.lerp = 1;
            for (int c = 0; c < 3; c++) {
                tex.lerp_hi[c] = (uint8_t)(lerp_hi >> (16 - 8 * c));
                tex.lerp_lo[c] = (uint8_t)(lerp_lo >> (16 - 8 * c));
            }
        }
        if (e->tex_cached && e->tex_cached_tile == tile && e->tex_cached_lerp == comb.lerp &&
            (!comb.lerp || (e->tex_cached_hi == lerp_hi && e->tex_cached_lo == lerp_lo))) {
            texture = e->tex_cached_handle;
            tex_w = e->tex_cached_w;
            tex_h = e->tex_cached_h;
        } else {
            texture = e->hooks->resolve_texture(e->hooks->user, &tex, &tex_w, &tex_h);
            if (texture == R_TEXTURE_NONE || !tex_w || !tex_h) {
                e->detail = 13u; /* the resolver could not decode the texture */
                *op_out = OP_REFUSED_TEXTURE;
                return false;
            }
            e->tex_cached = true;
            e->tex_cached_tile = tile;
            e->tex_cached_handle = texture;
            e->tex_cached_lerp = comb.lerp;
            e->tex_cached_hi = lerp_hi;
            e->tex_cached_lo = lerp_lo;
            e->tex_cached_w = tex_w;
            e->tex_cached_h = tex_h;
        }
        if (comb.fade) { /* the overlay shows the source image's shape (its alpha) in the fade colour */
            fade_texture = bake_texture(e, texture, BAKE_WHITE);
            if (fade_texture == R_TEXTURE_NONE) {
                *op_out = OP_REFUSED_TEXTURE;
                return false;
            }
        }
        if (comb.bake != BAKE_NONE) {
            texture = bake_texture(e, texture, comb.bake);
            if (texture == R_TEXTURE_NONE) {
                *op_out = OP_REFUSED_TEXTURE;
                return false;
            }
        }
        uls = (float)(e->size_w0[tile] >> 12 & 0xFFFu) / 4.0f;
        ult = (float)(e->size_w0[tile] & 0xFFFu) / 4.0f;
        shift_s = shift_scale(e->tile_w1[tile] & 0xFu);
        shift_t = shift_scale(e->tile_w1[tile] >> 10 & 0xFu);
    }
    Key key;
    memset(&key, 0, sizeof key);
    key.geo = e->geo & (GEO_ZBUFFER | GEO_CULL_FRONT | GEO_CULL_BACK | GEO_LIGHTING);
    key.viewport_on = viewport_on;
    key.vx = vx;
    key.vy = vy;
    key.vw = vw;
    key.vh = vh;
    key.scissor_on = scissor_on;
    key.sx0 = sx0;
    key.sy0 = sy0;
    key.sx1 = sx1;
    key.sy1 = sy1;
    key.other_l = e->other_l & (OML_Z_CMP | OML_Z_UPD | OML_ZMODE | OML_FORCE_BL | 3u);
    key.other_h = e->other_h & (3u << 12);
    key.combiner = combiner;
    key.n64 = comb.n64;
    if (comb.n64) {
        key.prim = e->prim;
        key.env = e->env;
    }
    key.texture = texture;
    key.tile_w1 = textured ? e->tile_w1[tile] : 0;
    if (comb.fade) {
        key.fade_rgba = comb.fade_rgba;
        key.fade_texture = fade_texture;
    }
    key.fog = blend_source == 3u && !fog_premix;
    if (key.fog)
        for (int c = 0; c < 3; c++)
            key.fog_color[c] = (float)e->fog_rgba[c] / 255.0f;
    /* The N64 multiplies a row vector, so the row major arrays are the column major matrices of the native draw. */
    static const FactorList no_factors = {0};
    key.weapon = e->weapon;
    if (skinned) {
        for (int c = 0; c < 4; c++)
            key.model[c * 4 + c] = 1.0f;
    } else {
        memcpy(key.model, sn[0]->m, sizeof key.model);
    }
    memcpy(key.projection, e->proj, sizeof key.projection);
    const FactorList *model_list = skinned ? &no_factors : &sn[0]->f;
    const bool tracked_moved = fl_moved(model_list) || fl_moved(&e->projf);
    if (tracked_moved) {
        key.model_factors = fl_hash(model_list, 1469598103934665603ull);
        key.projection_factors = fl_hash(&e->projf, 1469598103934665603ull);
    }
    if (e->open && memcmp(&key, &e->key, sizeof key) != 0 && !close_draw(e, e->key.texture, e->key.combiner)) {
        e->detail = 9u; /* the draw before it could not be stored */
        *op_out = OP_REFUSED_STATE;
        return false;
    }
    if (!e->open) {
        /* The factors the draw is built from are kept with it: the lists change as the list's own matrix commands run. */
        /* The copies live in two buffers that are kept from draw to draw and only grow. */
        if (tracked_moved) {
            if (!grow(&e->open_mf, &e->open_mf_capacity, model_list->n, sizeof *e->open_mf) ||
                !grow(&e->open_pf, &e->open_pf_capacity, e->projf.n, sizeof *e->open_pf)) {
                e->detail = 10u; /* memory ran out */
                *op_out = OP_REFUSED_STATE;
                return false;
            }
            if (model_list->n)
                memcpy(e->open_mf, model_list->f, model_list->n * sizeof *e->open_mf);
            if (e->projf.n)
                memcpy(e->open_pf, e->projf.f, e->projf.n * sizeof *e->open_pf);
        }
        e->open_mn = tracked_moved ? model_list->n : 0;
        e->open_pn = tracked_moved ? e->projf.n : 0;
        e->open_moved = tracked_moved;
        e->key = key;
        e->open = true;
    }
    if (!grow((void **)&e->vertices, &e->vertex_capacity, e->vertex_count + 3, sizeof *e->vertices) ||
        !grow((void **)&e->indices, &e->index_capacity, e->vertex_count + 3, sizeof *e->indices) ||
        !grow((void **)&e->normals, &e->normal_capacity, e->vertex_count + 3, sizeof *e->normals) ||
        (comb.fade && !grow((void **)&e->ov_vertices, &e->ov_capacity, e->vertex_count + 3, sizeof *e->ov_vertices))) {
        e->detail = 10u; /* memory ran out */
        *op_out = OP_REFUSED_STATE;
        return false;
    }
    for (int k = 0; k < 3; k++) {
        const Slot *s = &e->slots[pick[k] & 31u];
        R_Vertex *v = &e->vertices[e->vertex_count];
        float nrm[3] = {s->normal[0], s->normal[1], s->normal[2]};
        if (skinned) {
            /* Row vectors, as the RSP multiplies: the position takes the whole matrix, the normal its rotation and is cut
             * back to unit length (a bone may scale). */
            const MvSnap *own = &e->snaps[s->snap];
            for (int c = 0; c < 3; c++) {
                v->position[c] = (float)s->pos[0] * own->m[0][c] + (float)s->pos[1] * own->m[1][c] +
                                 (float)s->pos[2] * own->m[2][c] + own->m[3][c];
                nrm[c] = s->normal[0] * own->m[0][c] + s->normal[1] * own->m[1][c] + s->normal[2] * own->m[2][c];
            }
            const float len = sqrtf(nrm[0] * nrm[0] + nrm[1] * nrm[1] + nrm[2] * nrm[2]);
            const float inv = (len > 0.0f ? 1.0f : 0.0f) / (len > 0.0f ? len : 1.0f);
            for (int c = 0; c < 3; c++)
                nrm[c] = nrm[c] * inv;
        } else {
            v->position[0] = s->pos[0];
            v->position[1] = s->pos[1];
            v->position[2] = s->pos[2];
        }
        for (int c = 0; c < 3; c++)
            v->color[c] = src_value(e, comb.rgb_src, s->rgba[c], c);
        v->color[3] = src_value(e, comb.alpha_src, s->rgba[3], 3) * src_value(e, comb.alpha_mul, s->rgba[3], 3);
        /* Fog still needs the vertex alpha factor, so the alpha channel carries it. A lit vertex keeps its lit rgb. */
        if (fog_alpha)
            v->color[3] = (float)s->fog / 255.0f;
        if (fog_premix) {
            const float f = (float)s->fog / 255.0f;
            for (int c = 0; c < 3; c++)
                v->color[c] = v->color[c] * (1.0f - f) + (float)e->fog_rgba[c] / 255.0f * f;
        }
        for (int c = 0; c < 3; c++)
            e->normals[e->vertex_count][c] = nrm[c];
        /* Quirk (old N64 and Fast3D emulation, carried for parity): the interpreter adds half a texel to the coordinates
         * of a triangle whose list asks for a linear filter. */
        const float half = (key.other_h >> 12 & 3u) ? 0.5f : 0.0f;
        /* Generated and loaded coordinates both carry the texture scale already, in the s10.5 units of a vertex. */
        const float st_s = texgen ? (float)s->tg_s : s->st[0], st_t = texgen ? (float)s->tg_t : s->st[1];
        v->uv[0] = (st_s / ST_TEXEL_UNITS * shift_s - uls + half) / (float)tex_w;
        v->uv[1] = (st_t / ST_TEXEL_UNITS * shift_t - ult + half) / (float)tex_h;
        if (comb.fade) {
            /* (CONST - C) * a + C is C * (1 - a) + CONST * a. The first pass draws C scaled by 1 - a. The overlay adds the
             * constant at weight a, times the vertex alpha when the blender is on, since the blender then weighs the
             * whole result by that alpha. Added over the first pass, at equal depth, it is the exact sum. */
            const float a = (float)(comb.fade_rgba & 0xFFu) / 255.0f;
            R_Vertex *o = &e->ov_vertices[e->vertex_count];
            *o = *v;
            for (int c = 0; c < 3; c++) {
                o->color[c] = (float)(comb.fade_rgba >> (24 - 8 * c) & 0xFFu) / 255.0f;
                v->color[c] *= 1.0f - a;
            }
            o->color[3] = (e->other_l & OML_FORCE_BL) ? a * v->color[3] : a;
        }
        e->indices[e->vertex_count] = (uint32_t)e->vertex_count;
        e->vertex_count++;
        e->appended++;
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

/* A writable copy of the list at src, up to its end (a G_ENDDL or a branch). */
static uintptr_t *copy_list(Ex *e, const uintptr_t *src)
{
    size_t n = 0;
    for (;; n++) {
        const uint32_t op = (uint32_t)(src[n * 2] >> 24) & 0xFFu;
        if (op == OP_ENDDL || (op == OP_DL && (src[n * 2] >> 16 & 1u))) {
            n++;
            break;
        }
    }
    uintptr_t *dst = e->rw->alloc(e->rw->user, n * 2 * sizeof *dst);
    if (dst)
        memcpy(dst, src, n * 2 * sizeof *dst);
    return dst;
}

/* Ends the open draw so what follows draws after it: a command that draws or changes the target between native draws. */
static void flush(Ex *e)
{
    if (e->open)
        (void)close_draw(e, e->key.texture, e->key.combiner);
}

/* The command is a tag the game wrote (a fill, a texture rectangle, a sky fan, a flare) and not a G_SETTIMG. */
static bool is_marker(uint32_t w0, uintptr_t w1)
{
    return sizeof(uintptr_t) >= 8 && w0 == 0xFD000000u && (uint64_t)w1 >> 61 != 0;
}

/* Commands that draw somewhere else or change where drawing goes and leave what the 3D draws depend on alone. */
static bool draws_elsewhere(uint32_t op)
{
    switch (op) {
    case 0xE1: case 0xF1: /* the halves of a texture rectangle or a branch */
    case 0xE4: case 0xE5: /* texture rectangles */
    case 0xF6:            /* fill rectangle */
    case 0xFF: case 0xFE: /* colour and depth images */
    case 0x21: case 0x22: /* the interpreter's frame buffer set and reset */
        return true;
    default:
        return false;
    }
}

static bool extract(const uintptr_t *pairs, size_t count, const N64cExtractHooks *hooks, N64cExtractMesh *mesh,
                    uint32_t *unsupported_op, const N64cExtractRewrite *rw, N64cRewriteStats *rstats,
                    const uintptr_t **new_root)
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
    e->rw = rw;
    e->rstats = rstats;
    uint32_t op = 0;
    bool ok = grow((void **)&e->mv, &e->mv_capacity, 1, sizeof *e->mv);
    if (ok) {
        e->mv_known = calloc(e->mv_capacity, sizeof *e->mv_known);
        e->mvf = calloc(e->mv_capacity, sizeof *e->mvf);
        ok = e->mv_known != NULL && e->mvf != NULL;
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
    if (e->rw) { /* every list the walk enters is a copy it may patch */
        uintptr_t *root_copy = ok ? copy_list(e, pairs) : NULL;
        ok = root_copy != NULL;
        if (new_root)
            *new_root = root_copy;
        cur = root_copy;
        cur_count = SIZE_MAX;
    }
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
            if (e->rw) {
                /* Each call walks a copy of its own, so the covering of one call does not reach another call of the same
                 * list. Without memory for the copy the call stays as the guest wrote it and covering stops. */
                uintptr_t *callee_copy = copy_list(e, callee);
                if (!callee_copy) {
                    ok = false;
                    break;
                }
                ((uintptr_t *)cur)[i * 2 + 1] = (uintptr_t)callee_copy;
                callee = callee_copy;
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
        case OP_SETFILLCOLOR: case OP_SETBLENDCOLOR:
            break;
        case OP_SETSCISSOR:
            e->scissor_set = true;
            e->scissor_w0 = w0;
            e->scissor_w1 = w1;
            break;
        case OP_SETPRIMCOLOR:
            e->prim = w1;
            break;
        case OP_SETENVCOLOR:
            e->env = w1;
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
            } else if (index == 0x02u && (w0 & 0xFFFFu) == 0u) { /* G_MW_NUMLIGHT */
                e->num_lights = w1 / 24u;
                e->num_lights_set = true;
            } else if (index != 0x06u && index != 0x0Eu && index != 0x02u && index != 0x04u) {
                /* a segment, perspnorm, and the clip ratio (G_MW_CLIP), which only moves the RSP's guard band: the native
                 * pipeline clips on its own */
                ok = false;
            }
            break;
        }
        case OP_MOVEMEM: {
            const uint32_t ofs = (w0 >> 8 & 0xFFu) * 8u;
            const unsigned char *rec = (const unsigned char *)cur[i * 2 + 1];
            if ((w0 & 0xFFu) == 0x08u && rec && ofs == 0u) { /* G_MV_VIEWPORT */
                memcpy(e->vp, rec, sizeof e->vp);
                e->viewport_set = true;
                break;
            }
            /* The lights of a real list, indexed as the interpreter does with whole number division by 24: offsets below 48
             * are the two look at vectors (X then Y), then light n counted from zero sits at offset / 24 - 2 and the ambient
             * light is the one after the last directional light. A live list with one light sent offsets 0, 24, 48 and
             * 72, and a late light came at 112, which this division files under light 2. */
            if ((w0 & 0xFFu) != 0x0Au) {
                op = OP_REFUSED_STATE;
                ok = false;
                break;
            }
            if (!rec) {
                /* A light whose record the translator could not resolve (an unset segment, as in the fallout list word
                 * 0xDC080E0A): its data is unknown, so the light is forgotten. Unlit lists never read it, and a lit vertex
                 * load refuses by state because the light is not set. */
                if (ofs < 48u)
                    e->lookat[ofs / 24u].set = false;
                else if (ofs / 24u - 2u < e->light_count)
                    e->lights[ofs / 24u - 2u].set = false;
                break;
            }
            if (ofs < 48u) {
                Light *look = &e->lookat[ofs / 24u];
                memcpy(look->dir, rec + 8, 3);
                look->set = true;
                break;
            }
            const size_t slot = ofs / 24u - 2u;
            ok = grow((void **)&e->lights, &e->light_capacity, slot + 1, sizeof *e->lights);
            if (ok) {
                if (slot >= e->light_count)
                    memset(e->lights + e->light_count, 0, (slot + 1 - e->light_count) * sizeof *e->lights);
                Light *l = &e->lights[slot];
                memcpy(l->color, rec, 3);
                memcpy(l->dir, rec + 8, 3);
                l->set = true;
                if (slot >= e->light_count)
                    e->light_count = slot + 1;
            }
            break;
        }
        case OP_VTX: {
            const uint32_t n = w0 >> 12 & 0xFFu, end = w0 >> 1 & 0x7Fu;
            const unsigned char *rec = (const unsigned char *)cur[i * 2 + 1];
            uint32_t snap = 0;
            if (!rec || n > end || end > 32u || !snap_current(e, &snap)) {
                ok = false;
                break;
            }
            for (uint32_t k = 0; k < n; k++) {
                int16_t f[8];
                Slot *s = &e->slots[end - n + k];
                s->snap = snap;
                memcpy(f, rec + k * 16, sizeof f);
                s->pos[0] = f[0];
                s->pos[1] = f[1];
                s->pos[2] = f[2];
                s->st[0] = n64c_extract_scaled_st(f[4], e->tex_scale_s);
                s->st[1] = n64c_extract_scaled_st(f[5], e->tex_scale_t);
                memcpy(s->rgba, rec + k * 16 + 12, 4);
                s->has_normal = false;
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
                if (e->geo & GEO_LIGHTING) {
                    /* Under lighting the colour bytes are the normal: signed, with alpha kept. */
                    int8_t n8[3];
                    memcpy(n8, rec + k * 16 + 12, 3);
                    if (!light_vertex(e, s, n8)) {
                        op = OP_REFUSED_STATE;
                        ok = false;
                        break;
                    }
                }
            }
            break;
        }
        case OP_MODIFYVTX: {
            /* The walker keeps one G_MODIFYVTX in the list: the texture coordinates a native vertex takes after its
             * reload (G_MWO_POINT_ST 0x14, the slot times two in the low half, s then t in the operand). The walker
             * turns the position and colour forms into vertex loads, so any other form here is not modelled. */
            const uint32_t slot = (w0 & 0xFFFFu) / 2u;
            if ((w0 >> 16 & 0xFFu) != 0x14u || slot >= 32u) {
                ok = false;
                break;
            }
            /* The walker keeps one ahead of a reload too, for a slot this list has not loaded yet. No triangle can use a
             * slot that is not loaded, and a load replaces the coordinates, so there is nothing to take. */
            if (!e->slots[slot].loaded)
                break;
            /* G_MWO_POINT_ST writes the coordinates the transform would have made, so they are already scaled. */
            e->slots[slot].st[0] = (float)(int16_t)(w1 >> 16);
            e->slots[slot].st[1] = (float)(int16_t)(w1 & 0xFFFFu);
            break;
        }
        case OP_TRI1:
        case OP_TRI2:
        case OP_QUAD: {
            const uint32_t a[3] = {(w0 >> 16 & 0xFFu) / 2, (w0 >> 8 & 0xFFu) / 2, (w0 & 0xFFu) / 2};
            const uint32_t b[3] = {(w1 >> 16 & 0xFFu) / 2, (w1 >> 8 & 0xFFu) / 2, (w1 & 0xFFu) / 2};
            if (e->rw) {
                /* Cover the command when every triangle of it is modelled, else leave it to the guest after the native
                 * draw that precedes it. A second triangle that is refused takes the first back out of the run. */
                const uint32_t kind = op;
                uint32_t why = 0;
                bool good = !e->poisoned && loaded(e, a) && (kind == OP_TRI1 || loaded(e, b));
                const size_t before = e->appended;
                if (good)
                    good = triangle(e, a, &why);
                const bool added_a = e->appended != before;
                if (good && kind != OP_TRI1) {
                    good = triangle(e, b, &why);
                    if (!good && added_a)
                        e->vertex_count -= 3;
                }
                if (good) {
                    if (e->open && e->covered_count == e->covered_capacity) {
                        const size_t grown = e->covered_capacity ? e->covered_capacity * 2 : 64;
                        uintptr_t **bigger = realloc(e->covered, grown * sizeof *bigger);
                        if (!bigger) { /* no room to note it: the run ends and the command stays guest */
                            e->vertex_count -= e->appended - before;
                            good = false;
                        } else {
                            e->covered = bigger;
                            e->covered_capacity = grown;
                        }
                    }
                    if (good && e->open)
                        e->covered[e->covered_count++] = (uintptr_t *)&cur[i * 2];
                }
                if (!good) {
                    e->rstats->kept++;
                    if (e->poisoned)
                        e->rstats->kept_detail[15]++; /* kept because an earlier command stopped the covering */
                    else if (!why)
                        e->rstats->kept_detail[14]++; /* kept because a vertex it names was never loaded */
                    else if (why != OP_REFUSED_STATE && e->detail >= 11u && e->detail <= 13u)
                        e->rstats->kept_detail[e->detail]++;
                    if (why && !e->rstats->first_kept_state)
                        e->rstats->first_kept_state = why;
                    if (why == OP_REFUSED_STATE && e->detail == 2u && e->rw->combiner_refused)
                        e->rw->combiner_refused(e->rw->user, e->bad_combine_w0, e->bad_combine_w1);
                    if (why == OP_REFUSED_STATE && e->detail < 16u) {
                        e->rstats->kept_detail[e->detail]++;
                        if (e->detail == 8u && e->bad_viewport_known && !e->rstats->bad_viewport_known) {
                            memcpy(e->rstats->bad_viewport, e->bad_viewport, sizeof e->bad_viewport);
                            e->rstats->bad_viewport_known = true;
                        }
                        if (e->detail == 2u && !e->rstats->bad_combine_w1) {
                            e->rstats->bad_combine_w0 = e->bad_combine_w0;
                            e->rstats->bad_combine_w1 = e->bad_combine_w1;
                        }
                    }
                    flush(e);
                }
                break;
            }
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
            R_NativeInterpFactor factor;
            factor_of(e, (const void *)cur[i * 2 + 1], m, &factor);
            if (params & MTX_PROJECTION) {
                if (params & MTX_LOAD) {
                    memcpy(e->proj, m, sizeof m);
                    e->proj_known = true;
                    ok = fl_set(&e->projf, &factor);
                } else if (e->proj_known) {
                    matrix_mul(e->proj, m, e->proj);
                    ok = fl_prepend(&e->projf, &factor);
                } else
                    ok = false;
                break;
            }
            e->snap_valid = false; /* the top of the stack is about to change */
            if (params & MTX_PUSH) {
                const size_t old_capacity = e->mv_capacity;
                ok = grow((void **)&e->mv, &e->mv_capacity, e->mv_count + 1, sizeof *e->mv);
                if (ok) {
                    bool *known = realloc(e->mv_known, e->mv_capacity * sizeof *known);
                    FactorList *lists = known ? realloc(e->mvf, e->mv_capacity * sizeof *lists) : NULL;
                    ok = known != NULL && lists != NULL;
                    if (known)
                        e->mv_known = known;
                    if (lists)
                        e->mvf = lists;
                    if (ok) {
                        /* Only the entries the growth added start empty: the ones a pop left keep their buffers. */
                        memset(e->mvf + old_capacity, 0, (e->mv_capacity - old_capacity) * sizeof *e->mvf);
                        memcpy(e->mv[e->mv_count], e->mv[e->mv_count - 1], sizeof(M4));
                        e->mv_known[e->mv_count] = e->mv_known[e->mv_count - 1];
                        ok = fl_copy(&e->mvf[e->mv_count], &e->mvf[e->mv_count - 1]);
                        e->mv_count++;
                    }
                }
                if (!ok)
                    break;
            }
            if (params & MTX_LOAD) {
                memcpy(e->mv[e->mv_count - 1], m, sizeof m);
                e->mv_known[e->mv_count - 1] = true;
                ok = fl_set(&e->mvf[e->mv_count - 1], &factor);
            } else if (e->mv_known[e->mv_count - 1]) {
                matrix_mul(e->mv[e->mv_count - 1], m, e->mv[e->mv_count - 1]);
                ok = fl_prepend(&e->mvf[e->mv_count - 1], &factor);
            } else
                ok = false;
            break;
        }
        case OP_POPMTX: {
            size_t pops = w1 / 64u;
            while (pops-- && e->mv_count > 1)
                e->mv_count--;
            e->snap_valid = false;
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
            if (w0 == 0xFD000000u && ((uint64_t)cur[i * 2 + 1] >> 61) == 0 && cur[i * 2 + 1] < 0x400u) {
                /* A host span marker the translator left in the list (N64C_DL_MARKER and a small payload), not an image: it
                 * names no texture. The weapon span closes the open draw and sets the flag the draws inside it carry. */
                if (cur[i * 2 + 1] == N64C_DL_WEAPON_BEGIN || cur[i * 2 + 1] == N64C_DL_WEAPON_END) {
                    flush(e);
                    e->weapon = cur[i * 2 + 1] == N64C_DL_WEAPON_BEGIN;
                }
                break;
            }
            if (e->rw && is_marker(w0, cur[i * 2 + 1])) { /* a tag the game wrote draws here, after the native draws before it */
                flush(e);
                break;
            }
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
            e->loads[tile] = (Load){w0, w1, e->tile_w0[tile] & 0x1FFu, ++e->load_order, true, e->timg_w0, e->timg_ptr};
            e->tex_cached = false;
            break;
        }
        case OP_LOADTLUT:
            e->tlut_w0 = w0;
            e->tlut_w1 = w1;
            e->tlut_tmem = e->tile_w0[w1 >> 24 & 7u] & 0x1FFu;
            e->tlut_ptr = e->timg_ptr;
            e->tex_cached = false;
            break;
        case 0x34: /* the walker's note that a texture changed */
            e->tex_cached = false;
            break;
        default:
            if (e->rw && draws_elsewhere(op)) {
                flush(e); /* what draws after it draws after the native draws before it */
                break;
            }
            ok = false;
            break;
        }
        if (!ok && e->rw) {
            /* A command the extractor cannot follow may have changed what it tracks, so nothing after it is covered. The
             * root goes on as the guest wrote it, and what is covered so far stays covered. */
            if (e->rstats)
                e->rstats->refusals[op & 0xFFu]++;
            if (!e->poisoned && e->rstats) {
                e->rstats->poisoned = true;
                e->rstats->poison_op = op;
                e->rstats->poison_w0 = w0;
            }
            e->poisoned = true;
            ok = true;
            flush(e);
        }
    }
    if (ok)
        ok = close_draw(e, e->key.texture, e->key.combiner);
    if (!ok) {
        if (unsupported_op)
            *unsupported_op = op;
        n64c_extract_mesh_free(mesh);
    }
    free(e->covered);
    free(calls);
    free(e->ov_vertices);
    free(e->vertices);
    free(e->indices);
    free(e->normals);
    free(e->lights);
    free(e->mv);
    free(e->mv_known);
    for (size_t k = 0; k < e->snap_count; k++)
        free(e->snaps[k].f.f);
    free(e->snaps);
    for (size_t k = 0; k < e->mv_capacity && e->mvf; k++)
        free(e->mvf[k].f);
    free(e->mvf);
    free(e->projf.f);
    free(e->open_mf);
    free(e->open_pf);
    free(e);
    return ok;
}

bool n64c_extract_mesh(const uintptr_t *pairs, size_t count, const N64cExtractHooks *hooks, N64cExtractMesh *mesh,
                       uint32_t *unsupported_op)
{
    return extract(pairs, count, hooks, mesh, unsupported_op, NULL, NULL, NULL);
}

const uintptr_t *n64c_extract_rewrite(const uintptr_t *root, const N64cExtractHooks *hooks, const N64cExtractRewrite *rw,
                                      N64cRewriteStats *stats)
{
    N64cRewriteStats local;
    if (!stats)
        stats = &local;
    *stats = (N64cRewriteStats){0};
    if (!root || !rw || !rw->alloc || !rw->submit)
        return NULL;
    N64cExtractMesh unused;
    const uintptr_t *rewritten = NULL;
    if (!extract(root, SIZE_MAX, hooks, &unused, NULL, rw, stats, &rewritten))
        return NULL;
    return stats->draws ? rewritten : NULL;
}
