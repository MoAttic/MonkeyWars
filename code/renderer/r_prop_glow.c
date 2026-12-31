/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "r_prop_glow.h"

#include "r_lights.h"

#include <math.h>
#include <string.h>

/* The look, for the Artist to tune. Lengths are metres. */
static constexpr float HALO_RADIUS = 0.8f;    /* about a fighter's chest, so it hugs its feature */
static constexpr float HALO_ALPHA = 0.10f;    /* a tint over a lit wall, never a disc */
static constexpr float RAY_HEIGHT = 2.2f;     /* just over a head, so it is seen across a crowd */
static constexpr float RAY_FOOT = 0.5f;       /* width where it leaves the floor */
static constexpr float RAY_HEAD = 0.9f;       /* width where it dies away: a slight cone */
static constexpr float RAY_ALPHA = 0.07f;     /* fainter than the halo, since two rays cross */
static constexpr float NEAR_FADE = 1.0f;      /* a camera closer than this sees it thin out, not fill the screen */
static constexpr float RAY_FOOT_EASE = 0.15f; /* share of the height over which the shaft comes in off the floor */
static constexpr float CROSS = 0.70710678f;   /* cos and sin of 45 degrees: the rays cross square */

typedef struct Kept {
    R_PropPlace places[R_GLOW_MAX_PROPS];
    float eye[3];
    int count;
} Kept;

static Kept s_kept;

static float distance_of(const float a[3], const float b[3])
{
    const float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];
    return sqrtf(x * x + y * y + z * z);
}

/* The hue of a place, false for a kind that names none or a place that is not a number. */
static bool hue_of(const R_PropPlace *place, float color[3])
{
    if ((unsigned)place->kind >= R_PROP_KINDS)
        return false;
    const R_Shot *row = R_PropLightFor(place->kind);
    const float *hue = row ? row->color : place->color;
    for (int k = 0; k < 3; ++k) {
        if (!isfinite(place->base[k]) || !isfinite(hue[k]))
            return false;
        color[k] = hue[k];
    }
    return true;
}

/* The places within sight, nearest first, at most room of them and never more than R_GLOW_MAX_PROPS. */
static int nearest(const float eye[3], const R_PropPlace *places, int count, int out[R_GLOW_MAX_PROPS], int room)
{
    float away[R_GLOW_MAX_PROPS] = {0};
    int found = 0;
    for (int i = 0; i < count && room > 0; ++i) {
        float color[3];
        if (!hue_of(&places[i], color))
            continue;
        const float distance = distance_of(places[i].base, eye);
        /* Written so a NaN fails the comparison. */
        const bool crowded_out = found == room && distance >= away[found - 1];
        if (!(distance < R_PROP_SIGHT) || crowded_out)
            continue;
        int at = found < room ? found++ : found - 1;
        for (; at > 0 && away[at - 1] > distance; --at) {
            away[at] = away[at - 1];
            out[at] = out[at - 1];
        }
        away[at] = distance;
        out[at] = i;
    }
    return found;
}

/* The corners of a quad around its center, its half width along right and its half height along up. */
static void quad(R_GlowShape *shape, const float right[3], const float up[3], float half_width, float half_height)
{
    static const float side[4][2] = {{-1.0f, 1.0f}, {1.0f, 1.0f}, {1.0f, -1.0f}, {-1.0f, -1.0f}};
    for (int i = 0; i < 4; ++i)
        for (int k = 0; k < 3; ++k)
            shape->corners[i][k] =
                shape->center[k] + right[k] * side[i][0] * half_width + up[k] * side[i][1] * half_height;
}

