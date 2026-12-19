/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef R_PUBLIC_H
#define R_PUBLIC_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Mesh arrays remain caller-owned through Sys_Render. Resource image arrays
 * remain immutable until the next successful Sys_SetRenderResources or shutdown.
 * UV (0,0) addresses the top-left RGBA8 texel. Matrix depth is SDL_GPU 0..1. */
/* Counts of vertices, indices, textures, materials, batches, passes and draw states have no fixed bound (ruling
 * 2143). Storage grows with the frame. A texture, viewport or scissor edge has no fixed bound either: the checks only
 * refuse an empty edge, a byte size that overflows size_t and an edge the signed pixel types cannot hold. The GPU
 * backend refuses what its device cannot make. */
#define R_TEXTURE_NONE UINT32_MAX

typedef enum { R_WRAP_REPEAT = 0, R_WRAP_CLAMP = 1, R_WRAP_MIRROR = 2 } R_Wrap;
typedef enum { R_FILTER_NEAREST = 0, R_FILTER_LINEAR = 1 } R_Filter;
typedef enum { R_ALPHA_OPAQUE = 0, R_ALPHA_MASK = 1, R_ALPHA_BLEND = 2 } R_AlphaMode;
typedef enum { R_CULL_NONE = 0, R_CULL_FRONT = 1, R_CULL_BACK = 2 } R_CullMode;
typedef enum {
    R_BLEND_NONE = 0,
    R_BLEND_ALPHA = 1,
    R_BLEND_ADDITIVE = 2,
    R_BLEND_PREMULTIPLIED = 3
} R_BlendMode;
typedef enum { R_ALPHA_COMPARE_NONE = 0, R_ALPHA_COMPARE_THRESHOLD = 1 } R_AlphaCompare;
typedef enum {
    R_COMBINER_MODULATE = 0,
    R_COMBINER_UNTEXTURED = 1,
    R_COMBINER_TEXTURE_ONLY = 2,
    R_COMBINER_DECAL = 3,
    /* A menu or HUD glyph: an intensity image drawn as coverage of the vertex colour, with the clean sampling and the
     * drop shadow the guest's 2D enhance pass gives it. Draw it with R_BLEND_PREMULTIPLIED. */
    R_COMBINER_GLYPH = 4
} R_CombinerMode;
typedef enum {
    R_FOG_LINEAR_DEPTH = 0,
    R_FOG_VERTEX_FACTOR = 1
} R_FogMode;
typedef enum {
    R_CLEAR_NONE = 0,
    R_CLEAR_COLOR = 1u << 0,
    R_CLEAR_DEPTH = 1u << 1,
    R_CLEAR_ALL = R_CLEAR_COLOR | R_CLEAR_DEPTH
} R_ClearFlags;

typedef struct {
    float position[3];
    float color[4];
    float uv[2];
} R_Vertex;
typedef struct {
    uint32_t width;
    uint32_t height;
    const uint8_t *rgba8;
} R_Texture;
typedef struct {
    uint32_t texture_index;
    uint32_t wrap_u;
    uint32_t wrap_v;
    uint32_t filter;
    uint32_t alpha_mode;
    float alpha_cutoff;
} R_Material;
typedef struct {
    uint32_t wrap_u;
    uint32_t wrap_v;
    uint32_t filter;
} R_SamplerState;
typedef struct {
    bool depth_test;
    bool depth_write;
    uint32_t cull_mode;
    uint32_t blend_mode;
    uint32_t alpha_compare;
    float alpha_cutoff;
    uint32_t combiner_mode;
    /* R_COMBINER_GLYPH only: how dark the drop shadow is, 0 to 1. Zero draws no shadow (the black shadow pass of a glyph). */
    float glyph_shadow_strength;
    R_SamplerState sampler;
} R_DrawState;
typedef struct {
    uint32_t first_index;
    uint32_t index_count;
    uint32_t material_index;
    uint32_t draw_state_index;
} R_Batch;
typedef struct R_Mesh {
    const R_Vertex *vertices;
    size_t vertex_count;
    const uint32_t *indices;
    size_t index_count;
    const R_Texture *textures;
    size_t texture_count;
    const R_Material *materials;
    size_t material_count;
    const R_Batch *batches;
    size_t batch_count;
    /* Model space unit normals, one per vertex, for a lit pass. NULL for a mesh that is not lit. */
    const float (*normals)[3];
} R_Mesh;
typedef struct {
    float x;
    float y;
    float width;
    float height;
    float min_depth;
    float max_depth;
    bool enabled;
} R_Viewport;
typedef struct {
    int32_t x;
    int32_t y;
    uint32_t width;
    uint32_t height;
    bool enabled;
} R_Scissor;
typedef struct {
    float matrix[16];
} R_Projection;
typedef struct {
    bool enabled;
    uint32_t mode;
    float color[4];
    float near_plane;
    float far_plane;
} R_FogState;
typedef struct {
    bool enabled;
    float ambient[3];
    float diffuse_color[3];
    float diffuse_direction[3];
} R_LightState;
/* The frame's dynamic point lights and shadow casters. They have no fixed count: the GPU backend reads them from storage
 * buffers. A light is packed the way the lighting shader reads it, three vec4 in a row. Position is in the space the
 * pass's model matrix writes. The world lights come first and the viewmodel lights after them: a pass that is not the
 * weapon pass is lit by the first world_light_count lights, and the weapon pass by all of them. */
