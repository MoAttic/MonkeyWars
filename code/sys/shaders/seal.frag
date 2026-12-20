#version 450
// SPDX-License-Identifier: GPL-3.0-or-later
// The world seal (sys_world_seal.h, Sys_SealImage states the same rule in C for the unit test). A pixel whose depth lies
// behind the surfaces on both sides of it along one axis, by more than their own step plus one 16 bit depth unit, is a
// T junction gap the cartridge's coverage anti aliasing would have hidden: it takes the colour of those surfaces. Gaps up
// to two pixels wide are sealed, across, down, then along the diagonals where gaps meet.

layout(set = 2, binding = 0) uniform sampler2D color_image;
layout(set = 2, binding = 1) uniform sampler2D depth_image;

layout(location = 0) out vec4 out_color;

const float DEPTH_EPSILON = 1.0 / 65536.0;
const int MAX_GAP = 2;

ivec2 inside(ivec2 p)
{
    return clamp(p, ivec2(0), textureSize(depth_image, 0) - 1);
}

float depth_at(ivec2 p)
{
    return texelFetch(depth_image, inside(p), 0).r;
}

vec4 color_at(ivec2 p)
{
    return texelFetch(color_image, inside(p), 0);
}

bool behind(float d, float a, float b)
{
    return d - max(a, b) > abs(a - b) + DEPTH_EPSILON;
}

bool seal_axis(ivec2 p, ivec2 step_dir, float d, out vec4 sealed)
{
    const float before = depth_at(p - step_dir), after = depth_at(p + step_dir);
    if (behind(d, before, after)) {
        sealed = mix(color_at(p - step_dir), color_at(p + step_dir), 1.0 / 2.0);
        return true;
    }
    const float after2 = depth_at(p + MAX_GAP * step_dir);
    if (behind(d, before, after2) && behind(after, before, after2)) {
        sealed = mix(color_at(p - step_dir), color_at(p + MAX_GAP * step_dir), 1.0 / 3.0);
        return true;
    }
    const float before2 = depth_at(p - MAX_GAP * step_dir);
    if (behind(d, before2, after) && behind(before, before2, after)) {
        sealed = mix(color_at(p - MAX_GAP * step_dir), color_at(p + step_dir), 2.0 / 3.0);
        return true;
    }
    sealed = vec4(0.0);
    return false;
}

void main()
{
    const ivec2 p = ivec2(gl_FragCoord.xy);
    const float d = depth_at(p);
    vec4 sealed;
    if (seal_axis(p, ivec2(1, 0), d, sealed) || seal_axis(p, ivec2(0, 1), d, sealed) ||
        seal_axis(p, ivec2(1, 1), d, sealed) || seal_axis(p, ivec2(1, -1), d, sealed)) {
        out_color = vec4(sealed.rgb, 1.0);
        return;
    }
    out_color = color_at(p);
}
