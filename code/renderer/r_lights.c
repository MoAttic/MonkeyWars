/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Per-frame dynamic point light sidecar. */
#include "r_lights.h"

#include <limits.h>
#include <math.h>
#include <pthread.h>
#include <string.h>

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static int g_weapon_lighting = 1;
static int g_prop_lighting = 1;
static int g_mode = R_LIGHT_MODE_AUTHENTIC;
static int g_bump_maps = 1;
static int g_shadow_quality = R_SHADOW_OFF;
static int g_build_dirty = 0;
static R_LightFrame g_build;
static R_LightFrame g_committed;

/* Afterglow tracking: lights seen last frame with their age, and held ghosts of lights that just ended. */
typedef struct LightTrack {
    R_DynamicLight light;
    int age;
    int ghost_left;
    int ghost_total;
} LightTrack;
enum { TRACK_MAX = R_MAX_DYNAMIC_LIGHTS * 2 };
static LightTrack g_track[TRACK_MAX];
static int g_track_count;
#define TRACK_MATCH_DIST_SQ (48.0f * 48.0f)
#define TRACK_KIND (R_LIGHT_WORLD | R_LIGHT_SPARK | R_LIGHT_ROCKET | R_LIGHT_MUZZLE | \
                    R_LIGHT_PICKUP | R_LIGHT_FLARE | R_LIGHT_LAVA | R_LIGHT_PROP)

void R_LightsBoost(float *radius, float *intensity)
{
    if (radius) *radius *= R_LIGHT_BOOST_RADIUS;
    if (intensity) *intensity *= R_LIGHT_BOOST_INTENSITY;
}

int R_LightsTailFrames(int age_frames)
{
    if (age_frames <= 0) return 0;
    int t = (int)(ceilf((float)age_frames * R_LIGHT_TAIL_RATIO));
    return t > R_LIGHT_TAIL_MAX_FRAMES ? R_LIGHT_TAIL_MAX_FRAMES : t;
}

static float clampf(float v, float lo, float hi)
{
    if (v < lo)
        return lo;
    return v > hi ? hi : v;
}

/* The light's illuminance at the camera (the budget model in r_lights.h). */
static float light_score(const R_DynamicLight *l, const R_LightFrame *f)
{
    const float lum = 0.299f * l->color[0] + 0.587f * l->color[1] + 0.114f * l->color[2];
    float score = lum * l->intensity;
    if (l->flags & (R_LIGHT_LAVA | R_LIGHT_PROP))
        score *= R_LIGHT_LEVEL_GLOW_WORTH;
    if (f->has_camera) {
        const float dx = l->pos[0] - f->camera_pos[0];
        const float dy = l->pos[1] - f->camera_pos[1];
        const float dz = l->pos[2] - f->camera_pos[2];
        const float r2 = l->radius * l->radius;
        score *= r2 / (r2 + dx * dx + dy * dy + dz * dz);
    }
    return score;
}

static int build_candidate(R_DynamicLight *cand,
                           float x, float y, float z, float radius,
                           float r, float g, float b, float intensity,
                           float falloff, float wrap, float spec_scale, unsigned flags)
{
    const bool placed = isfinite(x) && isfinite(y) && isfinite(z);
    const bool sized = isfinite(radius) && isfinite(intensity);
    if (!placed || !sized)
        return 0;
    if (!isfinite(r) || !isfinite(g) || !isfinite(b))
        return 0;
    if (!isfinite(falloff) || !isfinite(wrap) || !isfinite(spec_scale))
        return 0;
    if (radius <= 1.0f || intensity <= R_LIGHT_VISIBLE_STEP)
        return 0;
    R_LightsBoost(&radius, &intensity);

    cand->pos[0] = x;
    cand->pos[1] = y;
    cand->pos[2] = z;
    cand->radius = clampf(radius, R_LIGHT_RADIUS_MIN, R_LIGHT_RADIUS_MAX);
    cand->color[0] = clampf(r, 0.0f, 1.0f);
    cand->color[1] = clampf(g, 0.0f, 1.0f);
    cand->color[2] = clampf(b, 0.0f, 1.0f);
    cand->intensity = clampf(intensity, 0.0f, R_LIGHT_INTENSITY_MAX);
    cand->falloff = clampf(falloff, R_LIGHT_FALLOFF_MIN, R_LIGHT_FALLOFF_MAX);
    cand->wrap = clampf(wrap, R_LIGHT_WRAP_MIN, R_LIGHT_WRAP_MAX);
    cand->spec_scale = clampf(spec_scale, R_LIGHT_SPEC_MIN, R_LIGHT_SPEC_MAX);
    cand->flags = flags;
    cand->source = 0u;
    cand->shooter = 0u;

    if (cand->color[0] + cand->color[1] + cand->color[2] <= R_LIGHT_VISIBLE_STEP)
        return 0;
    return 1;
}

