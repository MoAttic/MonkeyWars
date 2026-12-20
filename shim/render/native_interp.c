/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "native_interp.h"
#include "native_render.h"
#include "renderer/r_interp.h"

#include <math.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

/* One kept frame: the native items a tick drew, with the stored draws they name held until the frame is replaced. */
typedef struct {
    uint32_t surface;
    uint64_t serial;
    N64cList list;
    uint64_t *held;
    size_t held_count, held_capacity;
    bool camera_track; /* a camera factor moves: the frame has a 3D view that glides */
    bool moved;        /* some factor moves, so the frame is worth interpolating */
} Frame;

/* The samples the translation of the tick's lists bound to matrix operands, keyed by the host pointer of the operand. */
typedef struct {
    const void *key;
    R_NativeInterpFactor factor;
    bool used;
} SampleSlot;

struct N64cNativeInterp {
    N64cNativePresent *present;
    N64cInterpDisplay display;
    uint32_t target_w, target_h;
    pthread_mutex_t lock;
    SampleSlot *samples;
    size_t sample_capacity, sample_count;
    bool tick_known;
    uint32_t tick16;
    Frame *frames; /* one per colour image, replaced when the image's next group is kept */
    size_t frame_count, frame_capacity;
    Frame pending;
    uint32_t pending_tasks;
    uint32_t pending_surface;
    uint64_t serial;
    const Frame *selected;
    float alpha;
    float late_yaw, late_pitch; /* the late mouse look of the picture being drawn (set_late_look) */
    unsigned active;
    /* The stand-in draws of the picture being drawn. They are kept from picture to picture and only grow, so a glide
     * allocates nothing once it has run: draw reuses the first pool_used on the next picture. */
    R_NativeDraw **pool;
    size_t pool_used, pool_made, pool_capacity;
};

static void frame_release(Frame *f) {
    for (size_t i = 0; i < f->held_count; ++i)
        n64c_native_render_draw_put(f->held[i]);
    free(f->held);
    n64c_native_list_free(&f->list);
    memset(f, 0, sizeof *f);
}

N64cNativeInterp *n64c_native_interp_open(N64cNativePresent *present, const N64cInterpDisplay *display) {
    if (!present)
        return NULL;
    N64cNativeInterp *interp = calloc(1, sizeof *interp);
    if (!interp)
        return NULL;
    interp->present = present;
    if (display)
        interp->display = *display;
    interp->alpha = 1.0f;
    pthread_mutex_init(&interp->lock, NULL);
    return interp;
}

void n64c_native_interp_close(N64cNativeInterp *interp) {
    if (!interp)
        return;
    n64c_native_present_set_filter(interp->present, NULL, NULL);
    frame_release(&interp->pending);
    for (size_t i = 0; i < interp->frame_count; ++i)
        frame_release(&interp->frames[i]);
    free(interp->frames);
    free(interp->samples);
    for (size_t i = 0; i < interp->pool_made; ++i)
        free(interp->pool[i]);
    free(interp->pool);
    pthread_mutex_destroy(&interp->lock);
    free(interp);
}

void n64c_native_interp_set_target(N64cNativeInterp *interp, uint32_t width, uint32_t height) {
    if (!interp)
        return;
    interp->target_w = width;
    interp->target_h = height;
}

/* The tick the list was built on: the low 16 bits the build tag carried, widened to the engine's tick. */
static uint64_t build_tick(const N64cNativeInterp *interp) {
    const uint64_t now = R_InterpTick(R_InterpGlobal());
    if (!interp->tick_known)
        return now;
    uint64_t tick = (now & ~0xFFFFull) | interp->tick16;
    if (tick > now)
        tick -= 0x10000ull;
    return tick;
}

static size_t sample_hash(const void *key, size_t capacity) {
    uintptr_t v = (uintptr_t)key;
    v ^= v >> 17;
    v *= 0x9E3779B97F4A7C15ull;
    v ^= v >> 29;
    return (size_t)(v & (capacity - 1));
}

