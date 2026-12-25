/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The world seal: which passes to seal after, and the rule on the CPU. See sys_world_seal.h. */
#include "sys_world_seal.h"

#include "renderer/r_present.h"

#include <string.h>

bool Sys_SealPassIsWorld(const R_Pass *pass)
{
    if (!pass || !pass->has_mesh || !pass->mesh.batches)
        return false;
    const R_Mesh *mesh = &pass->mesh;
    for (size_t i = 0; i < mesh->batch_count; ++i) {
        const R_Batch *batch = &mesh->batches[i];
        /* A batch that points past its table draws nothing to seal. */
        if (pass->draw_state_count > 0) {
            if (pass->draw_states && batch->draw_state_index < pass->draw_state_count &&
                pass->draw_states[batch->draw_state_index].depth_test)
                return true;
        } else if (mesh->materials && batch->material_index < mesh->material_count &&
                   R_DrawStateFromMaterial(&mesh->materials[batch->material_index]).depth_test) {
            return true;
        }
    }
    return false;
}

static bool push_range(SysSealRange **ranges, size_t *count, size_t *capacity, void *(*realloc_fn)(void *, size_t),
                       const SysSealRange *range)
{
    if (*count == *capacity) {
        const size_t grown = *capacity ? *capacity * 2u : 8u;
        if (grown < *capacity || grown > SIZE_MAX / sizeof **ranges)
            return false;
        SysSealRange *bigger = realloc_fn(*ranges, grown * sizeof **ranges);
        if (!bigger)
            return false;
        *ranges = bigger;
        *capacity = grown;
    }
    (*ranges)[(*count)++] = *range;
    return true;
}

bool Sys_WorldSealRanges(const R_Pass *passes, size_t pass_count, uint32_t width, uint32_t height,
                         SysSealRange **ranges, size_t *count, size_t *capacity, void *(*realloc_fn)(void *, size_t))
{
    if (!ranges || !count || !capacity)
        return false;
    *count = 0;
    if (!passes || !realloc_fn)
        return true;
    /* The runs are signed pixel rectangles. */
    if (width > INT32_MAX || height > INT32_MAX)
        return false;
    bool open = false;
    SysSealRange run = {0};
    for (size_t p = 0; p < pass_count; ++p) {
        const bool world = Sys_SealPassIsWorld(&passes[p]);
        const bool clears_depth = (passes[p].clear_flags & (uint32_t)R_CLEAR_DEPTH) != 0;
        if (open && (!world || clears_depth)) {
            if (!push_range(ranges, count, capacity, realloc_fn, &run))
                return false;
            open = false;
        }
        if (!world)
            continue;
        R_PassTarget plan;
        R_ResolvePassTarget(&passes[p], p, width, height, &plan);
        const int32_t x0 = plan.scissor_x, y0 = plan.scissor_y;
        const int32_t x1 = x0 + (int32_t)plan.scissor_w, y1 = y0 + (int32_t)plan.scissor_h;
        if (!(x1 > x0 && y1 > y0))
            continue;
        if (!open) {
            run = (SysSealRange){p, x0, y0, x1, y1};
            open = true;
        } else {
            run.last_pass = p;
            run.x0 = x0 < run.x0 ? x0 : run.x0;
            run.y0 = y0 < run.y0 ? y0 : run.y0;
            run.x1 = x1 > run.x1 ? x1 : run.x1;
            run.y1 = y1 > run.y1 ? y1 : run.y1;
        }
    }
    return !open || push_range(ranges, count, capacity, realloc_fn, &run);
}

typedef struct {
    const uint8_t *rgba;
    const float *depth;
    int32_t w, h;
} Image;

static int32_t clamp_i(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }

static float depth_at(const Image *im, int32_t x, int32_t y)
{
    return im->depth[(size_t)clamp_i(y, 0, im->h - 1) * (size_t)im->w + (size_t)clamp_i(x, 0, im->w - 1)];
}

static const uint8_t *color_at(const Image *im, int32_t x, int32_t y)
{
    return im->rgba + ((size_t)clamp_i(y, 0, im->h - 1) * (size_t)im->w + (size_t)clamp_i(x, 0, im->w - 1)) * 4u;
}

/* The colour a fraction t of the way from the surface at a to the one at b. */
static void mix_into(const uint8_t *a, const uint8_t *b, float t, uint8_t *out)
{
    for (int c = 0; c < 3; ++c)
        out[c] = (uint8_t)lroundf((float)a[c] + ((float)b[c] - (float)a[c]) * t);
    out[3] = UINT8_MAX;
}

/* The rule along one axis step (dx, dy): a gap one pixel wide, or this pixel as either half of a gap two pixels wide.
 * The sealed colour is where the pixel sits on the line between the two surfaces. */
static bool seal_axis(const Image *im, int32_t x, int32_t y, int32_t dx, int32_t dy, float d, uint8_t *out)
{
    const float before = depth_at(im, x - dx, y - dy), after = depth_at(im, x + dx, y + dy);
    if (Sys_SealBehind(d, before, after)) {
        mix_into(color_at(im, x - dx, y - dy), color_at(im, x + dx, y + dy), 1.0f / 2.0f, out);
        return true;
    }
    const float after2 = depth_at(im, x + SYS_SEAL_MAX_GAP * dx, y + SYS_SEAL_MAX_GAP * dy);
    if (Sys_SealBehind(d, before, after2) && Sys_SealBehind(after, before, after2)) {
        mix_into(color_at(im, x - dx, y - dy), color_at(im, x + SYS_SEAL_MAX_GAP * dx, y + SYS_SEAL_MAX_GAP * dy),
                 1.0f / 3.0f, out);
        return true;
    }
    const float before2 = depth_at(im, x - SYS_SEAL_MAX_GAP * dx, y - SYS_SEAL_MAX_GAP * dy);
    if (Sys_SealBehind(d, before2, after) && Sys_SealBehind(before, before2, after)) {
        mix_into(color_at(im, x - SYS_SEAL_MAX_GAP * dx, y - SYS_SEAL_MAX_GAP * dy), color_at(im, x + dx, y + dy),
                 2.0f / 3.0f, out);
        return true;
    }
    return false;
}

void Sys_SealImage(const uint8_t *in, const float *depth, uint32_t width, uint32_t height, int32_t x0, int32_t y0,
                   int32_t x1, int32_t y1, uint8_t *out)
{
    if (!in || !depth || !out || in == out || !width || !height || width > INT32_MAX || height > INT32_MAX ||
        (size_t)width > SIZE_MAX / 4u / height)
        return;
    const Image im = {in, depth, (int32_t)width, (int32_t)height};
    memcpy(out, in, (size_t)width * height * 4u);
    /* Across, down, then the two diagonals for a junction where gaps meet. */
    static const int32_t axes[4][2] = {{1, 0}, {0, 1}, {1, 1}, {1, -1}};
    for (int32_t y = y0 < 0 ? 0 : y0; y < y1 && y < im.h; ++y)
        for (int32_t x = x0 < 0 ? 0 : x0; x < x1 && x < im.w; ++x) {
            const float d = depth_at(&im, x, y);
            uint8_t *px = out + ((size_t)y * width + (size_t)x) * 4u;
            for (int a = 0; a < 4; ++a)
                if (seal_axis(&im, x, y, axes[a][0], axes[a][1], d, px))
                    break;
        }
}
