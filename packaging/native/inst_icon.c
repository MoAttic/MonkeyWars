/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "packaging/native/inst_icon.h"
#include "shimmy/render.h"
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int floor_int(double v) {
    int i = (int)v;
    return v < (double)i ? i - 1 : i;
}

static const int ico_sizes[INST_ICON_ICO_SIZES] = {16, 32, 48, 64, 256};

enum { ENCODE_MAX_SIDE = 4096 };

static void put_be32(uint8_t *out, uint32_t v) {
    out[0] = (uint8_t)(v >> 24);
    out[1] = (uint8_t)(v >> 16);
    out[2] = (uint8_t)(v >> 8);
    out[3] = (uint8_t)v;
}

static void put_le16(uint8_t *out, uint16_t v) {
    out[0] = (uint8_t)(v & 0xFFu);
    out[1] = (uint8_t)(v >> 8);
}

static void put_le32(uint8_t *out, uint32_t v) {
    out[0] = (uint8_t)(v & 0xFFu);
    out[1] = (uint8_t)((v >> 8) & 0xFFu);
    out[2] = (uint8_t)((v >> 16) & 0xFFu);
    out[3] = (uint8_t)(v >> 24);
}

static uint32_t crc32_update(uint32_t crc, const uint8_t *data, size_t len) {
    for (size_t i = 0; i < len; ++i) {
        crc ^= data[i];
        for (int b = 0; b < 8; ++b)
            crc = (crc >> 1) ^ (0xEDB88320u & (uint32_t)-(int)(crc & 1u));
    }
    return crc;
}

static uint8_t clamp_byte(double v) {
    if (v <= 0.0)
        return 0;
    if (v >= 255.0)
        return 255;
    return (uint8_t)(v + 0.5);
}

/* Where the scaled source lands in the square of side size. */
typedef struct {
    int size, draw_w, draw_h, off_x, off_y;
} Fit;

/* Enlarging pixel art keeps hard edges: nearest sample, no blur and no colour bleed. */
static void scale_nearest(const uint8_t *src, int src_w, int src_h, uint8_t *dst, const Fit *fit) {
    for (int y = 0; y < fit->draw_h; ++y) {
        const int sy = (int)((2u * (size_t)y + 1u) * (size_t)src_h / (2u * (size_t)fit->draw_h));
        for (int x = 0; x < fit->draw_w; ++x) {
            const int sx = (int)((2u * (size_t)x + 1u) * (size_t)src_w / (2u * (size_t)fit->draw_w));
            memcpy(dst + ((size_t)(fit->off_y + y) * (size_t)fit->size + (size_t)(fit->off_x + x)) * 4u,
                   src + ((size_t)sy * (size_t)src_w + (size_t)sx) * 4u, 4u);
        }
    }
}

/* Premultiplied alpha bilinear sample of the four pixels around a point, which avoids dark transparent fringes. */
static void blend_quad(const uint8_t *const quad[4], double fx, double fy, uint8_t *out) {
    const uint8_t *p00 = quad[0], *p10 = quad[1], *p01 = quad[2], *p11 = quad[3];

    const double w00 = (1.0 - fx) * (1.0 - fy);
    const double w10 = fx * (1.0 - fy);
    const double w01 = (1.0 - fx) * fy;
    const double w11 = fx * fy;

    const double a00 = p00[3] * w00;
    const double a10 = p10[3] * w10;
    const double a01 = p01[3] * w01;
    const double a11 = p11[3] * w11;
    const double a = a00 + a10 + a01 + a11;

    if (a > 0.001) {
        const double r = (p00[0] * a00 + p10[0] * a10 + p01[0] * a01 + p11[0] * a11) / a;
        const double g = (p00[1] * a00 + p10[1] * a10 + p01[1] * a01 + p11[1] * a11) / a;
        const double b = (p00[2] * a00 + p10[2] * a10 + p01[2] * a01 + p11[2] * a11) / a;
        out[0] = clamp_byte(r);
        out[1] = clamp_byte(g);
        out[2] = clamp_byte(b);
        out[3] = clamp_byte(a);
    }
}

