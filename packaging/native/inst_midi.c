/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "packaging/native/inst_midi.h"
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* MAX_DELTA is the largest number the four byte variable length form holds. */
enum { TRACKS = 16, HEAD = 68, MAX_EVENTS = 0x100000, MAX_DELTA = 0x0fffffff };
/* the sequencer specific events of this file begin with the four bytes MWSQ and one of these */
enum { MARK_LOOP = 0x2d, MARK_ID = 0x2e, MARK_SLOT = 0x54, MARK_KEEP = 0x45 };
enum { EV_CH, EV_TEMPO, EV_ID, EV_LOOP, EV_OFF, EV_END };
static const uint8_t tag[4] = {'M', 'W', 'S', 'Q'};

typedef struct {
    uint32_t tick, value; /* a note on's length, a tempo, a loop's target tick */
    size_t pos;           /* where the event's delta time starts in the compact bytes */
    size_t order;
    uint8_t type, status, a, b, c0, c1, skip;
    bool pos_ok;
} Ev;

typedef struct {
    Ev *ev;
    size_t n, cap;
    int slot;
} Track;

static void tracks_free(Track *t, size_t n) {
    for (size_t i = 0; t && i < n; i++)
        free(t[i].ev);
    free(t);
}

static int push(Track *t, Ev e) {
    if (t->n == MAX_EVENTS)
        return -1;
    if (t->n == t->cap) {
        size_t cap = t->cap ? 2 * t->cap : 64;
        Ev *grown = realloc(t->ev, cap * sizeof *grown);
        if (!grown)
            return -1;
        t->ev = grown;
        t->cap = cap;
    }
    e.order = t->n;
    t->ev[t->n++] = e;
    return 0;
}

