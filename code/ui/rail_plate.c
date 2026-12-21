/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "rail_plate.h"

#include <math.h>
#include <string.h>

/* Where each thing sits in the rail art, read off the cartridge's own pages at 4.98 output pixels to an art unit. */
/* A socket is a ring of 9.3 units about its centre; the disc is a little wider so no yellow edge shows past it. The right
 * rail's art is the left's turned about, so its socket sits the same distance in from the other side. */
#define SOCKET_CY 109.4f
#define SOCKET_R 9.6f
#define SOCKET_LEFT_CX 67.2f
#define SOCKET_RIGHT_CX (100.0f - 67.2f)
static const float k_slot4[4] = {53.0f, 63.9f, 82.7f, 93.0f};
static const float k_outline_top[4] = {13.9f, 9.7f, 83.7f, 10.7f};
static const float k_outline_right[4] = {82.7f, 9.7f, 83.7f, 94.0f};
static const float k_outline_bottom[4] = {13.9f, 92.4f, 83.7f, 93.8f};
/* The bust's inner bezel, and how far in the bevel takes the scissor. */
static const float k_bust_bezel[4] = {14.85f, 11.35f, 50.0f, 92.1f};
#define BUST_BEVEL 0.8f
/* The cap fits this tall in the socket, and never wider than the disc's flat face. */
#define CAP_ART_H 10.0f
#define CAP_ART_MAX_W 13.0f

static void set_patch(RailPatch *p, int kind, int rail, const float rect[4]) {
    p->kind = kind;
    p->rail = rail;
    memcpy(p->rect, rect, 4 * sizeof(float));
}

static void socket_rect(int rail, float out[4]) {
    float disc[3];
    rail_plate_socket_disc(rail, disc);
    out[0] = disc[0] - disc[2];
    out[1] = disc[1] - disc[2];
    out[2] = disc[0] + disc[2];
    out[3] = disc[1] + disc[2];
}

void rail_plate_socket_disc(int rail, float out[3]) {
    out[0] = rail == MWUI_RAIL_RIGHT ? SOCKET_RIGHT_CX : SOCKET_LEFT_CX;
    out[1] = SOCKET_CY;
    out[2] = SOCKET_R;
}

int rail_plate_fill_rgb(int kind, uint32_t *rgb) {
    if (kind != RAIL_PATCH_SLOT4_BOX)
        return 0;
    if (rgb)
        *rgb = RAIL_BAY_FILL_RGB;
    return 1;
}

int rail_plate_has_socket(int owner) {
    return owner == RAIL_OWNER_TRIAL_CATALOG || owner == RAIL_OWNER_PLAYER_STATS ||
           owner == RAIL_OWNER_CHARACTER_SELECT || owner == RAIL_OWNER_WEAPON_LOADOUT;
}

int rail_empty_bay(int owner, RailPatch *out) {
    if (owner != RAIL_OWNER_TRIAL_CATALOG && owner != RAIL_OWNER_PAUSE_BAY)
        return 0;
    set_patch(out, RAIL_PATCH_SLOT4_BOX, MWUI_RAIL_LEFT, k_slot4);
    return 1;
}

/* The frame and dots are baked into empty seats. Cover the complete recess, including its one unit lip. */
int rail_character_patches(unsigned occupied, RailPatch out[RAIL_CHARACTER_PATCH_MAX]) {
    int n = 0;
    for (unsigned i = 0; i < 4; ++i) {
        const int right = (int)(i & 1u);
        const float x = right ? 49.0f : 14.0f;
        const float y = i < 2 ? 10.0f : 123.0f;
        const float box[4] = {x, y, x + 37.0f, y + 83.0f};
        const int rail = right ? MWUI_RAIL_RIGHT : MWUI_RAIL_LEFT;
        if (!(occupied & (1u << i))) {
            set_patch(&out[n++], RAIL_PATCH_BLANK, rail, box);
            continue;
        }
        for (unsigned edge = 0; edge < 4; ++edge) {
            float trim[4];
            memcpy(trim, box, sizeof trim);
            trim[edge ^ 2u] = box[edge] + (edge < 2 ? 1.0f : -1.0f);
            set_patch(&out[n++], RAIL_PATCH_TRIM, rail, trim);
        }
    }
    return n;
}

