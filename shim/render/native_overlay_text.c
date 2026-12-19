/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "native_overlay_text.h"
#include "native_ui.h"

#include <pthread.h>
#include <stdlib.h>
#include <string.h>

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static char *g_text;
static size_t g_length;
static int g_selected = -1;
static int g_scale = 2;

bool n64c_native_overlay_text_wanted(void) { return n64c_native_ui_active(); }

void n64c_native_overlay_text_set(const char *text, int selected_line, int max_scale) {
    char *copy = NULL;
    const size_t length = text ? strlen(text) : 0;
    if (length) {
        copy = malloc(length + 1);
        if (!copy)
            return; /* memory ran out: the overlay keeps what it showed */
        memcpy(copy, text, length + 1);
    }
    pthread_mutex_lock(&g_lock);
    free(g_text);
    g_text = copy;
    g_length = length;
    g_selected = selected_line;
    g_scale = max_scale > 0 ? max_scale : 1;
    pthread_mutex_unlock(&g_lock);
}

size_t n64c_native_overlay_text_get(char *buf, size_t cap, int *selected_line, int *max_scale) {
    pthread_mutex_lock(&g_lock);
    const size_t length = g_length;
    if (length) {
        if (buf && cap) {
            const size_t take = length < cap - 1 ? length : cap - 1;
            memcpy(buf, g_text, take);
            buf[take] = '\0';
        }
        if (selected_line)
            *selected_line = g_selected;
        if (max_scale)
            *max_scale = g_scale;
    } else if (buf && cap) {
        buf[0] = '\0';
    }
    pthread_mutex_unlock(&g_lock);
    return length;
}
