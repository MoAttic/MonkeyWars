/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The room a 3D model of the menus turns in. See model_sweep.h. */
#include "model_sweep.h"

#include <math.h>

/* The corners of the ring that stands for each end of a cylinder, and half the angle between two of them in radians. */
enum { RING_CORNERS = 32 };
static constexpr float HALF_CORNER = 3.14159265f / (float)RING_CORNERS;

ModelSweep ModelSweep_Open(float x, float z)
{
    return (ModelSweep){.x = x, .z = z, .radius = 0.0f, .low = INFINITY, .high = -INFINITY};
}

void ModelSweep_Take(ModelSweep *sweep, const float at[3])
{
    sweep->radius = fmaxf(sweep->radius, hypotf(at[0] - sweep->x, at[2] - sweep->z));
    sweep->low = fminf(sweep->low, at[1]);
    sweep->high = fmaxf(sweep->high, at[1]);
}

/* Widens a box by the place of a point in the picture. False for a point that is not before the camera. */
static bool take_corner(const float projection[16], float x, float y, float z, MwuiRect *box)
{
    float clip[4];
    for (int i = 0; i < 4; i++)
        clip[i] = projection[i] * x + projection[4 + i] * y + projection[8 + i] * z + projection[12 + i];
    if (!(clip[3] > 0.0f))
        return false;
    const float across = 0.5f + 0.5f * clip[0] / clip[3], down = 0.5f - 0.5f * clip[1] / clip[3];
    *box = (MwuiRect){fminf(box->x0, across), fminf(box->y0, down), fmaxf(box->x1, across), fmaxf(box->y1, down)};
    return isfinite(across) && isfinite(down);
}

bool ModelSweep_Project(const ModelSweep *sweep, const float projection[16], MwuiRect *out)
{
    if (!(sweep->high >= sweep->low))
        return false;
    /* The corners stand so far out that the sides between them touch the cylinder and none cuts it. */
    const float radius = sweep->radius / cosf(HALF_CORNER);
    MwuiRect box = {INFINITY, INFINITY, -INFINITY, -INFINITY};
    for (int i = 0; i < RING_CORNERS; i++) {
        const float angle = 2.0f * HALF_CORNER * (float)i;
        const float x = sweep->x + radius * cosf(angle), z = sweep->z + radius * sinf(angle);
        if (!take_corner(projection, x, sweep->low, z, &box) || !take_corner(projection, x, sweep->high, z, &box))
            return false;
    }
    *out = box;
    return true;
}
