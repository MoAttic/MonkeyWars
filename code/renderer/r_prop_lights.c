/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "r_prop_lights.h"

#include "r_lights.h"

#include <math.h>
#include <stddef.h>

/* The colours are linear. The size keeps the floor right below free of a white spot, and the reach ends inside the prop's
 * own corner of the room. The flag's light is the weakest and stands over the flag, so the flag and the fighters beside it
 * throw a shadow. */
static const R_Shot k_props[R_PROP_KINDS] = {
    [R_PROP_TAG_PLATFORM] = {.strength = 0.60f, .size = 0.60f, .range = 3.5f, .color = {1.00f, 0.56f, 0.14f},
                             .own_color = true, .flags = R_LIGHT_PROP, .lead = 1.0f},
    [R_PROP_TELEPORTER] = {.strength = 0.70f, .size = 0.60f, .range = 4.0f, .color = {0.24f, 0.52f, 1.00f},
                           .own_color = true, .flags = R_LIGHT_PROP, .lead = 1.2f},
    [R_PROP_FLAG] = {.strength = 0.40f, .size = 0.50f, .range = 3.5f, .color = {0.22f, 1.00f, 0.30f},
                     .own_color = true, .flags = R_LIGHT_PROP | R_LIGHT_SHADOW, .lead = 1.6f},
};

const R_Shot *R_PropLightFor(R_PropKind kind)
{
    /* A kind without a row is all zeros. */
    return (unsigned)kind < R_PROP_KINDS && k_props[kind].flags != 0u ? &k_props[kind] : NULL;
}

int R_PropLightsEmit(const float eye[3], const R_PropPlace *places, int count)
{
    int nearest[R_PROP_MAX_LIGHTS] = {0};
    float away[R_PROP_MAX_LIGHTS] = {0};
    int found = 0;
    if (!eye || !places || !R_LightsPropsShine())
        return 0;
    for (int i = 0; i < count; ++i) {
        const float x = places[i].base[0] - eye[0], y = places[i].base[1] - eye[1], z = places[i].base[2] - eye[2];
        const float distance = sqrtf(x * x + y * y + z * z);
        /* Written so a NaN fails the comparison. */
        if (!R_PropLightFor(places[i].kind) || !(distance < R_PROP_SIGHT))
            continue;
        if (found == R_PROP_MAX_LIGHTS && distance >= away[found - 1])
            continue;
        int at = found < R_PROP_MAX_LIGHTS ? found++ : found - 1;
        for (; at > 0 && away[at - 1] > distance; --at) {
            away[at] = away[at - 1];
            nearest[at] = nearest[at - 1];
        }
        away[at] = distance;
        nearest[at] = i;
    }
    for (int n = 0; n < found; ++n) {
        const R_PropPlace *place = &places[nearest[n]];
        const R_Shot *row = R_PropLightFor(place->kind);
        const float at[3] = {place->base[0], place->base[1] + row->lead * R_SHOT_METRE, place->base[2]};
        const float share = fminf((R_PROP_SIGHT - away[n]) / (R_PROP_SIGHT - R_PROP_FADE), 1.0f);
        R_LightsAddShot(place->source, 0u, at, row, row->color, share);
    }
    return found;
}