static void scale_bilinear(const uint8_t *src, int src_w, int src_h, uint8_t *dst, const Fit *fit) {
    for (int y = 0; y < fit->draw_h; ++y) {
        const double sy = ((double)y + 0.5) * (double)src_h / (double)fit->draw_h - 0.5;
        int y0 = floor_int(sy);
        int y1 = y0 + 1;
        const double fy = sy - (double)y0;
        if (y0 < 0)
            y0 = 0;
        if (y1 >= src_h)
            y1 = src_h - 1;
        for (int x = 0; x < fit->draw_w; ++x) {
            const double sx = ((double)x + 0.5) * (double)src_w / (double)fit->draw_w - 0.5;
            int x0 = floor_int(sx);
            int x1 = x0 + 1;
            const double fx = sx - (double)x0;
            if (x0 < 0)
                x0 = 0;
            if (x1 >= src_w)
                x1 = src_w - 1;

            const uint8_t *const quad[4] = {src + ((size_t)y0 * (size_t)src_w + (size_t)x0) * 4u,
                                            src + ((size_t)y0 * (size_t)src_w + (size_t)x1) * 4u,
                                            src + ((size_t)y1 * (size_t)src_w + (size_t)x0) * 4u,
                                            src + ((size_t)y1 * (size_t)src_w + (size_t)x1) * 4u};
            uint8_t *out = dst + ((size_t)(fit->off_y + y) * (size_t)fit->size + (size_t)(fit->off_x + x)) * 4u;
            blend_quad(quad, fx, fy, out);
        }
    }
}

uint8_t *inst_icon_scale_rgba(const uint8_t *src, int src_w, int src_h, int dst_size) {
    const bool source_ok = src && src_w > 0 && src_h > 0;
    if (!source_ok || dst_size <= 0 || dst_size > 1024)
        return NULL;
    uint8_t *dst = calloc((size_t)dst_size * (size_t)dst_size, 4u);
    if (!dst)
        return NULL;

    /* Fit inside dst_size x dst_size preserving aspect ratio. */
    int draw_w = dst_size, draw_h = dst_size;
    if (src_w > src_h) {
        draw_h = (int)((double)dst_size * (double)src_h / (double)src_w + 0.5);
        if (draw_h < 1)
            draw_h = 1;
    } else if (src_h > src_w) {
        draw_w = (int)((double)dst_size * (double)src_w / (double)src_h + 0.5);
        if (draw_w < 1)
            draw_w = 1;
    }
    const Fit fit = {.size = dst_size, .draw_w = draw_w, .draw_h = draw_h,
                     .off_x = (dst_size - draw_w) / 2, .off_y = (dst_size - draw_h) / 2};
    if (draw_w >= src_w && draw_h >= src_h)
        scale_nearest(src, src_w, src_h, dst, &fit);
    else
        scale_bilinear(src, src_w, src_h, dst, &fit);
    return dst;
}

/* ---- Floating glow styling ---- */

/* The share of the square kept clear on each side of the fitted core for the halo. */
#define GLOW_MARGIN 0.11
/* Halo alpha at the core edge, and how fast the blurred coverage reaches it. */
#define GLOW_PEAK 0.9
#define GLOW_GAIN 2.2
/* A translucent pixel darker than this, away from the core edge, belongs to the drop shadow. */
#define GLOW_SHADOW_MAX 96
#define GLOW_EDGE_RING 1

static int rgb_max(const uint8_t *p) {
    int m = p[0] > p[1] ? p[0] : p[1];
    return m > p[2] ? m : p[2];
}

static int rgb_min(const uint8_t *p) {
    int m = p[0] < p[1] ? p[0] : p[1];
    return m < p[2] ? m : p[2];
}