typedef struct {
    float position[3];
    float inv_radius; /* one over the sphere radius, at least one unit of radius */
    float color[3];
    float intensity;
    float falloff;    /* the exponent of the linear attenuation, 2 by default */
    float shadow;     /* 1 casts a shadow, plus 2 for a gun flash on the weapon pass */
    float wrap;       /* the diffuse floor */
    float spec_scale; /* weapon pass highlight scale */
} R_PointLight;
typedef struct {
    float position[3];
    float radius;
} R_ShadowCaster;
typedef struct {
    const R_PointLight *lights;
    size_t light_count;
    size_t world_light_count; /* at most light_count */
    const R_ShadowCaster *casters;
    size_t caster_count;
    float camera[3]; /* in the same space, for the weapon pass highlight */
} R_LightSet;

/* How a pass samples a material that asks for the linear filter. Zero is the hardware filter. The three point filter is
 * the N64's: it blends three texels and the texture is sampled by point. Point ignores the request. */
typedef enum {
    R_TEXFILTER_HARDWARE = 0,
    R_TEXFILTER_THREE_POINT = 1,
    R_TEXFILTER_POINT = 2
} R_TextureFilterMode;
typedef struct R_Pass {
    R_Viewport viewport;
    R_Scissor scissor;
    uint32_t clear_flags;
    float clear_color[4];
    float clear_depth;
    R_Projection projection;
    R_FogState fog;
    R_LightState lighting;
    R_Mesh mesh;
    bool has_mesh;
    const R_DrawState *draw_states;
    size_t draw_state_count;
    uint32_t texture_filter; /* R_TextureFilterMode */
    /* A lit pass adds the frame's point lights to its shaded colour, as the interpreter does. It needs mesh.normals and
     * lights. model is the matrix that writes the space the lights are in: the vertex position and normal go through it
     * before the lights see them. weapon_pass shades the first person weapon by all the lights, with its own highlight. */
    bool lit;
    bool weapon_pass;
    float model[16];
    const R_LightSet *lights;
} R_Pass;
typedef struct R_RenderStats {
    uint64_t frame_us;
    uint32_t pass_count;
    uint32_t batch_count;
    uint32_t triangle_count;
    uint64_t texture_bytes;
    uint64_t retired_gbi_commands;
} R_RenderStats;
typedef struct R_CommandList {
    float clear[4];
    float view_projection[16];
    R_Mesh mesh;
    bool has_mesh;
    R_Pass *passes; /* grown by R_SubmitPass, released by R_Free */
    size_t pass_count;
    size_t pass_capacity;
    uint64_t retired_gbi_commands;
} R_CommandList;

#ifdef __cplusplus
extern "C" {
#endif
/* A list starts zeroed. R_Begin resets and does not free: free a list that held passes first. */
void R_Begin(R_CommandList *list, const float clear[4]);
/* Releases the pass array and leaves the list zeroed. Mesh and image arrays stay the caller's. */
void R_Free(R_CommandList *list);
bool R_SetViewProjection(R_CommandList *list, const float matrix[16]);
bool R_SubmitMesh(R_CommandList *list, const R_Mesh *mesh);
void R_PassInit(R_Pass *pass);
R_DrawState R_DrawStateFromMaterial(const R_Material *material);
bool R_SubmitPass(R_CommandList *list, const R_Pass *pass);
bool R_ValidateDrawState(const R_DrawState *state);
bool R_ValidateViewport(const R_Viewport *viewport);
bool R_ValidateScissor(const R_Scissor *scissor);
bool R_ValidateFog(const R_FogState *fog);
bool R_ValidateLight(const R_LightState *light);
bool R_ValidatePass(const R_Pass *pass);
bool R_ValidateMesh(const R_Mesh *mesh);
bool R_Validate(const R_CommandList *list);
void R_ComputeStats(const R_CommandList *list, R_RenderStats *stats);
#ifdef __cplusplus
}
#endif
#endif
