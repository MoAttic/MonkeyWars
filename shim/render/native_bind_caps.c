/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "native_bind_caps.h"
#include <math.h>
#include <pthread.h>
#include <string.h>

enum { BIND_CAP_MAX = 128 };
static struct { const void *widget; N64cSteelCap cap; } g_bind_caps[BIND_CAP_MAX];
static pthread_mutex_t g_bind_cap_lock = PTHREAD_MUTEX_INITIALIZER;

void n64c_native_ui_bind_cap_set(const void *widget, const N64cSteelCap *cap) {
    int free_slot = -1;
    pthread_mutex_lock(&g_bind_cap_lock);
    for (int i = 0; i < BIND_CAP_MAX; ++i) {
        if (g_bind_caps[i].widget == widget) {
            if (cap)
                g_bind_caps[i].cap = *cap;
            else
                g_bind_caps[i].widget = NULL;
            pthread_mutex_unlock(&g_bind_cap_lock);
            return;
        }
        if (!g_bind_caps[i].widget && free_slot < 0)
            free_slot = i;
    }
    if (cap && free_slot >= 0) {
        g_bind_caps[free_slot].widget = widget;
        g_bind_caps[free_slot].cap = *cap;
    }
    pthread_mutex_unlock(&g_bind_cap_lock);
}

static const void *g_bind_focus;
static int g_bind_focus_extend;

void n64c_native_ui_bind_cap_clear(void) {
    pthread_mutex_lock(&g_bind_cap_lock);
    memset(g_bind_caps, 0, sizeof g_bind_caps);
    g_bind_focus = NULL;
    pthread_mutex_unlock(&g_bind_cap_lock);
}

void n64c_native_ui_bind_focus_set(const void *widget, int focused, int extend) {
    pthread_mutex_lock(&g_bind_cap_lock);
    if (focused) {
        g_bind_focus = widget;
        g_bind_focus_extend = extend > 0 ? extend : 0;
    } else if (g_bind_focus == widget) {
        g_bind_focus = NULL;
        g_bind_focus_extend = 0;
    }
    pthread_mutex_unlock(&g_bind_cap_lock);
}

int n64c_native_ui_bind_focus_get(const void *widget, int *extend) {
    pthread_mutex_lock(&g_bind_cap_lock);
    const int focused = widget && g_bind_focus == widget;
    if (extend) *extend = focused ? g_bind_focus_extend : 0;
    pthread_mutex_unlock(&g_bind_cap_lock);
    return focused;
}

int n64c_native_ui_bind_bracket_alpha(double seconds) {
    return (int)lround(cos(seconds * 1000.0 * 0.0033333334) * 30.0 + 220.0);
}

int n64c_native_ui_bind_cap_get(const void *widget, N64cSteelCap *cap) {
    int found = 0;
    pthread_mutex_lock(&g_bind_cap_lock);
    for (int i = 0; i < BIND_CAP_MAX && !found; ++i)
        if (g_bind_caps[i].widget == widget) {
            *cap = g_bind_caps[i].cap;
            found = 1;
        }
    pthread_mutex_unlock(&g_bind_cap_lock);
    return found;
}
