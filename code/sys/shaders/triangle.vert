/* SPDX-License-Identifier: GPL-3.0-or-later */
#version 450
layout(location = 0) in vec3 position;
layout(location = 1) in vec4 color;
layout(location = 2) in vec2 uv;
layout(set = 1, binding = 0, std140) uniform Camera {
    mat4 view_projection;
    vec4 fog_params;
} camera;
layout(location = 0) out vec4 vertex_color;
layout(location = 1) out vec2 vertex_uv;
layout(location = 2) out float vertex_depth;
layout(location = 3) out float vertex_fog;
void main() {
    vec4 clip = camera.view_projection * vec4(position, 1.0);
    gl_Position = clip;
    vertex_color = color;
    vertex_uv = uv;
    float ndc_depth = clip.w != 0.0 ? clip.z / clip.w : clip.z;
    vertex_depth = ndc_depth;
    if (camera.fog_params.w > 0.5 && camera.fog_params.z > 0.5) {
        /* Vertex factor fog: the vertex alpha is the factor and the surface draws opaque. */
        vertex_fog = clamp(color.a, 0.0, 1.0);
        vertex_color.a = 1.0;
    } else if (camera.fog_params.w > 0.5) {
        float span = max(camera.fog_params.y - camera.fog_params.x, 1e-6);
        vertex_fog = clamp((ndc_depth - camera.fog_params.x) / span, 0.0, 1.0);
    } else {
        vertex_fog = 0.0;
    }
}
