/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "render/native_sky.h"

#include <math.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

int n64c_native_world_mode;
uint64_t (*n64c_sky_fan_native_submit)(const N64cSkyFanSubmit *fan);
int (*n64c_sky_flare_native_tile)(const N64cSkyFlareTile *tile, uint64_t parts[4]);

int n64c_sky_fan_below(float fan_centre_y, float fan_rim_y_sum) {
    return fan_centre_y < fan_rim_y_sum * 0.25f;
}

static const uint8_t k_faces[4][3] = {{0, 1, 3}, {0, 3, 4}, {0, 4, 2}, {0, 2, 1}};

size_t n64c_sky_fan_build(const N64cSkyFanInput *in, N64cSkyVertex out[3 * N64C_SKY_FAN_MAX_TRIANGLES],
                          uint8_t face_out[N64C_SKY_FAN_MAX_TRIANGLES]) {
    const float texture_period = 5120.0f;
    const float wrap_period = 10240.0f;
    const bool below = n64c_sky_fan_below(in->fan_centre_y, in->fan_rim_y_sum);
    size_t triangles = 0;
    for (int face = 0; face < 4; face++) {
        const N64cSkyPoint *tri[3] = {&in->points[k_faces[face][0]], &in->points[k_faces[face][1]],
                                      &in->points[k_faces[face][2]]};
        /* normal.y of (t1 - t0) x (t2 - t1) */
        float ax = tri[1]->x - tri[0]->x, az = tri[1]->z - tri[0]->z;
        float bx = tri[2]->x - tri[1]->x, bz = tri[2]->z - tri[1]->z;
        float normal_y = (az * bx) - (ax * bz);
        bool draw = normal_y <= 0.0f ? !below : below;
        if (!draw) continue;

        float tex_x[3], tex_z[3];
        for (int i = 0; i < 3; i++) {
            tex_x[i] = tri[i]->x;
            tex_z[i] = tri[i]->z;
            tex_x[i] -= tri[0]->x * 0.5f;
            tex_z[i] -= tri[0]->z * 0.5f;
            tex_x[i] += in->offset_s;
            tex_z[i] += in->offset_t;
        }
        float max_s = tex_x[2];
        if (!(tex_x[1] <= max_s)) max_s = tex_x[1];
        if (!(tex_x[0] <= max_s)) max_s = tex_x[0];
        float min_s = tex_x[2];
        if (!(min_s <= tex_x[1])) min_s = tex_x[1];
        if (!(min_s <= tex_x[0])) min_s = tex_x[0];
        float max_t = tex_z[2];
        if (!(tex_z[1] <= max_t)) max_t = tex_z[1];
        if (!(tex_z[0] <= max_t)) max_t = tex_z[0];
        float min_t = tex_z[2];
        if (!(min_t <= tex_z[1])) min_t = tex_z[1];
        if (!(min_t <= tex_z[0])) min_t = tex_z[0];
        float shift_s, shift_t;
        if (wrap_period <= max_s) shift_s = (int32_t)(max_s / wrap_period) * -wrap_period;
        else if (min_s <= -wrap_period) shift_s = (int32_t)(min_s / wrap_period) * wrap_period;
        else shift_s = 0.0f;
        if (wrap_period <= max_t) shift_t = (int32_t)(max_t / wrap_period) * -wrap_period;
        else if (min_t <= -wrap_period) shift_t = (int32_t)(min_t / wrap_period) * wrap_period;
        else shift_t = 0.0f;

        const float factor = 16384.0f / texture_period;
        for (int i = 0; i < 3; i++) {
            N64cSkyVertex *v = &out[triangles * 3 + (size_t)i];
            const uint8_t point = k_faces[face][i];
            v->x = (int16_t)(int32_t)tri[i]->x;
            v->y = (int16_t)(int32_t)tri[i]->y;
            v->z = (int16_t)(int32_t)tri[i]->z;
            v->s = (int16_t)(int32_t)((tex_x[i] + shift_s) * factor);
            v->t = (int16_t)(int32_t)((tex_z[i] + shift_t) * factor);
            const uint8_t *colour = point == 0 ? in->centre : in->rim;
            v->r = (uint8_t)(uint32_t)(float)colour[0];
            v->g = (uint8_t)(uint32_t)(float)colour[1];
            v->b = (uint8_t)(uint32_t)(float)colour[2];
            v->a = (uint8_t)(uint32_t)(point == 0 ? in->fade : 0.0f);
        }
        if (face_out) face_out[triangles] = (uint8_t)face;
        triangles++;
    }
    return triangles;
}