static bool sample_grow(N64cNativeInterp *interp) {
    const size_t capacity = interp->sample_capacity ? interp->sample_capacity * 2 : 256;
    SampleSlot *fresh = calloc(capacity, sizeof *fresh);
    if (!fresh)
        return false;
    for (size_t i = 0; i < interp->sample_capacity; ++i) {
        const SampleSlot *old = &interp->samples[i];
        if (!old->used)
            continue;
        size_t at = sample_hash(old->key, capacity);
        while (fresh[at].used)
            at = (at + 1) & (capacity - 1);
        fresh[at] = *old;
    }
    free(interp->samples);
    interp->samples = fresh;
    interp->sample_capacity = capacity;
    return true;
}

void n64c_native_interp_build_tick(void *user, uint32_t tick16) {
    N64cNativeInterp *interp = user;
    if (!interp)
        return;
    pthread_mutex_lock(&interp->lock);
    interp->tick_known = true;
    interp->tick16 = tick16 & 0xFFFFu;
    pthread_mutex_unlock(&interp->lock);
}

void n64c_native_interp_matrix_bound(void *user, const uintptr_t cmd[2], uintptr_t guest_addr) {
    N64cNativeInterp *interp = user;
    if (!interp || !cmd || !cmd[1] || !guest_addr)
        return;
    pthread_mutex_lock(&interp->lock);
    R_InterpSample sample;
    memset(&sample, 0, sizeof sample);
    if (R_InterpGlobalLookupAddrAt(guest_addr, build_tick(interp), &sample)) {
        if ((interp->sample_count + 1) * 2 > interp->sample_capacity)
            (void)sample_grow(interp);
        if (interp->sample_capacity) {
            const void *key = (const void *)cmd[1];
            size_t at = sample_hash(key, interp->sample_capacity);
            while (interp->samples[at].used && interp->samples[at].key != key)
                at = (at + 1) & (interp->sample_capacity - 1);
            SampleSlot *slot = &interp->samples[at];
            if (!slot->used)
                interp->sample_count++;
            slot->used = true;
            slot->key = key;
            memcpy(slot->factor.prev, sample.prev, sizeof slot->factor.prev);
            memcpy(slot->factor.curr, sample.curr, sizeof slot->factor.curr);
            slot->factor.kind = sample.kind;
            slot->factor.moved = sample.moved != 0;
            slot->factor.snapped = sample.snapped != 0;
        }
    }
    pthread_mutex_unlock(&interp->lock);
}

bool n64c_native_interp_matrix_sample(void *user, const void *matrix, R_NativeInterpFactor *out) {
    N64cNativeInterp *interp = user;
    if (!interp || !matrix || !out)
        return false;
    bool found = false;
    pthread_mutex_lock(&interp->lock);
    if (interp->sample_capacity) {
        size_t at = sample_hash(matrix, interp->sample_capacity);
        while (interp->samples[at].used) {
            if (interp->samples[at].key == matrix) {
                *out = interp->samples[at].factor;
                found = true;
                break;
            }
            at = (at + 1) & (interp->sample_capacity - 1);
        }
    }
    pthread_mutex_unlock(&interp->lock);
    return found;
}

void n64c_native_interp_group_begin(N64cNativeInterp *interp) {
    if (!interp)
        return;
    frame_release(&interp->pending);
    interp->pending_tasks = 0;
    interp->pending_surface = 0;
    pthread_mutex_lock(&interp->lock);
    if (interp->samples)
        memset(interp->samples, 0, interp->sample_capacity * sizeof *interp->samples);
    interp->sample_count = 0;
    interp->tick_known = false;
    pthread_mutex_unlock(&interp->lock);
}

static bool frame_hold(Frame *f, uint64_t id) {
    if (f->held_count == f->held_capacity) {
        const size_t capacity = f->held_capacity ? f->held_capacity * 2 : 64;
        uint64_t *grown = realloc(f->held, capacity * sizeof *grown);
        if (!grown)
            return false;
        f->held = grown;
        f->held_capacity = capacity;
    }
    f->held[f->held_count++] = id;
    return true;
}

static bool is_camera(uint32_t kind) {
    return kind == R_INTERP_CAMERA_PROJ || kind == R_INTERP_CAMERA_WEAPON_PROJ;
}

static void scan_factors(Frame *f, const R_NativeInterpFactor *list, size_t count) {
    for (size_t i = 0; i < count; ++i) {
        if (!list[i].moved)
            continue;
        f->moved = true;
        if (is_camera(list[i].kind))
            f->camera_track = true;
    }
}

