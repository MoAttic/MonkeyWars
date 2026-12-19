/* SPDX-License-Identifier: GPL-3.0-or-later */
#version 450
layout(location = 0) in vec3 position;
layout(location = 1) in vec4 color;
layout(location = 2) in vec2 uv;
layout(set = 1, binding = 0, std140) uniform Camera {
    mat4 view_projection;
    vec4 fog_params;
    mat4 model;      /* the matrix that writes the space the lights are in, for a lit pass */
    vec4 light_info; /* x lit, y and z the low and high 16 bits of this pass's first normal, in floats */
} camera;
/* Model space unit normals, three floats a vertex, for every lit pass of the frame back to back. A float array and
 * not a vec3 array, so a vertex takes twelve bytes and not sixteen. */
layout(set = 0, binding = 0, std430) readonly buffer Normals {
    float data[];
} normals;
layout(location = 0) out vec4 vertex_color;
layout(location = 1) out vec2 vertex_uv;
layout(location = 2) out float vertex_depth;
layout(location = 3) out float vertex_fog;
layout(location = 4) out vec3 vertex_world;
layout(location = 5) out vec3 vertex_normal;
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
    if (camera.light_info.x > 0.5) {
        vec4 world = camera.model * vec4(position, 1.0);
        vertex_world = world.xyz;
        uint at = (uint(camera.light_info.z) * 65536u + uint(camera.light_info.y)) + uint(gl_VertexIndex) * 3u;
        vertex_normal = mat3(camera.model) * vec3(normals.data[at], normals.data[at + 1u], normals.data[at + 2u]);
    } else {
        vertex_world = vec3(0.0);
        vertex_normal = vec3(0.0);
    }
}
