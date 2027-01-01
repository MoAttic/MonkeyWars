/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "renderer/r_interp.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

enum {
    R_INTERP_INIT_TRACKS = 2048u,
    R_INTERP_INIT_BINDS = 2048u,
    R_INTERP_INIT_CUTS = 128u,
    R_INTERP_STALE_TICKS = 8u
};

/* The sub index of the place of an owner, apart from the static model it may draw (kind simple, sub 0). */
static const uint32_t R_INTERP_PLACE_SUB = UINT32_MAX;

static const float R_INTERP_TELEPORT_DIST_SQ = 2048.0f * 2048.0f;

typedef struct {
    uint64_t owner;
    uint64_t tag;
    uint64_t last_tick;
    uint32_t kind;
    uint32_t sub;
    float prev[16];
    float curr[16];
    float eye[16]; /* the eye that prev and curr stand against, while held */
    uint8_t used;
    uint8_t snapped;
    uint8_t moved;
    uint8_t held;
} InterpTrack;

typedef struct {
    uintptr_t addr;
    uint32_t gen;
    uint32_t track_index;
} InterpBind;

typedef struct {
    uint64_t owner;
    uint64_t armed_tick;
    uint64_t consumed_tick;
    uint8_t used;
    uint8_t consumed;
} InterpCut;

/* What one record left on its tick, by value and by address: the graphics work may draw a frame one tick
 * after the game built it, and then the matrices to look up are those the frame's own tick recorded. */
typedef struct {
    uintptr_t addr;
    uint64_t owner;
    uint32_t kind;
    uint32_t sub;
    float prev[16];
    float curr[16];
    uint8_t snapped;
    uint8_t moved;
} InterpSnap;

typedef struct {
    uintptr_t addr;
    uint32_t slot_plus_one; /* 0: empty */
} InterpSnapBind;

typedef struct {
    InterpSnap *items;
    size_t count;
    size_t cap;
    InterpSnapBind *binds;
    size_t bind_cap; /* a power of two, or 0 */
} InterpTickSnap;

struct R_InterpState {
    InterpTickSnap snaps[2]; /* [tick & 1] is the current tick, the other one the tick before */
    uint64_t tick;
    uint64_t unseen_before; /* the ticks in a row right before this one that no picture showed */
    bool unseen;            /* no picture shows this tick */
    uint32_t bind_gen;
    size_t track_cap;
    size_t track_count;
    InterpTrack *tracks;
    size_t bind_cap;
    size_t bind_count;
    InterpBind *binds;
    size_t cut_cap;
    size_t cut_count;
    InterpCut *cuts;
    size_t active_cameras;
};

static uint64_t mix64(uint64_t x)
{
    x ^= x >> 30u;
    x *= UINT64_C(0xbf58476d1ce4e5b9);
    x ^= x >> 27u;
    x *= UINT64_C(0x94d049bb133111eb);
    x ^= x >> 31u;
    return x;
}

static uint64_t hash_track(uint64_t owner, uint32_t kind, uint32_t sub)
{
    uint64_t h = mix64(owner);
    h ^= mix64(((uint64_t)kind << 32u) | (uint64_t)sub);
    return mix64(h);
}

static uint64_t hash_addr(uintptr_t addr)
{
    return mix64((uint64_t)addr);
}

static bool is_affine_world_kind(uint32_t kind)
{
    const bool bodied = kind == R_INTERP_ACTOR_BONE || kind == R_INTERP_SIMPLE || kind == R_INTERP_PARTICLE;
    const bool effect = kind == R_INTERP_FX_QUAD || kind == R_INTERP_RIBBON || kind == R_INTERP_MARKER;
    return bodied || effect;
}

static bool matrices_equal(const float a[16], const float b[16])
{
    for (int i = 0; i < 16; ++i) {
        if (a[i] != b[i]) {
            return false;
        }
    }
    return true;
}

static bool matrix_finite(const float m[16])
{
    for (int i = 0; i < 16; ++i) {
        if (!isfinite(m[i])) {
            return false;
        }
    }
    return true;
}

static bool is_camera_kind(uint32_t kind);
static bool camera_pose_jump(const float prev[16], const float curr[16]);

/* A tick to tick change no real motion makes. The check runs once per fixed simulation tick on the published poses, so
 * it never depends on how many frames the renderer draws between two ticks. */
static bool is_teleport_jump(const float prev[16], const float curr[16], uint32_t kind)
{
    if (is_camera_kind(kind)) {
        return camera_pose_jump(prev, curr);
    }
    if (!is_affine_world_kind(kind)) {
        return false;
    }
    const float dx = curr[12] - prev[12];
    const float dy = curr[13] - prev[13];
    const float dz = curr[14] - prev[14];
    const float d2 = dx * dx + dy * dy + dz * dz;
    return !(d2 <= R_INTERP_TELEPORT_DIST_SQ);
}

static bool alloc_tables(R_InterpState *s, size_t track_cap, size_t bind_cap, size_t cut_cap)
{
    s->tracks = calloc(track_cap, sizeof(*s->tracks));
    s->binds = calloc(bind_cap, sizeof(*s->binds));
    s->cuts = calloc(cut_cap, sizeof(*s->cuts));
    if (!s->tracks || !s->binds || !s->cuts) {
        free(s->tracks);
        free(s->binds);
        free(s->cuts);
        s->tracks = NULL;
        s->binds = NULL;
        s->cuts = NULL;
        return false;
    }
    s->track_cap = track_cap;
    s->bind_cap = bind_cap;
    s->cut_cap = cut_cap;
    return true;
}

R_InterpState *R_InterpCreate(void)
{
    R_InterpState *s = calloc(1, sizeof(*s));
    if (!s) {
        return NULL;
    }
    if (!alloc_tables(s, R_INTERP_INIT_TRACKS, R_INTERP_INIT_BINDS, R_INTERP_INIT_CUTS)) {
        free(s);
        return NULL;
    }
    s->bind_gen = 1u;
    return s;
}

static void snap_clear(InterpTickSnap *snap);
static void snap_free(InterpTickSnap *snap);

void R_InterpDestroy(R_InterpState *state)
{
    if (!state) {
        return;
    }
    snap_free(&state->snaps[0]);
    snap_free(&state->snaps[1]);
    free(state->tracks);
    free(state->binds);
    free(state->cuts);
    free(state);
}