/* Called with g_lock held: whether the switch a light of these kinds follows is on. */
static int switched_on_locked(unsigned flags)
{
    if ((flags & (R_LIGHT_PROP | R_LIGHT_LAVA)) && g_mode != R_LIGHT_MODE_DYNAMIC)
        return 0;
    return (flags & R_LIGHT_WEAPON_KINDS) ? g_weapon_lighting : g_prop_lighting;
}

static void insert_candidate_locked(const R_DynamicLight *cand)
{
    if (!switched_on_locked(cand->flags))
        return;
    /* Merge nearby spark lights so a single bullet impact cluster stays bright without filling all 16 slots. */
    if (cand->flags & R_LIGHT_SPARK) {
        for (int i = 0; i < g_build.count; ++i) {
            R_DynamicLight *cur = &g_build.lights[i];
            if (!(cur->flags & R_LIGHT_SPARK)) continue;
            const float dx = cur->pos[0] - cand->pos[0];
            const float dy = cur->pos[1] - cand->pos[1];
            const float dz = cur->pos[2] - cand->pos[2];
            const float smaller = cur->radius < cand->radius ? cur->radius : cand->radius;
            const float merge_dist = smaller * R_LIGHT_MERGE_FRACTION;
            if (dx * dx + dy * dy + dz * dz <= merge_dist * merge_dist) {
                /* Step from one end by half the gap: the sum of two huge positions would overflow. */
                cur->pos[0] -= 0.5f * dx;
                cur->pos[1] -= 0.5f * dy;
                cur->pos[2] -= 0.5f * dz;
                if (cand->radius > cur->radius) cur->radius = cand->radius;
                cur->intensity = clampf(sqrtf(cur->intensity * cur->intensity + cand->intensity * cand->intensity),
                                        0.0f, R_LIGHT_INTENSITY_MAX);
                cur->color[0] = fmaxf(cur->color[0], cand->color[0]);
                cur->color[1] = fmaxf(cur->color[1], cand->color[1]);
                cur->color[2] = fmaxf(cur->color[2], cand->color[2]);
                if (cand->falloff < cur->falloff) cur->falloff = cand->falloff;
                if (cand->wrap > cur->wrap) cur->wrap = cand->wrap;
                if (cand->spec_scale > cur->spec_scale) cur->spec_scale = cand->spec_scale;
                cur->flags |= cand->flags;
                return;
            }
        }
    }

    if (g_build.count < R_MAX_DYNAMIC_LIGHTS) {
        g_build.lights[g_build.count++] = *cand;
    } else {
        const float cand_score = light_score(cand, &g_build);
        int worst = 0;
        float worst_score = light_score(&g_build.lights[0], &g_build);
        for (int i = 1; i < R_MAX_DYNAMIC_LIGHTS; ++i) {
            const float s = light_score(&g_build.lights[i], &g_build);
            if (s < worst_score) {
                worst_score = s;
                worst = i;
            }
        }
        if (cand_score > worst_score)
            g_build.lights[worst] = *cand;
    }
}

void R_LightsSetWeaponLighting(int on)
{
    pthread_mutex_lock(&g_lock);
    g_weapon_lighting = on ? 1 : 0;
    pthread_mutex_unlock(&g_lock);
}

int R_LightsWeaponLighting(void)
{
    pthread_mutex_lock(&g_lock);
    const int on = g_weapon_lighting;
    pthread_mutex_unlock(&g_lock);
    return on;
}

void R_LightsSetPropLighting(int on)
{
    pthread_mutex_lock(&g_lock);
    g_prop_lighting = on ? 1 : 0;
    pthread_mutex_unlock(&g_lock);
}

int R_LightsPropLighting(void)
{
    pthread_mutex_lock(&g_lock);
    const int on = g_prop_lighting;
    pthread_mutex_unlock(&g_lock);
    return on;
}