/* The mean of the bright, saturated opaque pixels. False when there is none. */
static bool vivid_mean(const uint8_t *rgba, size_t count, double c[3]) {
    double sum_r = 0.0, sum_g = 0.0, sum_b = 0.0, sum_w = 0.0;
    for (size_t i = 0; i < count; ++i) {
        const uint8_t *p = rgba + i * 4u;
        if (p[3] != 255)
            continue;
        const int hi = rgb_max(p), lo = rgb_min(p);
        const double v = (double)hi / 255.0;
        const double s = hi ? (double)(hi - lo) / (double)hi : 0.0;
        if (s < 0.35 || v < 0.35)
            continue;
        /* Bright, saturated pixels lead: the glow takes the icon's most luminous hue. */
        const double w = s * v * v;
        sum_r += p[0] * w;
        sum_g += p[1] * w;
        sum_b += p[2] * w;
        sum_w += w;
    }
    if (sum_w <= 0.0)
        return false;
    c[0] = sum_r / sum_w;
    c[1] = sum_g / sum_w;
    c[2] = sum_b / sum_w;
    return true;
}

uint32_t inst_icon_glow_color(const uint8_t *rgba, int width, int height) {
    const uint32_t soft_white = 0xF8FAFCu;
    if (!rgba || width <= 0 || height <= 0)
        return soft_white;
    double c[3];
    if (!vivid_mean(rgba, (size_t)width * (size_t)height, c))
        return soft_white;
    double hi = c[0] > c[1] ? c[0] : c[1];
    hi = hi > c[2] ? hi : c[2];
    if (hi < 1.0)
        return soft_white;
    /* Full brightness, then saturation held at 0.72 so the halo reads as light, not paint. */
    double lo = 255.0;
    for (int k = 0; k < 3; ++k) {
        c[k] = c[k] * 255.0 / hi;
        lo = c[k] < lo ? c[k] : lo;
    }
    const double sat = (255.0 - lo) / 255.0;
    if (sat > 0.72)
        for (int k = 0; k < 3; ++k)
            c[k] = 255.0 - (255.0 - c[k]) * (0.72 / sat);
    return ((uint32_t)clamp_byte(c[0]) << 16) | ((uint32_t)clamp_byte(c[1]) << 8) |
           (uint32_t)clamp_byte(c[2]);
}

/* True when an opaque pixel lies within the edge ring of a pixel. */
static bool touches_opaque(const uint8_t *rgba, int width, int height, int x, int y) {
    for (int dy = -GLOW_EDGE_RING; dy <= GLOW_EDGE_RING; ++dy) {
        const int ny = y + dy;
        if (ny < 0 || ny >= height)
            continue;
        for (int dx = -GLOW_EDGE_RING; dx <= GLOW_EDGE_RING; ++dx) {
            const int nx = x + dx;
            if (nx >= 0 && nx < width && rgba[((size_t)ny * (size_t)width + (size_t)nx) * 4u + 3u] == 255)
                return true;
        }
    }
    return false;
}

void inst_icon_lift_shadow(uint8_t *rgba, int width, int height) {
    if (!rgba || width <= 0 || height <= 0)
        return;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            uint8_t *p = rgba + ((size_t)y * (size_t)width + (size_t)x) * 4u;
            if (p[3] == 0 || p[3] == 255 || rgb_max(p) >= GLOW_SHADOW_MAX)
                continue;
            /* Opaque pixels never change here, so the edge test reads them while clearing. */
            if (!touches_opaque(rgba, width, height, x, y))
                memset(p, 0, 4u);
        }
    }
}

/* One pass of a running window over every row (step 1) or column (step size) of a size x size
 * plane: a box mean of radius r, or a max filter when take_max is set. Outside reads as zero. */
