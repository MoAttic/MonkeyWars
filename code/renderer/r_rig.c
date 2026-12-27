/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The rig of the level on screen: set by the level loader, read once a frame by the model renderer. */
#include "r_rig.h"
#include "qcommon/com_curves.h"

#include <math.h>
#include <pthread.h>

static pthread_mutex_t s_lock = PTHREAD_MUTEX_INITIALIZER;
static R_Rig s_rig;
static bool s_present;

void R_RigSet(const R_Rig *rig) {
    pthread_mutex_lock(&s_lock);
    s_rig = *rig;
    s_present = true;
    pthread_mutex_unlock(&s_lock);
}

void R_RigClear(void) {
    pthread_mutex_lock(&s_lock);
    s_present = false;
    pthread_mutex_unlock(&s_lock);
}

bool R_RigSnapshot(R_Rig *out) {
    pthread_mutex_lock(&s_lock);
    const bool present = s_present;
    if (present)
        *out = s_rig;
    pthread_mutex_unlock(&s_lock);
    return present;
}

/**
 * Gives the brightness of a colour.
 * @param color Red, green and blue.
 * @return The brightness.
 */
static float brightness(const float color[3]) { return 0.2126f * color[0] + 0.7152f * color[1] + 0.0722f * color[2]; }

/**
 * Rises smoothly from 0 to 1 between two values.
 * @param low Where it leaves 0.
 * @param high Where it reaches 1.
 * @param value Value to place.
 * @return The share.
 */
static float rise(float low, float high, float value) {
    const float t = fminf(fmaxf((value - low) / (high - low), 0.0f), 1.0f);
    return Com_Smoothstep(t);
}

/**
 * Gives the mean colour of the sky of a rig.
 * @param rig Rig.
 * @param out Receives the colour.
 */
static void sky_mean(const R_Rig *rig, float out[3]) {
    for (int k = 0; k < 3; ++k)
        out[k] = fmaxf((rig->sky_top[k] + rig->sky_horizon[k]) * 0.5f, 0.0f);
}

float R_RigOvercast(const R_Rig *rig) {
    static constexpr float BLACK = 0.04f, SEEN = 0.12f;     /* a sky as dark as the first states nothing */
    static constexpr float DULL = 0.6f, BRIGHT = 0.85f;    /* the strongest channel of a dull and of a clear sky */
    static constexpr float GREY = 0.45f, COLOURED = 0.75f; /* the share of its strongest channel that is colour */
    float sky[3];
    sky_mean(rig, sky);
    const float most = fmaxf(sky[0], fmaxf(sky[1], sky[2])), least = fminf(sky[0], fminf(sky[1], sky[2]));
    if (!(most > BLACK))
        return 0.0f;
    return rise(BLACK, SEEN, most) * (1.0f - rise(DULL, BRIGHT, most)) * (1.0f - rise(GREY, COLOURED, (most - least) / most));
}

void R_RigBalance(R_Rig *rig) {
    static constexpr float HUE = 0.85f;     /* how much of its hue a directional light takes from an overcast sky */
    static constexpr float DIFFUSED = 0.5f; /* what clouds leave of its strength */
    const float ambient = brightness(rig->ambient);
    if (ambient > R_RIG_AMBIENT_MOST)
        for (int k = 0; k < 3; ++k)
            rig->ambient[k] *= R_RIG_AMBIENT_MOST / ambient;
    const float overcast = R_RigOvercast(rig);
    if (!(overcast > 0.0f))
        return;
    float sky[3];
    sky_mean(rig, sky);
    const float shown = brightness(sky);
    for (uint32_t i = 0; i < rig->light_count; ++i) {
        R_RigLight *light = &rig->lights[i];
        if (light->type != R_RIG_DIRECTIONAL) {
            if (light->range > R_RIG_LAMP_POOL)
                light->range += (R_RIG_LAMP_POOL - light->range) * overcast;
            continue;
        }
        const float bright = brightness(light->color);
        for (int k = 0; k < 3; ++k)
            light->color[k] += (sky[k] / shown * bright - light->color[k]) * HUE * overcast;
        light->intensity *= 1.0f + (DIFFUSED - 1.0f) * overcast;
    }
}

bool R_RigFog(float *near_at, float *far_at) {
    pthread_mutex_lock(&s_lock);
    const bool present = s_present;
    if (present) {
        *near_at = s_rig.fog_near;
        *far_at = s_rig.fog_far;
    }
    pthread_mutex_unlock(&s_lock);
    return present;
}
