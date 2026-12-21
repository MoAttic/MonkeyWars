/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "r_frame_interp.h"
#include "r_render.h"
#include "renderer/r_interp.h"

#include <math.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

/* One kept frame: the native items a tick drew, with the stored draws they name held until the frame is replaced. */
typedef struct {
    uint32_t surface;
    uint64_t serial;
    R_List list;
    uint64_t *held;
    size_t held_count, held_capacity;
    bool camera_track; /* a camera factor moves: the frame has a 3D view that glides */
    bool moved;        /* some factor moves, so the frame is worth interpolating */
} Frame;

/* The samples the translation of the tick's lists bound to matrix operands, keyed by the host pointer of the operand. */
typedef struct {
    const void *key;
    R_InterpFactor factor;
    bool used;
} SampleSlot;

struct R_FrameInterp {
    R_Present *present;
    R_FrameInterpDisplay display;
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
    R_Draw **pool;
    size_t pool_used, pool_made, pool_capacity;
};

static void frame_release(Frame *f) {
    for (size_t i = 0; i < f->held_count; ++i)
        R_RenderDrawPut(f->held[i]);
    free(f->held);
    R_ListFree(&f->list);
    memset(f, 0, sizeof *f);
}

R_FrameInterp *R_FrameInterpOpen(R_Present *present, const R_FrameInterpDisplay *display) {
    if (!present)
        return NULL;
    R_FrameInterp *interp = calloc(1, sizeof *interp);
    if (!interp)
        return NULL;
    interp->present = present;
    if (display)
        interp->display = *display;
    interp->alpha = 1.0f;
    pthread_mutex_init(&interp->lock, NULL);
    return interp;
}