int R_LightsPropsShine(void)
{
    pthread_mutex_lock(&g_lock);
    const int shine = g_prop_lighting && g_mode == R_LIGHT_MODE_DYNAMIC;
    pthread_mutex_unlock(&g_lock);
    return shine;
}

int R_LightsClampMode(int mode)
{
    if (mode < R_LIGHT_MODE_AUTHENTIC)
        return R_LIGHT_MODE_AUTHENTIC;
    return mode > R_LIGHT_MODE_DYNAMIC ? R_LIGHT_MODE_DYNAMIC : mode;
}

int R_LightsClampShadowQuality(int quality)
{
    if (quality < R_SHADOW_OFF)
        return R_SHADOW_OFF;
    return quality > R_SHADOW_HIGH ? R_SHADOW_HIGH : quality;
}

void R_LightsSetBumpMaps(int on)
{
    pthread_mutex_lock(&g_lock);
    g_bump_maps = on ? 1 : 0;
    pthread_mutex_unlock(&g_lock);
}

int R_LightsBumpMaps(void)
{
    pthread_mutex_lock(&g_lock);
    const int on = g_bump_maps;
    pthread_mutex_unlock(&g_lock);
    return on;
}

void R_LightsSetMode(int mode)
{
    pthread_mutex_lock(&g_lock);
    g_mode = R_LightsClampMode(mode);
    pthread_mutex_unlock(&g_lock);
}

int R_LightsMode(void)
{
    pthread_mutex_lock(&g_lock);
    const int mode = g_mode;
    pthread_mutex_unlock(&g_lock);
    return mode;
}

void R_LightsSetShadowQuality(int quality)
{
    pthread_mutex_lock(&g_lock);
    g_shadow_quality = R_LightsClampShadowQuality(quality);
    pthread_mutex_unlock(&g_lock);
}

int R_LightsShadowQuality(void)
{
    pthread_mutex_lock(&g_lock);
    const int quality = g_shadow_quality;
    pthread_mutex_unlock(&g_lock);
    return quality;
}

void R_LightsReset(void)
{
    pthread_mutex_lock(&g_lock);
    memset(&g_build, 0, sizeof g_build);
    memset(&g_committed, 0, sizeof g_committed);
    g_weapon_lighting = 1;
    g_prop_lighting = 1;
    g_mode = R_LIGHT_MODE_AUTHENTIC;
    g_bump_maps = 1;
    g_shadow_quality = R_SHADOW_OFF;
    g_build_dirty = 0;
    g_track_count = 0;
    pthread_mutex_unlock(&g_lock);
}

void R_LightsBeginFrame(void)
{
    pthread_mutex_lock(&g_lock);
    memset(&g_build, 0, sizeof g_build);
    g_build_dirty = 1;
    pthread_mutex_unlock(&g_lock);
}

void R_LightsSetCamera(const float position[3], const float forward[3])
{
    if (!position || !forward)
        return;
    const float x = position[0], y = position[1], z = position[2];
    const float fx = forward[0], fy = forward[1], fz = forward[2];
    if (!isfinite(x) || !isfinite(y) || !isfinite(z))
        return; /* a broken camera ranks nothing, so the frame keeps no camera */
    const float len = sqrtf(fx * fx + fy * fy + fz * fz);
    pthread_mutex_lock(&g_lock);
    g_build.camera_pos[0] = x;
    g_build.camera_pos[1] = y;
    g_build.camera_pos[2] = z;
    if (isfinite(len) && len > 1e-5f) {
        g_build.camera_fwd[0] = fx / len;
        g_build.camera_fwd[1] = fy / len;
        g_build.camera_fwd[2] = fz / len;
    } else {
        g_build.camera_fwd[0] = 0.0f;
        g_build.camera_fwd[1] = 0.0f;
        g_build.camera_fwd[2] = -1.0f;
    }
    g_build.has_camera = 1;
    pthread_mutex_unlock(&g_lock);
}

void R_LightsAddWorld(uintptr_t source, float x, float y, float z, float radius,
                           float r, float g, float b, float intensity,
                           float falloff, float wrap, float spec_scale, unsigned flags)
{
    R_DynamicLight cand;
    if (!build_candidate(&cand, x, y, z, radius, r, g, b, intensity, falloff, wrap, spec_scale, flags))
        return;
    cand.source = source;

    pthread_mutex_lock(&g_lock);
    insert_candidate_locked(&cand);
    pthread_mutex_unlock(&g_lock);
}

