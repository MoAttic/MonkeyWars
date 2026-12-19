/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef N64C_TEST_ACTOR_LIST_H
#define N64C_TEST_ACTOR_LIST_H
/* A builder for the display list shape Gobjinst_DrawVisibleCachedActor and the Trials 3D preview write: a viewport, a
 * projection, a lit state with its lights, then one pose matrix per limb pushed, a lit triangle run, and a pop. The
 * batch is a G_DL call into a second list, as Geometry_BeginModelBatch and Geometry_FlushModelBatch make it. The same
 * list feeds n64c_extract_mesh now and the run rewrite (n64c_extract_rewrite) once the hookup lands, so one fixture
 * proves both. Words are the pairs of pointer wide words n64c_dl_translate returns. */
#include <math.h>
#include <stdint.h>
#include <string.h>

typedef struct {
    uintptr_t words[512];
    size_t count;
} ActorList;

static inline void actor_emit(ActorList *l, uint32_t w0, uintptr_t w1)
{
    l->words[l->count * 2] = w0;
    l->words[l->count * 2 + 1] = w1;
    l->count++;
}

/* Fixed point Mtx as the walker hands it on: integer halves first, fraction halves after. */
static inline void actor_fixed_set(int32_t a[16], int i, int j, float value)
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

/* A limb pose: a translation, and a half turn about x when flip is set (y and z negate). */
static inline void actor_pose(int32_t a[16], float tx, float ty, float tz, int flip)
{
    memset(a, 0, 16 * sizeof a[0]);
    actor_fixed_set(a, 0, 0, 1.0f);
    actor_fixed_set(a, 1, 1, flip ? -1.0f : 1.0f);
    actor_fixed_set(a, 2, 2, flip ? -1.0f : 1.0f);
    actor_fixed_set(a, 3, 3, 1.0f);
    actor_fixed_set(a, 3, 0, tx);
    actor_fixed_set(a, 3, 1, ty);
    actor_fixed_set(a, 3, 2, tz);
}

/* Three lit vertices with one object space normal and an alpha. */
static inline void actor_vertices(unsigned char *rec, int8_t nx, int8_t ny, int8_t nz, uint8_t alpha)
{
    for (int i = 0; i < 3; i++) {
        const int16_t f[8] = {(int16_t)(i * 8), (int16_t)(i * 4), 0, 0, 0, 0, 0, 0};
        memcpy(rec + i * 16, f, sizeof f);
        rec[i * 16 + 12] = (uint8_t)nx;
        rec[i * 16 + 13] = (uint8_t)ny;
        rec[i * 16 + 14] = (uint8_t)nz;
        rec[i * 16 + 15] = alpha;
    }
}

static inline void actor_light(unsigned char *rec, uint8_t r, uint8_t g, uint8_t b, int8_t dx, int8_t dy, int8_t dz)
{
    memset(rec, 0, 16);
    rec[0] = rec[4] = r;
    rec[1] = rec[5] = g;
    rec[2] = rec[6] = b;
    rec[8] = (uint8_t)dx;
    rec[9] = (uint8_t)dy;
    rec[10] = (uint8_t)dz;
}

#define ACTOR_MTX(params) (0xDA000000u | (((params) ^ 1u) & 0xFFu))
enum { ACTOR_MTX_PROJECTION_LOAD = 0x06, ACTOR_MTX_LOAD = 0x02, ACTOR_MTX_PUSH_MUL = 0x01 };

/* The state a lit actor list sets: z buffer, shade, back cull, lighting, shade only combiner, one directional light and
 * an ambient light. */
static inline void actor_lit_state(ActorList *l, const unsigned char *dir, const unsigned char *amb)
{
    actor_emit(l, 0xD9000000u | 0x00FFFFFFu, 0x1 | 0x4 | 0x400 | 0x20000);
    actor_emit(l, 0xEF000000u, 0x10 | 0x20);
    actor_emit(l, 0xFC000000u | 0xFFFFFFu, 0xFFFE793Cu);
    actor_emit(l, 0xDB000000u | 2u << 16, 24u); /* one directional light */
    actor_emit(l, 0xDC000000u | 1u << 19 | 6u << 8 | 0x0Au, (uintptr_t)dir); /* light one: offset 48, as a live list sends it */
    actor_emit(l, 0xDC000000u | 1u << 19 | 9u << 8 | 0x0Au, (uintptr_t)amb); /* the ambient light: offset 72 */
}

/* One limb: push its pose, load three vertices, draw one triangle, pop. */
static inline void actor_limb(ActorList *l, const int32_t *pose, const unsigned char *verts)
{
    actor_emit(l, ACTOR_MTX(ACTOR_MTX_PUSH_MUL), (uintptr_t)pose);
    actor_emit(l, 0x01000000u | 3u << 12 | 3u << 1, (uintptr_t)verts);
    actor_emit(l, 0x05000000u | 2u << 8 | 4u, 0);
    actor_emit(l, 0xD8000000u, 64u);
}
#endif
