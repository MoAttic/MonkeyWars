/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The mesh vertex stage, one body for every device. The prologue in front of it (prologue_spirv.glsl, prologue_es3.glsl or
 * prologue_es2.glsl) gives the version line and the placement macros. */
RW_VERTEX_IN(0) vec3 position;
RW_VERTEX_IN(1) vec4 color;
RW_VERTEX_IN(2) vec2 uv;
RW_UNIFORM_BLOCK(1, 0) Camera {
    mat4 view_projection;
    vec4 fog_params; /* z 1 for vertex factor fog and 2 for volumetric, w 1 for fog */
    mat4 model;      /* the matrix that writes the space the lights are in, for a lit pass */
    vec4 light_info; /* x lit, y and z the low and high 16 bits of this pass's first normal, in floats */
} camera;
#if RW_SHADER_SPIRV
/* Model space unit normals, three floats a vertex, for every lit pass of the frame back to back. A float array and
 * not a vec3 array, so a vertex takes twelve bytes and not sixteen. */
layout(set = 0, binding = 0, std430) readonly buffer Normals {
    float data[];
} normals;
vec3 normal_of_vertex() {
    uint at = (uint(camera.light_info.z) * 65536u + uint(camera.light_info.y)) + uint(RW_VERTEX_INDEX) * 3u;
    return vec3(normals.data[at], normals.data[at + 1u], normals.data[at + 2u]);
}
#elif RW_SHADER_LIT
/* GLES 3.0 has no storage buffers: the lit pass's normals are a vertex stream. */
RW_VERTEX_IN(3) vec3 normal;
vec3 normal_of_vertex() {
    return normal;
}
#endif
RW_VARYING_OUT(0) vec4 vertex_color;
RW_VARYING_OUT(1) vec2 vertex_uv;
RW_VARYING_OUT(2) vec2 vertex_clip; /* clip z and w. The w of a perspective projection is the view distance. */
RW_VARYING_OUT(3) float vertex_fog;
RW_VARYING_OUT(4) vec3 vertex_world;
RW_VARYING_OUT(5) vec3 vertex_normal;
/* RW_FOG_DEPTH */
void main() {
    vec4 clip = camera.view_projection * vec4(position, 1.0);
    gl_Position = RW_CLIP(clip);
    vertex_color = color;
    vertex_uv = uv;
    vertex_clip = fog_clip(clip);
    bool volumetric = camera.fog_params.w > 0.5 && camera.fog_params.z > 1.5;
    if (camera.fog_params.w > 0.5 && camera.fog_params.z > 0.5 && !volumetric) {
        /* Vertex factor fog: the vertex alpha is the factor and the surface draws opaque. */
        vertex_fog = clamp(color.a, 0.0, 1.0);
        vertex_color.a = 1.0;
    } else {
        vertex_fog = 0.0;
    }
    if (camera.light_info.x > 0.5 || volumetric) {
        vec4 world = camera.model * vec4(position, 1.0);
        vertex_world = world.xyz;
#if RW_SHADER_LIT
        vertex_normal = camera.light_info.x > 0.5 ? mat3(camera.model) * normal_of_vertex() : vec3(0.0);
#else
        vertex_normal = vec3(0.0);
#endif
    } else {
        vertex_world = vec3(0.0);
        vertex_normal = vec3(0.0);
    }
}