int rail_plate_patches(int owner, RailPatch *out, int cap) {
    float rect[4];
    int n = 0;
    if (!out || cap < 1 || !rail_plate_has_socket(owner))
        return 0;
    socket_rect(MWUI_RAIL_LEFT, rect);
    set_patch(&out[n++], RAIL_PATCH_SOCKET, MWUI_RAIL_LEFT, rect);
    if (owner == RAIL_OWNER_CHARACTER_SELECT || owner == RAIL_OWNER_WEAPON_LOADOUT) {
        if (n < cap) {
            socket_rect(MWUI_RAIL_RIGHT, rect);
            set_patch(&out[n++], RAIL_PATCH_SOCKET, MWUI_RAIL_RIGHT, rect);
        }
    }
    if (owner == RAIL_OWNER_TRIAL_CATALOG) {
        if (n < cap)
            n += rail_empty_bay(owner, &out[n]);
        if (n < cap)
            set_patch(&out[n++], UI_RAIL_PATCH_OUTLINE_TOP, MWUI_RAIL_LEFT, k_outline_top);
        if (n < cap)
            set_patch(&out[n++], RAIL_PATCH_OUTLINE_RIGHT, MWUI_RAIL_LEFT, k_outline_right);
        if (n < cap)
            set_patch(&out[n++], UI_RAIL_PATCH_OUTLINE_BOTTOM, MWUI_RAIL_LEFT, k_outline_bottom);
    }
    return n;
}

void rail_plate_to_pixels(const float rail_px[4], const float art[4], float out[4]) {
    const float w = rail_px[2] - rail_px[0], h = rail_px[3] - rail_px[1];
    out[0] = rail_px[0] + art[0] / (float)RAIL_ART_W * w;
    out[1] = rail_px[1] + art[1] / (float)RAIL_ART_H * h;
    out[2] = rail_px[0] + art[2] / (float)RAIL_ART_W * w;
    out[3] = rail_px[1] + art[3] / (float)RAIL_ART_H * h;
}

void rail_plate_cap_rect(int rail, int cap_w, int cap_h, float out[4]) {
    float disc[3], s, w, h;
    rail_plate_socket_disc(rail, disc);
    if (cap_w < 1)
        cap_w = 1;
    if (cap_h < 1)
        cap_h = STEEL_CAP_H;
    s = CAP_ART_H / (float)cap_h;
    if ((float)cap_w * s > CAP_ART_MAX_W)
        s = CAP_ART_MAX_W / (float)cap_w;
    w = (float)cap_w * s;
    h = (float)cap_h * s;
    out[0] = disc[0] - w * 0.5f;
    out[1] = disc[1] - h * 0.5f;
    out[2] = disc[0] + w * 0.5f;
    out[3] = disc[1] + h * 0.5f;
}

void rail_plate_socket_cap(InputFamily family, SteelCap *out) {
    steel_cap_for_prompt(family, RAIL_SOCKET_GLYPH, out);
}

int rail_plate_tiles(const float dst[4], RailPlateQuad *out, int cap) {
    const float t = (float)RAIL_PLATE_TILE;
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

static uint8_t clamp_byte(double v) { return (uint8_t)(v < 0.0 ? 0.0 : v > 255.0 ? 255.0 : v + 0.5); }

void rail_plate_rgba(uint8_t *rgba, int size) {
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
            uint8_t *p = rgba + ((size_t)y * (size_t)size + (size_t)x) * 4u;
            p[0] = clamp_byte(135.0 + v);
            p[1] = clamp_byte(136.0 + v);
            p[2] = clamp_byte(139.0 + v);
            p[3] = 255;
        }
    }
}

void rail_plate_disc_rgba(uint8_t *rgba, int size) {
    const double half = (double)size * 0.5;
    int x, y;
    if (!rgba || size < 8)
        return;
    for (y = 0; y < size; ++y) {
        for (x = 0; x < size; ++x) {
            const double dx = ((double)x + 0.5 - half) / half, dy = ((double)y + 0.5 - half) / half;
            const double r = sqrt(dx * dx + dy * dy); /* 1 at the disc's edge */
            const double grain = (double)(int)(texel_hash((unsigned)x, (unsigned)y) & 7u) - 3.5;
            /* The face is the recessed chrome of the socket surround, a touch lighter toward the top, and a rim a quarter
             * of the way in closes it darker, as the socket's own lip does. */
            const double rim = r > 0.82 ? (r - 0.82) / 0.18 : 0.0;
            const double face = 100.0 - 6.0 * dy + grain * 0.6;
            const double tone = face - 38.0 * rim;
            const double edge = (1.0 - r) * half; /* texels in from the edge: soften the last texel */
            const double alpha = edge >= 1.0 ? 1.0 : edge <= 0.0 ? 0.0 : edge;
            uint8_t *p = rgba + ((size_t)y * (size_t)size + (size_t)x) * 4u;
            p[0] = clamp_byte(tone);
            p[1] = clamp_byte(tone + 1.0);
            p[2] = clamp_byte(tone + 4.0);
            p[3] = clamp_byte(alpha * 255.0);
        }
    }
}

void rail_plate_bust_limit(const float rail_px[4], float out[4]) {
    float inner[4];
    inner[0] = k_bust_bezel[0] + BUST_BEVEL;
    inner[1] = k_bust_bezel[1] + BUST_BEVEL;
    inner[2] = k_bust_bezel[2] - BUST_BEVEL;
    inner[3] = k_bust_bezel[3] - BUST_BEVEL;
    rail_plate_to_pixels(rail_px, inner, out);
}

int rail_plate_clamp_scissor(const float clip[4], const float limit[4], float out[4]) {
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
