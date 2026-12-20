/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "n64c_rail_plate.h"

#include <math.h>
#include <string.h>

/* Where each thing sits in the rail art, read off the cartridge's own page at 4.58 output pixels to an art unit. */
static const float k_socket[4] = {60.9f, 99.5f, 78.8f, 119.0f};
static const float k_slot4[4] = {53.0f, 63.9f, 82.7f, 93.0f};
static const float k_outline_top[4] = {13.9f, 9.7f, 83.7f, 10.7f};
static const float k_outline_right[4] = {82.7f, 9.7f, 83.7f, 94.0f};
static const float k_outline_bottom[4] = {13.9f, 92.4f, 83.7f, 93.8f};
/* The bust's inner bezel, and how far in the bevel takes the scissor. */
static const float k_bust_bezel[4] = {14.85f, 11.35f, 50.0f, 92.1f};
#define BUST_BEVEL 0.8f
/* The cap fits this tall in the socket, and never wider than the socket's clear width. */
#define CAP_ART_H 11.0f
#define CAP_ART_MAX_W 16.5f

static void set_patch(N64cRailPatch *p, int kind, const float rect[4]) {
    p->kind = kind;
    memcpy(p->rect, rect, 4 * sizeof(float));
}

int n64c_rail_plate_has_socket(int owner) {
    return owner == N64C_RAIL_OWNER_TRIAL_CATALOG || owner == N64C_RAIL_OWNER_PLAYER_STATS;
}

int n64c_rail_plate_patches(int owner, N64cRailPatch *out, int cap) {
    int n = 0;
    if (!out || cap < 1 || !n64c_rail_plate_has_socket(owner))
        return 0;
    set_patch(&out[n++], N64C_RAIL_PATCH_SOCKET, k_socket);
    if (owner == N64C_RAIL_OWNER_TRIAL_CATALOG) {
        if (n < cap)
            set_patch(&out[n++], N64C_RAIL_PATCH_SLOT4_BOX, k_slot4);
        if (n < cap)
            set_patch(&out[n++], N64C_RAIL_PATCH_OUTLINE_TOP, k_outline_top);
        if (n < cap)
            set_patch(&out[n++], N64C_RAIL_PATCH_OUTLINE_RIGHT, k_outline_right);
        if (n < cap)
            set_patch(&out[n++], N64C_RAIL_PATCH_OUTLINE_BOTTOM, k_outline_bottom);
    }
    return n;
}

void n64c_rail_plate_to_pixels(const float rail_px[4], const float art[4], float out[4]) {
    const float w = rail_px[2] - rail_px[0], h = rail_px[3] - rail_px[1];
    out[0] = rail_px[0] + art[0] / (float)N64C_RAIL_ART_W * w;
    out[1] = rail_px[1] + art[1] / (float)N64C_RAIL_ART_H * h;
    out[2] = rail_px[0] + art[2] / (float)N64C_RAIL_ART_W * w;
    out[3] = rail_px[1] + art[3] / (float)N64C_RAIL_ART_H * h;
}

void n64c_rail_plate_cap_rect(int cap_w, int cap_h, float out[4]) {
    const float cx = (k_socket[0] + k_socket[2]) * 0.5f, cy = (k_socket[1] + k_socket[3]) * 0.5f;
    float s, w, h;
    if (cap_w < 1)
        cap_w = 1;
    if (cap_h < 1)
        cap_h = N64C_STEEL_CAP_H;
    s = CAP_ART_H / (float)cap_h;
    if ((float)cap_w * s > CAP_ART_MAX_W)
        s = CAP_ART_MAX_W / (float)cap_w;
    w = (float)cap_w * s;
    h = (float)cap_h * s;
    out[0] = cx - w * 0.5f;
    out[1] = cy - h * 0.5f;
    out[2] = cx + w * 0.5f;
    out[3] = cy + h * 0.5f;
}

