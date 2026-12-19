/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "native_font.h"

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    int language;
    unsigned code;
    int width, height;
    uint8_t *texels;
    int used;
} Slot;

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static Slot *g_slots;
static size_t g_capacity, g_count;

static size_t hash_of(int language, unsigned code) {
    uint64_t h = (uint64_t)(unsigned)language * 0x9E3779B97F4A7C15ull ^ (uint64_t)code * 0xC2B2AE3D27D4EB4Full;
    h ^= h >> 29;
    return (size_t)h;
}

static Slot *find(int language, unsigned code) {
    if (!g_capacity)
        return NULL;
    for (size_t i = hash_of(language, code) % g_capacity;; i = (i + 1) % g_capacity) {
        if (!g_slots[i].used || (g_slots[i].language == language && g_slots[i].code == code))
            return &g_slots[i];
    }
}

static int grow(void) {
    const size_t capacity = g_capacity ? g_capacity * 2 : 256;
    Slot *slots = calloc(capacity, sizeof *slots);
    if (!slots)
        return 0;
    Slot *old = g_slots;
    const size_t old_capacity = g_capacity;
    g_slots = slots;
    g_capacity = capacity;
    for (size_t i = 0; i < old_capacity; ++i)
        if (old[i].used)
            *find(old[i].language, old[i].code) = old[i];
    free(old);
    return 1;
}

void n64c_native_font_remember(int language, unsigned code, const uint8_t *texels, int width, int height) {
    if (!texels || width <= 0 || height <= 0 || (size_t)width > SIZE_MAX / (size_t)height / 2u - 1u)
        return;
    const size_t bytes = ((size_t)width * (size_t)height + 1u) / 2u;
    pthread_mutex_lock(&g_lock);
    if ((g_count + 1) * 2 > g_capacity && !grow()) {
        pthread_mutex_unlock(&g_lock);
        return;
    }
    Slot *slot = find(language, code);
    if (!slot->used) {
        uint8_t *copy = malloc(bytes);
        if (copy) {
            memcpy(copy, texels, bytes);
            *slot = (Slot){language, code, width, height, copy, 1};
            ++g_count;
            /* N64C_NATIVE_FONT_TRACE=1 names each glyph the first time the game draws it, for a run to read. */
            static int trace = -1;
            if (trace < 0) {
                const char *env = getenv("N64C_NATIVE_FONT_TRACE");
                trace = env && env[0] == '1';
            }
            if (trace)
                fprintf(stderr, "native-font: language %d code %u glyph %dx%d\n", language, code, width, height);
        }
    }
    pthread_mutex_unlock(&g_lock);
}

int n64c_native_font_glyph(int language, unsigned code, N64cFontGlyph *out) {
    int found = 0;
    pthread_mutex_lock(&g_lock);
    Slot *slot = find(language, code);
    if (slot && slot->used) {
        found = 1;
        if (out) {
            out->width = slot->width;
            out->height = slot->height;
            out->texels = slot->texels;
        }
    }
    pthread_mutex_unlock(&g_lock);
    return found;
}

size_t n64c_native_font_count(void) {
    pthread_mutex_lock(&g_lock);
    const size_t count = g_count;
    pthread_mutex_unlock(&g_lock);
    return count;
}

void n64c_native_font_clear(void) {
    pthread_mutex_lock(&g_lock);
    for (size_t i = 0; i < g_capacity; ++i)
        if (g_slots[i].used)
            free(g_slots[i].texels);
    free(g_slots);
    g_slots = NULL;
    g_capacity = g_count = 0;
    pthread_mutex_unlock(&g_lock);
}
