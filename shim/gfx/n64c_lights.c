/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Per-frame dynamic point light and shadow caster sidecar. */
#include "n64c_lights.h"

#include <math.h>
#include <pthread.h>
#include <string.h>

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static int g_enabled = 1;
static int g_mode = N64C_LIGHT_MODE_HYBRID;
static int g_shadow_quality = N64C_SHADOW_OFF;
static int g_build_dirty = 0;
static N64cLightFrame g_build;
static N64cLightFrame g_committed;

/* Afterglow tracking: lights seen last frame with their age, and held ghosts of lights that just ended. */
typedef struct LightTrack {
    N64cDynamicLight light;
    int age;
    int ghost_left;
    int ghost_total;
} LightTrack;
enum { TRACK_MAX = N64C_MAX_DYNAMIC_LIGHTS * 2 };
static LightTrack g_track[TRACK_MAX];
static int g_track_count;
#define TRACK_MATCH_DIST_SQ (48.0f * 48.0f)
#define TRACK_KIND (N64C_LIGHT_WORLD | N64C_LIGHT_SPARK | N64C_LIGHT_ROCKET | N64C_LIGHT_MUZZLE | \
                    N64C_LIGHT_PICKUP | N64C_LIGHT_FLARE | N64C_LIGHT_MINE | N64C_LIGHT_MELEE | N64C_LIGHT_LAVA)

void n64c_lights_boost(float *radius, float *intensity)
{
    if (radius) *radius *= N64C_LIGHT_BOOST_RADIUS;
    if (intensity) *intensity *= N64C_LIGHT_BOOST_INTENSITY;
}

int n64c_lights_tail_frames(int age_frames)
{
    if (age_frames <= 0) return 0;
    int t = (int)ceilf((float)age_frames * N64C_LIGHT_TAIL_RATIO);
    return t > N64C_LIGHT_TAIL_MAX_FRAMES ? N64C_LIGHT_TAIL_MAX_FRAMES : t;
}

