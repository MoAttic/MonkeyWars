/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "renderer/r_frame.h"
#include <math.h>
#include <stddef.h>
#include <string.h>

bool R_ValidateFrameSetup(const R_FrameSetup *s) {
    if (!s || !s->width || !s->height || s->width > 16384 || s->height > 16384 ||
        (s->geometry & ~(uint32_t)R_GEOMETRY_ALL) || s->filter < R_TEXEL_POINT ||
        s->filter > R_TEXEL_AVERAGE || s->detail < R_DETAIL_CLAMP || s->detail > R_DETAIL_ADD)
        return false;
    if (s->projection)
        for (size_t i = 0; i < 16; ++i)
            if (!isfinite(s->projection[i]))
                return false;
    if (s->look_at)
        for (size_t row = 0; row < 2; ++row)
            for (size_t axis = 0; axis < 3; ++axis) {
                float v = s->look_at->direction[row][axis];
                if (!isfinite(v) || v < -1 || v > 127.0f / 128.0f)
                    return false;
            }
    for (size_t i = 0; i < 3; ++i) {
        if (!isfinite(s->viewport_scale[i]) || !isfinite(s->viewport_offset[i]) ||
            !isfinite(s->ambient[i]) || s->ambient[i] < 0 || s->ambient[i] > 1 ||
            !isfinite(s->light_color[i]) || s->light_color[i] < 0 || s->light_color[i] > 1 ||
            !isfinite(s->light_direction[i]) || s->light_direction[i] < -1 ||
            s->light_direction[i] > 1)
            return false;
    }
    if (s->viewport_scale[0] <= 0 || s->viewport_scale[1] <= 0 || s->viewport_scale[2] < 0)
        return false;
    for (size_t i = 0; i < 4; ++i)
        if (!isfinite(s->scissor[i]))
            return false;
    return s->scissor[0] >= 0 && s->scissor[1] >= 0 && s->scissor[2] >= s->scissor[0] &&
           s->scissor[3] >= s->scissor[1] && s->scissor[2] <= (float)s->width &&
           s->scissor[3] <= (float)s->height;
}

bool R_PassFromFrameSetup(const R_FrameSetup *setup, R_Pass *pass) {
    if (!pass || !R_ValidateFrameSetup(setup))
        return false;
    R_PassInit(pass);
    float vx = setup->viewport_offset[0] - setup->viewport_scale[0];
    float vy = setup->viewport_offset[1] - setup->viewport_scale[1];
    float vw = 2.0f * setup->viewport_scale[0];
    float vh = 2.0f * setup->viewport_scale[1];
    if (vx < 0.0f)
        vx = 0.0f;
    if (vy < 0.0f)
        vy = 0.0f;
    pass->viewport = (R_Viewport){.x = vx,
                                  .y = vy,
                                  .width = vw,
                                  .height = vh,
                                  .min_depth = 0.0f,
                                  .max_depth = 1.0f,
                                  .enabled = true};
    uint32_t sw = (uint32_t)(setup->scissor[2] - setup->scissor[0]);
    uint32_t sh = (uint32_t)(setup->scissor[3] - setup->scissor[1]);
    if (sw > 0 && sh > 0) {
        pass->scissor = (R_Scissor){.x = (int32_t)setup->scissor[0],
                                    .y = (int32_t)setup->scissor[1],
                                    .width = sw,
                                    .height = sh,
                                    .enabled = true};
    }
    if (setup->projection)
        memcpy(pass->projection.matrix, setup->projection, sizeof(pass->projection.matrix));
    if ((setup->geometry & R_GEOMETRY_LIGHTING) != 0) {
        pass->lighting.enabled = true;
        memcpy(pass->lighting.ambient, setup->ambient, sizeof(pass->lighting.ambient));
        memcpy(pass->lighting.diffuse_color, setup->light_color,
               sizeof(pass->lighting.diffuse_color));
        memcpy(pass->lighting.diffuse_direction, setup->light_direction,
               sizeof(pass->lighting.diffuse_direction));
    }
    return R_ValidatePass(pass);
}

