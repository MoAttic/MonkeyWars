/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The sky owners' native data against the guest's own arithmetic. The reference functions below are the code the game
 * ran before it moved to render/native_sky.c, kept here with the original control flow: Sky_DrawClippedEffectFan
 * (CAMERA/SKY/SKY.c) and Sky_DrawLensFlare (CAMERA/GSKY/SKY_DRAWLENSFLARE.c). */
#include "render/native_sky.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void check(int cond, const char *msg) {
    if (!cond) {
        fprintf(stderr, "FAIL: %s\n", msg);
        exit(1);
    }
}

typedef struct {
    float x, y, z;
} V3;

/* The guest's vertex slots: face * 3 + corner, with a flag marking a slot the face wrote. */
typedef struct {
    N64cSkyVertex v[12];
    int written[4];
} RefFan;

static void ref_fan(const N64cSkyFanInput *in, RefFan *out) {
    float red[5], green[5], blue[5], alpha[5];
    V3 triangle[3], texcoord[3], edge0, edge1, normal;
    float triRed[3], triGreen[3], triBlue[3], triAlpha[3];
    V3 points[5];
    int below = 1, i, face, first, second, third;
    float texturePeriod = 5120.0f, wrapPeriod = 10240.0f;
    float maxS, minS, maxT, minT, shiftS, shiftT, factor;
    memset(out, 0, sizeof *out);
    if (!(in->fan_centre_y < in->fan_rim_y_sum * 0.25f)) below = 0;
    for (i = 0; i < 5; i++) {
        points[i].x = in->points[i].x;
        points[i].y = in->points[i].y;
        points[i].z = in->points[i].z;
        red[i] = i == 0 ? in->centre[0] : in->rim[0];
        green[i] = i == 0 ? in->centre[1] : in->rim[1];
        blue[i] = i == 0 ? in->centre[2] : in->rim[2];
        alpha[i] = i == 0 ? in->fade : 0.0f;
    }
    for (face = 0; face < 4; face++) {
        switch (face) {
        case 0:
        default: first = 0; second = 1; third = 3; break;
        case 1: first = 0; second = 3; third = 4; break;
        case 2: first = 0; second = 4; third = 2; break;
        case 3: first = 0; second = 2; third = 1; break;
        }
        triangle[0] = points[first];
        triangle[1] = points[second];
        triangle[2] = points[third];
        edge0.x = triangle[1].x - triangle[0].x;
        edge0.y = triangle[1].y - triangle[0].y;
        edge0.z = triangle[1].z - triangle[0].z;
        edge1.x = triangle[2].x - triangle[1].x;
        edge1.y = triangle[2].y - triangle[1].y;
        edge1.z = triangle[2].z - triangle[1].z;
        normal.x = (edge0.y * edge1.z) - (edge0.z * edge1.y);
        normal.y = (edge0.z * edge1.x) - (edge0.x * edge1.z);
        normal.z = (edge0.x * edge1.y) - (edge0.y * edge1.x);
        if (normal.y <= 0.0f) {
            if (below != 1) goto draw_face;
        } else {
            if (below != 0) {
draw_face:
                triRed[0] = red[first]; triRed[1] = red[second]; triRed[2] = red[third];
                triGreen[0] = green[first]; triGreen[1] = green[second]; triGreen[2] = green[third];
                triBlue[0] = blue[first]; triBlue[1] = blue[second]; triBlue[2] = blue[third];
                triAlpha[0] = alpha[first]; triAlpha[1] = alpha[second]; triAlpha[2] = alpha[third];
                texcoord[0] = points[first];
                texcoord[1] = points[second];
                texcoord[2] = points[third];
                for (i = 0; i < 3; i++) {
                    texcoord[i].x -= triangle[0].x * 0.5f;
                    texcoord[i].z -= triangle[0].z * 0.5f;
                    texcoord[i].x += in->offset_s;
                    texcoord[i].z += in->offset_t;
                }
                maxS = texcoord[2].x;
                if (!(texcoord[1].x <= maxS)) maxS = texcoord[1].x;
                if (!(texcoord[0].x <= maxS)) maxS = texcoord[0].x;
                minS = texcoord[2].x;
                if (!(minS <= texcoord[1].x)) minS = texcoord[1].x;
                if (!(minS <= texcoord[0].x)) minS = texcoord[0].x;
                maxT = texcoord[2].z;
                if (!(texcoord[1].z <= maxT)) maxT = texcoord[1].z;
                if (!(texcoord[0].z <= maxT)) maxT = texcoord[0].z;
                minT = texcoord[2].z;
                if (!(minT <= texcoord[1].z)) minT = texcoord[1].z;
                if (!(minT <= texcoord[0].z)) minT = texcoord[0].z;
                if (wrapPeriod <= maxS) shiftS = (int)(maxS / wrapPeriod) * -wrapPeriod;
                else if (minS <= -wrapPeriod) shiftS = (int)(minS / wrapPeriod) * wrapPeriod;
                else shiftS = 0.0f;
                if (wrapPeriod <= maxT) shiftT = (int)(maxT / wrapPeriod) * -wrapPeriod;
                else if (minT <= -wrapPeriod) shiftT = (int)(minT / wrapPeriod) * wrapPeriod;
                else shiftT = 0.0f;
                for (i = 0; i < 3; i++) {
                    N64cSkyVertex *vertex = &out->v[face * 3 + i];
                    vertex->x = (int)triangle[i].x;
                    vertex->y = (int)triangle[i].y;
                    vertex->z = (int)triangle[i].z;
                    factor = 16384.0f / texturePeriod;
                    vertex->s = (int)((texcoord[i].x + shiftS) * factor);
                    vertex->t = (int)((texcoord[i].z + shiftT) * factor);
                    vertex->r = (unsigned)triRed[i];
                    vertex->g = (unsigned)triGreen[i];
                    vertex->b = (unsigned)triBlue[i];
                    vertex->a = (unsigned)triAlpha[i];
                }
                out->written[face] = 1;
            }
        }
    }
}