static float clampf(float v, float lo, float hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

/* The light's illuminance at the camera (the budget model in n64c_lights.h). */
static float light_score(const N64cDynamicLight *l, const N64cLightFrame *f)
{
    const float lum = 0.299f * l->color[0] + 0.587f * l->color[1] + 0.114f * l->color[2];
    float score = lum * l->intensity;
    if (l->flags & N64C_LIGHT_LAVA)
        score *= N64C_LIGHT_LEVEL_GLOW_WORTH;
    if (f->has_camera) {
        const float dx = l->pos[0] - f->camera_pos[0];
        const float dy = l->pos[1] - f->camera_pos[1];
        const float dz = l->pos[2] - f->camera_pos[2];
        const float r2 = l->radius * l->radius;
        score *= r2 / (r2 + dx * dx + dy * dy + dz * dz);
    }
    return score;
}

static float caster_dist_sq(const N64cShadowCaster *c, const N64cLightFrame *f)
{
    if (!f->has_camera) return 0.0f;
    const float dx = c->pos[0] - f->camera_pos[0];
    const float dy = c->pos[1] - f->camera_pos[1];
    const float dz = c->pos[2] - f->camera_pos[2];
    return dx * dx + dy * dy + dz * dz;
}

static int build_candidate(N64cDynamicLight *cand,
                           float x, float y, float z, float radius,
                           float r, float g, float b, float intensity,
                           float falloff, float wrap, float spec_scale, unsigned flags)
{
    if (!isfinite(x) || !isfinite(y) || !isfinite(z) || !isfinite(radius) || !isfinite(intensity))
        return 0;
    if (!isfinite(falloff) || !isfinite(wrap) || !isfinite(spec_scale))
        return 0;
    if (radius <= 1.0f || intensity <= N64C_LIGHT_VISIBLE_STEP)
        return 0;
    n64c_lights_boost(&radius, &intensity);

    cand->pos[0] = x;
    cand->pos[1] = y;
    cand->pos[2] = z;
    cand->radius = clampf(radius, N64C_LIGHT_RADIUS_MIN, N64C_LIGHT_RADIUS_MAX);
    cand->color[0] = clampf(r, 0.0f, 1.0f);
    cand->color[1] = clampf(g, 0.0f, 1.0f);
    cand->color[2] = clampf(b, 0.0f, 1.0f);
    cand->intensity = clampf(intensity, 0.0f, N64C_LIGHT_INTENSITY_MAX);
    cand->falloff = clampf(falloff, N64C_LIGHT_FALLOFF_MIN, N64C_LIGHT_FALLOFF_MAX);
    cand->wrap = clampf(wrap, N64C_LIGHT_WRAP_MIN, N64C_LIGHT_WRAP_MAX);
    cand->spec_scale = clampf(spec_scale, N64C_LIGHT_SPEC_MIN, N64C_LIGHT_SPEC_MAX);
    cand->flags = flags;
    cand->source = 0u;

    if (cand->color[0] + cand->color[1] + cand->color[2] <= N64C_LIGHT_VISIBLE_STEP)
        return 0;
    return 1;
}

static void insert_candidate_locked(const N64cDynamicLight *cand)
{
    /* Merge nearby spark lights so a single bullet impact cluster stays bright without filling all 16 slots. */
    if (cand->flags & N64C_LIGHT_SPARK) {
        for (int i = 0; i < g_build.count; ++i) {
            N64cDynamicLight *cur = &g_build.lights[i];
            if (!(cur->flags & N64C_LIGHT_SPARK)) continue;
            const float dx = cur->pos[0] - cand->pos[0];
            const float dy = cur->pos[1] - cand->pos[1];
            const float dz = cur->pos[2] - cand->pos[2];
            const float smaller = cur->radius < cand->radius ? cur->radius : cand->radius;
            const float merge_dist = smaller * N64C_LIGHT_MERGE_FRACTION;
            if (dx * dx + dy * dy + dz * dz <= merge_dist * merge_dist) {
                cur->pos[0] = 0.5f * (cur->pos[0] + cand->pos[0]);
                cur->pos[1] = 0.5f * (cur->pos[1] + cand->pos[1]);
                cur->pos[2] = 0.5f * (cur->pos[2] + cand->pos[2]);
                if (cand->radius > cur->radius) cur->radius = cand->radius;
                cur->intensity = clampf(sqrtf(cur->intensity * cur->intensity + cand->intensity * cand->intensity),
                                        0.0f, N64C_LIGHT_INTENSITY_MAX);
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

    if (g_build.count < N64C_MAX_DYNAMIC_LIGHTS) {
        g_build.lights[g_build.count++] = *cand;
    } else {
        const float cand_score = light_score(cand, &g_build);
        int worst = 0;
        float worst_score = light_score(&g_build.lights[0], &g_build);
        for (int i = 1; i < N64C_MAX_DYNAMIC_LIGHTS; ++i) {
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

void n64c_lights_set_enabled(int enabled)
{
    pthread_mutex_lock(&g_lock);
    g_enabled = enabled ? 1 : 0;
    pthread_mutex_unlock(&g_lock);
}

int n64c_lights_enabled(void)
{
    pthread_mutex_lock(&g_lock);
    const int enabled = g_enabled;
    pthread_mutex_unlock(&g_lock);
    return enabled;
}

int n64c_lights_clamp_mode(int mode)
{
    return mode < N64C_LIGHT_MODE_CLASSIC ? N64C_LIGHT_MODE_CLASSIC
         : (mode > N64C_LIGHT_MODE_ENHANCED ? N64C_LIGHT_MODE_ENHANCED : mode);
}

int n64c_lights_clamp_shadow_quality(int quality)
{
    return quality < N64C_SHADOW_OFF ? N64C_SHADOW_OFF : (quality > N64C_SHADOW_HIGH ? N64C_SHADOW_HIGH : quality);
}

int n64c_lights_dynamic_active(int switch_on, int mode)
{
    return switch_on && n64c_lights_clamp_mode(mode) != N64C_LIGHT_MODE_CLASSIC;
}

void n64c_lights_set_mode(int mode)
{
    pthread_mutex_lock(&g_lock);
    g_mode = n64c_lights_clamp_mode(mode);
    pthread_mutex_unlock(&g_lock);
}

int n64c_lights_mode(void)
{
    pthread_mutex_lock(&g_lock);
    const int mode = g_mode;
    pthread_mutex_unlock(&g_lock);
    return mode;
}

void n64c_lights_set_shadow_quality(int quality)
{
    pthread_mutex_lock(&g_lock);
    g_shadow_quality = n64c_lights_clamp_shadow_quality(quality);
    pthread_mutex_unlock(&g_lock);
}

int n64c_lights_shadow_quality(void)
{
    pthread_mutex_lock(&g_lock);
    const int quality = g_shadow_quality;
    pthread_mutex_unlock(&g_lock);
    return quality;
}

void n64c_lights_reset(void)
{
    pthread_mutex_lock(&g_lock);
    memset(&g_build, 0, sizeof g_build);
    memset(&g_committed, 0, sizeof g_committed);
    g_enabled = 1;
    g_mode = N64C_LIGHT_MODE_HYBRID;
    g_shadow_quality = N64C_SHADOW_OFF;
    g_build_dirty = 0;
    g_track_count = 0;
    pthread_mutex_unlock(&g_lock);
}

void n64c_lights_begin_frame(void)
{
    pthread_mutex_lock(&g_lock);
    memset(&g_build, 0, sizeof g_build);
    g_build.enabled = g_enabled;
    g_build_dirty = 1;
    pthread_mutex_unlock(&g_lock);
}

void n64c_lights_set_camera(float x, float y, float z, float fx, float fy, float fz)
{
    const float len = sqrtf(fx * fx + fy * fy + fz * fz);
    pthread_mutex_lock(&g_lock);
    g_build.camera_pos[0] = x;
    g_build.camera_pos[1] = y;
    g_build.camera_pos[2] = z;
    if (len > 1e-5f) {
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

void n64c_lights_add_world(unsigned source, float x, float y, float z, float radius,
                           float r, float g, float b, float intensity,
                           float falloff, float wrap, float spec_scale, unsigned flags)
{
    N64cDynamicLight cand;
    if (!build_candidate(&cand, x, y, z, radius, r, g, b, intensity, falloff, wrap, spec_scale, flags))
        return;
    cand.source = source;

    pthread_mutex_lock(&g_lock);
    insert_candidate_locked(&cand);
    pthread_mutex_unlock(&g_lock);
}

void n64c_lights_add_ex(float x, float y, float z, float radius,
                        float r, float g, float b, float intensity,
                        float falloff, float wrap, float spec_scale, unsigned flags)
{
    n64c_lights_add_world(0u, x, y, z, radius, r, g, b, intensity, falloff, wrap, spec_scale, flags);
}

void n64c_lights_add(float x, float y, float z, float radius,
                     float r, float g, float b, float intensity, unsigned flags)
{
    n64c_lights_add_ex(x, y, z, radius, r, g, b, intensity,
                       N64C_LIGHT_FALLOFF_DEFAULT, N64C_LIGHT_WRAP_DEFAULT, N64C_LIGHT_SPEC_DEFAULT, flags);
}

void n64c_lights_upgrade_source(unsigned source, float x, float y, float z, float radius,
                                float r, float g, float b, float intensity,
                                float falloff, float wrap, float spec_scale, unsigned flags)
{
    N64cDynamicLight cand;
    const int valid = build_candidate(&cand, x, y, z, radius, r, g, b, intensity, falloff, wrap, spec_scale, flags);
    cand.source = source;

    pthread_mutex_lock(&g_lock);
    int found = -1;
    for (int i = 0; source != 0u && i < g_build.count; ++i) {
        if (g_build.lights[i].source == source) {
            found = i;
            break;
        }
    }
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

void n64c_lights_drop_source(unsigned source)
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

void n64c_lights_add_caster(float x, float y, float z, float radius)
{
    if (!isfinite(x) || !isfinite(y) || !isfinite(z) || !isfinite(radius) || radius < 4.0f)
        return;

    N64cShadowCaster cand;
    cand.pos[0] = x;
    cand.pos[1] = y;
    cand.pos[2] = z;
    cand.radius = clampf(radius, N64C_CASTER_RADIUS_MIN, N64C_CASTER_RADIUS_MAX);

    pthread_mutex_lock(&g_lock);
    /* A body drawn in more than one pass is one caster. */
    for (int i = 0; i < g_build.caster_count; ++i) {
        const float dx = g_build.casters[i].pos[0] - x;
        const float dy = g_build.casters[i].pos[1] - y;
        const float dz = g_build.casters[i].pos[2] - z;
        const float smaller = g_build.casters[i].radius < cand.radius ? g_build.casters[i].radius : cand.radius;
        const float merge_dist = smaller * N64C_CASTER_MERGE_FRACTION;
        if (dx * dx + dy * dy + dz * dz < merge_dist * merge_dist) {
            if (cand.radius > g_build.casters[i].radius)
                g_build.casters[i].radius = cand.radius;
            pthread_mutex_unlock(&g_lock);
            return;
        }
    }
    if (g_build.caster_count < N64C_MAX_SHADOW_CASTERS) {
        g_build.casters[g_build.caster_count++] = cand;
    } else if (g_build.has_camera) {
        const float cand_d2 = caster_dist_sq(&cand, &g_build);
        int farthest = 0;
        float far_d2 = caster_dist_sq(&g_build.casters[0], &g_build);
        for (int i = 1; i < N64C_MAX_SHADOW_CASTERS; ++i) {
            const float d2 = caster_dist_sq(&g_build.casters[i], &g_build);
            if (d2 > far_d2) {
                far_d2 = d2;
                farthest = i;
            }
        }
        if (cand_d2 < far_d2)
            g_build.casters[farthest] = cand;
    }
    pthread_mutex_unlock(&g_lock);
}

/* Called with g_lock held on a gameplay commit: ages the live lights and appends fading ghosts of lights that ended. */
static void track_step(void)
{
    LightTrack next[TRACK_MAX];
    int next_count = 0;
    char used[TRACK_MAX] = {0};
    const int live = g_build.count;
    for (int i = 0; i < live && next_count < TRACK_MAX; ++i) {
        const N64cDynamicLight *l = &g_build.lights[i];
        int age = 1;
        for (int j = 0; j < g_track_count; ++j) {
            if (used[j] || (g_track[j].light.flags & TRACK_KIND) != (l->flags & TRACK_KIND)) continue;
            const float dx = g_track[j].light.pos[0] - l->pos[0];
            const float dy = g_track[j].light.pos[1] - l->pos[1];
            const float dz = g_track[j].light.pos[2] - l->pos[2];
            if (dx * dx + dy * dy + dz * dz > TRACK_MATCH_DIST_SQ) continue;
            used[j] = 1;
            age = g_track[j].age + 1;
            break;
        }
        next[next_count++] = (LightTrack){*l, age, 0, 0};
    }
    for (int j = 0; j < g_track_count && next_count < TRACK_MAX; ++j) {
        if (used[j]) continue;
        LightTrack t = g_track[j];
        if (t.light.flags & N64C_LIGHT_PICKUP) continue;
        if (t.ghost_total == 0) {
            t.ghost_total = n64c_lights_tail_frames(t.age);
            t.ghost_left = t.ghost_total;
        }
        if (t.ghost_left <= 0) continue;
        if (g_build.count < N64C_MAX_DYNAMIC_LIGHTS) {
            N64cDynamicLight g = t.light;
            g.intensity *= (float)t.ghost_left / (float)(t.ghost_total + 1);
            g_build.lights[g_build.count++] = g;
        }
        --t.ghost_left;
        next[next_count++] = t;
    }
    memcpy(g_track, next, sizeof(LightTrack) * (size_t)next_count);
    g_track_count = next_count;
}

void n64c_lights_commit_frame(void)
{
    pthread_mutex_lock(&g_lock);
    if (g_enabled) track_step(); else g_track_count = 0;
    g_build.enabled = g_enabled;
    g_committed = g_build;
    g_build_dirty = 0;
    pthread_mutex_unlock(&g_lock);
}

void n64c_lights_finish_frame(void)
{
    pthread_mutex_lock(&g_lock);
    if (g_build_dirty) {
        g_track_count = 0; /* a frame with no gameplay camera (menus) holds no afterglow */
        g_build.enabled = g_enabled;
        g_committed = g_build;
        g_build_dirty = 0;
    }
    pthread_mutex_unlock(&g_lock);
}

void n64c_lights_snapshot(N64cLightFrame *out)
{
    if (!out) return;
    pthread_mutex_lock(&g_lock);
    if (!g_enabled) {
        memset(out, 0, sizeof *out);
        out->enabled = 0;
    } else {
        *out = g_committed;
        out->enabled = 1;
    }
    out->mode = g_mode;
    out->shadow_quality = g_shadow_quality;
    pthread_mutex_unlock(&g_lock);
}