void R_InterpReset(R_InterpState *state)
{
    if (!state) {
        return;
    }
    if (state->tracks && state->track_cap > 0) {
        memset(state->tracks, 0, state->track_cap * sizeof(*state->tracks));
    }
    if (state->binds && state->bind_cap > 0) {
        memset(state->binds, 0, state->bind_cap * sizeof(*state->binds));
    }
    if (state->cuts && state->cut_cap > 0) {
        memset(state->cuts, 0, state->cut_cap * sizeof(*state->cuts));
    }
    state->track_count = 0;
    state->bind_count = 0;
    state->cut_count = 0;
    state->active_cameras = 0;
    state->bind_gen = 1u;
    state->tick++;
    state->unseen_before = 0;
    state->unseen = false;
    snap_clear(&state->snaps[0]);
    snap_clear(&state->snaps[1]);
}

static bool rehash_cuts(R_InterpState *state, size_t new_cap, bool prune_consumed)
{
    InterpCut *fresh = calloc(new_cap, sizeof(*fresh));
    if (!fresh) {
        return false;
    }
    const size_t mask = new_cap - 1u;
    size_t kept = 0;
    for (size_t i = 0; i < state->cut_cap; ++i) {
        const InterpCut *c = &state->cuts[i];
        if (!c->used) {
            continue;
        }
        if (prune_consumed && c->consumed && c->consumed_tick < state->tick) {
            continue;
        }
        size_t slot = (size_t)mix64(c->owner) & mask;
        while (fresh[slot].used) {
            slot = (slot + 1u) & mask;
        }
        fresh[slot] = *c;
        kept++;
    }
    free(state->cuts);
    state->cuts = fresh;
    state->cut_cap = new_cap;
    state->cut_count = kept;
    return true;
}

static bool rehash_tracks(R_InterpState *state, size_t new_cap)
{
    InterpTrack *fresh = calloc(new_cap, sizeof(*fresh));
    if (!fresh) {
        return false;
    }
    const size_t mask = new_cap - 1u;
    size_t kept = 0;
    uint32_t *remap = NULL;
    if (state->bind_count > 0) {
        remap = malloc(state->track_cap * sizeof(*remap));
        if (!remap) {
            free(fresh);
            return false;
        }
        memset(remap, 0xff, state->track_cap * sizeof(*remap));
    }
    for (size_t i = 0; i < state->track_cap; ++i) {
        const InterpTrack *t = &state->tracks[i];
        if (!t->used) {
            continue;
        }
        if (t->last_tick + R_INTERP_STALE_TICKS + state->unseen_before < state->tick) {
            continue;
        }
        size_t slot = (size_t)hash_track(t->owner, t->kind, t->sub) & mask;
        while (fresh[slot].used) {
            slot = (slot + 1u) & mask;
        }
        fresh[slot] = *t;
        if (remap) {
            remap[i] = (uint32_t)slot;
        }
        kept++;
    }
    if (remap) {
        for (size_t i = 0; i < state->bind_cap; ++i) {
            if (state->binds[i].gen == state->bind_gen) {
                const uint32_t old_idx = state->binds[i].track_index;
                if (old_idx < state->track_cap && remap[old_idx] != UINT32_MAX) {
                    state->binds[i].track_index = remap[old_idx];
                } else {
                    state->binds[i].gen = 0;
                }
            }
        }
        free(remap);
    }
    free(state->tracks);
    state->tracks = fresh;
    state->track_cap = new_cap;
    state->track_count = kept;
    return true;
}

static bool grow_binds(R_InterpState *state, size_t new_cap)
{
    InterpBind *fresh = calloc(new_cap, sizeof(*fresh));
    if (!fresh) {
        return false;
    }
    const size_t mask = new_cap - 1u;
    for (size_t i = 0; i < state->bind_cap; ++i) {
        const InterpBind *b = &state->binds[i];
        if (b->gen != state->bind_gen) {
            continue;
        }
        size_t slot = (size_t)hash_addr(b->addr) & mask;
        while (fresh[slot].gen == state->bind_gen) {
            slot = (slot + 1u) & mask;
        }
        fresh[slot] = *b;
    }
    free(state->binds);
    state->binds = fresh;
    state->bind_cap = new_cap;
    return true;
}

void R_InterpBeginTick(R_InterpState *state)
{
    if (!state) {
        return;
    }
    state->tick++;
    state->unseen_before = state->unseen ? state->unseen_before + 1u : 0u;
    state->unseen = false;
    snap_clear(&state->snaps[state->tick & 1u]); /* it held the tick before the last one */
    state->bind_count = 0;
    state->active_cameras = 0;
    state->bind_gen++;
    if (state->bind_gen == 0u) {
        memset(state->binds, 0, state->bind_cap * sizeof(*state->binds));
        state->bind_gen = 1u;
    }
    if (state->cut_count > 0) {
        (void)rehash_cuts(state, state->cut_cap, true);
    }
    if (state->track_count * 10u >= state->track_cap * 6u) {
        (void)rehash_tracks(state, state->track_cap);
        if (state->track_count * 10u >= state->track_cap * 5u) {
            (void)rehash_tracks(state, state->track_cap * 2u);
        }
    }
}

void R_InterpTickUnseen(R_InterpState *state)
{
    if (state) {
        state->unseen = true;
    }
}

void R_InterpCutOwner(R_InterpState *state, uint64_t owner)
{
    if (!state || !owner) {
        return;
    }
    if ((state->cut_count + 1u) * 10u >= state->cut_cap * 6u) {
        if (!rehash_cuts(state, state->cut_cap * 2u, true)) {
            return;
        }
    }
    const size_t mask = state->cut_cap - 1u;
    size_t slot = (size_t)mix64(owner) & mask;
    while (state->cuts[slot].used) {
        if (state->cuts[slot].owner == owner) {
            state->cuts[slot].armed_tick = state->tick;
            state->cuts[slot].consumed = 0;
            return;
        }
        slot = (slot + 1u) & mask;
    }
    state->cuts[slot].owner = owner;
    state->cuts[slot].armed_tick = state->tick;
    state->cuts[slot].consumed_tick = 0;
    state->cuts[slot].used = 1;
    state->cuts[slot].consumed = 0;
    state->cut_count++;
}

static bool owner_has_cut_for_tick(R_InterpState *state, uint64_t owner)
{
    if (!state || !owner || state->cut_count == 0) {
        return false;
    }
    const size_t mask = state->cut_cap - 1u;
    size_t slot = (size_t)mix64(owner) & mask;
    while (state->cuts[slot].used) {
        if (state->cuts[slot].owner == owner) {
            InterpCut *c = &state->cuts[slot];
            if (!c->consumed) {
                c->consumed = 1;
                c->consumed_tick = state->tick;
                return true;
            }
            return c->consumed_tick == state->tick;
        }
        slot = (slot + 1u) & mask;
    }
    return false;
}