static unsigned rng_state = 12345u;
static float frand(float lo, float hi) {
    rng_state = rng_state * 1664525u + 1013904223u;
    return lo + (hi - lo) * (float)(rng_state >> 8) / (float)(1u << 24);
}

static void test_fan(void) {
    int cases = 0, faces_seen[5] = {0};
    for (int n = 0; n < 20000; n++) {
        N64cSkyFanInput in;
        float span = n % 3 == 0 ? 40000.0f : 6000.0f;
        for (int i = 0; i < 5; i++) {
            in.points[i].x = frand(-span, span);
            in.points[i].y = frand(-3000.0f, 3000.0f);
            in.points[i].z = frand(-span, span);
        }
        in.fan_centre_y = frand(-100.0f, 100.0f);
        in.fan_rim_y_sum = frand(-400.0f, 400.0f);
        for (int c = 0; c < 3; c++) {
            in.centre[c] = (uint8_t)(rng_state >> (c * 3 + 4));
            in.rim[c] = (uint8_t)(rng_state >> (c * 3 + 9));
        }
        in.fade = frand(0.0f, 255.0f);
        in.offset_s = frand(0.0f, 20480.0f);
        in.offset_t = frand(0.0f, 20480.0f);
        RefFan ref;
        ref_fan(&in, &ref);
        N64cSkyVertex built[12];
        uint8_t faces[4];
        size_t count = n64c_sky_fan_build(&in, built, faces);
        size_t expect = 0;
        for (int f = 0; f < 4; f++) expect += (size_t)ref.written[f];
        check(count == expect, "fan triangle count matches the guest");
        size_t t = 0;
        for (int f = 0; f < 4; f++) {
            if (!ref.written[f]) continue;
            check(faces[t] == f, "fan face order matches the guest");
            for (int i = 0; i < 3; i++) {
                const N64cSkyVertex *a = &built[t * 3 + (size_t)i];
                const N64cSkyVertex *b = &ref.v[f * 3 + i];
                check(a->x == b->x && a->y == b->y && a->z == b->z, "fan positions match the guest");
                check(a->s == b->s && a->t == b->t, "fan texture coordinates match the guest");
                check(a->r == b->r && a->g == b->g && a->b == b->b && a->a == b->a, "fan colours match the guest");
            }
            t++;
        }
        faces_seen[count]++;
        cases++;
    }
    check(cases == 20000 && faces_seen[0] > 100 && faces_seen[1] + faces_seen[2] + faces_seen[3] + faces_seen[4] > 100,
          "the random fans cover drawn and skipped faces");
}

typedef struct {
    int count;
    N64cSkyFlareQuad q[7];
} RefFlare;