void R_LightsAddEx(float x, float y, float z, float radius,
                        float r, float g, float b, float intensity,
                        float falloff, float wrap, float spec_scale, unsigned flags)
{
    R_LightsAddWorld(0u, x, y, z, radius, r, g, b, intensity, falloff, wrap, spec_scale, flags);
}

void R_LightsAdd(float x, float y, float z, float radius,
                     float r, float g, float b, float intensity, unsigned flags)
{
    R_LightsAddEx(x, y, z, radius, r, g, b, intensity,
                       R_LIGHT_FALLOFF_DEFAULT, R_LIGHT_WRAP_DEFAULT, R_LIGHT_SPEC_DEFAULT, flags);
}

/* Where the build frame holds the light of a source, or -1. Called with g_lock held. */
static int source_find_locked(uintptr_t source)
{
    for (int i = 0; source != 0u && i < g_build.count; ++i)
        if (g_build.lights[i].source == source)
            return i;
    return -1;
}

void R_LightsUpgradeSource(uintptr_t source, float x, float y, float z, float radius,
                                float r, float g, float b, float intensity,
                                float falloff, float wrap, float spec_scale, unsigned flags)
{
    R_DynamicLight cand;
    const int valid = build_candidate(&cand, x, y, z, radius, r, g, b, intensity, falloff, wrap, spec_scale, flags);
    cand.source = source;

    pthread_mutex_lock(&g_lock);
    const int found = source_find_locked(source);
    if (valid) {
        if (found >= 0) {
            g_build.lights[found] = cand;
        } else {
            insert_candidate_locked(&cand);
        }
    } else if (found >= 0) {
        /* Decayed to invisible: drop the pool node's own light so it does not shine on past its owner's fade. */
        g_build.lights[found] = g_build.lights[--g_build.count];
    }
    pthread_mutex_unlock(&g_lock);
}

/* Where the build frame holds a flash that shines for this one too, or -1. The flashes of one weapon lie within a metre, and
 * so do the effects that make up one blast. The brightest one shines for all, so neither adds up to a lamp. Two shooters side
 * by side keep a flash each, as each body is spared its own. Called with g_lock held. */
static int flash_find_locked(const R_DynamicLight *cand)
{
    for (int i = 0; i < g_build.count; ++i) {
        const R_DynamicLight *near = &g_build.lights[i];
        const float x = near->pos[0] - cand->pos[0], y = near->pos[1] - cand->pos[1], z = near->pos[2] - cand->pos[2];
        if (near->flags != cand->flags || near->size != cand->size || near->shooter != cand->shooter)
            continue;
        if (!(x * x + y * y + z * z > R_SHOT_METRE * R_SHOT_METRE))
            return i;
    }
    return -1;
}

/* Gives a light its place and its colour. False for a light that is not finite or too dark to see. */
static bool shot_color(R_DynamicLight *cand, const float position[3], const float tint[3])
{
    bool valid = isfinite(cand->intensity) && cand->intensity > R_LIGHT_VISIBLE_STEP;
    for (int k = 0; k < 3; ++k) {
        valid = valid && isfinite(position[k]) && isfinite(tint[k]);
        cand->pos[k] = position[k];
        cand->color[k] = valid ? clampf(tint[k], 0.0f, 1.0f) : 0.0f;
    }
    return valid && cand->color[0] + cand->color[1] + cand->color[2] > R_LIGHT_VISIBLE_STEP;
}

void R_LightsAddShot(uintptr_t source, uint64_t shooter, const float position[3], const R_Shot *shot, const float color[3],
                     float share)
{
    if (!position || !shot || !color)
        return;
    R_DynamicLight cand = {.radius = shot->range * R_SHOT_METRE, .intensity = shot->strength * share,
                           .size = shot->size * R_SHOT_METRE, .flags = shot->flags | R_LIGHT_SPEC, .source = source,
                           .shooter = shot->held ? shooter : 0u};
    if (!shot_color(&cand, position, shot->own_color ? shot->color : color)) {
        R_LightsDropSource(source);
        return;
    }
    pthread_mutex_lock(&g_lock);
    int found = source_find_locked(source);
    const bool flashes = shot->life > 0.0f || shot->burst;
    if (found < 0 && flashes) {
        found = flash_find_locked(&cand);
        if (found >= 0 && g_build.lights[found].intensity > cand.intensity)
            cand = g_build.lights[found];
    }
    if (found >= 0)
        g_build.lights[found] = cand;
    else
        insert_candidate_locked(&cand);
    pthread_mutex_unlock(&g_lock);
}