void n64c_native_interp_task(N64cNativeInterp *interp, const uintptr_t *root, uint32_t surface) {
    if (!interp)
        return;
    interp->pending_surface = surface;
    /* Only the first task of a group is kept: a group of several (a loading screen) is not one picture to glide. */
    if (interp->pending_tasks++ != 0)
        return;
    Frame *f = &interp->pending;
    if (!n64c_native_list_walk(root, &f->list)) {
        interp->pending_tasks = 2; /* a list that could not be read in full is not kept */
        return;
    }
    for (size_t i = 0; i < f->list.count; ++i) {
        const N64cListItem *item = &f->list.items[i];
        if (item->kind != N64C_LIST_DRAW)
            continue;
        const R_NativeDraw *draw = n64c_native_render_draw_acquire(item->draw);
        if (!draw)
            continue;
        if (!frame_hold(f, item->draw)) {
            n64c_native_render_draw_put(item->draw);
            interp->pending_tasks = 2;
            return;
        }
        scan_factors(f, draw->model_factors, draw->model_factor_count);
        scan_factors(f, draw->projection_factors, draw->projection_factor_count);
    }
}

int n64c_native_interp_group_end(N64cNativeInterp *interp) {
    if (!interp || interp->pending_tasks == 0)
        return 0;
    const uint32_t surface = interp->pending_surface;
    const bool keep = interp->pending_tasks == 1 && interp->pending.moved && surface != 0;
    /* The frame the same image held before is gone either way: an image whose newest group cannot glide must not show an
     * older one. A group that cannot glide is also the picture the window shows now, so a frame any other image kept is
     * older than it and is gone too (a pause page over a frozen world must not give way to the gameplay frame before it). */
    for (size_t i = 0; i < interp->frame_count;) {
        if (keep && interp->frames[i].surface != surface) {
            ++i;
            continue;
        }
        if (interp->selected == &interp->frames[i])
            interp->selected = NULL;
        frame_release(&interp->frames[i]);
        interp->frames[i] = interp->frames[--interp->frame_count];
        if (interp->selected == &interp->frames[interp->frame_count])
            interp->selected = &interp->frames[i];
    }
    if (!keep) {
        frame_release(&interp->pending);
        interp->pending_tasks = 0;
        return 1;
    }
    if (interp->frame_count == interp->frame_capacity) {
        const size_t capacity = interp->frame_capacity ? interp->frame_capacity * 2 : 4;
        Frame *grown = realloc(interp->frames, capacity * sizeof *grown);
        if (!grown) {
            frame_release(&interp->pending);
            interp->pending_tasks = 0;
            return 1;
        }
        /* The selection points into the array: move it with the array. */
        if (interp->selected)
            interp->selected = grown + (interp->selected - interp->frames);
        interp->frames = grown;
        interp->frame_capacity = capacity;
    }
    Frame *slot = &interp->frames[interp->frame_count++];
    *slot = interp->pending;
    slot->surface = surface;
    slot->serial = ++interp->serial;
    memset(&interp->pending, 0, sizeof interp->pending);
    interp->pending_tasks = 0;
    return 3;
}

uint64_t n64c_native_interp_select(N64cNativeInterp *interp, uint32_t physical, int sequence) {
    if (!interp)
        return 0;
    interp->selected = NULL;
    if (!physical)
        return 0;
    for (size_t i = 0; i < interp->frame_count; ++i) {
        const Frame *f = &interp->frames[i];
        if (f->surface == physical && (!sequence || f->camera_track)) {
            interp->selected = f;
            return f->serial;
        }
    }
    return 0;
}

unsigned n64c_native_interp_active_transforms(const N64cNativeInterp *interp) {
    return interp ? interp->active : 0;
}