static void plane_pass(const float *in, float *out, int size, int r, bool vertical, bool take_max) {
    const size_t step = vertical ? (size_t)size : 1u;
    const size_t line = vertical ? 1u : (size_t)size;
    const float inv = 1.0f / (float)(2 * r + 1);
    for (int l = 0; l < size; ++l) {
        const float *src = in + (size_t)l * line;
        float *dst = out + (size_t)l * line;
        if (take_max) {
            for (int i = 0; i < size; ++i) {
                float m = 0.0f;
                for (int k = i - r; k <= i + r; ++k)
                    if (k >= 0 && k < size && src[(size_t)k * step] > m)
                        m = src[(size_t)k * step];
                dst[(size_t)i * step] = m;
            }
            continue;
        }
        float sum = 0.0f;
        for (int k = 0; k <= r && k < size; ++k)
            sum += src[(size_t)k * step];
        for (int i = 0; i < size; ++i) {
            dst[(size_t)i * step] = sum * inv;
            const int add = i + r + 1, drop = i - r;
            if (add < size)
                sum += src[(size_t)add * step];
            if (drop >= 0)
                sum -= src[(size_t)drop * step];
        }
    }
}

/* The box around the pixels that are not clear. False when all are. */
static bool visible_bounds(const uint8_t *src, int src_w, int src_h, int box[4]) {
    int x0 = src_w, y0 = src_h, x1 = -1, y1 = -1;
    for (int y = 0; y < src_h; ++y)
        for (int x = 0; x < src_w; ++x)
            if (src[((size_t)y * (size_t)src_w + (size_t)x) * 4u + 3u]) {
                x0 = x < x0 ? x : x0;
                x1 = x > x1 ? x : x1;
                y0 = y < y0 ? y : y0;
                y1 = y > y1 ? y : y1;
            }
    box[0] = x0;
    box[1] = y0;
    box[2] = x1;
    box[3] = y1;
    return x1 >= 0;
}

/* Crops src to its visible bounds and fits that core centred into a transparent size x size square,
 * leaving `margin` clear on each side. */
static uint8_t *fit_core(const uint8_t *src, int src_w, int src_h, int size, int margin) {
    int box[4];
    if (!visible_bounds(src, src_w, src_h, box))
        return NULL;
    const int x0 = box[0], y0 = box[1], x1 = box[2], y1 = box[3];
    const int bw = x1 - x0 + 1, bh = y1 - y0 + 1, inner = size - 2 * margin;
    int draw_w = inner, draw_h = inner;
    if (bw > bh)
        draw_h = (int)((double)inner * (double)bh / (double)bw + 0.5);
    else if (bh > bw)
        draw_w = (int)((double)inner * (double)bw / (double)bh + 0.5);
    draw_w = draw_w < 1 ? 1 : draw_w;
    draw_h = draw_h < 1 ? 1 : draw_h;
    uint8_t *crop = malloc((size_t)bw * (size_t)bh * 4u);
    uint8_t *scaled = malloc((size_t)draw_w * (size_t)draw_h * 4u);
    uint8_t *core = calloc((size_t)size * (size_t)size, 4u);
    if (!crop || !scaled || !core) {
        free(crop);
        free(scaled);
        free(core);
        return NULL;
    }
    for (int y = 0; y < bh; ++y)
        memcpy(crop + (size_t)y * (size_t)bw * 4u,
               src + ((size_t)(y0 + y) * (size_t)src_w + (size_t)x0) * 4u, (size_t)bw * 4u);
    shimmy_rgba_scale(crop, bw, bh, scaled, draw_w, draw_h);
    const int off_x = (size - draw_w) / 2, off_y = (size - draw_h) / 2;
    for (int y = 0; y < draw_h; ++y)
        memcpy(core + ((size_t)(off_y + y) * (size_t)size + (size_t)off_x) * 4u,
               scaled + (size_t)y * (size_t)draw_w * 4u, (size_t)draw_w * 4u);
    free(crop);
    free(scaled);
    return core;
}

/* Fills plane with the blurred coverage of the core: a little spread, then three box passes that make a smooth
 * Gaussian-like falloff that stays inside the margin. */
static void blur_silhouette(const uint8_t *core, int size, float *plane, float *tmp) {
    const size_t count = (size_t)size * (size_t)size;
    for (size_t i = 0; i < count; ++i)
        plane[i] = (float)core[i * 4u + 3u] / 255.0f;
    const int spread = size / 128 > 1 ? size / 128 : 1;
    const int blur = size / 32 > 1 ? size / 32 : 1;
    plane_pass(plane, tmp, size, spread, false, true);
    plane_pass(tmp, plane, size, spread, true, true);
    for (int pass = 0; pass < 3; ++pass) {
        plane_pass(plane, tmp, size, blur, false, false);
        plane_pass(tmp, plane, size, blur, true, false);
    }
}

