/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Native bank reader using the documented control container layout. */
#include "mixer_ctl.h"
#include <stdlib.h>

typedef struct {
    const u8 *c;
    u32 len;
    int bad;
} Rd;

enum { FLAG_MASK = 0x7FFFFFu };

static u32 u32at(Rd *r, u32 o)
{
    if (o > r->len || r->len - o < 4) { r->bad = 1; return 0; }
    return ((u32)r->c[o] << 24) | ((u32)r->c[o + 1] << 16) | ((u32)r->c[o + 2] << 8) | r->c[o + 3];
}
static u32 u16at(Rd *r, u32 o)
{
    if (o > r->len || r->len - o < 2) { r->bad = 1; return 0; }
    return ((u32)r->c[o] << 8) | r->c[o + 1];
}
static u32 u8at(Rd *r, u32 o)
{
    if (o >= r->len) { r->bad = 1; return 0; }
    return r->c[o];
}
static s32 s32at(Rd *r, u32 o) { return (s32)u32at(r, o); }
static s16 s16at(Rd *r, u32 o) { return (s16)u16at(r, o); }
static u32 offat(Rd *r, u32 o) { return u32at(r, o) & FLAG_MASK; }

static s32 ctl_file(const u8 *ctl, s32 len, s32 n, u32 *fileOffset)
{
    if (!ctl || len < 4) return 0;
    Rd r = {.c = ctl, .len = (u32)len};
    s32 count = s32at(&r, 0);
    if (count <= 0 || count > 256 || n < 0 || n >= count) return 0;
    u32 o = offat(&r, 4 + 8 * (u32)n);
    if (r.bad || o >= (u32)len) return 0;
    if (fileOffset) *fileOffset = o;
    return count;
}

/* ---- wave tables for the native mixer ---- */
typedef struct {
    Rd r;
    u8 *done;
    N64cAlWave *out;
    s32 max, n;
} Ww;
static int wfresh(Ww *w, u32 o)
{
    if (o >= w->r.len || (o & 3u)) { w->r.bad = 1; return 0; }
    if (w->done[o >> 2]) return 0;
    w->done[o >> 2] = 1;
    return 1;
}
static void walk_wave(Ww *w, u32 o)
{
    if (!o || !wfresh(w, o)) return;
    N64cAlWave v = {.offset = o, .base = u32at(&w->r, o), .len = u32at(&w->r, o + 4), .type = (u8)u8at(&w->r, o + 8),
                    .loop = offat(&w->r, o + 12)};
    if (v.type != N64C_AL_ADPCM_WAVE && v.type != N64C_AL_RAW16_WAVE) w->r.bad = 1;
    if (v.type == N64C_AL_ADPCM_WAVE) v.book = offat(&w->r, o + 16);
    if (w->r.bad) return;
    if (w->out && w->n < w->max) w->out[w->n] = v;
    w->n++;
}
static void walk_sound(Ww *w, u32 o)
{
    if (!o || !wfresh(w, o)) return;
    walk_wave(w, offat(&w->r, o + 8));
}
static void walk_inst(Ww *w, u32 o)
{
    if (!o || !wfresh(w, o)) return;
    s32 n = s16at(&w->r, o + 14);
    if (n < 0 || n > 4096) { w->r.bad = 1; return; }
    for (s32 i = 0; i < n && !w->r.bad; i++) walk_sound(w, offat(&w->r, o + 16 + 4 * (u32)i));
}
static void walk_bank(Ww *w, u32 o)
{
    if (!o || !wfresh(w, o)) return;
    s32 n = s16at(&w->r, o);
    if (n < 0 || n > 4096) { w->r.bad = 1; return; }
    walk_inst(w, offat(&w->r, o + 8));
    for (s32 i = 0; i < n && !w->r.bad; i++) walk_inst(w, offat(&w->r, o + 12 + 4 * (u32)i));
}
s32 n64c_al_ctl_waves(const u8 *ctl, s32 len, N64cAlWave *out, s32 max)
{
    s32 count = ctl_file(ctl, len, 0, NULL);
    if (!count) return -1;
    Ww w = {.r = {.c = ctl, .len = (u32)len}, .out = out, .max = max};
    w.done = calloc((size_t)len / 4 + 1, 1);
    if (!w.done) return -1;
    for (s32 f = 0; f < count && !w.r.bad; f++) {
        u32 o = 0;
        ctl_file(ctl, len, f, &o);
        if (!wfresh(&w, o)) continue;
        s32 n = s16at(&w.r, o + 2);
        if (n < 0 || n > 256) { w.r.bad = 1; break; }
        for (s32 i = 0; i < n && !w.r.bad; i++) walk_bank(&w, offat(&w.r, o + 4 + 4 * (u32)i));
    }
    free(w.done);
    return w.r.bad ? -1 : w.n;
}
int n64c_al_ctl_loop(const u8 *ctl, s32 len, u32 offset, N64cAlLoop *loop, s16 *state)
{
    if (!ctl || len < 0 || !loop || !offset) return 0;
    Rd r = {.c = ctl, .len = (u32)len};
    loop->start = u32at(&r, offset);
    loop->end = u32at(&r, offset + 4);
    loop->count = u32at(&r, offset + 8);
    for (u32 i = 0; state && i < 16; i++) state[i] = s16at(&r, offset + 12 + 2 * i);
    return !r.bad;
}
int n64c_al_ctl_book(const u8 *ctl, s32 len, u32 offset, s32 *order, s32 *npredictors, s16 *out, s32 cap)
{
    if (!ctl || len < 0 || !offset || !order || !npredictors) return 0;
    Rd r = {.c = ctl, .len = (u32)len};
    s32 o = s32at(&r, offset), np = s32at(&r, offset + 4);
    if (r.bad || o < 0 || np < 0 || o > 16 || np > 64) return 0;
    *order = o;
    *npredictors = np;
    if (!out) return 1;
    if (cap < o * np * 8) return 0;
    for (s32 i = 0; i < o * np * 8; i++) out[i] = s16at(&r, offset + 8 + 2 * (u32)i);
    return !r.bad;
}