bool R_PartitionSplitScreen(uint32_t target_width, uint32_t target_height, uint32_t player_count,
                            uint32_t player_index, R_Viewport *out_viewport,
                            R_Scissor *out_scissor) {
    if (!out_viewport || !out_scissor || !target_width || !target_height ||
        target_width > (uint32_t)INT32_MAX || target_height > (uint32_t)INT32_MAX)
        return false;
    if (player_count != 1u && player_count != 2u && player_count != 4u)
        return false;
    if (player_index >= player_count)
        return false;

    uint32_t x = 0u;
    uint32_t y = 0u;
    uint32_t w = target_width;
    uint32_t h = target_height;
    if (player_count == 2u) {
        if (target_height < 2u)
            return false;
        const uint32_t half_h = target_height / 2u;
        y = player_index == 0u ? 0u : half_h;
        h = player_index == 0u ? half_h : (target_height - half_h);
    } else if (player_count == 4u) {
        if (target_width < 2u || target_height < 2u)
            return false;
        const uint32_t half_w = target_width / 2u;
        const uint32_t half_h = target_height / 2u;
        const uint32_t col = player_index & 1u;
        const uint32_t row = player_index >> 1u;
        x = col == 0u ? 0u : half_w;
        w = col == 0u ? half_w : (target_width - half_w);
        y = row == 0u ? 0u : half_h;
        h = row == 0u ? half_h : (target_height - half_h);
    }

    *out_viewport = (R_Viewport){.x = (float)x,
                                 .y = (float)y,
                                 .width = (float)w,
                                 .height = (float)h,
                                 .min_depth = 0.0f,
                                 .max_depth = 1.0f,
                                 .enabled = true};
    *out_scissor = (R_Scissor){.x = (int32_t)x,
                               .y = (int32_t)y,
                               .width = w,
                               .height = h,
                               .enabled = true};
    return R_ValidateViewport(out_viewport) && R_ValidateScissor(out_scissor);
}

static float clamp01(float v) {
    if (!isfinite(v) || v < 0.0f)
        return 0.0f;
    if (v > 1.0f)
        return 1.0f;
    return v;
}

void R_EvaluateVertexLight(const R_LightState *light, const float normal[3],
                           const float base_color[4], float out_color[4]) {
    if (!out_color)
        return;
    const float br = base_color ? clamp01(base_color[0]) : 1.0f;
    const float bg = base_color ? clamp01(base_color[1]) : 1.0f;
    const float bb = base_color ? clamp01(base_color[2]) : 1.0f;
    const float ba = base_color ? clamp01(base_color[3]) : 1.0f;
    if (!light || !light->enabled || !normal) {
        out_color[0] = br;
        out_color[1] = bg;
        out_color[2] = bb;
        out_color[3] = ba;
        return;
    }
    float nx = normal[0];
    float ny = normal[1];
    float nz = normal[2];
    const float nlen = sqrtf(nx * nx + ny * ny + nz * nz);
    if (nlen > 1e-6f) {
        nx /= nlen;
        ny /= nlen;
        nz /= nlen;
    } else {
        nx = 0.0f;
        ny = 1.0f;
        nz = 0.0f;
    }
    float lx = light->diffuse_direction[0];
    float ly = light->diffuse_direction[1];
    float lz = light->diffuse_direction[2];
    const float llen = sqrtf(lx * lx + ly * ly + lz * lz);
    if (llen > 1e-6f) {
        lx /= llen;
        ly /= llen;
        lz /= llen;
    } else {
        lx = 0.0f;
        ly = 1.0f;
        lz = 0.0f;
    }
    float ndotl = nx * lx + ny * ly + nz * lz;
    if (ndotl < 0.0f)
        ndotl = 0.0f;
    out_color[0] = clamp01(br * clamp01(light->ambient[0] + light->diffuse_color[0] * ndotl));
    out_color[1] = clamp01(bg * clamp01(light->ambient[1] + light->diffuse_color[1] * ndotl));
    out_color[2] = clamp01(bb * clamp01(light->ambient[2] + light->diffuse_color[2] * ndotl));
    out_color[3] = ba;
}

float R_EncodePerspectiveDepth(float view_z, float near_z, float far_z) {
    if (!isfinite(view_z) || !isfinite(near_z) || !isfinite(far_z) || near_z <= 0.0f ||
        far_z <= near_z)
        return 1.0f;
    if (view_z <= near_z)
        return 0.0f;
    if (view_z >= far_z)
        return 1.0f;
    return clamp01((far_z * (view_z - near_z)) / (view_z * (far_z - near_z)));
}

float R_EncodeLinearFog(const R_FogState *fog, float encoded_depth) {
    if (!fog || !fog->enabled || !isfinite(encoded_depth) || !isfinite(fog->near_plane) ||
        !isfinite(fog->far_plane) || fog->far_plane <= fog->near_plane)
        return 0.0f;
    return clamp01((encoded_depth - fog->near_plane) / (fog->far_plane - fog->near_plane));
}