void R_LightsDropSource(uintptr_t source)
{
    if (source == 0u)
        return;
    pthread_mutex_lock(&g_lock);
    for (int i = 0; i < g_build.count; ++i) {
        if (g_build.lights[i].source == source) {
            g_build.lights[i] = g_build.lights[--g_build.count];
            break;
        }
    }
    pthread_mutex_unlock(&g_lock);
}

/* How many commits a live light has shone, counted from the track it goes on with, which it marks as used. Called with g_lock
 * held. */
static int track_age_locked(const R_DynamicLight *l, char used[TRACK_MAX])
{
    for (int j = 0; j < g_track_count; ++j) {
        if (used[j] || (g_track[j].light.flags & TRACK_KIND) != (l->flags & TRACK_KIND)) continue;
        const float dx = g_track[j].light.pos[0] - l->pos[0];
        const float dy = g_track[j].light.pos[1] - l->pos[1];
        const float dz = g_track[j].light.pos[2] - l->pos[2];
        if (dx * dx + dy * dy + dz * dz > TRACK_MATCH_DIST_SQ) continue;
        used[j] = 1;
        return g_track[j].age < INT_MAX ? g_track[j].age + 1 : INT_MAX;
    }
    return 1;
}

/* Called with g_lock held on a gameplay commit: ages the live lights and appends fading ghosts of lights that ended. */
static void track_step(void)
{
    LightTrack next[TRACK_MAX];
    int next_count = 0;
    char used[TRACK_MAX] = {0};
    const int live = g_build.count;
    for (int i = 0; i < live && next_count < TRACK_MAX; ++i) {
        const R_DynamicLight *l = &g_build.lights[i];
        next[next_count++] = (LightTrack){*l, track_age_locked(l, used), 0, 0};
    }
    for (int j = 0; j < g_track_count && next_count < TRACK_MAX; ++j) {
        if (used[j]) continue;
        LightTrack t = g_track[j];
        /* A light of the spec states its own life, so it leaves no afterglow. */
        if ((t.light.flags & (R_LIGHT_PICKUP | R_LIGHT_SPEC)) || !switched_on_locked(t.light.flags)) continue;
        if (t.ghost_total == 0) {
            t.ghost_total = R_LightsTailFrames(t.age);
            t.ghost_left = t.ghost_total;
        }
        if (t.ghost_left <= 0) continue;
        if (g_build.count < R_MAX_DYNAMIC_LIGHTS) {
            R_DynamicLight g = t.light;
            g.intensity *= (float)t.ghost_left / (float)(t.ghost_total + 1);
            g_build.lights[g_build.count++] = g;
        }
        --t.ghost_left;
        next[next_count++] = t;
    }
    memcpy(g_track, next, sizeof(LightTrack) * (size_t)next_count);
    g_track_count = next_count;
}

void R_LightsCommitFrame(void)
{
    pthread_mutex_lock(&g_lock);
    track_step();
    g_committed = g_build;
    g_build_dirty = 0;
    pthread_mutex_unlock(&g_lock);
}

void R_LightsFinishFrame(void)
{
    pthread_mutex_lock(&g_lock);
    if (g_build_dirty) {
        g_track_count = 0; /* a frame with no gameplay camera (menus) holds no afterglow */
        g_committed = g_build;
        g_build_dirty = 0;
    }
    pthread_mutex_unlock(&g_lock);
}

void R_LightsSnapshot(R_LightFrame *out)
{
    if (!out) return;
    pthread_mutex_lock(&g_lock);
    *out = g_committed;
    /* A switch turned off since the frame was built takes its lights out now. */
    out->count = 0;
    for (int i = 0; i < g_committed.count; ++i)
        if (switched_on_locked(g_committed.lights[i].flags))
            out->lights[out->count++] = g_committed.lights[i];
    out->weapon_lighting = g_weapon_lighting;
    out->prop_lighting = g_prop_lighting;
    out->mode = g_mode;
    out->shadow_quality = g_shadow_quality;
    out->bump_maps = g_bump_maps;
    pthread_mutex_unlock(&g_lock);
}
