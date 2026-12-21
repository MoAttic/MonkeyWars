/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "r_queue.h"
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

/* A ring slot owns its scene until the host takes it. A new build may run ahead of presentation. */
typedef struct Slot {
    const void *key;
    R_Scene scene;
    R_ListPlace placement;
    struct Slot *next;
} Slot;

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static Slot *slots, *current;

static Slot *lookup(const void *key) {
    for (Slot *s = slots; s; s = s->next)
        if (s->key == key)
            return s;
    return NULL;
}

void R_QueueBegin(const void *root) {
    if (!root)
        abort();
    pthread_mutex_lock(&lock);
    current = lookup(root);
    if (!current) {
        current = calloc(1, sizeof *current);
        if (!current)
            abort();
        current->key = root;
        current->next = slots;
        slots = current;
    }
    R_ListFree(&current->scene.items);
    current->scene = (R_Scene){0};
    current->placement = (R_ListPlace){.panel_slot = -1};
    pthread_mutex_unlock(&lock);
}

void R_QueueFrameTarget(uint32_t surface, uint32_t tick16, uint16_t width, uint16_t height) {
    pthread_mutex_lock(&lock);
    if (!current || !surface || !width || !height)
        abort();
    current->placement.surface_width = width;
    current->placement.surface_height = height;
    current->scene.surface = surface;
    current->scene.tick = tick16 & 0xffffu;
    pthread_mutex_unlock(&lock);
}

static void submit(const void *key, R_ListItem item) {
    pthread_mutex_lock(&lock);
    if (!current || (key && current->key != key))
        abort();
    item.place = current->placement;
    R_ListAppend(&current->scene.items, item);
    pthread_mutex_unlock(&lock);
}

void R_QueueUIAnchor(uint8_t edge, bool panel) {
    pthread_mutex_lock(&lock);
    if (!current)
        abort();
    current->placement.hud_anchor = edge;
    current->placement.hud_panel = panel;
    pthread_mutex_unlock(&lock);
}

void R_QueuePreview(bool active) {
    pthread_mutex_lock(&lock);
    if (current)
        current->placement.preview = active;
    pthread_mutex_unlock(&lock);
}

void R_QueueUI(uint64_t draw) {
    if (!draw)
        abort();
    submit(NULL, (R_ListItem){.kind = R_LIST_DRAW, .draw = draw});
}

void R_QueueDraw(const void *key, uint64_t id) {
    if (!id)
        abort();
    submit(key, (R_ListItem){.kind = R_LIST_DRAW, .draw = id});
}

void R_QueueFill(const void *key, uint32_t r, uint32_t g, uint32_t b, uint32_t a,
                 uint32_t left, uint32_t top, uint32_t right, uint32_t bottom) {
    pthread_mutex_lock(&lock);
    if (!current || (key && current->key != key) ||
        !current->placement.surface_width || !current->placement.surface_height)
        abort();
    R_ListItem item = {.kind = R_LIST_FILL, .r = r, .g = g, .b = b, .a = a,
                       .left = left, .top = top, .right = right, .bottom = bottom,
                       .place = current->placement};
    R_ListAppend(&current->scene.items, item);
    pthread_mutex_unlock(&lock);
}

void R_QueueTexrect(const void *key, R_TexRect rect) {
    submit(key, (R_ListItem){.kind = R_LIST_TEXRECT, .rect = rect});
}

void R_QueueSpan(const void *key, uint32_t kind, uint32_t data) {
    pthread_mutex_lock(&lock);
    if (!current || key != current->key)
        abort();
    R_ListSpan(&current->placement, kind, data);
    pthread_mutex_unlock(&lock);
}

void R_QueueDepthClear(const void *key) {
    submit(key, (R_ListItem){.kind = R_LIST_DEPTH_CLEAR});
}

bool R_QueueTakeScene(const void *root, R_Scene *out) {
    pthread_mutex_lock(&lock);
    Slot *slot = lookup(root);
    const bool ready = out && slot && slot->scene.surface;
    if (ready) {
        *out = slot->scene;
        slot->scene = (R_Scene){0};
        if (slot == current)
            current = NULL;
    }
    pthread_mutex_unlock(&lock);
    return ready;
}

void R_QueueReset(void) {
    pthread_mutex_lock(&lock);
    while (slots) {
        Slot *next = slots->next;
        R_ListFree(&slots->scene.items);
        free(slots);
        slots = next;
    }
    current = NULL;
    pthread_mutex_unlock(&lock);
}
