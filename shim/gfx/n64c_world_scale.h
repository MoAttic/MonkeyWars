/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef N64C_WORLD_SCALE_H
#define N64C_WORLD_SCALE_H
#include <stdint.h>

#if RAGE_NATIVE_SETTINGS
/* Render Scale runs from 50 to 200 percent. Older profiles saved 25 and 0 (the fixed 320 by 240 Original):
 * n64c_world_scale_migrate reads those as the nearest choice. */
enum { N64C_WORLD_SCALE_CHOICES = 5, N64C_WORLD_SCALE_NATIVE = 2 };
#define N64C_WORLD_SCALE_LABELS "0.5X", "0.75X", "1X NATIVE", "1.5X", "2X"
#define N64C_WORLD_SCALE_LIST 50, 75, 100, 150, 200
#else
enum { N64C_WORLD_SCALE_CHOICES = 7, N64C_WORLD_SCALE_NATIVE = 3 };
#define N64C_WORLD_SCALE_LABELS "0.25X", "0.5X", "0.75X", "1X NATIVE", "1.5X", "2X", "ORIGINAL"
#define N64C_WORLD_SCALE_LIST 25, 50, 75, 100, 150, 200, 0
#endif
static inline int n64c_world_scale_choice(int index)
{
    static const int scales[N64C_WORLD_SCALE_CHOICES] = {N64C_WORLD_SCALE_LIST};
    return scales[index];
}
static inline int n64c_world_scale_index(int scale)
{
    for (int i = 0; i < N64C_WORLD_SCALE_CHOICES; ++i)
        if (n64c_world_scale_choice(i) == scale) return i;
    return N64C_WORLD_SCALE_NATIVE;
}
static inline int n64c_world_scale_valid(int scale)
{
    return n64c_world_scale_choice(n64c_world_scale_index(scale)) == scale;
}
/* A percentage from an older profile that the choices no longer hold: 25 and 0 (Original). */
static inline int n64c_world_scale_legacy(int scale)
{
    return scale == 0 || scale == 25;
}
/* The choice a saved percentage stands for. Original (0) becomes native and 25 becomes 50. */
static inline int n64c_world_scale_migrate(int scale)
{
    if (n64c_world_scale_valid(scale)) return scale;
    return scale == 25 ? n64c_world_scale_choice(0) : n64c_world_scale_choice(N64C_WORLD_SCALE_NATIVE);
}
static inline const char *n64c_world_scale_label(int scale)
{
    static const char *const labels[N64C_WORLD_SCALE_CHOICES] = {N64C_WORLD_SCALE_LABELS};
    return labels[n64c_world_scale_index(scale)];
}

static inline void n64c_world_scale_size(int scale, uint32_t width, uint32_t height,
                                        uint32_t *world_width, uint32_t *world_height)
{
    if (scale == 0) {
        *world_width = 320;
        *world_height = 240;
        return;
    }
    const uint64_t w = (uint64_t)width * (unsigned)scale / 100;
    const uint64_t h = (uint64_t)height * (unsigned)scale / 100;
    *world_width = w == 0 ? 1 : w > UINT32_MAX ? UINT32_MAX : (uint32_t)w;
    *world_height = h == 0 ? 1 : h > UINT32_MAX ? UINT32_MAX : (uint32_t)h;
}

#endif