/* Composites the core over its halo. */
static void light_from_behind(uint8_t *out, const float *plane, size_t count, uint32_t glow) {
    const double gr = (double)((glow >> 16) & 0xFFu), gg = (double)((glow >> 8) & 0xFFu),
                 gb = (double)(glow & 0xFFu);
    for (size_t i = 0; i < count; ++i) {
        uint8_t *p = out + i * 4u;
        double halo = (double)plane[i] * GLOW_GAIN;
        /* Under every pixel the core touches the halo is at full strength, so an anti-aliased
         * dark edge is lit from behind and never reads as shadow. */
        halo = (halo > 1.0 || p[3] ? 1.0 : halo) * GLOW_PEAK;
        const double a = (double)p[3] / 255.0;
        /* The core composited over its halo: opaque pixels come through untouched. */
        const double under = halo * (1.0 - a);
        const double out_a = a + under;
        if (out_a <= 0.0)
            continue;
        p[0] = clamp_byte(((double)p[0] * a + gr * under) / out_a);
        p[1] = clamp_byte(((double)p[1] * a + gg * under) / out_a);
        p[2] = clamp_byte(((double)p[2] * a + gb * under) / out_a);
        p[3] = clamp_byte(out_a * 255.0);
    }
}

uint8_t *inst_icon_glow_rgba(const uint8_t *src, int src_w, int src_h, int size) {
    const bool source_ok = src && src_w > 0 && src_h > 0;
    const bool source_small = src_w <= 4096 && src_h <= 4096;
    const bool size_ok = size >= 16 && size <= 1024;
    if (!source_ok || !source_small || !size_ok)
        return NULL;
    uint8_t *lifted = malloc((size_t)src_w * (size_t)src_h * 4u);
    if (!lifted)
        return NULL;
    memcpy(lifted, src, (size_t)src_w * (size_t)src_h * 4u);
    inst_icon_lift_shadow(lifted, src_w, src_h);
    const uint32_t glow = inst_icon_glow_color(lifted, src_w, src_h);
    const int margin = (int)((double)size * GLOW_MARGIN + 0.5);
    uint8_t *out = fit_core(lifted, src_w, src_h, size, margin);
    free(lifted);
    if (!out)
        return NULL;

    const size_t count = (size_t)size * (size_t)size;
    float *plane = malloc(count * sizeof *plane);
    float *tmp = malloc(count * sizeof *tmp);
    if (!plane || !tmp) {
        free(plane);
        free(tmp);
        free(out);
        return NULL;
    }
    blur_silhouette(out, size, plane, tmp);
    free(tmp);
    light_from_behind(out, plane, count, glow);
    free(plane);
    return out;
}

static size_t append_chunk(uint8_t *buf, size_t at, const char type[4], const uint8_t *data,
                           size_t len) {
    put_be32(buf + at, (uint32_t)len);
    memcpy(buf + at + 4, type, 4);
    if (len)
        memcpy(buf + at + 8, data, len);
    uint32_t crc = crc32_update(0xFFFFFFFFu, buf + at + 4, 4);
    if (len)
        crc = crc32_update(crc, data, len);
    put_be32(buf + at + 8 + len, crc ^ 0xFFFFFFFFu);
    return at + 12u + len;
}

/* True for a picture the encoder takes. The side limit keeps width * 4 and the chunk lengths inside their types. */
static bool encodable(const uint8_t *pixels, int width, int height, int pitch, const size_t *out_size) {
    const bool given = pixels && out_size;
    const bool positive = width > 0 && height > 0;
    const bool bounded = width <= ENCODE_MAX_SIDE && height <= ENCODE_MAX_SIDE;
    if (!given || !positive || !bounded)
        return false;
    return pitch >= width * 4;
}