void n64c_sky_fan_to_mesh(const N64cSkyVertex *vertices, size_t triangles, uint32_t texture_width,
                          uint32_t texture_height, N64cSkyFanMesh *out) {
    if (triangles > N64C_SKY_FAN_MAX_TRIANGLES) triangles = N64C_SKY_FAN_MAX_TRIANGLES;
    const float inv_w = texture_width ? 1.0f / ((float)texture_width * 32.0f) : 0.0f;
    const float inv_h = texture_height ? 1.0f / ((float)texture_height * 32.0f) : 0.0f;
    out->vertex_count = triangles * 3;
    out->index_count = triangles * 3;
    for (size_t i = 0; i < triangles * 3; i++) {
        const N64cSkyVertex *s = &vertices[i];
        R_Vertex *d = &out->vertices[i];
        d->position[0] = (float)s->x;
        d->position[1] = (float)s->y;
        d->position[2] = (float)s->z;
        d->color[0] = (float)s->r / 255.0f;
        d->color[1] = (float)s->g / 255.0f;
        d->color[2] = (float)s->b / 255.0f;
        d->color[3] = (float)s->a / 255.0f;
        d->uv[0] = (float)s->s * inv_w;
        d->uv[1] = (float)s->t * inv_h;
        out->indices[i] = (uint32_t)i;
    }
}

int32_t n64c_sky_material_cache_slot(N64cSkyMaterialCache *cache, const N64cSkyFanMaterialKey *key) {
    for (size_t i = 0; i < cache->count; i++) {
        if (memcmp(&cache->keys[i], key, sizeof *key) == 0) return (int32_t)i;
    }
    if (cache->count == cache->capacity) {
        size_t capacity = cache->capacity ? cache->capacity * 2 : 16;
        N64cSkyFanMaterialKey *grown = realloc(cache->keys, capacity * sizeof *grown);
        if (!grown) return -1;
        cache->keys = grown;
        cache->capacity = capacity;
    }
    cache->keys[cache->count] = *key;
    return (int32_t)cache->count++;
}

void n64c_sky_material_cache_release(N64cSkyMaterialCache *cache) {
    free(cache->keys);
    memset(cache, 0, sizeof *cache);
}

size_t n64c_sky_flare_build(const N64cSkyFlareInput *in, N64cSkyFlareQuad out[N64C_SKY_FLARE_MAX_QUADS]) {
    float x = in->x, y = in->y, intensity = in->intensity;
    const int32_t special = in->special;
    const int32_t vw = in->view_width, vh = in->view_height;
    float dx = vw / 2 - x;
    float dy = vh / 2 - y;
    float distance = sqrtf(dx * dx + dy * dy);
    float nx, ny, edge, bottom, right, left, top, half, width, alpha;
    if (!special) {
        edge = distance / sqrtf((float)(vw * vw) * 0.25f + (float)(vh * vh) * 0.25f);
        if (edge > 1.0f) intensity = 0.0f;
        else intensity *= 1.0f - edge;
    }
    distance *= 0.4f;
    if ((dx < 0.0f ? -dx : dx) > (dy < 0.0f ? -dy : dy)) {
        nx = -1.0f;
        if (dx > 0.0f) nx = 1.0f;
        ny = dy / (dx < 0.0f ? -dx : dx);
    } else {
        nx = dx / (dy < 0.0f ? -dy : dy);
        ny = -1.0f;
        if (dy > 0.0f) ny = 1.0f;
    }
    if (special) {
        half = 35.2f;
        bottom = (float)vh + half;
        right = (float)vw + half - x;
        left = x + half;
        top = y + half;
        edge = bottom - y;
        if (!(edge <= right)) edge = right;
        if (!(edge <= top)) edge = top;
        if (!(edge <= left)) edge = left;
        if (!(edge <= half)) edge = half;
        if (edge < 0.0f) intensity = 0.0f;
        else {
            alpha = bottom - y;
            if (!(alpha <= right)) alpha = right;
            if (!(alpha <= top)) alpha = top;
            if (!(alpha <= left)) alpha = left;
            if (!(alpha <= half)) alpha = half;
            intensity *= alpha / half;
        }
        intensity = intensity > 1.0f || !(intensity < 0.0f) ? (intensity > 1.0f ? 1.0f : intensity) : 0.0f;
    }
    size_t count = 0;
    for (int i = 0; i < 7; i++) {
        x += nx * distance;
        y += ny * distance;
        if (special && i == 0) width = 2.0f;
        else width = in->radii[i] * 0.03125f;
        width *= 0.55f;
        half = width * 16.0f;
        if (!(x > -half && x < vw + half && y > (top = -half) && y < vh + half)) return count;
        N64cSkyFlareQuad *q = &out[count++];
        q->x = (int16_t)(int32_t)(x - half);
        q->y = (int16_t)(int32_t)(y - half);
        q->size = width;
        if (special && i == 0) {
            q->resource = 600;
            q->env[0] = q->env[1] = q->env[2] = 255;
            q->env_alpha = intensity * 255.0f;
        } else {
            q->resource = 601;
            q->env[0] = in->colors[i * 3];
            q->env[1] = in->colors[i * 3 + 1];
            q->env[2] = in->colors[i * 3 + 2];
            q->env_alpha = in->alphas[i] * intensity;
        }
    }
    return count;
}