static void bind_addr_to_track(R_InterpState *state, uintptr_t addr, uint32_t track_index)
{
    if (!addr) {
        return;
    }
    if ((state->bind_count + 1u) * 10u >= state->bind_cap * 6u) {
        if (!grow_binds(state, state->bind_cap * 2u)) {
            return;
        }
    }
    const size_t mask = state->bind_cap - 1u;
    size_t slot = (size_t)hash_addr(addr) & mask;
    while (state->binds[slot].gen == state->bind_gen) {
        if (state->binds[slot].addr == addr) {
            state->binds[slot].track_index = track_index;
            return;
        }
        slot = (slot + 1u) & mask;
    }
    state->binds[slot].addr = addr;
    state->binds[slot].gen = state->bind_gen;
    state->binds[slot].track_index = track_index;
    state->bind_count++;
}

static void snap_clear(InterpTickSnap *snap)
{
    snap->count = 0;
    if (snap->binds && snap->bind_cap > 0) {
        memset(snap->binds, 0, snap->bind_cap * sizeof(*snap->binds));
    }
}

static void snap_free(InterpTickSnap *snap)
{
    free(snap->items);
    free(snap->binds);
    memset(snap, 0, sizeof(*snap));
}

static bool snap_grow_binds(InterpTickSnap *snap, size_t want)
{
    size_t cap = snap->bind_cap ? snap->bind_cap : 2048u;
    while (cap < want * 2u) {
        cap *= 2u;
    }
    if (cap == snap->bind_cap) {
        return true;
    }
    InterpSnapBind *binds = calloc(cap, sizeof(*binds));
    if (!binds) {
        return false;
    }
    for (size_t i = 0; i < snap->count; ++i) {
        size_t slot = (size_t)hash_addr(snap->items[i].addr) & (cap - 1u);
        while (binds[slot].slot_plus_one) {
            slot = (slot + 1u) & (cap - 1u);
        }
        binds[slot].addr = snap->items[i].addr;
        binds[slot].slot_plus_one = (uint32_t)i + 1u;
    }
    free(snap->binds);
    snap->binds = binds;
    snap->bind_cap = cap;
    return true;
}

/* The track as the record just left it, under its address. A second record of one address on the tick replaces the
 * first. */
static void snap_add(InterpTickSnap *snap, uintptr_t addr, const InterpTrack *track)
{
    if (!addr) {
        return;
    }
    if (!snap_grow_binds(snap, snap->count + 1u)) {
        return;
    }
    size_t slot = (size_t)hash_addr(addr) & (snap->bind_cap - 1u);
    size_t index = snap->count;
    while (snap->binds[slot].slot_plus_one) {
        if (snap->binds[slot].addr == addr) {
            index = snap->binds[slot].slot_plus_one - 1u;
            break;
        }
        slot = (slot + 1u) & (snap->bind_cap - 1u);
    }
    if (index == snap->count) {
        if (snap->count == snap->cap) {
            const size_t cap = snap->cap ? snap->cap * 2u : 1024u;
            InterpSnap *grown = realloc(snap->items, cap * sizeof(*grown));
            if (!grown) {
                return;
            }
            snap->items = grown;
            snap->cap = cap;
        }
        snap->binds[slot].addr = addr;
        snap->binds[slot].slot_plus_one = (uint32_t)index + 1u;
        snap->count++;
    }
    InterpSnap *item = &snap->items[index];
    item->addr = addr;
    item->owner = track->owner;
    item->kind = track->kind;
    item->sub = track->sub;
    memcpy(item->prev, track->prev, sizeof(item->prev));
    memcpy(item->curr, track->curr, sizeof(item->curr));
    item->snapped = track->snapped;
    item->moved = track->moved;
}

/* The determinant of the upper 3x3, in double. */
static double determinant3(const float m[16])
{
    return (double)m[0] * ((double)m[5] * (double)m[10] - (double)m[6] * (double)m[9]) -
           (double)m[1] * ((double)m[4] * (double)m[10] - (double)m[6] * (double)m[8]) +
           (double)m[2] * ((double)m[4] * (double)m[9] - (double)m[5] * (double)m[8]);
}

/* Moves an affine matrix from where it stands against one eye to where it stands the same way against another:
 * m * inverse(from) * to, row vectors. The offset from the old eye is taken first and in double, so a walk far from the
 * world origin loses nothing. from has an inverse: R_InterpRecordHeld checked it. */
static void ride_eye(float m[16], const float from[16], const float to[16])
{
    const double inv_det = 1.0 / determinant3(from);
    double inverse[9], turn[9];
    for (int r = 0; r < 3; ++r) {
        for (int c = 0; c < 3; ++c) {
            const int r1 = (r + 1) % 3, r2 = (r + 2) % 3, c1 = (c + 1) % 3, c2 = (c + 2) % 3;
            inverse[c * 3 + r] =
                ((double)from[r1 * 4 + c1] * (double)from[r2 * 4 + c2] - (double)from[r1 * 4 + c2] * (double)from[r2 * 4 + c1]) * inv_det;
        }
    }
    for (int r = 0; r < 3; ++r) {
        for (int c = 0; c < 3; ++c) {
            turn[r * 3 + c] = inverse[r * 3 + 0] * (double)to[c] + inverse[r * 3 + 1] * (double)to[4 + c] + inverse[r * 3 + 2] * (double)to[8 + c];
        }
    }
    for (int r = 0; r < 4; ++r) {
        double row[3];
        for (int c = 0; c < 3; ++c) {
            row[c] = (double)m[r * 4 + c] - (r == 3 ? (double)from[12 + c] : 0.0);
        }
        for (int c = 0; c < 3; ++c) {
            const double turned = row[0] * turn[c] + row[1] * turn[3 + c] + row[2] * turn[6 + c];
            m[r * 4 + c] = (float)(turned + (r == 3 ? (double)to[12 + c] : 0.0));
        }
    }
}

/* Where the probe for a track ends: its slot, or the free one it would take. */
static size_t track_slot(const R_InterpState *state, uint64_t owner, uint32_t kind, uint32_t sub)
{
    const size_t mask = state->track_cap - 1u;
    size_t slot = (size_t)hash_track(owner, kind, sub) & mask;
    for (; state->tracks[slot].used; slot = (slot + 1u) & mask) {
        const InterpTrack *track = &state->tracks[slot];
        if (track->owner == owner && track->kind == kind && track->sub == sub) {
            break;
        }
    }
    return slot;
}

/* Cuts a track to a matrix: it did not move there from anywhere. */
static void track_snap(InterpTrack *track, const float curr[16])
{
    memcpy(track->prev, curr, 16u * sizeof(float));
    track->snapped = 1;
    track->moved = 0;
}