static uint32_t be32(const uint8_t *p) {
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

/* ---- the compact sequence reader, the way the game's sequencer reads a track ---- */

typedef struct {
    const uint8_t *d;
    size_t start, position, end, repeat, remaining;
} Rd;

static int rd_byte(Rd *r) {
    if (r->remaining) {
        r->remaining--;
        return r->d[r->repeat++];
    }
    if (r->position >= r->end)
        return -1;
    size_t marker = r->position++;
    int value = r->d[marker];
    if (value != 0xfe)
        return value;
    if (r->position >= r->end)
        return -1;
    unsigned high = r->d[r->position++];
    if (high == 0xfe)
        return 0xfe;
    if (r->end - r->position < 2)
        return -1;
    size_t distance = (high << 8) | r->d[r->position++];
    size_t length = r->d[r->position++];
    if (distance > marker || marker - distance < HEAD || !length || length > distance)
        return -1;
    r->repeat = marker - distance;
    r->remaining = length - 1;
    return r->d[r->repeat++];
}

static bool rd_var(Rd *r, uint32_t *value) {
    *value = 0;
    for (unsigned i = 0; i < 4; i++) {
        int byte = rd_byte(r);
        if (byte < 0)
            return false;
        *value = (*value << 7) | (uint32_t)(byte & 127);
        if (byte < 128)
            return true;
    }
    return false;
}

static int parse_track(const uint8_t *d, size_t offset, size_t end, Track *t) {
    Rd r = {.d = d, .start = offset, .position = offset, .end = end};
    uint32_t tick = 0;
    int status = 0;
    for (;;) {
        Ev e = {.pos = r.position, .pos_ok = !r.remaining};
        uint32_t delta;
        if (!rd_var(&r, &delta) || delta > UINT32_MAX - tick)
            return -1;
        tick += delta;
        e.tick = tick;
        int byte = rd_byte(&r);
        if (byte < 0)
            return -1;
        if (byte == 0xff) {
            status = 0;
            int type = rd_byte(&r);
            if (type == 0x2f) {
                e.type = EV_END;
                return push(t, e);
            } else if (type == 0x51) {
                e.type = EV_TEMPO;
                for (int i = 0; i < 3; i++) {
                    int b = rd_byte(&r);
                    if (b < 0)
                        return -1;
                    e.value = (e.value << 8) | (uint32_t)b;
                }
                if (!e.value)
                    return -1;
            } else if (type == 0x2e) {
                int id = rd_byte(&r);
                if (id < 0 || id > 127 || rd_byte(&r) != 0xff)
                    return -1;
                e.type = EV_ID;
                e.a = (uint8_t)id;
            } else if (type == 0x2d) {
                if (r.remaining || r.end - r.position < 6)
                    return -1;
                const uint8_t *body = d + r.position;
                r.position += 6;
                uint32_t distance = be32(body + 2);
                if (distance < 8 || distance > r.position - r.start)
                    return -1;
                e.type = EV_LOOP;
                e.c0 = body[0];
                e.c1 = body[1];
                e.value = (uint32_t)(r.position - distance); /* the raw place it restarts at, until
                                                                it is found below */
            } else {
                return -1;
            }
        } else {
            if (byte >= 0x80 && byte < 0xf0) {
                status = byte;
                byte = rd_byte(&r);
            }
            if (!status || byte < 0 || byte >= 128)
                return -1;
            e.type = EV_CH;
            e.status = (uint8_t)status;
            e.a = (uint8_t)byte;
            unsigned kind = (unsigned)status >> 4;
            if (kind != 0xc && kind != 0xd) {
                byte = rd_byte(&r);
                if (byte < 0 || byte >= 128)
                    return -1;
                e.b = (uint8_t)byte;
            }
            if (kind == 9 && !rd_var(&r, &e.value))
                return -1;
        }
        if (push(t, e))
            return -1;
    }
}

/* A loop names the event it restarts at by its tick and by how many events at that tick come before
 * it. Events are in order of place and of tick, so both are found without a walk of the whole track. */
static int resolve_loops(Track *t) {
    for (size_t i = 0; i < t->n; i++) {
        Ev *loop = &t->ev[i];
        if (loop->type != EV_LOOP)
            continue;
        size_t j = 0, high = i;
        while (j < high) {
            const size_t middle = j + (high - j) / 2;
            if (t->ev[middle].pos < loop->value)
                j = middle + 1;
            else
                high = middle;
        }
        while (j < i && t->ev[j].pos == loop->value && !t->ev[j].pos_ok)
            j++;
        if (j == i || t->ev[j].pos != loop->value)
            return -1;
        size_t skip = 0;
        while (skip < j && skip <= 255 && t->ev[j - skip - 1].tick == t->ev[j].tick)
            skip++;
        if (skip > 255)
            return -1;
        loop->value = t->ev[j].tick;
        loop->skip = (uint8_t)skip;
    }
    return 0;
}

/* ---- bytes out ---- */

typedef struct {
    uint8_t *p;
    size_t n, cap;
    bool bad;
} Buf;

static void put(Buf *b, uint8_t v) {
    if (b->bad)
        return;
    if (b->n == b->cap) {
        size_t cap = b->cap ? 2 * b->cap : 256;
        uint8_t *grown = realloc(b->p, cap);
        if (!grown) {
            b->bad = true;
            return;
        }
        b->p = grown;
        b->cap = cap;
    }
    b->p[b->n++] = v;
}

static void put_n(Buf *b, const uint8_t *v, size_t n) {
    for (size_t i = 0; i < n; i++)
        put(b, v[i]);
}

static void put32(Buf *b, uint32_t v) {
    for (int s = 24; s >= 0; s -= 8)
        put(b, (uint8_t)(v >> s));
}

/* A variable length number in the form both the MIDI file and the compact sequence use. */
static void put_var(Buf *b, uint32_t v, bool escape) {
    uint8_t groups[5];
    int n = 0;
    do {
        groups[n++] = (uint8_t)(v & 127);
        v >>= 7;
    } while (v);
    for (int i = n - 1; i >= 0; i--) {
        uint8_t byte = (uint8_t)(groups[i] | (i ? 0x80 : 0));
        put(b, byte);
        if (escape && byte == 0xfe)
            put(b, byte);
    }
}

/* ---- compact to MIDI ---- */

static int by_time(const void *a, const void *b) {
    const Ev *x = a, *y = b;
    if (x->tick != y->tick)
        return x->tick < y->tick ? -1 : 1;
    int px = x->type == EV_OFF   ? 0
             : x->type == EV_END ? 2
                                 : 1,
        py = y->type == EV_OFF   ? 0
             : y->type == EV_END ? 2
                                 : 1;
    if (px != py)
        return px < py ? -1 : 1;
    return x->order < y->order ? -1 : x->order > y->order;
}

static void put_mark(Buf *b, const uint8_t *body, size_t n) {
    put(b, 0xff);
    put(b, 0x7f);
    put_var(b, (uint32_t)(4 + n), false);
    put_n(b, tag, 4);
    put_n(b, body, n);
}

static int write_track(Buf *out, const Track *src, int slot, const uint8_t *keep,
                       size_t keep_size) {
    size_t n = src->n;
    Ev *ev = malloc((2 * n + 1) * sizeof *ev);
    if (!ev)
        return -1;
    size_t count = 0, order = 0;
    uint32_t last = 0;
    for (size_t i = 0; i < n; i++) {
        Ev e = src->ev[i];
        if (e.type == EV_END)
            continue;
        e.order = order++;
        ev[count++] = e;
        if (e.tick > last)
            last = e.tick;
        if (e.type == EV_CH && e.status >> 4 == 9) {
            if (e.value > UINT32_MAX - e.tick) {
                free(ev);
                return -1;
            }
            Ev off = {.tick = e.tick + e.value,
                      .type = EV_OFF,
                      .status = (uint8_t)(0x80 | (e.status & 15)),
                      .a = e.a,
                      .order = order++};
            ev[count++] = off;
            if (off.tick > last)
                last = off.tick;
        }
    }
    ev[count++] = (Ev){.tick = last, .type = EV_END, .order = order};
    qsort(ev, count, sizeof *ev, by_time);
    Buf body = {0};
    const uint8_t slot_mark[2] = {MARK_SLOT, (uint8_t)slot};
    put_var(&body, 0, false);
    put_mark(&body, slot_mark, 2);
    if (keep) {
        Buf mark = {0};
        put(&mark, MARK_KEEP);
        put_n(&mark, keep, keep_size);
        put_var(&body, 0, false);
        put_mark(&body, mark.p, mark.n);
        free(mark.p);
        if (mark.bad)
            body.bad = true;
    }
    uint32_t previous = 0;
    for (size_t i = 0; i < count; i++) {
        const Ev *e = &ev[i];
        put_var(&body, e->tick - previous, false);
        previous = e->tick;
        if (e->type == EV_CH || e->type == EV_OFF) {
            put(&body, e->status);
            put(&body, e->a);
            unsigned kind = (unsigned)e->status >> 4;
            if (e->type == EV_OFF)
                put(&body, 64);
            else if (kind != 0xc && kind != 0xd)
                put(&body, e->b);
        } else if (e->type == EV_TEMPO) {
            const uint8_t t[] = {0xff,
                                 0x51,
                                 3,
                                 (uint8_t)(e->value >> 16),
                                 (uint8_t)(e->value >> 8),
                                 (uint8_t)e->value};
            put_n(&body, t, sizeof t);
        } else if (e->type == EV_ID) {
            const uint8_t m[] = {MARK_ID, e->a};
            put_mark(&body, m, 2);
        } else if (e->type == EV_LOOP) {
            const uint8_t m[] = {MARK_LOOP,
                                 e->c0,
                                 e->c1,
                                 (uint8_t)(e->value >> 24),
                                 (uint8_t)(e->value >> 16),
                                 (uint8_t)(e->value >> 8),
                                 (uint8_t)e->value,
                                 e->skip};
            put_mark(&body, m, sizeof m);
        } else {
            const uint8_t m[] = {0xff, 0x2f, 0};
            put_n(&body, m, sizeof m);
        }
    }
    free(ev);
    put_n(out, (const uint8_t *)"MTrk", 4);
    put32(out, (uint32_t)body.n);
    if (!body.bad)
        put_n(out, body.p, body.n);
    free(body.p);
    return body.bad || out->bad ? -1 : 0;
}

/* Reads the header and every track of a compact sequence. Returns the tracks, or null for one that is not sound. */
static Track *read_song(const uint8_t *seq, size_t size, uint32_t offset[TRACKS], uint32_t *division, size_t *active) {
    if (size < HEAD || size > 0x01000000)
        return NULL;
    *division = be32(seq + 4 * TRACKS);
    if (!*division || *division > 32767)
        return NULL;
    *active = 0;
    for (int i = 0; i < TRACKS; i++) {
        offset[i] = be32(seq + 4 * i);
        if (offset[i] && (offset[i] < HEAD || offset[i] >= size))
            return NULL;
        *active += offset[i] != 0;
    }
    if (!*active)
        return NULL;
    Track *tracks = calloc(TRACKS, sizeof *tracks);
    if (!tracks)
        return NULL;
    for (int i = 0; i < TRACKS; i++) {
        if (!offset[i])
            continue;
        size_t end = size;
        for (int j = 0; j < TRACKS; j++)
            if (offset[j] > offset[i] && offset[j] < end)
                end = offset[j];
        tracks[i].slot = i;
        if (parse_track(seq, offset[i], end, &tracks[i]) || resolve_loops(&tracks[i])) {
            tracks_free(tracks, TRACKS);
            return NULL;
        }
    }
    return tracks;
}

int inst_midi_loops(const uint8_t *seq, size_t size) {
    uint32_t offset[TRACKS], division;
    size_t active;
    Track *tracks = read_song(seq, size, offset, &division, &active);
    if (!tracks)
        return -1;
    int loops = 0;
    for (int i = 0; i < TRACKS; i++)
        for (size_t k = 0; k < tracks[i].n; k++) {
            const Ev *e = &tracks[i].ev[k];
            loops |= e->type == EV_LOOP && ((!e->c0 && !e->c1) || e->c1 == 255);
        }
    tracks_free(tracks, TRACKS);
    return loops;
}

int inst_midi_write(const uint8_t *seq, size_t size, bool keep, uint8_t **out, size_t *out_size) {
    uint32_t offset[TRACKS], division;
    size_t active;
    Track *tracks = read_song(seq, size, offset, &division, &active);
    Buf buf = {0};
    int rc = -1;
    if (!tracks)
        return -1;
    put_n(&buf, (const uint8_t *)"MThd", 4);
    put32(&buf, 6);
    put(&buf, 0);
    put(&buf, 1);
    put(&buf, 0);
    put(&buf, (uint8_t)active);
    put(&buf, (uint8_t)(division >> 8));
    put(&buf, (uint8_t)division);
    bool first = true;
    for (int i = 0; i < TRACKS; i++) {
        if (!offset[i])
            continue;
        if (write_track(&buf, &tracks[i], i, first && keep ? seq : NULL, size))
            goto done;
        first = false;
    }
    if (!buf.bad) {
        *out = buf.p;
        *out_size = buf.n;
        buf.p = NULL;
        rc = 0;
    }
done:
    free(buf.p);
    tracks_free(tracks, TRACKS);
    return rc;
}

/* ---- MIDI to compact ---- */

static bool take_var(const uint8_t *m, size_t end, size_t *p, uint32_t *value) {
    *value = 0;
    for (int i = 0; i < 4; i++) {
        if (*p >= end)
            return false;
        uint8_t byte = m[(*p)++];
        *value = (*value << 7) | (byte & 127u);
        if (byte < 128)
            return true;
    }
    return false;
}

static int parse_midi_track(const uint8_t *m, size_t start, size_t end, Track *t,
                            const uint8_t **keep, size_t *keep_size) {
    size_t p = start;
    uint32_t tick = 0;
    int status = 0;
    bool done = false;
    while (p < end && !done) {
        uint32_t delta;
        if (!take_var(m, end, &p, &delta) || delta > UINT32_MAX - tick || p >= end)
            return -1;
        tick += delta;
        Ev e = {.tick = tick};
        uint8_t byte = m[p++];
        if (byte == 0xff || byte == 0xf0 || byte == 0xf7) {
            uint8_t type = 0;
            if (byte == 0xff) {
                if (p >= end)
                    return -1;
                type = m[p++];
            }
            uint32_t len;
            if (!take_var(m, end, &p, &len) || len > end - p)
                return -1;
            const uint8_t *data = m + p;
            p += len;
            status = 0;
            if (byte != 0xff)
                continue;
            if (type == 0x2f) {
                e.type = EV_END;
                done = true;
            } else if (type == 0x51 && len == 3) {
                e.type = EV_TEMPO;
                e.value = (uint32_t)data[0] << 16 | (uint32_t)data[1] << 8 | data[2];
                if (!e.value)
                    continue;
            } else if (type == 0x7f && len >= 5 && !memcmp(data, tag, 4)) {
                if (data[4] == MARK_SLOT && len == 6) {
                    if (data[5] >= TRACKS)
                        return -1;
                    t->slot = data[5];
                    continue;
                } else if (data[4] == MARK_KEEP) {
                    if (!*keep) {
                        *keep = data + 5;
                        *keep_size = len - 5;
                    }
                    continue;
                } else if (data[4] == MARK_ID && len == 6 && data[5] < 128) {
                    e.type = EV_ID;
                    e.a = data[5];
                } else if (data[4] == MARK_LOOP && len == 12) {
                    e.type = EV_LOOP;
                    e.c0 = data[5];
                    e.c1 = data[6];
                    e.value = be32(data + 7);
                    e.skip = data[11];
                } else {
                    continue;
                }
            } else {
                continue; /* text, time signature and the like have no place in a compact track */
            }
        } else {
            uint8_t first = byte;
            if (byte >= 0x80) {
                if (byte >= 0xf0)
                    return -1; /* a system message has no channel, 0xfe would read as a copy marker */
                status = byte;
                if (p >= end)
                    return -1;
                first = m[p++];
            } else if (!status) {
                return -1;
            }
            unsigned kind = (unsigned)status >> 4;
            uint8_t second = 0;
            if (kind != 0xc && kind != 0xd) {
                if (p >= end)
                    return -1;
                second = m[p++];
            }
            if (first > 127 || second > 127)
                return -1;
            e.type = EV_CH;
            e.status = (uint8_t)status;
            e.a = first;
            e.b = second;
            if (kind == 8 || (kind == 9 && !second)) {
                e.type = EV_OFF;
                e.status = (uint8_t)(0x80 | (status & 15));
            }
        }
        if (push(t, e))
            return -1;
    }
    if (!t->n || t->ev[t->n - 1].type != EV_END)
        return push(t, (Ev){.tick = tick, .type = EV_END});
    return 0;
}

static int parse_midi(const uint8_t *m, size_t n, Track **out, size_t *count, uint32_t *division,
                      const uint8_t **keep, size_t *keep_size) {
    *out = NULL;
    *count = 0;
    *keep = NULL;
    if (n < 14 || memcmp(m, "MThd", 4) != 0 || be32(m + 4) < 6 || be32(m + 4) > n - 8)
        return -1;
    uint32_t d = (uint32_t)m[12] << 8 | m[13];
    if (!d || d >= 0x8000)
        return -1;
    *division = d;
    size_t p = 8 + (size_t)be32(m + 4);
    Track *tracks = calloc(TRACKS, sizeof *tracks);
    if (!tracks)
        return -1;
    size_t found = 0;
    while (p <= n && n - p >= 8) {
        uint32_t len = be32(m + p + 4);
        if (len > n - p - 8)
            goto fail;
        if (!memcmp(m + p, "MTrk", 4)) {
            if (found == TRACKS)
                goto fail;
            tracks[found].slot = -1;
            if (parse_midi_track(m, p + 8, p + 8 + len, &tracks[found], keep, keep_size))
                goto fail;
            found++;
        }
        p += 8 + (size_t)len;
    }
    if (!found)
        goto fail;
    *out = tracks;
    *count = found;
    return 0;
fail:
    tracks_free(tracks, TRACKS);
    return -1;
}

/* The length of each note: from its note on to the next note off of that key and channel that no
 * earlier note on took, or to the end of the track. The open notes of each key wait in a queue. */
static int note_lengths(Track *t) {
    enum { KEYS = 2048 }; /* 128 keys on each of 16 channels */
    uint32_t last = 0;
    for (size_t i = 0; i < t->n; i++)
        last = t->ev[i].tick > last ? t->ev[i].tick : last;
    size_t *next = malloc((t->n + (size_t)2 * KEYS) * sizeof *next);
    if (!next)
        return -1;
    size_t *head = next + t->n, *tail = head + KEYS;
    for (size_t k = 0; k < KEYS; k++)
        head[k] = SIZE_MAX;
    for (size_t i = 0; i < t->n; i++) {
        Ev *e = &t->ev[i];
        const size_t key = (size_t)(e->status & 15U) * 128 + e->a;
        if (e->type == EV_CH && (unsigned)e->status >> 4U == 9) {
            e->value = last - e->tick;
            next[i] = SIZE_MAX;
            if (head[key] == SIZE_MAX)
                head[key] = i;
            else
                next[tail[key]] = i;
            tail[key] = i;
        } else if (e->type == EV_OFF && head[key] != SIZE_MAX) {
            Ev *on = &t->ev[head[key]];
            on->value = e->tick - on->tick;
            head[key] = next[head[key]];
        }
    }
    free(next);
    return 0;
}

/* One track's compact bytes, appended to out. Copy markers are not made: every byte of the track is
 * written out. */
static int encode_track(Buf *out, Track *t) {
    size_t start = out->n;
    if (note_lengths(t))
        return -1;
    size_t *place = calloc(t->n + 1, sizeof *place);
    size_t *kept =
        calloc(t->n + 1, sizeof *kept); /* the events written, by their place in the track */
    size_t written = 0;
    int status = 0, rc = -1;
    uint32_t previous = 0;
    if (!place || !kept)
        goto done;
    for (size_t i = 0; i < t->n; i++) {
        const Ev *e = &t->ev[i];
        if (e->type == EV_OFF)
            continue;
        place[written] = out->n - start;
        kept[written++] = i;
        Buf *b = out;
        /* skipped events add their deltas up, past what a track can say */
        if (e->tick - previous > MAX_DELTA ||
            (e->type == EV_CH && (unsigned)e->status >> 4U == 9 && e->value > MAX_DELTA))
            goto done;
        put_var(b, e->tick - previous, true);
        previous = e->tick;
        if (e->type == EV_CH) {
            unsigned kind = (unsigned)e->status >> 4;
            if (e->status != status) {
                put(b, e->status);
                status = e->status;
            }
            put(b, e->a);
            if (kind != 0xc && kind != 0xd)
                put(b, e->b);
            if (kind == 9)
                put_var(b, e->value, true);
        } else if (e->type == EV_TEMPO) {
            status = 0;
            put(b, 0xff);
            put(b, 0x51);
            put(b, (uint8_t)(e->value >> 16));
            if ((uint8_t)(e->value >> 16) == 0xfe)
                put(b, 0xfe);
            put(b, (uint8_t)(e->value >> 8));
            if ((uint8_t)(e->value >> 8) == 0xfe)
                put(b, 0xfe);
            put(b, (uint8_t)e->value);
            if ((uint8_t)e->value == 0xfe)
                put(b, 0xfe);
        } else if (e->type == EV_ID) {
            status = 0;
            put(b, 0xff);
            put(b, 0x2e);
            put(b, e->a);
            put(b, 0xff);
        } else if (e->type == EV_LOOP) {
            /* the first event at the target tick, then skip more: the event the loop restarts at */
            size_t at = 0, high = written - 1;
            while (at < high) {
                const size_t middle = at + (high - at) / 2;
                if (t->ev[kept[middle]].tick < e->value)
                    at = middle + 1;
                else
                    high = middle;
            }
            at += e->skip;
            if (at + 1 >= written || t->ev[kept[at]].tick != e->value)
                goto done;
            status = 0;
            put(b, 0xff);
            put(b, 0x2d);
            size_t after = out->n - start + 6;
            uint32_t distance = (uint32_t)(after - place[at]);
            if (distance < 8)
                goto done;
            put(b, e->c0);
            put(b, e->c1);
            put32(b, distance);
        } else {
            put(b, 0xff);
            put(b, 0x2f);
        }
    }
    rc = out->bad ? -1 : 0;
done:
    free(place);
    free(kept);
    return rc;
}

static int by_slot(const void *a, const void *b) {
    const Track *x = a, *y = b;
    return x->slot - y->slot;
}

static int encode_compact(Track *tracks, size_t count, uint32_t division, size_t room,
                          uint8_t *seq) {
    /* a track without a slot of its own takes the next one that is free */
    bool taken[TRACKS] = {0};
    for (size_t i = 0; i < count; i++) {
        if (tracks[i].slot < 0)
            continue;
        if (taken[tracks[i].slot])
            return -1;
        taken[tracks[i].slot] = true;
    }
    for (size_t i = 0, slot = 0; i < count; i++) {
        if (tracks[i].slot >= 0)
            continue;
        while (slot < TRACKS && taken[slot])
            slot++;
        if (slot == TRACKS)
            return -1;
        tracks[i].slot = (int)slot;
        taken[slot++] = true;
    }
    qsort(tracks, count, sizeof *tracks, by_slot);
    Buf out = {0};
    uint32_t offset[TRACKS] = {0};
    for (int i = 0; i < HEAD; i++)
        put(&out, 0);
    int rc = -1;
    for (size_t i = 0; i < count; i++) {
        offset[tracks[i].slot] = (uint32_t)out.n;
        if (encode_track(&out, &tracks[i]) || out.n > room)
            goto done;
    }
    if (out.bad || out.n > room)
        goto done;
    for (int i = 0; i < TRACKS; i++)
        for (int s = 0; s < 4; s++)
            out.p[4 * i + s] = (uint8_t)(offset[i] >> (24 - 8 * s));
    for (int s = 0; s < 4; s++)
        out.p[4 * TRACKS + s] = (uint8_t)(division >> (24 - 8 * s));
    memset(seq, 0, room);
    memcpy(seq, out.p, out.n);
    rc = 0;
done:
    free(out.p);
    return rc;
}

int inst_midi_read(const uint8_t *mid, size_t size, size_t room, uint8_t *seq) {
    Track *tracks;
    size_t count, keep_size = 0;
    uint32_t division;
    const uint8_t *keep;
    if (parse_midi(mid, size, &tracks, &count, &division, &keep, &keep_size))
        return -1;
    int rc = -1;
    if (keep && keep_size <= room) {
        uint8_t *again;
        size_t again_size;
        if (!inst_midi_write(keep, keep_size, true, &again, &again_size)) {
            if (again_size == size && !memcmp(again, mid, size)) {
                memset(seq, 0, room);
                memcpy(seq, keep, keep_size);
                rc = 0;
            }
            free(again);
        }
    }
    if (rc)
        rc = encode_compact(tracks, count, division, room, seq);
    tracks_free(tracks, TRACKS);
    return rc;
}

/* ---- the header words as JSON ---- */

int inst_song_json_write(const uint8_t header[INST_SONG_HEADER_BYTES], char **out,
                         size_t *out_size) {
    char *text = malloc(128);
    if (!text)
        return -1;
    int n = snprintf(text, 128, "{\n  \"volume\": %lu,\n  \"fade\": %u,\n  \"extra\": %u\n}\n",
                     (unsigned long)be32(header), (unsigned)header[4] << 8 | header[5],
                     (unsigned)header[6] << 8 | header[7]);
    if (n < 0 || n >= 128) {
        free(text);
        return -1;
    }
    *out = text;
    *out_size = (size_t)n;
    return 0;
}

static bool json_number(const char *text, const char *key, unsigned long limit,
                        unsigned long *value) {
    char name[16];
    snprintf(name, sizeof name, "\"%s\"", key);
    const char *at = strstr(text, name);
    if (!at)
        return false;
    at = strchr(at + strlen(name), ':');
    if (!at)
        return false;
    do
        at++;
    while (isspace((unsigned char)*at));
    if (!isdigit((unsigned char)*at))
        return false; /* strtoul would take a sign and wrap a negative number */
    errno = 0;
    *value = strtoul(at, NULL, 10);
    return !errno && *value <= limit;
}

int inst_song_json_read(const char *text, size_t size, uint8_t header[INST_SONG_HEADER_BYTES]) {
    char *copy = malloc(size + 1);
    unsigned long volume, fade, extra;
    if (!copy)
        return -1;
    memcpy(copy, text, size);
    copy[size] = 0;
    bool ok = json_number(copy, "volume", 0xfffffffful, &volume) &&
              json_number(copy, "fade", 0xffff, &fade) &&
              json_number(copy, "extra", 0xffff, &extra);
    free(copy);
    if (!ok)
        return -1;
    for (int s = 0; s < 4; s++)
        header[s] = (uint8_t)(volume >> (24 - 8 * s));
    header[4] = (uint8_t)(fade >> 8);
    header[5] = (uint8_t)fade;
    header[6] = (uint8_t)(extra >> 8);
    header[7] = (uint8_t)extra;
    return 0;
}