void n64c_rail_plate_socket_cap(N64cInputFamily family, N64cSteelCap *out) {
    n64c_steel_cap_for_prompt(family, N64C_RAIL_SOCKET_GLYPH, out);
}

int n64c_rail_plate_tiles(const float dst[4], N64cRailPlateQuad *out, int cap) {
    const float t = (float)N64C_RAIL_PLATE_TILE;
    int n = 0, gx, gy;
    if (!dst || !out || cap < 1 || !(dst[2] > dst[0]) || !(dst[3] > dst[1]))
        return 0;
    for (gy = (int)floorf(dst[1] / t); (float)gy * t < dst[3]; ++gy) {
        for (gx = (int)floorf(dst[0] / t); (float)gx * t < dst[2]; ++gx) {
            const float tx = (float)gx * t, ty = (float)gy * t;
            const float x0 = dst[0] > tx ? dst[0] : tx, y0 = dst[1] > ty ? dst[1] : ty;
            const float x1 = dst[2] < tx + t ? dst[2] : tx + t, y1 = dst[3] < ty + t ? dst[3] : ty + t;
            if (n >= cap)
                return n;
            out[n].rect[0] = x0;
            out[n].rect[1] = y0;
            out[n].rect[2] = x1;
            out[n].rect[3] = y1;
            out[n].uv[0] = (x0 - tx) / t;
            out[n].uv[1] = (y0 - ty) / t;
            out[n].uv[2] = (x1 - tx) / t;
            out[n].uv[3] = (y1 - ty) / t;
            ++n;
        }
    }
    return n;
}

/* A hash of a texel, the same for the texel at either side of the wrap since it reads the position modulo the size. */
static unsigned texel_hash(unsigned x, unsigned y) {
    unsigned h = x * 374761393u + y * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

void n64c_rail_plate_rgba(uint8_t *rgba, int size) {
    const double two_pi = 6.283185307179586;
    int x, y;
    if (!rgba || size < 4)
        return;
    for (y = 0; y < size; ++y) {
        for (x = 0; x < size; ++x) {
            /* Diagonal brushing: whole numbers of waves across the tile along x + y keep the edges continuous. */
            const double u = (double)(x + y) / (double)size;
            const double brush = 4.0 * sin(two_pi * 3.0 * u) + 2.5 * sin(two_pi * 7.0 * u + 1.3);
            const double grain = (double)(int)(texel_hash((unsigned)x, (unsigned)y) & 15u) - 7.5;
            const double v = brush + grain * 0.7;
            double c[3] = {135.0 + v, 136.0 + v, 139.0 + v};
            uint8_t *p = rgba + ((size_t)y * (size_t)size + (size_t)x) * 4u;
            int k;
            for (k = 0; k < 3; ++k)
                p[k] = (uint8_t)(c[k] < 0.0 ? 0.0 : c[k] > 255.0 ? 255.0 : c[k] + 0.5);
            p[3] = 255;
        }
    }
}

void n64c_rail_plate_bust_limit(const float rail_px[4], float out[4]) {
    float inner[4];
    inner[0] = k_bust_bezel[0] + BUST_BEVEL;
    inner[1] = k_bust_bezel[1] + BUST_BEVEL;
    inner[2] = k_bust_bezel[2] - BUST_BEVEL;
    inner[3] = k_bust_bezel[3] - BUST_BEVEL;
    n64c_rail_plate_to_pixels(rail_px, inner, out);
}

int n64c_rail_plate_clamp_scissor(const float clip[4], const float limit[4], float out[4]) {
    out[0] = clip[0] > limit[0] ? clip[0] : limit[0];
    out[1] = clip[1] > limit[1] ? clip[1] : limit[1];
    out[2] = clip[2] < limit[2] ? clip[2] : limit[2];
    out[3] = clip[3] < limit[3] ? clip[3] : limit[3];
    if (out[2] > out[0] && out[3] > out[1])
        return 1;
    out[2] = out[0];
    out[3] = out[1];
    return 0;
}
