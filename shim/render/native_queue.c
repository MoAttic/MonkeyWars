/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The native submission queue (native_queue.h). */
#include "native_queue.h"
#include "gfx/n64c_dl.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct {
    size_t offset;
    uintptr_t w0, w1;
} QueueItem;

typedef struct {
    uintptr_t root;
    QueueItem *items;
    size_t count, capacity;
    uint32_t build_tick;
    bool build_tick_set;
} RootQueue;

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static RootQueue *roots;
static size_t root_count, root_capacity, dropped;
static uintptr_t current;

/* The queue of root, made when create is set. Called under the lock. */
static RootQueue *find_root(uintptr_t root, bool create) {
    for (size_t i = 0; i < root_count; ++i)
        if (roots[i].root == root)
            return &roots[i];
    if (!create)
        return NULL;
    if (root_count == root_capacity) {
        const size_t next = root_capacity ? root_capacity * 2 : 4;
        RootQueue *grown = realloc(roots, next * sizeof *grown);
        if (!grown)
            return NULL;
        roots = grown;
        root_capacity = next;
    }
    roots[root_count] = (RootQueue){.root = root};
    return &roots[root_count++];
}

void native_queue_begin(const void *root) {
    static unsigned long begun;
    if (++begun <= 8) /* the first frames opened, to compare with the roots the tasks translate */
        fprintf(stderr, "native-queue: frame %lu opened on root %p\n", begun, root);
    pthread_mutex_lock(&lock);
    current = (uintptr_t)root;
    RootQueue *q = root ? find_root(current, true) : NULL;
    if (q) {
        q->count = 0;
        q->build_tick_set = false;
    }
    pthread_mutex_unlock(&lock);
}

/* Appends n items at one address of the open frame. Items that do not fit when memory ran out are dropped. */
static void push(const void *at, const uintptr_t (*words)[2], size_t n) {
    pthread_mutex_lock(&lock);
    RootQueue *q = current && at && (uintptr_t)at >= current ? find_root(current, true) : NULL;
    if (q && q->count + n > q->capacity) {
        size_t next = q->capacity ? q->capacity * 2 : 64;
        while (next < q->count + n)
            next *= 2;
        QueueItem *grown = realloc(q->items, next * sizeof *grown);
        if (grown) {
            q->items = grown;
            q->capacity = next;
        }
    }
    if (q && q->count + n <= q->capacity) {
        const size_t offset = (size_t)((uintptr_t)at - current);
        for (size_t i = 0; i < n; ++i)
            q->items[q->count++] = (QueueItem){offset, words[i][0], words[i][1]};
    } else {
        dropped += n;
    }
    pthread_mutex_unlock(&lock);
}

static uint32_t edge(uint32_t v) { return v > N64C_DL_FILL_MAX ? N64C_DL_FILL_MAX : v; }

void native_queue_fill(const void *at, uint32_t r, uint32_t g, uint32_t b, uint32_t a, uint32_t left, uint32_t top,
                            uint32_t right, uint32_t bottom) {
    if (sizeof(uintptr_t) < 8)
        return;
    const uintptr_t words[2][2] = {
        {N64C_DL_MARKER,
         (uintptr_t)n64c_dl_fill_color_marker(n64c_dl_fill_color_w0(r & 0xff, g & 0xff, b & 0xff), n64c_dl_fill_color_w1(a))},
        {N64C_DL_MARKER, (uintptr_t)n64c_dl_fill_rect_marker(n64c_dl_fill_rect_w0(edge(left), edge(top)),
                                                             n64c_dl_fill_rect_w1(edge(right), edge(bottom)))}};
    push(at, words, 2);
}

void native_queue_draw(const void *at, uint64_t id) {
    if (sizeof(uintptr_t) < 8 || !id || id > N64C_DL_DRAW_ID_MAX)
        return;
    const uintptr_t words[1][2] = {{N64C_DL_MARKER, (uintptr_t)n64c_dl_draw_marker(n64c_dl_draw_w0(id), n64c_dl_draw_w1(id))}};
    push(at, words, 1);
}