uint8_t *inst_icon_encode_png(const uint8_t *pixels, int width, int height, int pitch,
                              size_t *out_size) {
    if (!encodable(pixels, width, height, pitch, out_size))
        return NULL;
    const size_t row_bytes = 1u + (size_t)width * 4u;
    const size_t raw_size = row_bytes * (size_t)height;
    uint8_t *raw = malloc(raw_size);
    if (!raw)
        return NULL;
    uint32_t s1 = 1, s2 = 0;
    for (int y = 0; y < height; ++y) {
        uint8_t *dst = raw + (size_t)y * row_bytes;
        dst[0] = 0;
        memcpy(dst + 1, pixels + (size_t)y * (size_t)pitch, (size_t)width * 4u);
        for (size_t i = 0; i < row_bytes; ++i) {
            s1 = (s1 + dst[i]) % 65521u;
            s2 = (s2 + s1) % 65521u;
        }
    }
    const size_t blocks = (raw_size + 65534u) / 65535u;
    const size_t zsize = 2u + raw_size + blocks * 5u + 4u;
    uint8_t *zbuf = malloc(zsize);
    if (!zbuf) {
        free(raw);
        return NULL;
    }
    size_t zout = 0;
    zbuf[zout++] = 0x78;
    zbuf[zout++] = 0x01;
    for (size_t pos = 0; pos < raw_size;) {
        const size_t chunk = raw_size - pos > 65535u ? 65535u : raw_size - pos;
        const uint16_t len = (uint16_t)chunk, nlen = (uint16_t)~len;
        zbuf[zout++] = (pos + chunk == raw_size) ? 1 : 0;
        zbuf[zout++] = (uint8_t)(len & 0xFFu);
        zbuf[zout++] = (uint8_t)(len >> 8);
        zbuf[zout++] = (uint8_t)(nlen & 0xFFu);
        zbuf[zout++] = (uint8_t)(nlen >> 8);
        memcpy(zbuf + zout, raw + pos, chunk);
        zout += chunk;
        pos += chunk;
    }
    put_be32(zbuf + zout, (s2 << 16) | s1);
    zout += 4;
    free(raw);

    const size_t total = 8u + (12u + 13u) + (12u + zout) + 12u;
    uint8_t *png = malloc(total);
    if (!png) {
        free(zbuf);
        return NULL;
    }
    static const uint8_t sig[8] = {137, 80, 78, 71, 13, 10, 26, 10};
    memcpy(png, sig, 8);
    uint8_t ihdr[13];
    put_be32(ihdr, (uint32_t)width);
    put_be32(ihdr + 4, (uint32_t)height);
    ihdr[8] = 8;
    ihdr[9] = 6;
    ihdr[10] = 0;
    ihdr[11] = 0;
    ihdr[12] = 0;
    size_t at = 8;
    at = append_chunk(png, at, "IHDR", ihdr, sizeof ihdr);
    at = append_chunk(png, at, "IDAT", zbuf, zout);
    at = append_chunk(png, at, "IEND", NULL, 0);
    free(zbuf);
    *out_size = at;
    return png;
}

static bool write_bytes_file(const char *path, const uint8_t *bytes, size_t size) {
    FILE *f = fopen(path, "wb");
    if (!f)
        return false;
    const bool ok = fwrite(bytes, 1, size, f) == size && fflush(f) == 0;
    return fclose(f) == 0 && ok;
}

bool inst_icon_write_png(const char *path, const uint8_t *pixels, int width, int height,
                         int pitch) {
    size_t len = 0;
    uint8_t *png = inst_icon_encode_png(pixels, width, height, pitch, &len);
    if (!png)
        return false;
    const bool ok = write_bytes_file(path, png, len);
    free(png);
    return ok;
}

bool inst_icon_write_scaled_png(const char *path, const uint8_t *src, int src_w, int src_h,
                                int dst_size) {
    uint8_t *scaled = inst_icon_scale_rgba(src, src_w, src_h, dst_size);
    if (!scaled)
        return false;
    const bool ok = inst_icon_write_png(path, scaled, dst_size, dst_size, dst_size * 4);
    free(scaled);
    return ok;
}

