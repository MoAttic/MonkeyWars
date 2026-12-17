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
void main() {
    vec4 tex = texture(color_texture, vertex_uv);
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