/* The halo and the two rays of one place. */
static void shapes_of(const float eye[3], const R_PropPlace *place, R_GlowShape out[R_GLOW_SHAPES_PER_PROP])
{
    float color[3] = {0};
    (void)hue_of(place, color);
    const float *base = place->base;
    const float share = fminf((R_PROP_SIGHT - distance_of(base, eye)) / (R_PROP_SIGHT - R_PROP_FADE), 1.0f);

    /* The halo stands on the base, so its rim meets the floor where its coverage is already 0. */
    const float middle[3] = {base[0], base[1] + HALO_RADIUS * R_SHOT_METRE, base[2]};
    float to[3] = {middle[0] - eye[0], middle[1] - eye[1], middle[2] - eye[2]};
    const float flat = hypotf(to[0], to[2]);
    /* The viewer's right, level. Straight above or below the place any level direction serves. */
    float level[3] = {1.0f, 0.0f, 0.0f};
    if (flat > 0.0f) {
        level[0] = -to[2] / flat;
        level[2] = to[0] / flat;
    }
    const float length = distance_of(middle, eye);
    float up[3] = {0.0f, 1.0f, 0.0f};
    if (length > 0.0f) {
        for (int k = 0; k < 3; ++k)
            to[k] /= length;
        up[0] = level[1] * to[2] - level[2] * to[1];
        up[1] = level[2] * to[0] - level[0] * to[2];
        up[2] = level[0] * to[1] - level[1] * to[0];
    }
    out[0] = (R_GlowShape){.kind = R_GLOW_HALO,
                           .center = {middle[0], middle[1], middle[2]},
                           .color = {color[0], color[1], color[2]},
                           .alpha = HALO_ALPHA * share * fminf(length / (NEAR_FADE * R_SHOT_METRE), 1.0f)};
    quad(&out[0], level, up, HALO_RADIUS * R_SHOT_METRE, HALO_RADIUS * R_SHOT_METRE);

    /* The rays turn about the upright axis alone, each 45 degrees off the line of sight. */
    static const float straight[3] = {0.0f, 1.0f, 0.0f};
    const float height = RAY_HEIGHT * R_SHOT_METRE;
    /* The point of the shaft nearest the camera. */
    const float axis[3] = {base[0], fminf(fmaxf(eye[1], base[1]), base[1] + height), base[2]};
    const float close = fminf(distance_of(axis, eye) / (NEAR_FADE * R_SHOT_METRE), 1.0f);
    const float back[3] = {level[2], 0.0f, -level[0]}; /* level, from the place to the camera */
    for (int ray = 0; ray < 2; ++ray) {
        const float turn = ray == 0 ? CROSS : -CROSS;
        const float right[3] = {level[0] * CROSS + back[0] * turn, 0.0f, level[2] * CROSS + back[2] * turn};
        R_GlowShape *shape = &out[1 + ray];
        *shape = (R_GlowShape){.kind = R_GLOW_RAY,
                               .center = {base[0], base[1] + 0.5f * height, base[2]},
                               .color = {color[0], color[1], color[2]},
                               .alpha = RAY_ALPHA * share * close};
        quad(shape, right, straight, 0.5f * RAY_HEAD * R_SHOT_METRE, 0.5f * height);
    }
}

size_t R_PropGlow_Shapes(const float eye[3], const R_PropPlace *places, int count, R_GlowShape *out, size_t room)
{
    int order[R_GLOW_MAX_PROPS] = {0};
    if (!eye || !places || !out)
        return 0;
    if (!R_LightsPropsShine())
        return 0;
    for (int k = 0; k < 3; ++k)
        if (!isfinite(eye[k]))
            return 0;
    const size_t fit = room / R_GLOW_SHAPES_PER_PROP;
    const int found = nearest(eye, places, count, order, fit < R_GLOW_MAX_PROPS ? (int)fit : R_GLOW_MAX_PROPS);
    for (int i = 0; i < found; ++i)
        shapes_of(eye, &places[order[i]], &out[(size_t)i * R_GLOW_SHAPES_PER_PROP]);
    return (size_t)found * R_GLOW_SHAPES_PER_PROP;
}

void R_PropGlow_Keep(const float eye[3], const R_PropPlace *places, int count)
{
    int order[R_GLOW_MAX_PROPS] = {0};
    s_kept.count = 0;
    if (!eye || !places)
        return;
    memcpy(s_kept.eye, eye, sizeof s_kept.eye);
    const int found = nearest(eye, places, count, order, R_GLOW_MAX_PROPS);
    for (int i = 0; i < found; ++i)
        s_kept.places[i] = places[order[i]];
    s_kept.count = found;
}

size_t R_PropGlow_Kept(R_GlowShape *out, size_t room)
{
    return R_PropGlow_Shapes(s_kept.eye, s_kept.places, s_kept.count, out, room);
}

static float eased(float x)
{
    const float t = fminf(fmaxf(x, 0.0f), 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

/* Coverage of the halo at x and y in [-1, 1]: it reaches the rim with no slope, so no disc shows. */
static float halo_at(float x, float y)
{
    const float inside = fmaxf(1.0f - (x * x + y * y), 0.0f);
    return inside * inside;
}

/* Coverage of the shaft at x in [-1, 1] across the quad and height in [0, 1] from its foot. */
static float ray_at(float x, float height)
{
    const float foot = RAY_FOOT / RAY_HEAD;
    const float across = x / (foot + (1.0f - foot) * height);
    const float inside = fmaxf(1.0f - across * across, 0.0f);
    return inside * inside * eased(height / RAY_FOOT_EASE) * eased(1.0f - height);
}

const uint8_t *R_PropGlow_Mask(R_GlowKind kind)
{
    static uint8_t masks[R_GLOW_KINDS][R_GLOW_MASK_SIZE * R_GLOW_MASK_SIZE];
    static bool made;
    if ((unsigned)kind >= R_GLOW_KINDS)
        return nullptr;
    if (!made) {
        /* The outer texels stay 0. */
        for (int row = 1; row < R_GLOW_MASK_SIZE - 1; ++row) {
            for (int column = 1; column < R_GLOW_MASK_SIZE - 1; ++column) {
                const float x = ((float)column + 0.5f) / (float)R_GLOW_MASK_SIZE * 2.0f - 1.0f;
                const float down = ((float)row + 0.5f) / (float)R_GLOW_MASK_SIZE;
                const int at = row * R_GLOW_MASK_SIZE + column;
                masks[R_GLOW_HALO][at] = (uint8_t)lrintf(255.0f * halo_at(x, down * 2.0f - 1.0f));
                masks[R_GLOW_RAY][at] = (uint8_t)lrintf(255.0f * ray_at(x, 1.0f - down));
            }
        }
        made = true;
    }
    return masks[kind];
}