/* 32-bit BGRA Windows DIB icon image (40-byte BITMAPINFOHEADER + bottom-up BGRA XOR + 1-bpp AND). */
static uint8_t *encode_dib32(const uint8_t *rgba, int size, size_t *out_size) {
    const size_t xor_bytes = (size_t)size * (size_t)size * 4u;
    const size_t and_stride = (((size_t)size + 31u) / 32u) * 4u;
    const size_t and_bytes = and_stride * (size_t)size;
    const size_t total = 40u + xor_bytes + and_bytes;
    uint8_t *dib = calloc(1, total);
    if (!dib)
        return NULL;
    put_le32(dib + 0, 40u);                    /* biSize */
    put_le32(dib + 4, (uint32_t)size);         /* biWidth */
    put_le32(dib + 8, (uint32_t)(size * 2));   /* biHeight (XOR + AND) */
    put_le16(dib + 12, 1u);                    /* biPlanes */
    put_le16(dib + 14, 32u);                   /* biBitCount */
    put_le32(dib + 16, 0u);                    /* BI_RGB */
    put_le32(dib + 20, (uint32_t)(xor_bytes + and_bytes)); /* biSizeImage */

    uint8_t *xor_dst = dib + 40u;
    uint8_t *and_dst = xor_dst + xor_bytes;
    for (int y = 0; y < size; ++y) {
        const int src_y = size - 1 - y;
        uint8_t *row_xor = xor_dst + (size_t)y * (size_t)size * 4u;
        uint8_t *row_and = and_dst + (size_t)y * and_stride;
        for (int x = 0; x < size; ++x) {
            const uint8_t *p = rgba + ((size_t)src_y * (size_t)size + (size_t)x) * 4u;
            row_xor[x * 4 + 0] = p[2];
            row_xor[x * 4 + 1] = p[1];
            row_xor[x * 4 + 2] = p[0];
            row_xor[x * 4 + 3] = p[3];
            if (p[3] < 128)
                row_and[x >> 3] |= (uint8_t)(0x80u >> (x & 7));
        }
    }
    *out_size = total;
    return dib;
}

bool inst_icon_build_pe_group(const uint8_t *src, int src_w, int src_h, InstPeIconGroup *out) {
    const bool source_ok = src && src_w > 0 && src_h > 0;
    if (!source_ok || !out)
        return false;
    memset(out, 0, sizeof *out);
    for (size_t i = 0; i < INST_ICON_ICO_SIZES; ++i) {
        const int dim = ico_sizes[i];
        uint8_t *scaled = inst_icon_scale_rgba(src, src_w, src_h, dim);
        if (!scaled) {
            inst_icon_free_pe_group(out);
            return false;
        }
        size_t blob_len = 0;
        uint8_t *blob = (dim >= 256)
                            ? inst_icon_encode_png(scaled, dim, dim, dim * 4, &blob_len)
                            : encode_dib32(scaled, dim, &blob_len);
        free(scaled);
        if (!blob) {
            inst_icon_free_pe_group(out);
            return false;
        }
        out->icons[i].id = (uint16_t)(i + 1u);
        out->icons[i].size = dim;
        out->icons[i].bytes = blob;
        out->icons[i].length = blob_len;
        out->count = i + 1u;
    }

    /* GRPICONDIR (6 bytes) + count * GRPICONDIRENTRY (14 bytes each). */
    out->group_length = 6u + out->count * 14u;
    out->group_bytes = calloc(1, out->group_length);
    if (!out->group_bytes) {
        inst_icon_free_pe_group(out);
        return false;
    }
    put_le16(out->group_bytes + 0, 0u);
    put_le16(out->group_bytes + 2, 1u); /* type = icon */
    put_le16(out->group_bytes + 4, (uint16_t)out->count);
    for (size_t i = 0; i < out->count; ++i) {
        uint8_t *e = out->group_bytes + 6u + i * 14u;
        const uint8_t dim_byte = out->icons[i].size >= 256 ? 0u : (uint8_t)out->icons[i].size;
        e[0] = dim_byte;
        e[1] = dim_byte;
        e[2] = 0;
        e[3] = 0;
        put_le16(e + 4, 1u);
        put_le16(e + 6, 32u);
        put_le32(e + 8, (uint32_t)out->icons[i].length);
        put_le16(e + 12, out->icons[i].id);
    }
    return true;
}