/* Brings a track to the eye it is recorded against. True when it has no motion from where it was: it was taken into the hand
 * or let go, or its tag names another thing. */
static bool track_ride(InterpTrack *track, uint64_t tag, const float eye[16])
{
    if (track->held != (eye != NULL)) {
        return true;
    }
    if (eye && !matrices_equal(track->eye, eye)) {
        ride_eye(track->prev, track->eye, eye);
        ride_eye(track->curr, track->eye, eye);
    }
    return track->tag != tag;
}

/* Whether a matrix lies too far from the previous one of a moving track to blend. */
static bool jumps_from_prev(const InterpTrack *track, const float curr[16])
{
    return !track->snapped && is_teleport_jump(track->prev, curr, track->kind);
}

/* A track recorded again on its tick (e.g. pause/cinema double update or multi-pass): prev from tick - 1 stays. */
static void track_repeat(InterpTrack *track, bool cut, const float curr[16])
{
    if (cut || jumps_from_prev(track, curr)) {
        track_snap(track, curr);
        return;
    }
    track->moved = (!track->snapped && !matrices_equal(track->prev, curr)) ? 1u : 0u;
}

/* A track recorded on a later tick. It moves on from the tick before, and starts again after a gap. What only the draw
 * records misses the ticks that no picture showed. That is no gap: it moved evenly over them, so the tick before is the
 * last step of that way, and a jump is judged by one step as on every other tick. */
static void track_advance(InterpTrack *track, const R_InterpState *state, bool cut, const float curr[16])
{
    const uint64_t steps = state->tick - track->last_tick;
    if (cut || steps > state->unseen_before + 1u) {
        track_snap(track, curr);
        return;
    }
    float before[16];
    memcpy(before, track->curr, sizeof(before));
    if (steps > 1u) {
        R_InterpEvalMatrix(track->curr, curr, (float)(steps - 1u) / (float)steps, track->kind, before);
    }
    if (is_teleport_jump(before, curr, track->kind)) {
        track_snap(track, curr);
        return;
    }
    memcpy(track->prev, before, sizeof(before));
    track->snapped = 0;
    track->moved = !matrices_equal(track->prev, curr) ? 1u : 0u;
}

/* Opens the first tick and makes room for one more track. False when memory ran out. */
static bool tracks_ready(R_InterpState *state)
{
    if (state->tick == 0) {
        R_InterpBeginTick(state);
    }
    const bool full = (state->track_count + 1u) * 10u >= state->track_cap * 6u;
    return !full || rehash_tracks(state, state->track_cap * 2u);
}

/* One record of a track. eye is null for a matrix that stands in the world, and the eye of a held one. */
static void record_track(R_InterpState *state, uint64_t owner, uint32_t kind, uint32_t sub, uint64_t tag,
                         uintptr_t addr, const float curr[16], const float eye[16], uint32_t flags)
{
    /* A matrix that is not finite is not published: blending it would spread NaN over the picture, and the draw
     * keeps the matrix the game built. */
    const bool given = state && owner && curr;
    if (!given || kind >= R_INTERP_KIND_COUNT || !matrix_finite(curr)) {
        return;
    }
    if (!tracks_ready(state)) {
        return;
    }
    bool cut = owner_has_cut_for_tick(state, owner) || (flags & (uint32_t)R_INTERP_FLAG_SNAP) != 0u;
    const size_t slot = track_slot(state, owner, kind, sub);
    InterpTrack *track = &state->tracks[slot];
    const bool again = track->used && track->last_tick == state->tick;
    if (!track->used) {
        track->used = 1;
        track->owner = owner;
        track->kind = kind;
        track->sub = sub;
        track_snap(track, curr);
        state->track_count++;
    } else {
        cut = track_ride(track, tag, eye) || cut;
        if (again) {
            track_repeat(track, cut, curr);
        } else {
            track_advance(track, state, cut, curr);
        }
    }
    if (!again && kind == R_INTERP_CAMERA_PROJ) {
        state->active_cameras++;
    }
    memcpy(track->curr, curr, 16u * sizeof(float));
    track->tag = tag;
    track->last_tick = state->tick;
    track->held = eye != NULL;
    if (eye) {
        memcpy(track->eye, eye, 16u * sizeof(float));
    }
    bind_addr_to_track(state, addr, (uint32_t)slot);
    snap_add(&state->snaps[state->tick & 1u], addr, track);
}

void R_InterpRecord(R_InterpState *state, uint64_t owner, uint32_t kind, uint32_t sub, uint64_t tag,
                    uintptr_t addr, const float curr[16], uint32_t flags)
{
    record_track(state, owner, kind, sub, tag, addr, curr, NULL, flags);
}

void R_InterpRecordHeld(R_InterpState *state, uint64_t owner, uint32_t sub, uint64_t tag, const float eye[16],
                        const float curr[16])
{
    if (!eye || !matrix_finite(eye) || !(fabs(determinant3(eye)) > 1e-12)) {
        return;
    }
    record_track(state, owner, R_INTERP_ACTOR_BONE, sub, tag, 0, curr, eye, R_INTERP_FLAG_NONE);
}

bool R_InterpOwnerCut(R_InterpState *state, uint64_t owner)
{
    return owner_has_cut_for_tick(state, owner);
}

void R_InterpRecordPackedFixed(R_InterpState *state, uint64_t owner, uint32_t kind, uint32_t sub, uint64_t tag,
                               uintptr_t addr, const void *packed_fixed_64b, uint32_t flags)
{
    if (!packed_fixed_64b) {
        return;
    }
    int32_t words[16];
    memcpy(words, packed_fixed_64b, sizeof(words));
    float mf[16];
    for (int i = 0; i < 4; ++i) {
        for (int j = 0; j < 4; j += 2) {
            const int32_t int_part = words[i * 2 + j / 2];
            const uint32_t frac_part = (uint32_t)words[8 + i * 2 + j / 2];
            mf[i * 4 + j] = (float)(int32_t)(((uint32_t)int_part & 0xffff0000u) | (frac_part >> 16u)) / 65536.0f;
            mf[i * 4 + j + 1] =
                (float)(int32_t)(((uint32_t)int_part << 16u) | (frac_part & 0x0000ffffu)) / 65536.0f;
        }
    }
    R_InterpRecord(state, owner, kind, sub, tag, addr, mf, flags);
}

