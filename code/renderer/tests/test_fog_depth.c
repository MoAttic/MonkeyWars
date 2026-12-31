/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Verify the linear fog of the mesh shaders on a triangle that passes under the eye. The test
 * builds the shader's own text as C and plays the rasterizer: it blends what the vertex stage hands
 * on by the share of the clip space edge, as a device does. */
#include <math.h>
#include <stddef.h>

#include "test_check.h"

typedef struct vec2 {
    float x, y;
} vec2;
typedef struct vec4 {
    float x, y, z, w;
} vec4;
#define vec2(a, b) ((vec2){(a), (b)})
#define max(a, b) fmaxf((float)(a), (float)(b))
#define clamp(value, low, high) fminf(fmaxf((float)(value), (float)(low)), (float)(high))
vec2 fog_clip(vec4 clip);
float fog_linear(vec2 clip, float near_at, float far_at, bool by_distance);
float fog_enhanced(vec2 clip, float near_at, float far_at, bool by_distance);
#include "sys/shaders/fog_depth.glsl"

static constexpr float NEAR_AT = 16.0f;
static constexpr float FAR_AT = 3000.0f;
static constexpr float FOG_START = 0.97f;

/* A corner at a view distance, which is negative behind the eye, in device clip space with a depth
 * of 0 to 1. */
static vec4 corner(float distance) {
    return (vec4){.z = FAR_AT * (distance - NEAR_AT) / (FAR_AT - NEAR_AT), .w = distance};
}

/* What a fragment at a view distance reads from the edge between two corners. */
static vec2 fragment(float from, float to, float distance) {
    const vec2 a = fog_clip(corner(from)), b = fog_clip(corner(to));
    const float share = (distance - from) / (to - from);
    return vec2(a.x + share * (b.x - a.x), a.y + share * (b.y - a.y));
}

/* The fog the depth of one point gives. */
static float wanted(float distance) {
    const float depth = FAR_AT * (distance - NEAR_AT) / ((FAR_AT - NEAR_AT) * distance);
    return fminf(fmaxf((depth - FOG_START) / (1.0f - FOG_START), 0.0f), 1.0f);
}

static bool same(float a, float b) {
    return fabsf(a - b) < 1e-3f;
}

int main(void) {
    static const float behind[] = {-6000.0f, -500.0f, -1.0f, 0.0f, 20.0f};
    static const float seen[] = {20.0f, 60.0f, 200.0f, 700.0f, 1500.0f, 2900.0f};
    for (size_t b = 0; b < sizeof behind / sizeof *behind; ++b)
        for (size_t s = 0; s < sizeof seen / sizeof *seen; ++s) {
            const vec2 at = fragment(behind[b], FAR_AT, seen[s]);
            const float along = fminf(fmaxf((seen[s] - 500.0f) / 2000.0f, 0.0f), 1.0f);
            Test_Check(same(fog_linear(at, FOG_START, 1.0f, false), wanted(seen[s])),
                       "the depth fog of a point is the same on every triangle that holds it");
            Test_Check(same(fog_linear(at, 500.0f, 2500.0f, true), along),
                       "the distance fog of a point is the same on every triangle that holds it");
        }
    Test_Check(fog_linear(fragment(-6000.0f, FAR_AT, 60.0f), FOG_START, 1.0f, false) < 1e-3f,
               "no fog underfoot");
    Test_Check(fog_linear(fragment(-6000.0f, FAR_AT, 2999.0f), FOG_START, 1.0f, false) > 0.99f,
               "full fog at the far plane");

    /* Range-matched enhanced haze: clear foreground at/before near, 0.5 at midpoint, full 1.0 at/past far, softened edges. */
    Test_Check(fog_enhanced(fragment(-6000.0f, FAR_AT, 500.0f), 500.0f, 2500.0f, true) == 0.0f,
               "enhanced haze keeps a clear foreground at near");
    Test_Check(same(fog_enhanced(fragment(-6000.0f, FAR_AT, 2500.0f), 500.0f, 2500.0f, true), 1.0f) &&
                   fog_enhanced(vec2(1.0f, 2500.0f), 500.0f, 2500.0f, true) == 1.0f,
               "enhanced haze reaches full opacity at the authentic far bound");
    Test_Check(same(fog_enhanced(fragment(-6000.0f, FAR_AT, 1500.0f), 500.0f, 2500.0f, true), 0.5f),
               "enhanced haze matches original at the midpoint");
    Test_Check(fog_enhanced(fragment(-6000.0f, FAR_AT, 800.0f), 500.0f, 2500.0f, true) <
                   fog_linear(fragment(-6000.0f, FAR_AT, 800.0f), 500.0f, 2500.0f, true),
               "enhanced haze eases in more gently past near");
    Test_Check(fog_enhanced(fragment(-6000.0f, FAR_AT, 2200.0f), 500.0f, 2500.0f, true) >
                   fog_linear(fragment(-6000.0f, FAR_AT, 2200.0f), 500.0f, 2500.0f, true),
               "enhanced haze rounds smoothly into full fog before far");
    Test_Check(fog_enhanced(fragment(-6000.0f, FAR_AT, 60.0f), FOG_START, 1.0f, false) == 0.0f &&
                   fog_enhanced(fragment(-6000.0f, FAR_AT, 2999.0f), FOG_START, 1.0f, false) > 0.99f,
               "enhanced depth mode keeps the same foreground and far endpoints");
    puts("test_fog_depth: PASS");
    return EXIT_SUCCESS;
}