void R_FrameInterpClose(R_FrameInterp *interp) {
    if (!interp)
        return;
    R_PresentSetFilter(interp->present, NULL, NULL);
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

void R_FrameInterpSetTarget(R_FrameInterp *interp, uint32_t width, uint32_t height) {
    if (!interp)
        return;
    interp->target_w = width;
    interp->target_h = height;
}

/* The tick the list was built on: the low 16 bits the build tag carried, widened to the engine's tick. */
static uint64_t build_tick(const R_FrameInterp *interp) {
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

static bool sample_grow(R_FrameInterp *interp) {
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

void R_FrameInterpBuildTick(void *user, uint32_t tick16) {
    R_FrameInterp *interp = user;
    if (!interp)
        return;
    pthread_mutex_lock(&interp->lock);
    interp->tick_known = true;
    interp->tick16 = tick16 & 0xFFFFu;
    pthread_mutex_unlock(&interp->lock);
}

void R_FrameInterpMatrixBound(void *user, const uintptr_t cmd[2], uintptr_t guest_addr) {
    R_FrameInterp *interp = user;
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

bool R_FrameInterpMatrixSample(void *user, const void *matrix, R_InterpFactor *out) {
    R_FrameInterp *interp = user;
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

void R_FrameInterpGroupBegin(R_FrameInterp *interp) {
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

static void scan_factors(Frame *f, const R_InterpFactor *list, size_t count) {
    for (size_t i = 0; i < count; ++i) {
        if (!list[i].moved)
            continue;
        f->moved = true;
        if (is_camera(list[i].kind))
            f->camera_track = true;
    }
}

void R_FrameInterpTask(R_FrameInterp *interp, const uintptr_t *root, uint32_t surface) {
    R_List scene = {0};
    R_FrameInterpList(interp, R_ListWalk(root, &scene) ? &scene : NULL, surface);
    R_ListFree(&scene);
}

void R_FrameInterpList(R_FrameInterp *interp, const R_List *scene, uint32_t surface) {
    if (!interp)
        return;
    interp->pending_surface = surface;
    /* Only the first task of a group is kept: a group of several (a loading screen) is not one picture to glide. */
    if (interp->pending_tasks++ != 0)
        return;
    Frame *f = &interp->pending;
    if (scene && scene->count)
        f->list.items = malloc(scene->count * sizeof(*scene->items));
    if (!scene || (scene->count && !f->list.items)) {
        interp->pending_tasks = 2; /* a list that could not be read in full is not kept */
        return;
    }
    f->list.count = f->list.capacity = scene->count;
    if (scene->count)
        memcpy(f->list.items, scene->items, scene->count * sizeof(*scene->items));
    for (size_t i = 0; i < f->list.count; ++i) {
        const R_ListItem *item = &f->list.items[i];
        if (item->kind != R_LIST_DRAW)
            continue;
        const R_Draw *draw = R_RenderDrawAcquire(item->draw);
        if (!draw)
            continue;
        if (!frame_hold(f, item->draw)) {
            R_RenderDrawPut(item->draw);
            interp->pending_tasks = 2;
            return;
        }
        scan_factors(f, draw->model_factors, draw->model_factor_count);
        scan_factors(f, draw->projection_factors, draw->projection_factor_count);
    }
}

int R_FrameInterpGroupEnd(R_FrameInterp *interp) {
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

uint64_t R_FrameInterpSelect(R_FrameInterp *interp, uint32_t physical, int sequence) {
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

unsigned R_FrameInterpActiveTransforms(const R_FrameInterp *interp) {
    return interp ? interp->active : 0;
}

/* The product of a draw's factors at alpha: each moving factor evaluated, the rest held, multiplied newest first. */
static void eval_factors(const R_InterpFactor *list, size_t count, float alpha, float yaw, float pitch,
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

static R_Draw *filter_draw(void *user, const R_Draw *draw) {
    R_FrameInterp *interp = user;
    if (!draw->model_factor_count && !draw->projection_factor_count)
        return NULL;
    if (interp->pool_used == interp->pool_made) {
        if (interp->pool_made == interp->pool_capacity) {
            const size_t grown = interp->pool_capacity ? interp->pool_capacity * 2 : 64;
            R_Draw **bigger = realloc(interp->pool, grown * sizeof *bigger);
            if (!bigger)
                return NULL;
            interp->pool = bigger;
            interp->pool_capacity = grown;
        }
        R_Draw *fresh = malloc(sizeof *fresh);
        if (!fresh)
            return NULL;
        interp->pool[interp->pool_made++] = fresh;
    }
    R_Draw *copy = interp->pool[interp->pool_used++]; /* the interp owns it: the present never frees it */
    *copy = *draw; /* borrows the stored draw's vertices and factors, which the frame holds */
    if (draw->model_factor_count)
        eval_factors(draw->model_factors, draw->model_factor_count, interp->alpha, 0.0f, 0.0f, copy->model);
    if (draw->projection_factor_count)
        eval_factors(draw->projection_factors, draw->projection_factor_count, interp->alpha, interp->late_yaw,
                     interp->late_pitch, copy->projection);
    interp->active++;
    return copy;
}

void R_FrameInterpSetLateLook(R_FrameInterp *interp, float yaw, float pitch) {
    if (!interp)
        return;
    interp->late_yaw = isfinite(yaw) ? yaw : 0.0f;
    interp->late_pitch = isfinite(pitch) ? pitch : 0.0f;
}

int R_FrameInterpDraw(R_FrameInterp *interp, float alpha) {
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
    R_PresentSetFilter(interp->present, alpha >= 1.0f && !late ? NULL : filter_draw, interp);
    R_PresentStats stats;
    const bool drawn = R_PresentList(interp->present, &interp->selected->list, true, interp->target_w,
                                                interp->target_h, NULL, &stats);
    R_PresentSetFilter(interp->present, NULL, NULL);
    return drawn ? 1 : 0;
}

int R_FrameInterpPresent(R_FrameInterp *interp) {
    if (!interp)
        return 0;
    return !interp->display.present || interp->display.present(interp->display.user);
}

int R_FrameInterpRead(R_FrameInterp *interp, uint32_t *rgba, uint32_t w, uint32_t h) {
    if (!interp || !rgba || !w || !h || !interp->display.read)
        return 0;
    return interp->display.read(interp->display.user, rgba, w, h) ? 1 : 0;
}