bool R_InterpLookupAddr(const R_InterpState *state, uintptr_t addr, R_InterpSample *out)
{
    if (!state || !addr || state->bind_count == 0) {
        return false;
    }
    const size_t mask = state->bind_cap - 1u;
    size_t slot = (size_t)hash_addr(addr) & mask;
    while (state->binds[slot].gen == state->bind_gen) {
        if (state->binds[slot].addr == addr) {
            const uint32_t idx = state->binds[slot].track_index;
            if (idx >= state->track_cap || !state->tracks[idx].used) {
                return false;
            }
            const InterpTrack *t = &state->tracks[idx];
            if (out) {
                memcpy(out->prev, t->prev, 16u * sizeof(float));
                memcpy(out->curr, t->curr, 16u * sizeof(float));
                out->owner = t->owner;
                out->kind = t->kind;
                out->sub = t->sub;
                out->snapped = t->snapped;
                out->moved = t->moved;
            }
            return true;
        }
        slot = (slot + 1u) & mask;
    }
    return false;
}

bool R_InterpLookupAddrAt(const R_InterpState *state, uintptr_t addr, uint64_t tick, R_InterpSample *out)
{
    if (!state || !addr) {
        return false;
    }
    if (tick != state->tick && tick + 1u != state->tick) {
        return false;
    }
    const InterpTickSnap *snap = &state->snaps[tick & 1u];
    if (snap->count == 0 || snap->bind_cap == 0) {
        return false;
    }
    const size_t mask = snap->bind_cap - 1u;
    size_t slot = (size_t)hash_addr(addr) & mask;
    while (snap->binds[slot].slot_plus_one) {
        if (snap->binds[slot].addr == addr) {
            const InterpSnap *item = &snap->items[snap->binds[slot].slot_plus_one - 1u];
            if (out) {
                memcpy(out->prev, item->prev, 16u * sizeof(float));
                memcpy(out->curr, item->curr, 16u * sizeof(float));
                out->owner = item->owner;
                out->kind = item->kind;
                out->sub = item->sub;
                out->snapped = item->snapped;
                out->moved = item->moved;
            }
            return true;
        }
        slot = (slot + 1u) & mask;
    }
    return false;
}

/**
 * Finds the sample an owner published for one kind and sub index on the newest tick that recorded it.
 *
 * @param state Registry to search.
 * @param owner Engine identity that recorded the matrix. Zero never matches.
 * @param kind R_InterpKind the owner recorded under.
 * @param sub Sub index the owner recorded under, such as a bone index.
 * @param out Receives the sample, or nullptr to only test.
 * @return True when the owner recorded that track.
 */
bool R_InterpLookupOwner(const R_InterpState *state, uint64_t owner, uint32_t kind, uint32_t sub, R_InterpSample *out)
{
    const bool held = state && owner;
    if (!held || state->track_count == 0 || kind >= R_INTERP_KIND_COUNT) {
        return false;
    }
    const size_t mask = state->track_cap - 1u;
    size_t slot = (size_t)hash_track(owner, kind, sub) & mask;
    while (state->tracks[slot].used) {
        const InterpTrack *t = &state->tracks[slot];
        if (t->owner == owner && t->kind == kind && t->sub == sub) {
            if (out) {
                memcpy(out->prev, t->prev, 16u * sizeof(float));
                memcpy(out->curr, t->curr, 16u * sizeof(float));
                out->owner = t->owner;
                out->kind = t->kind;
                out->sub = t->sub;
                out->snapped = t->snapped;
                out->moved = t->moved;
            }
            return true;
        }
        slot = (slot + 1u) & mask;
    }
    return false;
}

void R_InterpRecordPlace(R_InterpState *state, uint64_t owner, uint64_t tag, const float place[3])
{
    if (!place) {
        return;
    }
    const float at[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, place[0], place[1], place[2], 1};
    R_InterpRecord(state, owner, R_INTERP_SIMPLE, R_INTERP_PLACE_SUB, tag, 0, at, R_INTERP_FLAG_NONE);
}

bool R_InterpStep(const R_InterpState *state, uint64_t owner, float step[3])
{
    step[0] = step[1] = step[2] = 0.0f;
    if (!state || !owner || state->track_count == 0) {
        return false;
    }
    const size_t mask = state->track_cap - 1u;
    size_t slot = (size_t)hash_track(owner, R_INTERP_SIMPLE, R_INTERP_PLACE_SUB) & mask;
    while (state->tracks[slot].used) {
        const InterpTrack *t = &state->tracks[slot];
        if (t->owner == owner && t->kind == R_INTERP_SIMPLE && t->sub == R_INTERP_PLACE_SUB) {
            if (t->last_tick != state->tick || !t->moved) {
                return false;
            }
            for (int i = 0; i < 3; ++i) {
                step[i] = t->curr[12 + i] - t->prev[12 + i];
            }
            return true;
        }
        slot = (slot + 1u) & mask;
    }
    return false;
}

uint64_t R_InterpTick(const R_InterpState *state)
{
    return state ? state->tick : 0u;
}

size_t R_InterpActiveCameraCount(const R_InterpState *state)
{
    return state ? state->active_cameras : 0u;
}

size_t R_InterpBindingCount(const R_InterpState *state)
{
    return state ? state->bind_count : 0u;
}

/* Converts a row-major 3x3 rotation matrix (row vectors v' = v * R) to a quaternion near unit length, x y z w. */
static void quat_from_rows(const float r[9], float q[4])
{
    const float trace = r[0] + r[4] + r[8];
    if (trace > 0.0f) {
        const float t = sqrtf(trace + 1.0f) * 2.0f;
        q[3] = 0.25f * t;
        q[0] = (r[5] - r[7]) / t;
        q[1] = (r[6] - r[2]) / t;
        q[2] = (r[1] - r[3]) / t;
    } else if (r[0] > r[4] && r[0] > r[8]) {
        const float t = sqrtf(1.0f + r[0] - r[4] - r[8]) * 2.0f;
        q[3] = (r[5] - r[7]) / t;
        q[0] = 0.25f * t;
        q[1] = (r[1] + r[3]) / t;
        q[2] = (r[2] + r[6]) / t;
    } else if (r[4] > r[8]) {
        const float t = sqrtf(1.0f + r[4] - r[0] - r[8]) * 2.0f;
        q[3] = (r[6] - r[2]) / t;
        q[0] = (r[1] + r[3]) / t;
        q[1] = 0.25f * t;
        q[2] = (r[5] + r[7]) / t;
    } else {
        const float t = sqrtf(1.0f + r[8] - r[0] - r[4]) * 2.0f;
        q[3] = (r[1] - r[3]) / t;
        q[0] = (r[2] + r[6]) / t;
        q[1] = (r[5] + r[7]) / t;
        q[2] = 0.25f * t;
    }
}

/* Split the upper 3x3 into a unit quaternion and one scale per row (a bone scaled along one axis keeps its rotation
 * through a blend instead of falling to the entry by entry blend). Shear and mirrors have no such split. A blend turns the
 * first row of two mirrored matrices round before it splits them. */