void inst_icon_free_pe_group(InstPeIconGroup *group) {
    if (!group)
        return;
    for (size_t i = 0; i < group->count; ++i)
        free(group->icons[i].bytes);
    free(group->group_bytes);
    memset(group, 0, sizeof *group);
}

uint8_t *inst_icon_encode_ico(const uint8_t *src, int src_w, int src_h, size_t *out_size) {
    if (!out_size)
        return NULL;
    InstPeIconGroup group;
    if (!inst_icon_build_pe_group(src, src_w, src_h, &group))
        return NULL;
    const size_t header_len = 6u + group.count * 16u;
    size_t total = header_len;
    for (size_t i = 0; i < group.count; ++i)
        total += group.icons[i].length;
    uint8_t *ico = calloc(1, total);
    if (!ico) {
        inst_icon_free_pe_group(&group);
        return NULL;
    }
    put_le16(ico + 0, 0u);
    put_le16(ico + 2, 1u);
    put_le16(ico + 4, (uint16_t)group.count);
    size_t offset = header_len;
    for (size_t i = 0; i < group.count; ++i) {
        uint8_t *e = ico + 6u + i * 16u;
        const uint8_t dim_byte = group.icons[i].size >= 256 ? 0u : (uint8_t)group.icons[i].size;
        e[0] = dim_byte;
        e[1] = dim_byte;
        e[2] = 0;
        e[3] = 0;
        put_le16(e + 4, 1u);
        put_le16(e + 6, 32u);
        put_le32(e + 8, (uint32_t)group.icons[i].length);
        put_le32(e + 12, (uint32_t)offset);
        memcpy(ico + offset, group.icons[i].bytes, group.icons[i].length);
        offset += group.icons[i].length;
    }
    inst_icon_free_pe_group(&group);
    *out_size = total;
    return ico;
}

bool inst_icon_write_ico(const char *path, const uint8_t *src, int src_w, int src_h) {
    size_t len = 0;
    uint8_t *ico = inst_icon_encode_ico(src, src_w, src_h, &len);
    if (!ico)
        return false;
    const bool ok = write_bytes_file(path, ico, len);
    free(ico);
    return ok;
}

bool inst_icon_embed_win32_exe(const char *target_exe, const uint8_t *src, int src_w, int src_h) {
#ifdef _WIN32
    if (!target_exe || !target_exe[0])
        return false;
    InstPeIconGroup group;
    if (!inst_icon_build_pe_group(src, src_w, src_h, &group))
        return false;
    HANDLE update = BeginUpdateResourceA(target_exe, FALSE);
    if (!update) {
        inst_icon_free_pe_group(&group);
        return false;
    }
    const WORD lang = MAKELANGID(LANG_NEUTRAL, SUBLANG_NEUTRAL);
    bool ok = true;
    for (size_t i = 0; ok && i < group.count; ++i) {
        ok = UpdateResourceA(update, RT_ICON, MAKEINTRESOURCEA(group.icons[i].id), lang,
                             group.icons[i].bytes, (DWORD)group.icons[i].length) != FALSE;
    }
    if (ok) {
        ok = UpdateResourceA(update, RT_GROUP_ICON, MAKEINTRESOURCEA(1), lang, group.group_bytes,
                             (DWORD)group.group_length) != FALSE;
    }
    const BOOL ended = EndUpdateResourceA(update, !ok);
    inst_icon_free_pe_group(&group);
    return ok && ended != FALSE;
#else
    (void)target_exe;
    (void)src;
    (void)src_w;
    (void)src_h;
    return false;
#endif
}
