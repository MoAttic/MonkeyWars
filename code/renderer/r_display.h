/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Monitor model of the game window: a list of the connected displays, the choice of one by index with a safe
 * fallback to the primary, and the state of the Display row of the Video page. Pure functions with no SDL, so
 * every rule is a unit test. The host fills the list from its windowing layer. */
#ifndef R_DISPLAY_H
#define R_DISPLAY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { R_DISPLAY_MAX = 16, R_DISPLAY_NAME = 96, R_MODE_MAX = 64 };

/* The window modes of the options screen, in the order of UI_WIN_*. */
enum { R_WINDOW_WINDOWED, R_WINDOW_BORDERLESS, R_WINDOW_FULLSCREEN };

typedef struct {
    unsigned id; /* the platform's display id */
    char name[R_DISPLAY_NAME];
    int x, y, width, height; /* desktop bounds */
    bool primary;
} R_DisplayInfo;

typedef struct {
    R_DisplayInfo display[R_DISPLAY_MAX];
    int count;
} R_DisplayList;

typedef struct {
    int width, height;
    float refresh_hz;
} R_DisplayMode;

typedef struct {
    R_DisplayMode mode[R_MODE_MAX];
    int count;
} R_ModeList;

/* Appends a display. False when the list is full. */
static inline bool R_DisplayAdd(R_DisplayList *list, unsigned id, const char *name, int x, int y, int width,
                                   int height, bool primary) {
    if (list->count >= R_DISPLAY_MAX) return false;
    R_DisplayInfo *info = &list->display[list->count++];
    memset(info, 0, sizeof *info);
    info->id = id;
    if (snprintf(info->name, sizeof info->name, "%s", name && name[0] ? name : "Display") < 0) info->name[0] = '\0';
    info->x = x;
    info->y = y;
    info->width = width;
    info->height = height;
    info->primary = primary;
    return true;
}

/* The primary display's index: the one marked primary, else the first. -1 when no display is connected. */
static inline int R_DisplayPrimary(const R_DisplayList *list) {
    for (int i = 0; i < list->count; ++i)
        if (list->display[i].primary) return i;
    return list->count > 0 ? 0 : -1;
}

/* The display a saved index selects. A negative index, an index past the connected displays (a monitor that was
 * unplugged since the setting was saved) or an empty list falls back to the primary. Never returns an index that is
 * not connected: -1 only when no display exists. */
static inline int R_DisplayResolve(const R_DisplayList *list, int saved) {
    if (saved >= 0 && saved < list->count) return saved;
    return R_DisplayPrimary(list);
}

/* True when the saved index named a display that is no longer connected. */
static inline bool R_DisplayMissing(const R_DisplayList *list, int saved) {
    return saved < 0 || saved >= list->count;
}

/* The display the step moves to from index, wrapping around the connected displays. */
static inline int R_DisplayStep(const R_DisplayList *list, int index, int step) {
    if (list->count <= 0) return -1;
    const int from = R_DisplayResolve(list, index);
    int next = (from + step) % list->count;
    if (next < 0) next += list->count;
    return next;
}

/* The desktop rectangle fullscreen and borderless windows cover. Windowed mode ignores the display (the user drags
 * the window freely), so it has no rectangle and returns false. */
static inline bool R_DisplayTargetBounds(const R_DisplayList *list, int saved, int mode, int *x, int *y,
                                             int *width, int *height) {
    if (mode == R_WINDOW_WINDOWED) return false;
    const int index = R_DisplayResolve(list, saved);
    if (index < 0) return false;
    *x = list->display[index].x;
    *y = list->display[index].y;
    *width = list->display[index].width;
    *height = list->display[index].height;
    return true;
}

/* The Display row of the Video page: GREYED while windowed, with one display, or where the host cannot move
 * windows between displays (Android). ACTIVE in borderless and fullscreen with two or more displays. */
typedef enum { R_MONITOR_GREYED, R_MONITOR_ACTIVE } R_MonitorRow;

static inline R_MonitorRow R_MonitorRowState(int mode, int display_count, bool host_selects) {
    if (!host_selects || display_count < 2) return R_MONITOR_GREYED;
    return mode == R_WINDOW_BORDERLESS || mode == R_WINDOW_FULLSCREEN ? R_MONITOR_ACTIVE
                                                                           : R_MONITOR_GREYED;
}

/* Adds a display mode, keeping the list sorted by size then refresh, largest first, with no duplicate. False when the
 * list is full or the mode is empty. A refresh within half a hertz of an entry is the same mode. */
static inline bool R_ModesAdd(R_ModeList *list, int width, int height, float refresh_hz) {
    if (width <= 0 || height <= 0) return false;
    int at = 0;
    for (; at < list->count; ++at) {
        const R_DisplayMode *mode = &list->mode[at];
        if (mode->width == width && mode->height == height) {
            const float delta = mode->refresh_hz - refresh_hz;
            if (delta < 0.5f && delta > -0.5f) return true;
            if (mode->refresh_hz < refresh_hz) break;
            continue;
        }
        const bool shorter = mode->width == width && mode->height < height;
        if (mode->width < width || shorter) break;
    }
    if (list->count >= R_MODE_MAX) return false;
    memmove(&list->mode[at + 1], &list->mode[at], (size_t)(list->count - at) * sizeof list->mode[0]);
    list->mode[at] = (R_DisplayMode){width, height, refresh_hz};
    ++list->count;
    return true;
}

/* The display's refresh as the whole rate it is sold at, the nearest whole hertz to the rate the mode reports. A mode
 * built from CVT timings reads a little under it (Xwayland, and so gamescope, reports a 60 Hz output as 59.96 Hz) and
 * so does a 59.94 Hz television: both are 60, never 59, or vsync presentation would pace one picture short of every VI
 * about once a second. 60 when the mode reports no rate. */
static inline unsigned R_RefreshHz(float refresh_rate) {
    return refresh_rate >= 0.5f && refresh_rate <= 10000.0f ? (unsigned)(refresh_rate + 0.5f) : 60u;
}

/* The monitor's name for the Monitor row, "1: <name>" counted from one, never longer than capacity. */
static inline void R_DisplayLabel(const R_DisplayList *list, int index, char *text, size_t capacity) {
    if (index < 0 || index >= list->count) {
        if (snprintf(text, capacity, "%s", "PRIMARY") < 0 && capacity) text[0] = '\0';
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