static bool extract_rigid_trs(const float m[16], float q[4], float scale_out[3])
{
    const bool projective = fabsf(m[3]) > 1e-4f || fabsf(m[7]) > 1e-4f || fabsf(m[11]) > 1e-4f;
    if (projective || fabsf(m[15] - 1.0f) > 1e-3f) {
        return false;
    }
    const float sx = sqrtf(m[0] * m[0] + m[1] * m[1] + m[2] * m[2]);
    const float sy = sqrtf(m[4] * m[4] + m[5] * m[5] + m[6] * m[6]);
    const float sz = sqrtf(m[8] * m[8] + m[9] * m[9] + m[10] * m[10]);
    if (!(sx > 1e-4f && sy > 1e-4f && sz > 1e-4f)) {
        return false;
    }
    const float ix = 1.0f / sx, iy = 1.0f / sy, iz = 1.0f / sz;
    const float r00 = m[0] * ix, r01 = m[1] * ix, r02 = m[2] * ix;
    const float r10 = m[4] * iy, r11 = m[5] * iy, r12 = m[6] * iy;
    const float r20 = m[8] * iz, r21 = m[9] * iz, r22 = m[10] * iz;

    const float d01 = r00 * r10 + r01 * r11 + r02 * r12;
    const float d02 = r00 * r20 + r01 * r21 + r02 * r22;
    const float d12 = r10 * r20 + r11 * r21 + r12 * r22;
    if (fabsf(d01) > 2e-2f || fabsf(d02) > 2e-2f || fabsf(d12) > 2e-2f) {
        return false;
    }
    /* Right-handed check (reject mirrors/reflections). */
    const float cx = r01 * r12 - r02 * r11;
    const float cy = r02 * r10 - r00 * r12;
    const float cz = r00 * r11 - r01 * r10;
    const float det = cx * r20 + cy * r21 + cz * r22;
    if (det <= 0.5f) {
        return false;
    }

    const float rows[9] = {r00, r01, r02, r10, r11, r12, r20, r21, r22};
    float turn[4];
    quat_from_rows(rows, turn);
    const float x = turn[0], y = turn[1], z = turn[2], w = turn[3];
    const float qlen = sqrtf(w * w + x * x + y * y + z * z);
    if (!(qlen > 1e-6f)) {
        return false;
    }
    const float qinv = 1.0f / qlen;
    q[0] = x * qinv;
    q[1] = y * qinv;
    q[2] = z * qinv;
    q[3] = w * qinv;
    scale_out[0] = sx;
    scale_out[1] = sy;
    scale_out[2] = sz;
    return true;
}

/* True when the upper 3x3 turns a right hand into a left one. */
static bool mirrors(const float m[16])
{
    return m[0] * (m[5] * m[10] - m[6] * m[9]) - m[1] * (m[4] * m[10] - m[6] * m[8]) +
               m[2] * (m[4] * m[9] - m[5] * m[8]) <
           0.0f;
}

static void slerp_quat(const float a[4], const float b_in[4], float t, float out[4])
{
    float b[4] = {b_in[0], b_in[1], b_in[2], b_in[3]};
    float dot = a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3];
    if (dot < 0.0f) {
        dot = -dot;
        b[0] = -b[0];
        b[1] = -b[1];
        b[2] = -b[2];
        b[3] = -b[3];
    }
    float k0, k1;
    if (dot > 0.9995f) {
        k0 = 1.0f - t;
        k1 = t;
    } else {
        if (dot > 1.0f) {
            dot = 1.0f;
        }
        const float theta = acosf(dot);
        const float sin_theta = sinf(theta);
        k0 = sinf((1.0f - t) * theta) / sin_theta;
        k1 = sinf(t * theta) / sin_theta;
    }
    out[0] = a[0] * k0 + b[0] * k1;
    out[1] = a[1] * k0 + b[1] * k1;
    out[2] = a[2] * k0 + b[2] * k1;
    out[3] = a[3] * k0 + b[3] * k1;
    const float len = sqrtf(out[0] * out[0] + out[1] * out[1] + out[2] * out[2] + out[3] * out[3]);
    if (len > 1e-6f) {
        const float inv = 1.0f / len;
        out[0] *= inv;
        out[1] *= inv;
        out[2] *= inv;
        out[3] *= inv;
    }
}

/* The upper 3x3 of out (row major, scaled by s) and its fourth column and row cleared. */
static void rotation_from_quat(const float q[4], float s, float out[16])
{
    const float x = q[0], y = q[1], z = q[2], w = q[3];
    const float xx = x * x, yy = y * y, zz = z * z;
    const float xy = x * y, xz = x * z, yz = y * z;
    const float wx = w * x, wy = w * y, wz = w * z;

    out[0] = (1.0f - 2.0f * (yy + zz)) * s;
    out[1] = (2.0f * (xy + wz)) * s;
    out[2] = (2.0f * (xz - wy)) * s;
    out[3] = 0.0f;

    out[4] = (2.0f * (xy - wz)) * s;
    out[5] = (1.0f - 2.0f * (xx + zz)) * s;
    out[6] = (2.0f * (yz + wx)) * s;
    out[7] = 0.0f;

    out[8] = (2.0f * (xz + wy)) * s;
    out[9] = (2.0f * (yz - wx)) * s;
    out[10] = (1.0f - 2.0f * (xx + yy)) * s;
    out[11] = 0.0f;
}

static bool is_camera_kind(uint32_t kind)
{
    return kind == R_INTERP_CAMERA_PROJ || kind == R_INTERP_CAMERA_WEAPON_PROJ || kind == R_INTERP_CAMERA_HUD_PROJ;
}

/* A camera's view projection is a rigid world to view transform times a perspective lens, so it holds a rotation, the
 * camera's world position and five lens terms. Blending the product entry by entry shrinks the rotation and slides the
 * position along a chord, and a held weapon, whose pose is blended as a rotation and a position, then drifts against it
 * by far more than its own offset (the farther the camera is from the world origin, the worse). Blending the parts
 * keeps every subframe a true camera.
 *   m = [R 0; t 1] * [qx 0 0 0; 0 qy 0 0; 0 0 qz qw; 0 0 qb 0], row vectors. */
typedef struct {
    float q[4];   /* the rotation as a unit quaternion */
    float pos[3]; /* the camera's world position */
    float lens[5]; /* qx qy qz qw qb */
} CameraPose;

