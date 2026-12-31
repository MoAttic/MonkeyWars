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
    const bool outside = distance > marker || marker - distance < HEAD;
    const bool oversized = !length || length > distance;
    if (outside || oversized)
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

static bool read_tempo(Rd *r, Ev *e) {
    e->type = EV_TEMPO;
    for (int i = 0; i < 3; i++) {
        int b = rd_byte(r);
        if (b < 0)
            return false;
        e->value = (e->value << 8) | (uint32_t)b;
    }
    return e->value != 0;
}

static bool read_id(Rd *r, Ev *e) {
    int id = rd_byte(r);
    if (id < 0 || id > 127 || rd_byte(r) != 0xff)
        return false;
    e->type = EV_ID;
    e->a = (uint8_t)id;
    return true;
}

static bool read_loop(Rd *r, Ev *e) {
    if (r->remaining || r->end - r->position < 6)
        return false;
    const uint8_t *body = r->d + r->position;
    r->position += 6;
    uint32_t distance = be32(body + 2);
    if (distance < 8 || distance > r->position - r->start)
        return false;
    e->type = EV_LOOP;
    e->c0 = body[0];
    e->c1 = body[1];
    e->value = (uint32_t)(r->position - distance); /* the raw place it restarts at, until it is found below */
    return true;
}

static bool read_meta(Rd *r, Ev *e) {
    int type = rd_byte(r);
    if (type == 0x2f) {
        e->type = EV_END;
        return true;
    }
    if (type == 0x51)
        return read_tempo(r, e);
    if (type == 0x2e)
        return read_id(r, e);
    return type == 0x2d && read_loop(r, e);
}

/* A channel event whose first byte was read: a new status, or data under the running one. */
static bool read_channel(Rd *r, int byte, int *status, Ev *e) {
    if (byte >= 0x80 && byte < 0xf0) {
        *status = byte;
        byte = rd_byte(r);
    }
    if (!*status || byte < 0 || byte >= 128)
        return false;
    e->type = EV_CH;
    e->status = (uint8_t)*status;
    e->a = (uint8_t)byte;
    unsigned kind = (unsigned)*status >> 4;
    if (kind != 0xc && kind != 0xd) {
        byte = rd_byte(r);
        if (byte < 0 || byte >= 128)
            return false;
        e->b = (uint8_t)byte;
    }
    return kind != 9 || rd_var(r, &e->value);
}

/* One delta time and the event after it. */
static bool read_event(Rd *r, uint32_t *tick, int *status, Ev *e) {
    uint32_t delta;
    if (!rd_var(r, &delta) || delta > UINT32_MAX - *tick)
        return false;
    *tick += delta;
    e->tick = *tick;
    int byte = rd_byte(r);
    if (byte < 0)
        return false;
    if (byte != 0xff)
        return read_channel(r, byte, status, e);
    *status = 0;
    return read_meta(r, e);
}