void native_queue_texrect(const void *at, const uint64_t part[4]) {
    if (sizeof(uintptr_t) < 8 || !part)
        return;
    uintptr_t words[N64C_DL_TEXRECT_PARTS][2];
    for (unsigned i = 0; i < N64C_DL_TEXRECT_PARTS; ++i) {
        words[i][0] = N64C_DL_MARKER;
        words[i][1] = (uintptr_t)n64c_dl_texrect_marker(n64c_dl_texrect_w0(part[i]), n64c_dl_texrect_w1(i, part[i]));
    }
    push(at, words, sizeof words / sizeof words[0]);
}

void native_queue_texrect_words(const void *at, const uint32_t packet[8]) {
    if (sizeof(uintptr_t) < 8 || !packet)
        return;
    uintptr_t words[N64C_DL_TEXRECT_PARTS][2];
    for (unsigned i = 0; i < N64C_DL_TEXRECT_PARTS; ++i) {
        words[i][0] = N64C_DL_MARKER;
        words[i][1] = (uintptr_t)n64c_dl_texrect_marker(packet[i * 2], packet[i * 2 + 1]);
    }
    push(at, words, sizeof words / sizeof words[0]);
}

void native_queue_span(const void *at, uint32_t kind, uint32_t data) {
    const uintptr_t words[1][2] = {{n64c_dl_span_w0(kind, data), n64c_dl_span_w1(kind, data)}};
    push(at, words, 1);
}

void native_queue_weapon(const void *at, bool begin) {
    const uintptr_t words[1][2] = {{N64C_DL_MARKER, begin ? N64C_DL_WEAPON_BEGIN : N64C_DL_WEAPON_END}};
    push(at, words, 1);
}

void native_queue_depth_clear(const void *at) {
    const uintptr_t words[1][2] = {{N64C_DL_MARKER, NATIVE_QUEUE_DEPTH_CLEAR_MARK}};
    push(at, words, 1);
}

void native_queue_build_tick(uint32_t tick16) {
    pthread_mutex_lock(&lock);
    RootQueue *q = current ? find_root(current, true) : NULL;
    if (q) {
        q->build_tick = tick16 & 0xFFFFu;
        q->build_tick_set = true;
    }
    pthread_mutex_unlock(&lock);
}

size_t native_queue_take(const void *root, void (*emit)(void *user, size_t offset, uintptr_t w0, uintptr_t w1),
                              void *user) {
    pthread_mutex_lock(&lock);
    RootQueue *q = root ? find_root((uintptr_t)root, false) : NULL;
    QueueItem *taken = NULL;
    size_t n = 0;
    if (q) {
        taken = q->items;
        n = q->count;
        q->items = NULL;
        q->count = q->capacity = 0;
    }
    pthread_mutex_unlock(&lock);
    for (size_t i = 0; i < n && emit; ++i)
        emit(user, taken[i].offset, taken[i].w0, taken[i].w1);
    free(taken);
    return emit ? n : 0;
}

bool native_queue_take_build_tick(const void *root, uint32_t *tick16) {
    pthread_mutex_lock(&lock);
    RootQueue *q = root ? find_root((uintptr_t)root, false) : NULL;
    const bool set = q && q->build_tick_set;
    if (set) {
        if (tick16)
            *tick16 = q->build_tick;
        q->build_tick_set = false;
    }
    pthread_mutex_unlock(&lock);
    return set;
}

size_t native_queue_pending(void) {
    pthread_mutex_lock(&lock);
    size_t n = 0;
    for (size_t i = 0; i < root_count; ++i)
        n += roots[i].count;
    pthread_mutex_unlock(&lock);
    return n;
}

size_t native_queue_dropped(void) {
    pthread_mutex_lock(&lock);
    const size_t n = dropped;
    pthread_mutex_unlock(&lock);
    return n;
}

void native_queue_reset(void) {
    pthread_mutex_lock(&lock);
    for (size_t i = 0; i < root_count; ++i)
        free(roots[i].items);
    free(roots);
    roots = NULL;
    root_count = root_capacity = dropped = 0;
    current = 0;
    pthread_mutex_unlock(&lock);
}