static bool factor_view_projection(const float m[16], CameraPose *out)
{
    float c0[3], c1[3], c2[3], c3[3];
    for (int i = 0; i < 3; ++i) {
        c0[i] = m[i * 4 + 0];
        c1[i] = m[i * 4 + 1];
        c2[i] = m[i * 4 + 2];
        c3[i] = m[i * 4 + 3];
    }
    const float n0 = sqrtf(c0[0] * c0[0] + c0[1] * c0[1] + c0[2] * c0[2]);
    const float n1 = sqrtf(c1[0] * c1[0] + c1[1] * c1[1] + c1[2] * c1[2]);
    if (!(n0 > 1e-6f && n1 > 1e-6f)) {
        return false;
    }
    /* The game mirrors the picture horizontally after the lens, so the x term is negative and the y term positive. */
    const float qx = -n0, qy = n1;
    float r0[3], r1[3], r2[3];
    for (int i = 0; i < 3; ++i) {
        r0[i] = c0[i] / qx;
        r1[i] = c1[i] / qy;
    }
    r2[0] = r0[1] * r1[2] - r0[2] * r1[1];
    r2[1] = r0[2] * r1[0] - r0[0] * r1[2];
    r2[2] = r0[0] * r1[1] - r0[1] * r1[0];
    float qz = 0.0f, qw = 0.0f, offz = 0.0f, offw = 0.0f;
    for (int i = 0; i < 3; ++i) {
        qz += c2[i] * r2[i];
        qw += c3[i] * r2[i];
    }
    for (int i = 0; i < 3; ++i) {
        offz += fabsf(c2[i] - qz * r2[i]);
        offw += fabsf(c3[i] - qw * r2[i]);
    }
    const float scale = n0 + n1 + fabsf(qz) + fabsf(qw);
    const float dot01 = r0[0] * r1[0] + r0[1] * r1[1] + r0[2] * r1[2];
    const bool flat = !(fabsf(qw) > 1e-6f) || fabsf(dot01) > 1e-2f;
    const bool sheared = offz > 1e-3f * scale || offw > 1e-3f * scale;
    if (flat || sheared || fabsf(sqrtf(r0[0] * r0[0] + r0[1] * r0[1] + r0[2] * r0[2]) - 1.0f) > 1e-2f) {
        return false;
    }
    const float t0 = m[12] / qx, t1 = m[13] / qy, t2 = m[15] / qw;
    float rot[16] = {r0[0], r1[0], r2[0], 0.0f, r0[1], r1[1], r2[1], 0.0f, r0[2], r1[2], r2[2], 0.0f,
                     0.0f,  0.0f,  0.0f,  1.0f};
    float s[3];
    if (!extract_rigid_trs(rot, out->q, s)) {
        return false;
    }
    /* position = -t * R^T */
    for (int i = 0; i < 3; ++i) {
        out->pos[i] = -(rot[i * 4 + 0] * t0 + rot[i * 4 + 1] * t1 + rot[i * 4 + 2] * t2);
    }
    out->lens[0] = qx;
    out->lens[1] = qy;
    out->lens[2] = qz;
    out->lens[3] = qw;
    out->lens[4] = m[14] - t2 * qz;
    return true;
}

static void eval_view_projection(const CameraPose *a, const CameraPose *b, float alpha, float out[16])
{
    float q[4], rot[16], pos[3], lens[5];
    slerp_quat(a->q, b->q, alpha, q);
    rotation_from_quat(q, 1.0f, rot);
    for (int i = 0; i < 3; ++i) {
        pos[i] = a->pos[i] + (b->pos[i] - a->pos[i]) * alpha;
    }
    for (int i = 0; i < 5; ++i) {
        lens[i] = a->lens[i] + (b->lens[i] - a->lens[i]) * alpha;
    }
    float t[3];
    for (int j = 0; j < 3; ++j) {
        t[j] = -(pos[0] * rot[0 * 4 + j] + pos[1] * rot[1 * 4 + j] + pos[2] * rot[2 * 4 + j]);
    }
    for (int i = 0; i < 3; ++i) {
        out[i * 4 + 0] = rot[i * 4 + 0] * lens[0];
        out[i * 4 + 1] = rot[i * 4 + 1] * lens[1];
        out[i * 4 + 2] = rot[i * 4 + 2] * lens[2];
        out[i * 4 + 3] = rot[i * 4 + 2] * lens[3];
    }
    out[12] = t[0] * lens[0];
    out[13] = t[1] * lens[1];
    out[14] = t[2] * lens[2] + lens[4];
    out[15] = t[2] * lens[3];
}

/* A shot cut: the eye moves farther than any camera travels in one tick, or the view turns by more than a quarter
 * turn. A cinematic jumps between shots this way, and blending across it would smear the picture over the world.
 * Written so a non finite pose counts as a cut. */
static bool camera_pose_jump(const float prev[16], const float curr[16])
{
    CameraPose a, b;
    if (!factor_view_projection(prev, &a) || !factor_view_projection(curr, &b)) {
        return false;
    }
    float d2 = 0.0f;
    for (int i = 0; i < 3; ++i) {
        const float d = b.pos[i] - a.pos[i];
        d2 += d * d;
    }
    if (!(d2 <= R_INTERP_TELEPORT_DIST_SQ)) {
        return true;
    }
    const float dot = fabsf(a.q[0] * b.q[0] + a.q[1] * b.q[1] + a.q[2] * b.q[2] + a.q[3] * b.q[3]);
    /* |dot| of two unit quaternions is cos(angle / 2): below cos(45 degrees) the view turned past 90 degrees. */
    return !(dot >= 0.70710678f);
}

bool R_InterpApplyViewTurn(const float in[16], float yaw, float pitch, float out[16])
{
    CameraPose pose;
    if (!in || !out) {
        return false;
    }
    if (!isfinite(yaw) || !isfinite(pitch) || !factor_view_projection(in, &pose)) {
        memmove(out, in, 16u * sizeof(float));
        return false;
    }
    float rot[16], turned[16];
    rotation_from_quat(pose.q, 1.0f, rot);
    const float cy = cosf(yaw), sy = sinf(yaw), cp = cosf(pitch), sp = sinf(pitch);
    /* Row vectors, as the game builds a camera: view' = view * T, and straight ahead is negative view z. A positive yaw puts a
     * point straight ahead at positive view x, which the game's horizontal flip shows on the left: the camera turned right. A
     * positive pitch puts it at negative view y, lower on the screen: the camera looked up. T = Ty * Tx. */
    const float ty[9] = {cy, 0.0f, sy, 0.0f, 1.0f, 0.0f, -sy, 0.0f, cy};
    const float tx[9] = {1.0f, 0.0f, 0.0f, 0.0f, cp, -sp, 0.0f, sp, cp};
    float t[9];
    for (int r = 0; r < 3; ++r) {
        for (int c = 0; c < 3; ++c) {
            t[r * 3 + c] = ty[r * 3 + 0] * tx[0 * 3 + c] + ty[r * 3 + 1] * tx[1 * 3 + c] + ty[r * 3 + 2] * tx[2 * 3 + c];
        }
    }
    memset(turned, 0, sizeof turned);
    for (int r = 0; r < 3; ++r) {
        for (int c = 0; c < 3; ++c) {
            turned[r * 4 + c] = rot[r * 4 + 0] * t[0 * 3 + c] + rot[r * 4 + 1] * t[1 * 3 + c] + rot[r * 4 + 2] * t[2 * 3 + c];
        }
    }
    turned[15] = 1.0f;
    float scale[3];
    if (!extract_rigid_trs(turned, pose.q, scale)) {
        memmove(out, in, 16u * sizeof(float));
        return false;
    }
    /* A matrix with a non finite or out of range translation or depth term splits into a pose that
     * rebuilds as NaN. The result goes through a copy because out may be in. */
    float result[16];
    eval_view_projection(&pose, &pose, 0.0f, result);
    const bool ok = matrix_finite(result);
    memmove(out, ok ? result : in, 16u * sizeof(float));
    return ok;
}

