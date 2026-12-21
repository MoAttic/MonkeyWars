/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The native submission queue (r_queue.h). */
#include "r_queue.h"
#include "renderer/r_translate.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    size_t offset;
    uintptr_t w0, w1;
} QueueItem;

typedef struct {
    uintptr_t root;
    R_List ui;
    R_ListPlace placement;
    QueueItem *items;
    size_t count, capacity;
    uint32_t surface, build_tick;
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

void R_QueueBegin(const void *root) {
    static unsigned long begun;
    if (++begun <= 8) /* the first frames opened, to compare with the roots the tasks translate */
        fprintf(stderr, "r-queue: frame %lu opened on root %p\n", begun, root);
    pthread_mutex_lock(&lock);
    current = (uintptr_t)root;
    RootQueue *q = root ? find_root(current, true) : NULL;
    if (q) {
        q->ui.count = 0;
        q->placement = (R_ListPlace){.panel_slot = -1};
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

static uint32_t edge(uint32_t v) { return v > R_TAG_FILL_MAX ? R_TAG_FILL_MAX : v; }

void R_QueueFill(const void *at, uint32_t r, uint32_t g, uint32_t b, uint32_t a, uint32_t left, uint32_t top,
                            uint32_t right, uint32_t bottom) {
    if (sizeof(uintptr_t) < 8)
        return;
    const uintptr_t words[2][2] = {
        {R_TRANSLATE_MARKER,
         (uintptr_t)R_TagFillColorMarker(R_TagFillColorW0(r & 0xff, g & 0xff, b & 0xff), R_TagFillColorW1(a))},
        {R_TRANSLATE_MARKER, (uintptr_t)R_TagFillRectMarker(R_TagFillRectW0(edge(left), edge(top)),
                                                             R_TagFillRectW1(edge(right), edge(bottom)))}};
    push(at, words, 2);
}

void R_QueueDraw(const void *at, uint64_t id) {
    if (sizeof(uintptr_t) < 8 || !id || id > R_TAG_DRAW_ID_MAX)
        return;
    const uintptr_t words[1][2] = {{R_TRANSLATE_MARKER, (uintptr_t)R_TagDrawMarker(R_TagDrawW0(id), R_TagDrawW1(id))}};
    push(at, words, 1);
}

void R_QueueTexrect(const void *at, const uint64_t part[4]) {
    if (sizeof(uintptr_t) < 8 || !part)
        return;
    uintptr_t words[R_TAG_TEXRECT_PARTS][2];
    for (unsigned i = 0; i < R_TAG_TEXRECT_PARTS; ++i) {
        words[i][0] = R_TRANSLATE_MARKER;
        words[i][1] = (uintptr_t)R_TagTexrectMarker(R_TagTexrectW0(part[i]), R_TagTexrectW1(i, part[i]));
    }
    push(at, words, sizeof words / sizeof words[0]);
}

void R_QueueTexrectWords(const void *at, const uint32_t packet[8]) {
    if (sizeof(uintptr_t) < 8 || !packet)
        return;
    uintptr_t words[R_TAG_TEXRECT_PARTS][2];
    for (unsigned i = 0; i < R_TAG_TEXRECT_PARTS; ++i) {
        words[i][0] = R_TRANSLATE_MARKER;
        words[i][1] = (uintptr_t)R_TagTexrectMarker(packet[i * 2], packet[i * 2 + 1]);
    }
    push(at, words, sizeof words / sizeof words[0]);
}

void R_QueueSpan(const void *at, uint32_t kind, uint32_t data) {
    pthread_mutex_lock(&lock);
    RootQueue *q = find_root(current, false);
    if (q)
        R_ListSpan(&q->placement, kind, data);
    pthread_mutex_unlock(&lock);
    const uintptr_t words[1][2] = {{R_TagSpanW0(kind, data), R_TagSpanW1(kind, data)}};
    push(at, words, 1);
}

static bool reserve_ui(R_List *list, size_t count) {
    if (count <= list->capacity)
        return true;
    size_t capacity = count + count / 2 + 32;
    R_ListItem *items = realloc(list->items, capacity * sizeof(*items));
    if (!items)
        return false;
    list->items = items;
    list->capacity = capacity;
    return true;
}

void R_QueueUIAnchor(uint8_t edge, bool panel) {
    pthread_mutex_lock(&lock);
    RootQueue *q = find_root(current, false);
    if (q) {
        q->placement.hud_anchor = edge;
        q->placement.hud_panel = panel;
    }
    pthread_mutex_unlock(&lock);
}

void R_QueueUI(uint64_t draw) {
    if (!draw)
        return;
    pthread_mutex_lock(&lock);
    RootQueue *q = find_root(current, false);
    if (q && reserve_ui(&q->ui, q->ui.count + 1))
        q->ui.items[q->ui.count++] = (R_ListItem){.kind = R_LIST_DRAW, .draw = draw, .place = q->placement};
    else
        ++dropped;
    pthread_mutex_unlock(&lock);
}

bool R_QueueAppendUI(const void *root, R_List *scene) {
    pthread_mutex_lock(&lock);
    RootQueue *q = find_root((uintptr_t)root, false);
    bool ok = true;
    if (q && q->ui.count) {
        ok = reserve_ui(scene, scene->count + q->ui.count);
        if (ok) {
            memcpy(scene->items + scene->count, q->ui.items, q->ui.count * sizeof(*scene->items));
            scene->count += q->ui.count;
        }
        q->ui.count = 0;
    }
    pthread_mutex_unlock(&lock);
    return ok;
}

void R_QueueWeapon(const void *at, bool begin) {
    const uintptr_t words[1][2] = {{R_TRANSLATE_MARKER, begin ? R_TRANSLATE_WEAPON_BEGIN : R_TRANSLATE_WEAPON_END}};
    push(at, words, 1);
}

void R_QueueDepthClear(const void *at) {
    const uintptr_t words[1][2] = {{R_TRANSLATE_MARKER, R_QUEUE_DEPTH_CLEAR_MARK}};
    push(at, words, 1);
}

void R_QueueFrameTarget(uint32_t surface, uint32_t tick16) {
    pthread_mutex_lock(&lock);
    RootQueue *q = current ? find_root(current, true) : NULL;
    if (!q || !surface)
        abort();
    q->surface = surface;
    q->build_tick = tick16 & 0xFFFFu;
    q->build_tick_set = true;
    pthread_mutex_unlock(&lock);
}

size_t R_QueueTake(const void *root, void (*emit)(void *user, size_t offset, uintptr_t w0, uintptr_t w1),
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

bool R_QueueTakeFrameTarget(const void *root, uint32_t *surface, uint32_t *tick16) {
    pthread_mutex_lock(&lock);
    RootQueue *q = root ? find_root((uintptr_t)root, false) : NULL;
    const bool set = q && q->build_tick_set;
    if (set) {
        *surface = q->surface;
        if (tick16)
            *tick16 = q->build_tick;
        q->build_tick_set = false;
    }
    pthread_mutex_unlock(&lock);
    return set;
}

size_t R_QueuePending(void) {
    pthread_mutex_lock(&lock);
    size_t n = 0;
    for (size_t i = 0; i < root_count; ++i)
        n += roots[i].count + roots[i].ui.count;
    pthread_mutex_unlock(&lock);
    return n;
}

size_t R_QueueDropped(void) {
    pthread_mutex_lock(&lock);
    const size_t n = dropped;
    pthread_mutex_unlock(&lock);
    return n;
}

void R_QueueReset(void) {
    pthread_mutex_lock(&lock);
    for (size_t i = 0; i < root_count; ++i) {
        free(roots[i].ui.items);
        free(roots[i].items);
    }
    free(roots);
    roots = NULL;
    root_count = root_capacity = dropped = 0;
    current = 0;
    pthread_mutex_unlock(&lock);
}