static int parse_track(const uint8_t *d, size_t offset, size_t end, Track *t) {
    Rd r = {.d = d, .start = offset, .position = offset, .end = end};
    uint32_t tick = 0;
    int status = 0;
    for (;;) {
        Ev e = {.pos = r.position, .pos_ok = !r.remaining};
        if (!read_event(&r, &tick, &status, &e) || push(t, e))
            return -1;
        if (e.type == EV_END)
            return 0;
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

static int event_priority(const Ev *event) {
    if (event->type == EV_OFF)
        return 0;
    return event->type == EV_END ? 2 : 1;
}

static int by_time(const void *a, const void *b) {
    const Ev *x = a, *y = b;
    if (x->tick != y->tick)
        return x->tick < y->tick ? -1 : 1;
    const int px = event_priority(x);
    const int py = event_priority(y);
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

/* Lists the events of a track with a note off for each note on, and one end. ev holds 2 * src->n + 1 events. Returns
 * their count, or 0 for a note that ends past the last tick. */
static size_t timed_events(const Track *src, Ev *ev) {
    size_t count = 0, order = 0;
    uint32_t last = 0;
    for (size_t i = 0; i < src->n; i++) {
        Ev e = src->ev[i];
        if (e.type == EV_END)
            continue;
        e.order = order++;
        ev[count++] = e;
        if (e.tick > last)
            last = e.tick;
        if (e.type == EV_CH && e.status >> 4 == 9) {
            if (e.value > UINT32_MAX - e.tick)
                return 0;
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
    return count;
}

/* The mark that keeps the compact bytes of the whole song. */
static void put_keep(Buf *body, const uint8_t *keep, size_t keep_size) {
    Buf mark = {0};
    put(&mark, MARK_KEEP);
    put_n(&mark, keep, keep_size);
    put_var(body, 0, false);
    put_mark(body, mark.p, mark.n);
    free(mark.p);
    if (mark.bad)
        body->bad = true;
}

/* The bytes of one event of a MIDI track, after its delta time. */
static void put_midi_event(Buf *body, const Ev *e) {
    if (e->type == EV_CH || e->type == EV_OFF) {
        put(body, e->status);
        put(body, e->a);
        unsigned kind = (unsigned)e->status >> 4;
        if (e->type == EV_OFF)
            put(body, 64);
        else if (kind != 0xc && kind != 0xd)
            put(body, e->b);
    } else if (e->type == EV_TEMPO) {
        const uint8_t t[] = {0xff,
                             0x51,
                             3,
                             (uint8_t)(e->value >> 16),
                             (uint8_t)(e->value >> 8),
                             (uint8_t)e->value};
        put_n(body, t, sizeof t);
    } else if (e->type == EV_ID) {
        const uint8_t m[] = {MARK_ID, e->a};
        put_mark(body, m, 2);
    } else if (e->type == EV_LOOP) {
        const uint8_t m[] = {MARK_LOOP,
                             e->c0,
                             e->c1,
                             (uint8_t)(e->value >> 24),
                             (uint8_t)(e->value >> 16),
                             (uint8_t)(e->value >> 8),
                             (uint8_t)e->value,
                             e->skip};
        put_mark(body, m, sizeof m);
    } else {
        const uint8_t m[] = {0xff, 0x2f, 0};
        put_n(body, m, sizeof m);
    }
}

static int write_track(Buf *out, const Track *src, int slot, const uint8_t *keep,
                       size_t keep_size) {
    Ev *ev = malloc((2 * src->n + 1) * sizeof *ev);
    if (!ev)
        return -1;
    const size_t count = timed_events(src, ev);
    if (!count) {
        free(ev);
        return -1;
    }
    qsort(ev, count, sizeof *ev, by_time);
    Buf body = {0};
    const uint8_t slot_mark[2] = {MARK_SLOT, (uint8_t)slot};
    put_var(&body, 0, false);
    put_mark(&body, slot_mark, 2);
    if (keep)
        put_keep(&body, keep, keep_size);
    uint32_t previous = 0;
    for (size_t i = 0; i < count; i++) {
        const Ev *e = &ev[i];
        put_var(&body, e->tick - previous, false);
        previous = e->tick;
        put_midi_event(&body, e);
    }
    free(ev);
    put_n(out, (const uint8_t *)"MTrk", 4);
    put32(out, (uint32_t)body.n);
    if (!body.bad)
        put_n(out, body.p, body.n);
    free(body.p);
    return body.bad || out->bad ? -1 : 0;
}

/* Reads where each track starts, and counts those that are there. */
static bool track_offsets(const uint8_t *seq, size_t size, uint32_t offset[TRACKS], size_t *active) {
    *active = 0;
    for (int i = 0; i < TRACKS; i++) {
        offset[i] = be32(seq + 4 * i);
        const bool outside = offset[i] < HEAD || offset[i] >= size;
        if (offset[i] && outside)
            return false;
        *active += offset[i] != 0;
    }
    return *active != 0;
}

/* A track ends where the next one starts, or at the end. */
static size_t track_end(const uint32_t offset[TRACKS], int track, size_t size) {
    size_t end = size;
    for (int j = 0; j < TRACKS; j++)
        if (offset[j] > offset[track] && offset[j] < end)
            end = offset[j];
    return end;
}

/* Reads the header and every track of a compact sequence. Returns the tracks, or null for one that is not sound. */
static Track *read_song(const uint8_t *seq, size_t size, uint32_t offset[TRACKS], uint32_t *division, size_t *active) {
    if (size < HEAD || size > 0x01000000)
        return NULL;
    *division = be32(seq + 4 * TRACKS);
    if (!*division || *division > 32767)
        return NULL;
    if (!track_offsets(seq, size, offset, active))
        return NULL;
    Track *tracks = calloc(TRACKS, sizeof *tracks);
    if (!tracks)
        return NULL;
    for (int i = 0; i < TRACKS; i++) {
        if (!offset[i])
            continue;
        const size_t end = track_end(offset, i, size);
        tracks[i].slot = i;
        if (parse_track(seq, offset[i], end, &tracks[i]) || resolve_loops(&tracks[i])) {
            tracks_free(tracks, TRACKS);
            return NULL;
        }
    }
    return tracks;
}

/* A loop without a count, which never ends. */
static bool endless_loop(const Ev *e) {
    if (e->type != EV_LOOP)
        return false;
    const bool uncounted = !e->c0 && !e->c1;
    return uncounted || e->c1 == 255;
}

int inst_midi_loops(const uint8_t *seq, size_t size) {
    uint32_t offset[TRACKS], division;
    size_t active;
    Track *tracks = read_song(seq, size, offset, &division, &active);
    if (!tracks)
        return -1;
    int loops = 0;
    for (int i = 0; i < TRACKS; i++)
        for (size_t k = 0; k < tracks[i].n; k++)
            loops |= endless_loop(&tracks[i].ev[k]);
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

/* What one event of a MIDI track gives the compact track. */
typedef enum { TAKE_BROKEN, TAKE_NOTHING, TAKE_EVENT } Taken;

/* Where a MIDI track is read, and the compact bytes that a mark of it keeps. */
typedef struct {
    const uint8_t *m;
    size_t at, end;
    int status;
    const uint8_t **keep;
    size_t *keep_size;
} MidiIn;

/* The sequencer specific event of this file. */
static Taken take_mark(MidiIn *in, const uint8_t *data, uint32_t len, Track *t, Ev *e) {
    if (data[4] == MARK_SLOT && len == 6) {
        if (data[5] >= TRACKS)
            return TAKE_BROKEN;
        t->slot = data[5];
        return TAKE_NOTHING;
    }
    if (data[4] == MARK_KEEP) {
        if (!*in->keep) {
            *in->keep = data + 5;
            *in->keep_size = len - 5;
        }
        return TAKE_NOTHING;
    }
    if (data[4] == MARK_ID && len == 6 && data[5] < 128) {
        e->type = EV_ID;
        e->a = data[5];
        return TAKE_EVENT;
    }
    if (data[4] == MARK_LOOP && len == 12) {
        e->type = EV_LOOP;
        e->c0 = data[5];
        e->c1 = data[6];
        e->value = be32(data + 7);
        e->skip = data[11];
        return TAKE_EVENT;
    }
    return TAKE_NOTHING;
}

/* A meta event or a system exclusive one. */
static Taken take_system(MidiIn *in, uint8_t byte, Track *t, Ev *e) {
    uint8_t type = 0;
    if (byte == 0xff) {
        if (in->at >= in->end)
            return TAKE_BROKEN;
        type = in->m[in->at++];
    }
    uint32_t len;
    if (!take_var(in->m, in->end, &in->at, &len) || len > in->end - in->at)
        return TAKE_BROKEN;
    const uint8_t *data = in->m + in->at;
    in->at += len;
    in->status = 0;
    if (byte != 0xff)
        return TAKE_NOTHING;
    if (type == 0x2f) {
        e->type = EV_END;
        return TAKE_EVENT;
    }
    if (type == 0x51 && len == 3) {
        e->type = EV_TEMPO;
        e->value = (uint32_t)data[0] << 16 | (uint32_t)data[1] << 8 | data[2];
        return e->value ? TAKE_EVENT : TAKE_NOTHING;
    }
    if (type == 0x7f && len >= 5 && !memcmp(data, tag, 4))
        return take_mark(in, data, len, t, e);
    return TAKE_NOTHING; /* text, time signature and the like have no place in a compact track */
}

static Taken take_channel(MidiIn *in, uint8_t byte, Ev *e) {
    uint8_t first = byte;
    if (byte >= 0x80) {
        if (byte >= 0xf0)
            return TAKE_BROKEN; /* a system message has no channel, 0xfe would read as a copy marker */
        in->status = byte;
        if (in->at >= in->end)
            return TAKE_BROKEN;
        first = in->m[in->at++];
    } else if (!in->status) {
        return TAKE_BROKEN;
    }
    unsigned kind = (unsigned)in->status >> 4;
    uint8_t second = 0;
    if (kind != 0xc && kind != 0xd) {
        if (in->at >= in->end)
            return TAKE_BROKEN;
        second = in->m[in->at++];
    }
    if (first > 127 || second > 127)
        return TAKE_BROKEN;
    e->type = EV_CH;
    e->status = (uint8_t)in->status;
    e->a = first;
    e->b = second;
    const bool silent = kind == 9 && !second;
    if (kind == 8 || silent) {
        e->type = EV_OFF;
        e->status = (uint8_t)(0x80 | (in->status & 15));
    }
    return TAKE_EVENT;
}

static int parse_midi_track(const uint8_t *m, size_t start, size_t end, Track *t,
                            const uint8_t **keep, size_t *keep_size) {
    MidiIn in = {.m = m, .at = start, .end = end, .keep = keep, .keep_size = keep_size};
    uint32_t tick = 0;
    bool done = false;
    while (in.at < end && !done) {
        uint32_t delta;
        if (!take_var(m, end, &in.at, &delta) || delta > UINT32_MAX - tick || in.at >= end)
            return -1;
        tick += delta;
        Ev e = {.tick = tick};
        uint8_t byte = m[in.at++];
        const bool system = byte == 0xff || byte == 0xf0 || byte == 0xf7;
        const Taken taken = system ? take_system(&in, byte, t, &e) : take_channel(&in, byte, &e);
        if (taken == TAKE_BROKEN)
            return -1;
        if (taken == TAKE_NOTHING)
            continue;
        done = e.type == EV_END;
        if (push(t, e))
            return -1;
    }
    if (!t->n || t->ev[t->n - 1].type != EV_END)
        return push(t, (Ev){.tick = tick, .type = EV_END});
    return 0;
}

static bool midi_head(const uint8_t *m, size_t n) {
    if (n < 14 || memcmp(m, "MThd", 4) != 0)
        return false;
    const uint32_t head = be32(m + 4);
    return head >= 6 && head <= n - 8;
}

static int parse_midi(const uint8_t *m, size_t n, Track **out, size_t *count, uint32_t *division,
                      const uint8_t **keep, size_t *keep_size) {
    *out = NULL;
    *count = 0;
    *keep = NULL;
    if (!midi_head(m, n))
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

/* True for an event whose delta or note length a compact track cannot say. */
static bool too_long(const Ev *e, uint32_t previous) {
    const bool note = e->type == EV_CH && (unsigned)e->status >> 4U == 9;
    const bool long_note = note && e->value > MAX_DELTA;
    return e->tick - previous > MAX_DELTA || long_note;
}

static void put_channel(Buf *b, const Ev *e, int *status) {
    unsigned kind = (unsigned)e->status >> 4;
    if (e->status != *status) {
        put(b, e->status);
        *status = e->status;
    }
    put(b, e->a);
    if (kind != 0xc && kind != 0xd)
        put(b, e->b);
    if (kind == 9)
        put_var(b, e->value, true);
}

/* A byte of an event's body, doubled when it would read as a copy marker. */
static void put_escaped(Buf *b, uint8_t byte) {
    put(b, byte);
    if (byte == 0xfe)
        put(b, 0xfe);
}

static void put_tempo(Buf *b, uint32_t value) {
    put(b, 0xff);
    put(b, 0x51);
    put_escaped(b, (uint8_t)(value >> 16));
    put_escaped(b, (uint8_t)(value >> 8));
    put_escaped(b, (uint8_t)value);
}

/* The events written so far: where each starts in the track and which event of the source it is. */
typedef struct {
    const size_t *place, *kept;
    size_t count, start;
} Written;

/* The loop event, the last of the written ones. Returns false when its target cannot be named. */
static bool put_loop(Buf *b, const Track *t, const Written *w, const Ev *e) {
    /* the first event at the target tick, then skip more: the event the loop restarts at */
    size_t at = 0, high = w->count - 1;
    while (at < high) {
        const size_t middle = at + (high - at) / 2;
        if (t->ev[w->kept[middle]].tick < e->value)
            at = middle + 1;
        else
            high = middle;
    }
    at += e->skip;
    if (at + 1 >= w->count || t->ev[w->kept[at]].tick != e->value)
        return false;
    put(b, 0xff);
    put(b, 0x2d);
    size_t after = b->n - w->start + 6;
    uint32_t distance = (uint32_t)(after - w->place[at]);
    if (distance < 8)
        return false;
    put(b, e->c0);
    put(b, e->c1);
    put32(b, distance);
    return true;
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
        /* skipped events add their deltas up, past what a track can say */
        if (too_long(e, previous))
            goto done;
        put_var(out, e->tick - previous, true);
        previous = e->tick;
        if (e->type == EV_CH) {
            put_channel(out, e, &status);
        } else if (e->type == EV_TEMPO) {
            status = 0;
            put_tempo(out, e->value);
        } else if (e->type == EV_ID) {
            status = 0;
            put(out, 0xff);
            put(out, 0x2e);
            put(out, e->a);
            put(out, 0xff);
        } else if (e->type == EV_LOOP) {
            status = 0;
            const Written so_far = {place, kept, written, start};
            if (!put_loop(out, t, &so_far, e))
                goto done;
        } else {
            put(out, 0xff);
            put(out, 0x2f);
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

/* Gives each track without a slot of its own the next one that is free. False when two claim one slot, or none is. */
static bool assign_slots(Track *tracks, size_t count) {
    bool taken[TRACKS] = {0};
    for (size_t i = 0; i < count; i++) {
        if (tracks[i].slot < 0)
            continue;
        if (taken[tracks[i].slot])
            return false;
        taken[tracks[i].slot] = true;
    }
    for (size_t i = 0, slot = 0; i < count; i++) {
        if (tracks[i].slot >= 0)
            continue;
        while (slot < TRACKS && taken[slot])
            slot++;
        if (slot == TRACKS)
            return false;
        tracks[i].slot = (int)slot;
        taken[slot++] = true;
    }
    return true;
}

static int encode_compact(Track *tracks, size_t count, uint32_t division, size_t room,
                          uint8_t *seq) {
    if (!assign_slots(tracks, count))
        return -1;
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