/* Blends two world transforms as a turn, a scale and a move. False for a pair with no such split, which leaves out as it was. */
static bool eval_affine(const float prev[16], const float curr[16], float alpha, float out[16])
{
    float q0[4], q1[4], s0[3], s1[3], a[16], b[16];
    const bool mirrored = mirrors(prev) && mirrors(curr);
    memcpy(a, prev, sizeof a);
    memcpy(b, curr, sizeof b);
    for (int column = 0; mirrored && column < 3; ++column) {
        a[column] = -a[column];
        b[column] = -b[column];
    }
    if (!extract_rigid_trs(a, q0, s0) || !extract_rigid_trs(b, q1, s1)) {
        return false;
    }
    float q[4];
    slerp_quat(q0, q1, alpha, q);
    rotation_from_quat(q, 1.0f, out);
    for (int row = 0; row < 3; ++row) {
        const float s = (s0[row] + (s1[row] - s0[row]) * alpha) * (mirrored && row == 0 ? -1.0f : 1.0f);
        out[row * 4 + 0] *= s;
        out[row * 4 + 1] *= s;
        out[row * 4 + 2] *= s;
    }

    const float inv_a = 1.0f - alpha;
    out[12] = prev[12] * inv_a + curr[12] * alpha;
    out[13] = prev[13] * inv_a + curr[13] * alpha;
    out[14] = prev[14] * inv_a + curr[14] * alpha;
    out[15] = 1.0f;
    return true;
}

void R_InterpEvalMatrix(const float prev[16], const float curr[16], float alpha, uint32_t kind, float out[16])
{
    if (!prev || !curr || !out) {
        return;
    }
    /* Written so a NaN alpha draws the earlier pose. */
    if (!(alpha > 0.0f)) {
        memcpy(out, prev, 16u * sizeof(float));
        return;
    }
    if (alpha >= 1.0f) {
        memcpy(out, curr, 16u * sizeof(float));
        return;
    }
    if (is_camera_kind(kind)) {
        CameraPose a, b;
        if (factor_view_projection(prev, &a) && factor_view_projection(curr, &b)) {
            eval_view_projection(&a, &b, alpha, out);
            /* A camera position past the float range has no blend as a pose: the entries are
             * blended instead. */
            if (matrix_finite(out)) {
                return;
            }
        }
    }
    if (is_affine_world_kind(kind) && eval_affine(prev, curr, alpha, out)) {
        return;
    }
    /* Only a sheared transform, one that turns into its mirror image, or a lens that is no view projection, reaches here:
     * it has no rotation to follow, so blending its entries is the one continuous path left. */
    const float inv_a = 1.0f - alpha;
    for (int i = 0; i < 16; ++i) {
        out[i] = prev[i] * inv_a + curr[i] * alpha;
    }
}

static R_InterpState *g_interp_state;

R_InterpState *R_InterpGlobal(void)
{
    if (!g_interp_state) {
        g_interp_state = R_InterpCreate();
    }
    return g_interp_state;
}

void R_InterpGlobalReset(void)
{
    if (g_interp_state) {
        R_InterpReset(g_interp_state);
    }
}

void R_InterpGlobalBeginTick(void)
{
    R_InterpBeginTick(R_InterpGlobal());
}

void R_InterpGlobalTickUnseen(void)
{
    R_InterpTickUnseen(R_InterpGlobal());
}

void R_InterpGlobalCutOwner(uint64_t owner)
{
    R_InterpCutOwner(R_InterpGlobal(), owner);
}

void R_InterpGlobalRecord(uint64_t owner, uint32_t kind, uint32_t sub, uint64_t tag,
                          uintptr_t addr, const float curr[16], uint32_t flags)
{
    R_InterpRecord(R_InterpGlobal(), owner, kind, sub, tag, addr, curr, flags);
}

void R_InterpGlobalRecordPackedFixed(uint64_t owner, uint32_t kind, uint32_t sub, uint64_t tag,
                                     uintptr_t addr, const void *packed_fixed_64b, uint32_t flags)
{
    R_InterpRecordPackedFixed(R_InterpGlobal(), owner, kind, sub, tag, addr, packed_fixed_64b, flags);
}

void R_InterpGlobalRecordHeld(uint64_t owner, uint32_t sub, uint64_t tag, const float eye[16], const float curr[16])
{
    R_InterpRecordHeld(R_InterpGlobal(), owner, sub, tag, eye, curr);
}

bool R_InterpGlobalOwnerCut(uint64_t owner)
{
    return R_InterpOwnerCut(R_InterpGlobal(), owner);
}

void R_InterpGlobalRecordPlace(uint64_t owner, uint64_t tag, const float place[3])
{
    R_InterpRecordPlace(R_InterpGlobal(), owner, tag, place);
}

bool R_InterpGlobalStep(uint64_t owner, float step[3])
{
    return R_InterpStep(R_InterpGlobal(), owner, step);
}

bool R_InterpGlobalLookupAddr(uintptr_t addr, R_InterpSample *out)
{
    return R_InterpLookupAddr(R_InterpGlobal(), addr, out);
}

bool R_InterpGlobalLookupOwner(uint64_t owner, uint32_t kind, uint32_t sub, R_InterpSample *out)
{
    return R_InterpLookupOwner(R_InterpGlobal(), owner, kind, sub, out);
}

bool R_InterpGlobalLookupAddrAt(uintptr_t addr, uint64_t tick, R_InterpSample *out)
{
    return R_InterpLookupAddrAt(R_InterpGlobal(), addr, tick, out);
}