/* The product of a draw's factors at alpha: each moving factor evaluated, the rest held, multiplied newest first. */
static void eval_factors(const R_NativeInterpFactor *list, size_t count, float alpha, float yaw, float pitch,
                         float out[16]) {
    float acc[16] = {0}, next[16] = {0}, product[16] = {0};
    for (size_t i = 0; i < count; ++i) {
        if (list[i].moved)
            R_InterpEvalMatrix(list[i].prev, list[i].curr, alpha, list[i].kind, next);
        else
            memcpy(next, list[i].curr, sizeof next);
        /* The world camera only: the held weapon and the HUD ride the camera, so they stay where they are. */
        if (list[i].kind == R_INTERP_CAMERA_PROJ && (yaw != 0.0f || pitch != 0.0f)) {
            float turned[16];
            if (R_InterpApplyViewTurn(next, yaw, pitch, turned))
                memcpy(next, turned, sizeof next);
        }
        if (i == 0) {
            memcpy(acc, next, sizeof acc);
            continue;
        }
        /* Row major product acc * next, as the guest's matrix command multiplies. */
        for (int r = 0; r < 4; ++r)
            for (int c = 0; c < 4; ++c)
                product[r * 4 + c] = acc[r * 4 + 0] * next[0 * 4 + c] + acc[r * 4 + 1] * next[1 * 4 + c] +
                                     acc[r * 4 + 2] * next[2 * 4 + c] + acc[r * 4 + 3] * next[3 * 4 + c];
        memcpy(acc, product, sizeof acc);
    }
    memcpy(out, acc, sizeof acc);
}

static R_NativeDraw *filter_draw(void *user, const R_NativeDraw *draw) {
    N64cNativeInterp *interp = user;
    if (!draw->model_factor_count && !draw->projection_factor_count)
        return NULL;
    if (interp->pool_used == interp->pool_made) {
        if (interp->pool_made == interp->pool_capacity) {
            const size_t grown = interp->pool_capacity ? interp->pool_capacity * 2 : 64;
            R_NativeDraw **bigger = realloc(interp->pool, grown * sizeof *bigger);
            if (!bigger)
                return NULL;
            interp->pool = bigger;
            interp->pool_capacity = grown;
        }
        R_NativeDraw *fresh = malloc(sizeof *fresh);
        if (!fresh)
            return NULL;
        interp->pool[interp->pool_made++] = fresh;
    }
    R_NativeDraw *copy = interp->pool[interp->pool_used++]; /* the interp owns it: the present never frees it */
    *copy = *draw; /* borrows the stored draw's vertices and factors, which the frame holds */
    if (draw->model_factor_count)
        eval_factors(draw->model_factors, draw->model_factor_count, interp->alpha, 0.0f, 0.0f, copy->model);
    if (draw->projection_factor_count)
        eval_factors(draw->projection_factors, draw->projection_factor_count, interp->alpha, interp->late_yaw,
                     interp->late_pitch, copy->projection);
    interp->active++;
    return copy;
}

void n64c_native_interp_set_late_look(N64cNativeInterp *interp, float yaw, float pitch) {
    if (!interp)
        return;
    interp->late_yaw = isfinite(yaw) ? yaw : 0.0f;
    interp->late_pitch = isfinite(pitch) ? pitch : 0.0f;
}

int n64c_native_interp_draw(N64cNativeInterp *interp, float alpha) {
    if (!interp || !interp->selected || !interp->target_w || !interp->target_h)
        return 0;
    if (!isfinite(alpha))
        alpha = 1.0f;
    alpha = alpha < 0.0f ? 0.0f : alpha > 1.0f ? 1.0f : alpha;
    interp->alpha = alpha;
    interp->active = 0;
    interp->pool_used = 0; /* the last picture is drawn: its stand-ins are free to reuse */
    /* At alpha 1 the stored matrices are the game's own picture exactly, so the draws go through untouched, unless the mouse
     * turned since the tick: then the camera of the picture takes that late turn. */
    const bool late = interp->late_yaw != 0.0f || interp->late_pitch != 0.0f;
    n64c_native_present_set_filter(interp->present, alpha >= 1.0f && !late ? NULL : filter_draw, interp);
    N64cPresentStats stats;
    const bool drawn = n64c_native_present_list(interp->present, &interp->selected->list, true, interp->target_w,
                                                interp->target_h, NULL, &stats);
    n64c_native_present_set_filter(interp->present, NULL, NULL);
    return drawn ? 1 : 0;
}

int n64c_native_interp_present(N64cNativeInterp *interp) {
    if (!interp)
        return 0;
    return !interp->display.present || interp->display.present(interp->display.user);
}

int n64c_native_interp_read(N64cNativeInterp *interp, uint32_t *rgba, uint32_t w, uint32_t h) {
    if (!interp || !rgba || !w || !h || !interp->display.read)
        return 0;
    return interp->display.read(interp->display.user, rgba, w, h) ? 1 : 0;
}
