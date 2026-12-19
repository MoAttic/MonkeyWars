/* SPDX-License-Identifier: GPL-3.0-or-later */
#version 450
layout(location = 0) in vec4 vertex_color;
layout(location = 1) in vec2 vertex_uv;
layout(location = 2) in float vertex_depth;
layout(location = 3) in float vertex_fog;
layout(set = 2, binding = 0) uniform sampler2D color_texture;
layout(set = 3, binding = 0, std140) uniform Material {
    vec4 parameters;
    vec4 fog_color;
    vec4 combiner;
} material;
layout(location = 0) out vec4 output_color;
/* The N64's three point filter, as the interpreter has it. The sampler is by point when this runs. */
vec4 three_point_tap(vec2 coord, vec2 off, vec2 size) { return texture(color_texture, coord - off / size); }
vec4 filter3point(vec2 coord) {
    vec2 size = vec2(textureSize(color_texture, 0));
    vec2 offset = fract(coord * size - vec2(0.5));
    offset -= step(1.0, offset.x + offset.y);
    vec4 c0 = three_point_tap(coord, offset, size);
    vec4 c1 = three_point_tap(coord, vec2(offset.x - sign(offset.x), offset.y), size);
    vec4 c2 = three_point_tap(coord, vec2(offset.x, offset.y - sign(offset.y)), size);
    return c0 + abs(offset.x) * (c1 - c0) + abs(offset.y) * (c2 - c0);
}
void main() {
    vec4 tex = material.combiner.y > 0.5 ? filter3point(vertex_uv) : texture(color_texture, vertex_uv);
    vec4 shaded;
    if (material.combiner.x < 0.5) {
        shaded = tex * vertex_color;
    } else if (material.combiner.x < 1.5) {
        shaded = vertex_color;
    } else if (material.combiner.x < 2.5) {
        shaded = vec4(tex.rgb, tex.a * vertex_color.a);
    } else {
        shaded = vec4(mix(vertex_color.rgb, tex.rgb, tex.a), vertex_color.a);
    }
    if (material.parameters.y > 0.5 && shaded.a < material.parameters.x)
        discard;
    if (material.fog_color.a > 0.5) {
        float factor;
        if (material.fog_color.a > 1.5) {
            factor = clamp(vertex_fog, 0.0, 1.0);
        } else {
            float span = max(material.parameters.w - material.parameters.z, 1e-6);
            factor = clamp((vertex_depth - material.parameters.z) / span, 0.0, 1.0);
        }
        shaded.rgb = mix(shaded.rgb, material.fog_color.rgb, factor);
    }
    output_color = shaded;
}