size_t n64c_sky_frame_palette_entries(int format) {
    switch (format) {
    case 0: return 256;
    case 1:
    case 3: return 16;
    default: return 0;
    }
}

size_t n64c_sky_frame_bytes(int format, int log2_width, int log2_height) {
    if (log2_width < 0 || log2_height < 0 || log2_width > N64C_SKY_FRAME_MAX_LOG2 ||
        log2_height > N64C_SKY_FRAME_MAX_LOG2)
        return 0;
    size_t texels = (size_t)1 << (log2_width + log2_height);
    switch (format) {
    case 0: return texels;
    case 1:
    case 3: return (texels + 1) / 2;
    case 2: return texels * 4;
    default: return 0;
    }
}

static void palette_to_rgba(const uint8_t *palette, size_t index, uint8_t *out) {
    unsigned v = (unsigned)palette[index * 2] << 8 | palette[index * 2 + 1];
    unsigned r = v >> 11 & 31, g = v >> 6 & 31, b = v >> 1 & 31;
    out[0] = (uint8_t)(r << 3 | r >> 2);
    out[1] = (uint8_t)(g << 3 | g >> 2);
    out[2] = (uint8_t)(b << 3 | b >> 2);
    out[3] = (v & 1) ? 255 : 0;
}

int n64c_sky_decode_frame(int format, int log2_width, int log2_height, const uint8_t *texels,
                          const uint8_t *palette, uint8_t *rgba_out) {
    if (!n64c_sky_frame_bytes(format, log2_width, log2_height) || !texels || !rgba_out) return 0;
    if (n64c_sky_frame_palette_entries(format) && !palette) return 0;
    size_t count = (size_t)1 << (log2_width + log2_height);
    for (size_t i = 0; i < count; i++) {
        uint8_t *out = &rgba_out[i * 4];
        switch (format) {
        case 0:
            palette_to_rgba(palette, texels[i], out);
            break;
        case 2:
            memcpy(out, &texels[i * 4], 4);
            break;
        default:
            palette_to_rgba(palette, (i & 1) ? (texels[i >> 1] & 15u) : (texels[i >> 1] >> 4), out);
            break;
        }
    }
    return 1;
}

uint64_t n64c_sky_texel_hash(const uint8_t *rgba, uint32_t width, uint32_t height) {
    uint64_t h = UINT64_C(1469598103934665603);
    const uint64_t prime = UINT64_C(1099511628211);
    uint32_t size[2] = {width, height};
    for (size_t i = 0; i < sizeof size; i++) h = (h ^ ((const uint8_t *)size)[i]) * prime;
    size_t bytes = (size_t)width * height * 4;
    for (size_t i = 0; i < bytes; i++) h = (h ^ rgba[i]) * prime;
    return h;
}
