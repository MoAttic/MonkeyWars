/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The contact shadows of one view.
 */
#include "WORLD/CONTACT_SHADOW.H"

#include <math.h>
#include <stdlib.h>

#include "PORT/GAME_FAIL.H"
#include "qcommon/com_curves.h"
#include "RENDER/GEOMETRY_DRAWPARTS.H"
#include "renderer/r_lights.h"

extern void BuildYawMatrix(void *matrix, f32 yaw);
extern void ScaleMatrixLocal(void *matrix, f32 x, f32 y, f32 z);
extern void TranslateMatrix(void *matrix, f32 x, f32 y, f32 z);
extern void Graphu64_ConvertMatrixToFixed(void *matrix, void *record);
extern s32 Graphu64_LimitVectorLength(void *vector, f32 longest);
extern f32 Region_GetPolygonHeight(void *node, f32 x, f32 z);

/** The longest position the packed matrix takes. */
static constexpr f32 POSITION_REACH = 20000.0f;
/** How far over the floor polygon a resting body still stands on it and not on a thing above it. */
static constexpr f32 FLOOR_TOLERANCE = 16.0f;
/** How far over its surface a shadow lies, so the two do not fight for a pixel. */
static constexpr f32 SURFACE_LIFT = 2.56f;
/** The part of its radius a shadow keeps as it fades out. */
static constexpr f32 SMALLEST = 0.55f;
/** The alpha of the middle of the shadow of a body on its surface. */
static constexpr f32 DARKEST = 176.0f;

typedef struct ContactShadow {
    CVector3 centre;
    f32 radius;
    f32 rise_x, rise_z; /* how much the surface rises over one radius along x and z */
    u8 alpha;
    f32 step[3]; /* how far its body moved since the frame before */
} ContactShadow;

static ContactShadow *s_shadows;
static size_t s_count, s_capacity;

static void keep(ContactShadow shadow) {
    if (s_count == s_capacity) {
        const size_t grown = s_capacity ? s_capacity * 2u : 64u;
        ContactShadow *const moved = realloc(s_shadows, grown * sizeof *moved);
        if (moved == NULL)
            G_Fatal("ContactShadow: out of memory for %zu shadows", grown);
        s_shadows = moved;
        s_capacity = grown;
    }
    s_shadows[s_count++] = shadow;
}

void ContactShadow_Add(CVector3 base, void *floor, bool resting, f32 radius) {
    if (R_LightsMode() != R_LIGHT_MODE_DYNAMIC || radius <= 0.0f)
        return;
    f32 ground = 0.0f;
    bool on_floor = false;
    if (floor != NULL) {
        ground = Region_GetPolygonHeight(floor, base.x, base.z);
        const f32 above = base.y - ground;
        const bool near_top = !resting || above < FLOOR_TOLERANCE;
        on_floor = above > -FLOOR_TOLERANCE && near_top;
    }
    if (!on_floor) {
        if (!resting)
            return;
        ground = base.y;
    }
    const f32 height = fmaxf(base.y - ground, 0.0f);
    if (height >= CONTACT_SHADOW_REACH)
        return;
    const f32 nearness = 1.0f - height / CONTACT_SHADOW_REACH;
    const f32 fade = Com_Smoothstep(nearness);
    ContactShadow shadow = {.centre = {base.x, ground + SURFACE_LIFT, base.z},
                            .radius = radius * (SMALLEST + (1.0f - SMALLEST) * fade),
                            .alpha = (u8)lroundf(DARKEST * fade)};
    if (shadow.alpha == 0)
        return;
    if (on_floor) {
        shadow.rise_x = Region_GetPolygonHeight(floor, base.x + shadow.radius, base.z) - ground;
        shadow.rise_z = Region_GetPolygonHeight(floor, base.x, base.z + shadow.radius) - ground;
    }
    Geometry_StepGet(shadow.step);
    keep(shadow);
}

void ContactShadow_Flush(void) {
    for (size_t i = 0; i < s_count; ++i) {
        ContactShadow *const shadow = &s_shadows[i];
        const u8 color[4] = {6, 8, 10, shadow->alpha};
        f32 matrix[16];
        _Alignas(8) u8 record[64];
        (void)Graphu64_LimitVectorLength(&shadow->centre, POSITION_REACH);
        BuildYawMatrix(matrix, 0.0f);
        ScaleMatrixLocal(matrix, shadow->radius, 1.0f, shadow->radius);
        matrix[1] = shadow->rise_x; /* the height of the patch follows its x and z */
        matrix[9] = shadow->rise_z;
        TranslateMatrix(matrix, shadow->centre.x, shadow->centre.y, shadow->centre.z);
        Graphu64_ConvertMatrixToFixed(matrix, record);
        Geometry_StepSet(shadow->step);
        Geometry_DrawSoftDisc(record, color, true);
    }
    Geometry_StepSet(NULL);
    s_count = 0;
}
