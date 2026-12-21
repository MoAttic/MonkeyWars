/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef R_WORLD_SCALE_H
#define R_WORLD_SCALE_H
#include <stdint.h>

/* Render Scale runs from 50 to 200 percent. Older profiles saved 25 and 0 (the fixed 320 by 240 Original):
 * R_WorldScaleMigrate reads those as the nearest choice. */
enum { R_WORLD_SCALE_CHOICES = 5, R_WORLD_SCALE_NATIVE = 2 };
#define R_WORLD_SCALE_LABELS "0.5X", "0.75X", "1X NATIVE", "1.5X", "2X"
#define R_WORLD_SCALE_LIST 50, 75, 100, 150, 200
static inline int R_WorldScaleChoice(int index)
{
    static const int scales[R_WORLD_SCALE_CHOICES] = {R_WORLD_SCALE_LIST};
    return scales[index < 0 || index >= R_WORLD_SCALE_CHOICES ? R_WORLD_SCALE_NATIVE : index];
}
static inline int R_WorldScaleIndex(int scale)
{
    for (int i = 0; i < R_WORLD_SCALE_CHOICES; ++i)
        if (R_WorldScaleChoice(i) == scale) return i;
    return R_WORLD_SCALE_NATIVE;
}
static inline int R_WorldScaleValid(int scale)
{
    return R_WorldScaleChoice(R_WorldScaleIndex(scale)) == scale;
}
/* A percentage from an older profile that the choices no longer hold: 25 and 0 (Original). */
static inline int R_WorldScaleLegacy(int scale)
{
    return scale == 0 || scale == 25;
}
/* The choice a saved percentage stands for. Original (0) becomes native and 25 becomes 50. */
static inline int R_WorldScaleMigrate(int scale)
{
    if (R_WorldScaleValid(scale)) return scale;
    return scale == 25 ? R_WorldScaleChoice(0) : R_WorldScaleChoice(R_WORLD_SCALE_NATIVE);
}
static inline const char *R_WorldScaleLabel(int scale)
{
    static const char *const labels[R_WORLD_SCALE_CHOICES] = {R_WORLD_SCALE_LABELS};
    return labels[R_WorldScaleIndex(scale)];
}

static inline void R_WorldScaleSize(int scale, uint32_t width, uint32_t height,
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