static void ref_flare(const N64cSkyFlareInput *in, RefFlare *out) {
    float x = in->x, y = in->y, intensity = in->intensity;
    int special = in->special, i;
    float dx, dy, distance, nx, ny, bottom, right, left, top, edge, width, half, alpha;
    int W = in->view_width, H = in->view_height;
    out->count = 0;
    dx = W / 2 - x;
    dy = H / 2 - y;
    distance = sqrtf(dx * dx + dy * dy);
    if (!special) {
        edge = distance / sqrtf((float)(W * W) * 0.25f + (float)(H * H) * 0.25f);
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
        bottom = (float)H + half;
        right = (float)W + half - x;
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
    for (i = 0; i < 7; i++) {
        x += nx * distance;
        y += ny * distance;
        if (special && i == 0) width = 2.0f;
        else width = in->radii[i] * 0.03125f;
        width *= 0.55f;
        half = width * 16.0f;
        if (!(x > -half && x < W + half && y > (top = -half) && y < H + half)) return;
        N64cSkyFlareQuad *q = &out->q[out->count++];
        q->x = (int16_t)(int)(x - half);
        q->y = (int16_t)(int)(y - half);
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
}

static void test_flare(void) {
    int drawn = 0;
    for (int n = 0; n < 20000; n++) {
        N64cSkyFlareInput in;
        in.view_width = n % 2 ? 320 : 160;
        in.view_height = n % 2 ? 240 : 120;
        in.x = frand(-40.0f, (float)in.view_width + 40.0f);
        in.y = frand(-40.0f, (float)in.view_height + 40.0f);
        in.intensity = frand(0.0f, 1.0f);
        in.special = n % 4 == 0;
        for (int i = 0; i < 7; i++) {
            in.radii[i] = frand(16.0f, 400.0f);
            in.alphas[i] = (int32_t)frand(0.0f, 255.0f);
        }
        for (int i = 0; i < 21; i++) in.colors[i] = (int32_t)frand(0.0f, 255.0f);
        RefFlare ref;
        ref_flare(&in, &ref);
        N64cSkyFlareQuad got[7];
        size_t count = n64c_sky_flare_build(&in, got);
        check((int)count == ref.count, "flare sprite count matches the guest");
        for (size_t i = 0; i < count; i++) {
            check(got[i].x == ref.q[i].x && got[i].y == ref.q[i].y, "flare position matches");
            check(got[i].size == ref.q[i].size && got[i].resource == ref.q[i].resource, "flare size matches");
            check(got[i].env[0] == ref.q[i].env[0] && got[i].env[1] == ref.q[i].env[1] &&
                      got[i].env[2] == ref.q[i].env[2] && got[i].env_alpha == ref.q[i].env_alpha,
                  "flare env colour matches");
        }
        drawn += (int)count;
    }
    check(drawn > 10000, "the random flares draw sprites");
}

static void test_mesh_and_cache(void) {
    N64cSkyFanInput in;
    memset(&in, 0, sizeof in);
    in.points[0] = (N64cSkyPoint){0.0f, 100.0f, 0.0f};
    in.points[1] = (N64cSkyPoint){-1000.0f, 100.0f, -1000.0f};
    in.points[2] = (N64cSkyPoint){1000.0f, 100.0f, -1000.0f};
    in.points[3] = (N64cSkyPoint){-1000.0f, 100.0f, 1000.0f};
    in.points[4] = (N64cSkyPoint){1000.0f, 100.0f, 1000.0f};
    in.fan_centre_y = 0.0f;
    in.fan_rim_y_sum = 40.0f;
    in.centre[0] = 255;
    in.centre[1] = 128;
    in.rim[2] = 64;
    in.fade = 255.0f;
    N64cSkyVertex built[12];
    size_t count = n64c_sky_fan_build(&in, built, NULL);
    in.fan_rim_y_sum = -40.0f;
    N64cSkyVertex other[12];
    size_t other_count = n64c_sky_fan_build(&in, other, NULL);
    check((count == 4 && other_count == 0) || (count == 0 && other_count == 4),
          "a flat fan draws all four faces from one side only");
    if (count == 0) {
        memcpy(built, other, sizeof built);
        count = other_count;
    }
    N64cSkyFanMesh mesh;
    n64c_sky_fan_to_mesh(built, count, 64, 32, &mesh);
    check(mesh.vertex_count == 12 && mesh.index_count == 12, "mesh holds three vertices per triangle");
    check(mesh.vertices[0].color[0] == 1.0f && mesh.vertices[0].color[3] == 1.0f, "centre colour is 0..1");
    check(mesh.vertices[1].color[3] == 0.0f && fabsf(mesh.vertices[1].color[2] - 64.0f / 255.0f) < 1e-6f,
          "rim colour and clear alpha");
    check(fabsf(mesh.vertices[0].uv[0] - (float)built[0].s / (64.0f * 32.0f)) < 1e-6f, "uv scales by texture size");
    check(mesh.vertices[0].position[0] == (float)built[0].x, "position carries over");

    N64cSkyMaterialCache cache;
    memset(&cache, 0, sizeof cache);
    N64cSkyFanMaterialKey a, b;
    memset(&a, 0, sizeof a);
    a.texture_id = 7;
    a.frame = 2;
    a.scale_s = 3;
    a.scale_t = 3;
    a.combine = 32;
    a.env[0] = 9;
    b = a;
    check(n64c_sky_material_cache_slot(&cache, &a) == 0, "first key takes slot 0");
    check(n64c_sky_material_cache_slot(&cache, &b) == 0, "the same source data finds its slot");
    b.frame = 3;
    check(n64c_sky_material_cache_slot(&cache, &b) == 1, "a new frame is a new slot");
    for (uint32_t i = 0; i < 100; i++) {
        b.texture_id = 100 + i;
        check(n64c_sky_material_cache_slot(&cache, &b) == (int32_t)(2 + i), "the cache grows with no limit");
    }
    check(n64c_sky_material_cache_slot(&cache, &a) == 0, "slots stay put as the cache grows");
    n64c_sky_material_cache_release(&cache);
    check(cache.count == 0 && cache.keys == NULL, "release leaves a zeroed cache");
}

static void test_texels(void) {
    /* RGBA16 entries: 0xF801 red opaque, 0x07C0 green clear, 0x003F blue opaque, 0xFFFF white opaque. */
    uint8_t palette[512] = {0xF8, 0x01, 0x07, 0xC0, 0x00, 0x3F, 0xFF, 0xFF};
    uint8_t out[4 * 4 * 4];
    /* CI4, 4 x 4: nibbles 0 1 2 3 on row 0, high nibble first. */
    uint8_t ci4[8] = {0x01, 0x23, 0x32, 0x10, 0x00, 0x00, 0x33, 0x33};
    check(n64c_sky_frame_bytes(1, 2, 2) == 8 && n64c_sky_frame_bytes(3, 2, 2) == 8, "ci4 holds two texels a byte");
    check(n64c_sky_frame_bytes(0, 2, 2) == 16 && n64c_sky_frame_bytes(2, 2, 2) == 64, "ci8 and rgba32 sizes");
    check(n64c_sky_frame_bytes(7, 2, 2) == 0 && n64c_sky_frame_bytes(0, 11, 2) == 0, "unknown format or size");
    check(n64c_sky_frame_palette_entries(0) == 256 && n64c_sky_frame_palette_entries(1) == 16 &&
              n64c_sky_frame_palette_entries(2) == 0,
          "palette sizes");
    check(n64c_sky_decode_frame(1, 2, 2, ci4, palette, out), "ci4 decodes");
    check(out[0] == 255 && out[1] == 0 && out[2] == 0 && out[3] == 255, "texel 0 is opaque red");
    check(out[4] == 0 && out[5] == 255 && out[6] == 0 && out[7] == 0, "texel 1 is clear green");
    check(out[8] == 0 && out[9] == 0 && out[10] == 255 && out[11] == 255, "texel 2 is opaque blue");
    check(out[12] == 255 && out[13] == 255 && out[14] == 255 && out[15] == 255, "texel 3 is opaque white");
    check(out[16] == 255 && out[17] == 255 && out[18] == 255, "row 1 starts with white, the high nibble of 0x32 is 3");
    check(out[28] == 255 && out[29] == 0, "row 1 texel 3 is the low nibble of 0x10, entry 0, red");
    /* CI8, 2 x 2 */
    uint8_t ci8[4] = {3, 2, 1, 0};
    check(n64c_sky_decode_frame(0, 1, 1, ci8, palette, out), "ci8 decodes");
    check(out[0] == 255 && out[4] == 0 && out[6] == 255 && out[8] == 0 && out[9] == 255 && out[12] == 255 &&
              out[15] == 255,
          "ci8 reads one palette entry a byte");
    /* RGBA32 passes through */
    uint8_t rgba[16];
    for (int i = 0; i < 16; i++) rgba[i] = (uint8_t)(i * 17);
    uint8_t copy[16];
    check(n64c_sky_decode_frame(2, 1, 1, rgba, NULL, copy) && memcmp(copy, rgba, 16) == 0, "rgba32 is copied");
    check(!n64c_sky_decode_frame(0, 1, 1, ci8, NULL, out), "a ci frame with no palette is refused");
    /* The hash follows the texels and the size, not the format they came from. */
    uint8_t out2[16];
    check(n64c_sky_decode_frame(1, 1, 1, (const uint8_t[]){0x32, 0x10}, palette, out2), "second frame");
    check(n64c_sky_decode_frame(0, 1, 1, ci8, palette, out), "first frame");
    check(n64c_sky_texel_hash(out, 2, 2) == n64c_sky_texel_hash(out2, 2, 2),
          "same texels from ci4 and ci8 hash alike");
    out2[0] ^= 1;
    check(n64c_sky_texel_hash(out, 2, 2) != n64c_sky_texel_hash(out2, 2, 2), "a changed texel changes the hash");
    check(n64c_sky_texel_hash(out, 2, 2) != n64c_sky_texel_hash(out, 4, 1), "the size is part of the hash");
}

int main(void) {
    test_texels();
    test_fan();
    test_flare();
    test_mesh_and_cache();
    puts("native sky ok");
    return 0;
}
