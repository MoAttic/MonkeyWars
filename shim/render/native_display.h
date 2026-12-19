/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Monitor model of the game window: a list of the connected displays, the choice of one by index with a safe
 * fallback to the primary, and the state of the Monitor row of the Video options. Pure functions with no SDL, so
 * every rule is a unit test. The host fills the list from its windowing layer. */
#ifndef NATIVE_DISPLAY_H
#define NATIVE_DISPLAY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { NATIVE_DISPLAY_MAX = 16, NATIVE_DISPLAY_NAME = 96, NATIVE_MODE_MAX = 64 };

/* The window modes of the options screen, in the order of N64C_WIN_*. */
enum { NATIVE_WINDOW_WINDOWED, NATIVE_WINDOW_BORDERLESS, NATIVE_WINDOW_FULLSCREEN };

typedef struct {
    unsigned id; /* the platform's display id */
    char name[NATIVE_DISPLAY_NAME];
    int x, y, width, height; /* desktop bounds */
    bool primary;
} NativeDisplayInfo;

typedef struct {
    NativeDisplayInfo display[NATIVE_DISPLAY_MAX];
    int count;
} NativeDisplayList;

typedef struct {
    int width, height;
    float refresh_hz;
} NativeDisplayMode;

typedef struct {
    NativeDisplayMode mode[NATIVE_MODE_MAX];
    int count;
} NativeModeList;

/* Appends a display. False when the list is full. */
static inline bool native_display_add(NativeDisplayList *list, unsigned id, const char *name, int x, int y, int width,
                                   int height, bool primary) {
    if (list->count >= NATIVE_DISPLAY_MAX) return false;
    NativeDisplayInfo *info = &list->display[list->count++];
    memset(info, 0, sizeof *info);
    info->id = id;
    snprintf(info->name, sizeof info->name, "%s", name && name[0] ? name : "Display");
    info->x = x;
    info->y = y;
    info->width = width;
    info->height = height;
    info->primary = primary;
    return true;
}

/* The primary display's index: the one marked primary, else the first. -1 when no display is connected. */
static inline int native_display_primary(const NativeDisplayList *list) {
    for (int i = 0; i < list->count; ++i)
        if (list->display[i].primary) return i;
    return list->count > 0 ? 0 : -1;
}

/* The display a saved index selects. A negative index, an index past the connected displays (a monitor that was
 * unplugged since the setting was saved) or an empty list falls back to the primary. Never returns an index that is
 * not connected: -1 only when no display exists. */
static inline int native_display_resolve(const NativeDisplayList *list, int saved) {
    if (saved >= 0 && saved < list->count) return saved;
    return native_display_primary(list);
}

/* True when the saved index named a display that is no longer connected. */
static inline bool native_display_missing(const NativeDisplayList *list, int saved) {
    return saved < 0 || saved >= list->count;
}

/* The display the step moves to from index, wrapping around the connected displays. */
static inline int native_display_step(const NativeDisplayList *list, int index, int step) {
    if (list->count <= 0) return -1;
    const int from = native_display_resolve(list, index);
    int next = (from + step) % list->count;
    if (next < 0) next += list->count;
    return next;
}

/* The desktop rectangle fullscreen and borderless windows cover. Windowed mode ignores the display (the user drags
 * the window freely), so it has no rectangle and returns false. */
static inline bool native_display_target_bounds(const NativeDisplayList *list, int saved, int mode, int *x, int *y,
                                             int *width, int *height) {
    if (mode == NATIVE_WINDOW_WINDOWED) return false;
    const int index = native_display_resolve(list, saved);
    if (index < 0) return false;
    *x = list->display[index].x;
    *y = list->display[index].y;
    *width = list->display[index].width;
    *height = list->display[index].height;
    return true;
}

/* The Monitor row of the Video options: GREYED while windowed, with one display, or where the host cannot move
 * windows between displays (Android). ACTIVE in borderless and fullscreen with two or more displays. */
typedef enum { NATIVE_MONITOR_GREYED, NATIVE_MONITOR_ACTIVE } NativeMonitorRow;

static inline NativeMonitorRow native_monitor_row_state(int mode, int display_count, bool host_selects) {
    if (!host_selects || display_count < 2) return NATIVE_MONITOR_GREYED;
    return mode == NATIVE_WINDOW_BORDERLESS || mode == NATIVE_WINDOW_FULLSCREEN ? NATIVE_MONITOR_ACTIVE
                                                                           : NATIVE_MONITOR_GREYED;
}

/* Adds a display mode, keeping the list sorted by size then refresh, largest first, with no duplicate. False when the
 * list is full or the mode is empty. A refresh within half a hertz of an entry is the same mode. */
static inline bool native_modes_add(NativeModeList *list, int width, int height, float refresh_hz) {
    if (width <= 0 || height <= 0) return false;
    int at = 0;
    for (; at < list->count; ++at) {
        const NativeDisplayMode *mode = &list->mode[at];
        if (mode->width == width && mode->height == height) {
            const float delta = mode->refresh_hz - refresh_hz;
            if (delta < 0.5f && delta > -0.5f) return true;
            if (mode->refresh_hz < refresh_hz) break;
            continue;
        }
        if (mode->width < width || (mode->width == width && mode->height < height)) break;
    }
    if (list->count >= NATIVE_MODE_MAX) return false;
    memmove(&list->mode[at + 1], &list->mode[at], (size_t)(list->count - at) * sizeof list->mode[0]);
    list->mode[at] = (NativeDisplayMode){width, height, refresh_hz};
    ++list->count;
    return true;
}

/* The display's refresh as the whole rate it is sold at, the nearest whole hertz to the rate the mode reports. A mode
 * built from CVT timings reads a little under it (Xwayland, and so gamescope, reports a 60 Hz output as 59.96 Hz) and
 * so does a 59.94 Hz television: both are 60, never 59, or vsync presentation would pace one picture short of every VI
 * about once a second. 60 when the mode reports no rate. */
static inline unsigned native_refresh_hz(float refresh_rate) {
    return refresh_rate >= 0.5f && refresh_rate <= 10000.0f ? (unsigned)(refresh_rate + 0.5f) : 60u;
}

/* The monitor's name for the Monitor row, "1: <name>" counted from one, never longer than capacity. */
static inline void native_display_label(const NativeDisplayList *list, int index, char *text, size_t capacity) {
    if (index < 0 || index >= list->count) {
        snprintf(text, capacity, "%s", "PRIMARY");
        return;
    }
    char whole[128];
    const int length = snprintf(whole, sizeof whole, "%d: %s", index + 1, list->display[index].name);
    if (capacity == 0) return;
    size_t keep = length < 0 ? 0 : (size_t)length;
    if (keep > sizeof whole - 1) keep = sizeof whole - 1;
    if (keep > capacity - 1) keep = capacity - 1;
    memcpy(text, whole, keep);
    text[keep] = '\0';
}

#ifdef __cplusplus
}
#endif
#endif
