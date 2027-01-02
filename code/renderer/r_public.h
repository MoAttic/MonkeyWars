/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef R_PUBLIC_H
#define R_PUBLIC_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "motech/light_reach.h"
#include "motech/scene.h"
#include "motech/shadow.h"

/* Mesh arrays remain caller-owned through Sys_Render. Resource image arrays
 * remain immutable until the next successful Sys_SetRenderResources or shutdown.
 * UV (0,0) addresses the top-left RGBA8 texel. Matrix depth is SDL_GPU 0..1. */
/* Counts of vertices, indices, textures, materials, batches, passes and draw states have no fixed bound. Storage grows with the frame. A texture, viewport or scissor edge has no fixed bound either: the checks only
 * refuse an empty edge, a byte size that overflows size_t and an edge the signed pixel types cannot hold. The GPU
 * backend refuses what its device cannot make. */
#define R_TEXTURE_NONE UINT32_MAX

typedef enum { R_WRAP_REPEAT = 0, R_WRAP_CLAMP = 1, R_WRAP_MIRROR = 2 } R_Wrap;
/* LINEAR takes the texture filter the player chose. PICTURE is for a whole 2D picture: the cartridge draws it texel for
 * pixel, where the three point filter shows nothing, but scaled up it draws diagonal lines through the lettering. So
 * PICTURE stays bilinear under the three point setting and takes the point setting like any other. */
typedef enum { R_FILTER_NEAREST = 0, R_FILTER_LINEAR = 1, R_FILTER_PICTURE = 2 } R_Filter;
typedef enum { R_ALPHA_OPAQUE = 0, R_ALPHA_MASK = 1, R_ALPHA_BLEND = 2 } R_AlphaMode;
typedef enum { R_CULL_NONE = 0, R_CULL_FRONT = 1, R_CULL_BACK = 2 } R_CullMode;
typedef enum {
    R_BLEND_NONE = 0,
    R_BLEND_ALPHA = 1,
    R_BLEND_ADDITIVE = 2,
    R_BLEND_PREMULTIPLIED = 3,
    /* Destination colour times source colour: a lightmap or shadow filter. */
    R_BLEND_MULTIPLY = 4,
    /* Destination colour times source colour, twice over: the 2x modulate of an overbright lightmap. */
    R_BLEND_MODULATE2X = 5,
    /* One minus destination colour times source, plus destination: a screen blend for glow. */
    R_BLEND_SCREEN = 6
} R_BlendMode;
/* THRESHOLD keeps a texel whose alpha is at or above the cutoff. LESS keeps one below it. DITHER keeps a texel whose
 * alpha is at or above a fixed per pixel noise, the original's noise alpha compare, and ignores the cutoff. */
typedef enum {
    R_ALPHA_COMPARE_NONE = 0,
    R_ALPHA_COMPARE_THRESHOLD = 1,
    R_ALPHA_COMPARE_LESS = 2,
    R_ALPHA_COMPARE_DITHER = 3
} R_AlphaCompare;
typedef enum {
    R_COMBINER_MODULATE = 0,
    R_COMBINER_UNTEXTURED = 1,
    R_COMBINER_TEXTURE_ONLY = 2,
    R_COMBINER_DECAL = 3,
    /* A menu or HUD glyph: an intensity image drawn as coverage of the vertex colour, with the clean sampling and the
     * drop shadow the guest's 2D enhance pass gives it. Draw it with R_BLEND_PREMULTIPLIED. */
    R_COMBINER_GLYPH = 4,
    /* The original style programmable combiner: per cycle and per channel (colour, alpha) the result is
     * (A - B) * C + D over the inputs below, clamped to 0..1. R_DrawState.combine holds the selectors. */
    R_COMBINER_GUEST = 5,
    /* The composite pass alone: the world picture with its edges smoothed along their own direction (FXAA). */
    R_COMBINER_FXAA = 6
} R_CombinerMode;
/* The inputs of a combiner slot. In a colour slot the *_ALPHA inputs read the alpha as a grey. In an alpha slot a
 * colour input reads its alpha. COMBINED is the first cycle's result, and zero in the first cycle. */
typedef enum {
    R_CI_COMBINED = 0,
    R_CI_TEXEL = 1,
    R_CI_PRIM = 2,
    R_CI_SHADE = 3,
    R_CI_ENV = 4,
    R_CI_ONE = 5,
    R_CI_ZERO = 6,
    R_CI_TEXEL_ALPHA = 7,
    R_CI_SHADE_ALPHA = 8,
    R_CI_PRIM_ALPHA = 9,
    R_CI_ENV_ALPHA = 10,
    R_CI_COMBINED_ALPHA = 11,
    R_CI_COUNT = 12
} R_CombinerInput;
/* The index of a combiner selector in R_DrawState.combine: the cycle (0 or 1), the channel (0 colour, 1 alpha) and the
 * slot (0 A, 1 B, 2 C, 3 D). */
#define R_COMBINE_SLOT(cycle, channel, slot) ((cycle) * 8u + (channel) * 4u + (slot))
enum { R_COMBINE_SLOTS = 16 };
/* How fog meets the surface. COLOR mixes the surface toward the fog colour. TO_BLACK scales the surface by one minus
 * the factor, which an additive or multiply surface needs so it fades and does not glow. ALPHA scales the alpha by one
 * minus the factor and leaves the colour, for a blended surface that should fade out. */
typedef enum { R_FOG_MIX_COLOR = 0, R_FOG_MIX_TO_BLACK = 1, R_FOG_MIX_ALPHA = 2 } R_FogMix;
/* LINEAR_DEPTH is the cartridge's distance fog. VERTEX_FACTOR takes the factor from the vertex alpha. ENHANCED is the
 * range-matched softened haze over the same authentic near and far bounds. Only R_FogResolve makes an enhanced state. */
typedef enum {
    R_FOG_LINEAR_DEPTH = 0,
    R_FOG_VERTEX_FACTOR = 1,
    R_FOG_ENHANCED = 2
} R_FogMode;
/* The r_fog setting: Off draws no distance fog, Linear the original fog, Enhanced the range-matched softened haze. */
enum { R_FOG_LEVEL_OFF = 0, R_FOG_LEVEL_LINEAR = 1, R_FOG_LEVEL_ENHANCED = 2 };
typedef enum {
    R_CLEAR_NONE = 0,
    R_CLEAR_COLOR = 1u << 0u,
    R_CLEAR_DEPTH = 1u << 1u,
    R_CLEAR_ALL = (1u << 0u) | (1u << 1u) /* colour and depth */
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
    /* Names these pixels for good: a set that holds the same serial at the same place holds the same texture. 0 for pixels
     * that have none, which upload with every set. */
    uint64_t serial;
} R_Texture;
typedef struct {
    uint32_t texture_index;
    uint32_t wrap_u;
    uint32_t wrap_v;
    uint32_t filter;
    uint32_t alpha_mode;
    float alpha_cutoff;
    /* The texture of the normal map, counted from 1 so that zero is a surface with none. It is read with the coordinates and
     * the wrap of the image, by a lit pass only. */
    uint32_t normal_map;
    /* The two images after texture_index in an animation that fades each image into the next, and their normal maps, counted
     * from 1. All zero for a surface that shows one image. The list holds the time of the picture (clock_passed), so the same
     * material shows every picture of a frame (R_MaterialShown). A fade has a normal map on all three images or on none. */
    uint32_t later_texture[2];
    uint32_t later_normal[2];
    float clock_place; /* how far the clock the frame was built with stands into texture_index, -R_PLAY_RATE_MAX to 1. It is
                        * below 0 for an animation that starts after that clock */
    float clock_rate;  /* images a game frame, 0 to R_PLAY_RATE_MAX */
} R_Material;
/* The most images an animation that fades may run through in one game frame. */
#define R_PLAY_RATE_MAX 2.0f
/* The images an animation with a clock of its own shows until the next frame is built. The caller names them, so it alone
 * knows how the animation goes on: around, back, or holding its last image. A rate of 0 is a draw that plays none. */
typedef struct R_ImagePlay {
    uint32_t images[3]; /* one after the other: numbers of the images of a material for a model, else registered textures */
    float place;        /* where the clock the frame was built with stands from images[0], as clock_place */
    float rate;         /* images a game frame, as clock_rate */
} R_ImagePlay;
/* What one picture shows of a material: an image, the one it fades into and how much of that one shows, 0 to 1. The normal
 * maps count from 1 as in R_Material. */
typedef struct {
    uint32_t texture, next_texture;
    uint32_t normal_map, next_normal;
    float share;
} R_MaterialImages;
typedef struct {
    uint32_t wrap_u;
    uint32_t wrap_v;
    uint32_t filter;
} R_SamplerState;
typedef struct {
    uint32_t cull_mode;
    uint32_t blend_mode;
    uint32_t alpha_compare;
    float alpha_cutoff;
    uint32_t combiner_mode;
    /* R_COMBINER_GLYPH only: how dark the drop shadow is, 0 to 1. Zero draws no shadow (the black shadow pass of a glyph). */
    float glyph_shadow_strength;
    /* Original tile shift, 0 to 15, as the guest tile holds it: 1 to 10 shifts the texture coordinate right (a coarser
     * tile), 11 to 15 shifts it left by 16 minus the value, and 0 leaves it. Applied before wrap, mirror and clamp. */
    uint32_t tile_shift_s;
    uint32_t tile_shift_t;
    float tint_amount;
    /* How far before the solid surfaces of the scene the alpha of the draw starts to fall, in world units: it is whole there and
     * zero where the draw touches them. 0 fades nothing, and so does a projection without a perspective. */
    float soft;
    R_SamplerState sampler;
    /* A constant tint after the combiner and before the blend: rgb = mix(rgb, tint_color, tint_amount). The amount is 0
     * to 1 and zero leaves the colour. It has no depth or resolution term, and the alpha is untouched. */
    float tint_color[3];
    /* R_COMBINER_GUEST only. */
    float prim_color[4];
    float env_color[4];
    uint32_t combine[R_COMBINE_SLOTS]; /* R_CombinerInput per R_COMBINE_SLOT */
    bool depth_test;
    bool depth_write;
    bool two_cycle;                    /* run the second cycle too, which reads the first as COMBINED */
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
    /* Not 0 for a range of a mesh the device keeps (R_WorldMeshCreate). vertices, indices and normals are then NULL,
     * vertex_count is that of the whole mesh, index_count is that of the range, which starts at first_index, and the
     * batches count from the start of the range. Such a pass has the identity as its model and joins no other. box is then
     * around the range, and faces around the flat unit normals of its triangles on the side that they are lit on, both
     * measured once for all views. */
    uint32_t world_mesh;
    uint32_t first_index;
    MoTechLightBox box, faces;
} R_Mesh;
/* A run of vertices of a kept mesh. */
typedef struct R_VertexRange {
    uint32_t first, count;
} R_VertexRange;
/* A kept mesh as a device takes it. The arrays stand until R_WorldMeshDestroy and only the colours in the recoloured
 * ranges change, each change raising colors. A device uploads the positions, uvs, indices and normals once and the
 * colours of the recoloured ranges again when colors differs from what it holds. */
typedef struct R_WorldData {
    uint32_t id;
    const R_Vertex *vertices;
    const float (*normals)[3];
    const uint32_t *indices;
    size_t vertex_count, index_count;
    uint64_t colors;
    const R_VertexRange *recolored;
    size_t recolored_count;
} R_WorldData;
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
    uint32_t mix; /* R_FogMix */
} R_FogState;
typedef struct {
    bool enabled;
    float ambient[3];
    float diffuse_color[3];
    float diffuse_direction[3];
    /* The grey of a second light, which stands behind what it lights, 0 for none, and the way to it. The shader draws it on the
     * outline of a preview. It is in no vertex colour: the light above fills those at the shoulders and leaves it no room. */
    float rim;
    float rim_direction[3];
} R_LightState;
/* The frame's lights and the shadow tiles that shade them, as MoTech's light_surface.glsl reads them (motech/shadow.h).
 * They have no fixed count: the GPU backend reads them from storage buffers. Positions are in the space the pass's model
 * matrix writes. The world lights come first and the viewmodel lights after them: a pass that is not the weapon pass is
 * lit by the first world_light_count lights, and the weapon pass by all of them. */
enum { R_LEVEL_LIGHTS = 68 }; /* room for the two suns and 64 lamps of a profile, in whole vec4 */
typedef struct {
    const MoTechLightRow *lights;
    size_t light_count;
    size_t world_light_count; /* at most light_count */
    /* One tile holds one light and one body. The device draws the passes whose shadow_caster is the tile's caster into
     * the square of the atlas that the tile names. */
    const MoTechShadowTile *tiles;
    size_t tile_count;
    uint32_t atlas_side; /* in pixels, 0 without a tile */
    float camera[3];     /* in the same space, for highlights and outlines */
    /* The first rig_count lights are the level's own. With rig_on they light a pass that has rig set, in place of its baked
     * shade, and every other pass skips them. A level in its original light has none, and no body shades it. */
    size_t rig_count;
    /* The room_count lights after them are lamps whose light the baked walls hold already. They light bodies, and where a body
     * stands in the way of one, its shadow takes that lamp's light off a wall again. In a level with a light profile the last
     * of them gives no light. It stands for all light on a body that has no tile of its own, and the strength of its tiles is
     * the share that this light has of the whole, weighed by what such a shadow takes (R_REST_PLATFORM). */
    size_t room_count;
    /* The preview_count rows after all lights shine on nothing. Each names the tile of one menu preview, which holds the light
     * of the preview's own light state off the preview itself. */
    size_t preview_count;
    /* Behind them lie the outlines of the menu previews with a light behind them, R_OUTLINE_ROWS rows each (r_outline.h). */
    size_t outline_count;
    float rig_sky[3];    /* light on a surface that faces up */
    float rig_ground[3]; /* light on a surface that faces down */
    float rig_shadow_tint[3];
    float rig_rim[3];
    float rig_rim_direction[3];
    float rig_ceiling; /* the brightest a lit surface shows */
    bool rig_on;
    bool rig_bump; /* perturb the normal from the texture's brightness */
    /* The R_SHADOW_* tier (r_lights.h), which sets how many texels a shadow edge reads. */
    uint32_t shadow_quality;
    bool soft; /* a shadow edge reads four texels on the Low tier too */
    /* A level with a light profile adds its light as linear light, scaled by the exposure. Its walls take the baked light
     * and the visibility of each level light from two textures of the frame's table. */
    bool linear;
    float exposure;
    float bake_scale;                     /* light = bake_scale * stored * stored */
    uint32_t bake_light, bake_visibility; /* texture indices, read only for a baked pass */
    float channels[R_LEVEL_LIGHTS];       /* the visibility channel of each level light, 0 to 3 */
    float weapon_lift; /* how much more light of shots the weapon in the hand shows, while a light shines on it alone */
} R_LightSet;
/* What the shadow of the last light of a level with a light profile takes of the light on a wall at most: R_REST_PLATFORM under a
 * tile of full strength, as SHADOW_REST in code/sys/shaders/triangle.frag has it, and R_REST_BODY under a fighter or an item. A
 * platform keeps the light off all the floor under it, and a body only off the spot it stands on. */
static constexpr float R_REST_PLATFORM = 0.65f, R_REST_BODY = 0.45f;
/* The rows of one outline: one that places it, and 64 by 64 cells of one float. */
enum { R_OUTLINE_ROWS = 257 };
/* Gives how many rows lights holds: the lights, the rows of the previews and their outlines. */
static inline size_t R_LightRows(const R_LightSet *set) {
    return set->light_count + set->preview_count + set->outline_count * R_OUTLINE_ROWS;
}

/* What reaches a body of a level with a light profile: the weak light from +x, -x, +y, -y, +z and -z, and the share of each
 * level light that no wall holds off. */
typedef struct {
    float air[6][4];
    float share[R_LEVEL_LIGHTS];
    float level; /* what the body takes of all that light, 1 for a fighter */
} R_BodyLight;

/* How a pass samples a material that asks for the linear filter. Zero is the hardware filter. The three point filter is
 * the original's: it blends three texels and the texture is sampled by point. Point ignores the request. */
typedef enum {
    R_TEXFILTER_HARDWARE = 0,
    R_TEXFILTER_THREE_POINT = 1,
    R_TEXFILTER_POINT = 2
} R_TextureFilterMode;
/* How much of a pass was validated before and did not change since, so it is not walked again. */
typedef enum {
    R_CHECKED_NONE = 0,
    R_CHECKED_MESH = 1, /* the values of the vertices, normals and indices */
    R_CHECKED_ALL = 2   /* and the draw states, the materials and the batches */
} R_Checked;
typedef struct R_Pass {
    const R_DrawState *draw_states;
    size_t draw_state_count;
    const R_LightSet *lights;
    /* The light around a body, for a rig pass of a linear light set that is not baked. */
    const R_BodyLight *body_light;
    R_Mesh mesh;
    uint32_t clear_flags;
    float clear_depth;
    uint32_t texture_filter; /* R_TextureFilterMode */
    /* The player view the pass is seen through, counted from 1, or 0 for a pass of no player. The late turn of a player
     * (R_FrameLatch) turns the passes of that view alone. */
    uint32_t view;
    /* The body this pass draws a part of, which the shadow tiles name, or 0 for a pass that casts no shadow. */
    uint32_t shadow_caster;
    /* The row of the light set, counted from 1, whose tile holds the light of lighting off this pass, or 0. The vertex colours
     * hold that light already. Only a lit pass of a preview may set it. */
    uint32_t own_shadow;
    /* The outline of the light set, counted from 1, that says where the background beside this pass is open, so the light behind
     * in lighting shows there alone. A lit pass with a rim names one, and any other pass has 0. */
    uint32_t outline;
    /* The lights that this body fired itself, of which it takes R_SHOT_SELF_SHARE: bit n for the light n after the rig_count and
     * room_count lights of the set. Only a lit pass may set it. */
    uint32_t own_shots;
    /* How many textures the table held when the materials were checked against it, or 0. Set beside R_CHECKED_ALL. A name that
     * was inside a table is inside every longer one. */
    uint32_t checked_textures;
    /* How far the eye turned to the right and up since the frame before, in radians, by what turns it in ticks alone. A picture
     * between two frames looks that much of the way. Zero for a pass of something held to the camera. */
    float turn[2];
    /* How far the eye moved since the frame before against what the pass shows, in the space of the vertices. The pass is
     * built at the newest eye, and a picture between two frames stands that much of the way (R_FramePhaseSet). Zero for a pass
     * whose place on screen does not follow a moving eye. */
    float step[3];
    /* The eye that a preview with a rim in lighting is seen from, in the space model writes. The camera of the light set stands
     * in the level. Only a lit pass has that rim, and without one nothing reads the eye. */
    float eye[3];
    float clear_color[4];
    R_Scissor scissor;
    R_Viewport viewport;
    R_FogState fog;
    R_LightState lighting;
    R_Projection projection;
    float model[16];
    bool has_mesh;
    /* A lit pass adds the frame's point lights to its shaded colour, as the interpreter does. It needs mesh.normals and
     * lights. model is the matrix that writes the space the lights are in: the vertex position and normal go through it
     * before the lights see them. weapon_pass shades the first person weapon by all the lights, with its own highlight. */
    bool lit;
    bool weapon_pass;
    /* A pass of something held to the camera, lit or not: the late turn of a picture leaves it where it is on screen. */
    bool held;
    /* A lit pass of a body that moves, which takes the level's rim light on its outline. */
    bool body;
    /* A pass of the level's world under the light set's rig. Only a lit pass may set it. */
    bool rig;
    /* A rig pass of an item to pick up: it never falls under a floor of light and shows an outline, both in the tint of the
     * light around it, so it reads in a dark corner. */
    bool pickup;
    /* The pass's normals point into its faces, as a mirrored placement turns a flat face normal: the rig reads them
     * turned back. The dynamic lights read them as they are. */
    bool rig_inward;
    /* A rig pass whose surface is self lit, its colour has no shade term: it takes the rig's atmosphere and none of its
     * light or shadow, so it glows as bright as without the rig. */
    bool self_lit;
    /* The vertex colours hold the shade of lighting, or paint that shows as if under it, and no light of the level. The
     * normal map of a material then scales the colour by what lighting gives the mapped normal over what it gives the plain
     * one, so a flat texel keeps its colour. Only a lit pass may set it. */
    bool relief;
    /* A pass of the menu's 3D previews: the frame draws it over the 2D draws and not under them. */
    bool overlay;
    /* A pass that stands in the left steel door of a menu page. Each picture moves it by R_FrameSlideSet. */
    bool slides;
    /* A pass of the HUD, a menu or a menu's preview: under a fixed render resolution it is drawn at the target's size. */
    bool ui;
    /* The quad that lays the world picture of a list with a world size over the target. Set by r_composite.c alone. */
    bool composite;
    /* The vertices move between two pictures of one frame (R_ModelsPose). The pass joins no other, so a picture finds them
     * where the pass was recorded and nothing else is copied again. */
    bool moves;
    uint8_t checked; /* R_Checked. Whoever sets it owns the arrays and changes none of them while the pass
                      * lives, but for R_ModelsPose, which moves vertices between two checked poses. */
    /* A wall with baked light: red and green of its vertex colour hold its place in the images of the light set. */
    bool baked;
} R_Pass;
typedef struct R_RenderStats {
    uint64_t frame_us;
    uint32_t pass_count;
    uint32_t batch_count;
    uint32_t triangle_count;
    uint64_t texture_bytes;
    uint64_t retired_gbi_commands;
    /* Since the device opened, not of one frame: the frames drawn, the scene textures and the pipelines made, and the bytes
     * of the scene textures held now with their mip levels. */
    uint64_t frames_drawn, textures_made, pipelines_made, held_texture_bytes;
} R_RenderStats;
typedef struct R_CommandList {
    float clear[4];
    R_Pass *passes; /* grown by R_SubmitPass, released by R_Free */
    size_t pass_count;
    size_t pass_capacity;
    uint64_t retired_gbi_commands;
    /* Both nonzero: the passes before the composite pass are drawn at this size in a world target of their own, and the
     * composite pass and those after it in the target. Both zero: every pass is drawn in the target. */
    uint32_t world_width, world_height;
    /* The game frames, 0 to 2, from the clock the passes were built with to this picture. Fading images move by it. */
    float clock_passed;
} R_CommandList;

#ifdef __cplusplus
extern "C" {
#endif
/* A list starts zeroed. R_Begin resets and does not free: free a list that held passes first. */
void R_Begin(R_CommandList *list, const float clear[4]);
/* Like R_Begin, for a list that was zeroed or used before (never an uninitialized one): it empties the list and keeps its
 * pass array, so a steady frame allocates nothing. R_Free releases the array. */
void R_BeginKeep(R_CommandList *list, const float clear[4]);
/* Releases the pass array and leaves the list zeroed. Mesh and image arrays stay the caller's. */
void R_Free(R_CommandList *list);
void R_PassInit(R_Pass *pass);
R_DrawState R_DrawStateFromMaterial(const R_Material *material);
/* Gives what a picture shows of a material, clock_passed game frames (R_CommandList) after the clock of its frame. A material
 * with one image shows it whole, next to itself with no share. */
R_MaterialImages R_MaterialShown(const R_Material *material, float clock_passed);
/* True for a play whose place and rate a material can hold. The images are not looked at. */
bool R_ImagePlayOk(const R_ImagePlay *play);
/* Makes a material without normal maps fade through the textures of a play that R_ImagePlayOk accepts and that has a rate. */
void R_MaterialPlay(R_Material *material, const R_ImagePlay *play);
/* Gives the one image a shadow is cast through, where no two can mix: the image that shows the most. */
uint32_t R_MaterialCaster(const R_Material *material, float clock_passed);
/* Validates a pass but for what its checked mark covers and adds it to the list. A pass joined into the list's own arrays is
 * R_CHECKED_ALL, so R_Validate walks none of them again. A pass on its caller's arrays keeps the mark the caller gave it, and
 * R_Validate checks again what that mark leaves open. */
bool R_SubmitPass(R_CommandList *list, const R_Pass *pass);
bool R_ValidateDrawState(const R_DrawState *state);
bool R_ValidateViewport(const R_Viewport *viewport);
bool R_ValidateScissor(const R_Scissor *scissor);
bool R_ValidateFog(const R_FogState *fog);
/* Sets the fog level, one of R_FOG_LEVEL_*. A value outside them is refused and leaves the level as it was. The
 * level starts Off. */
bool R_FogSetLevel(int level);
int R_FogGetLevel(void);
/* The fog a pass draws with, for a fog a draw submitted. Off disables it, whatever the draw asked. On keeps the
 * cartridge fog. Volumetric turns linear distance fog into the smooth atmosphere with the same colour and mix. Only
 * the fog changes, so a screen or underwater tint, which is not fog, stays whole. */
R_FogState R_FogResolve(const R_FogState *submitted);
bool R_ValidateLight(const R_LightState *light);
/* Multiplies the rgb of a vertex colour by the light's ambient plus diffuse term for a normal in the space of
 * diffuse_direction, which points at the light. A normal of zero length gets the ambient term alone. The rim is no part of it. */
void R_LightShadeVertex(const R_LightState *light, const float normal[3], float color[4]);
bool R_ValidatePass(const R_Pass *pass);
/* Validates what the pass's checked mark leaves open and marks it R_CHECKED_ALL. table_known says that the caller validated
 * the texture table of the pass's mesh before, so no pass of a frame walks it but the first. last is a pass that this marked
 * before, whose view, fog and light are not checked again where the pass holds the same bytes, nor the light set that both
 * name, or NULL. */
bool R_CheckPass(R_Pass *pass, bool table_known, const R_Pass *last);
bool R_ValidateMesh(const R_Mesh *mesh);
/* The kept meshes. Create, recolour and destroy run while no device draws (R_SmpDrain). An id is never 0 and never
 * used twice. Create and recolour answer a MoTechStatus. A mesh has finite values and a triangle list that stays
 * inside its vertices. Recolour takes four floats a vertex. Destroy ignores an id that names nothing. */
int R_WorldMeshCreate(const MoTechSceneVertex *vertices, size_t vertex_count, const uint32_t *indices, size_t index_count,
                      uint32_t *out);
int R_WorldMeshRecolor(uint32_t id, uint32_t first_vertex, const float *rgba, uint32_t count);
void R_WorldMeshDestroy(uint32_t id);
/* The mesh of an id, or NULL. */
const R_WorldData *R_WorldMeshFind(uint32_t id);
/* Copies a pass to out and, for a pass of a kept mesh, points out at the mesh's arrays, with indices at the start of
 * its range and normals for a lit pass alone, so that what reads a mesh on the CPU reads it. False for a kept mesh that
 * is gone or a range outside it. out may be the pass. */
bool R_PassResolve(const R_Pass *pass, R_Pass *out);
/* The same for a list: out is the list, with its passes resolved into scratch, which grows as needed and the caller
 * frees, when one of them names a kept mesh. False when a kept mesh cannot be resolved or memory ran out. */
bool R_ListResolve(const R_CommandList *list, R_CommandList *out, R_Pass **scratch, size_t *capacity);
bool R_Validate(const R_CommandList *list);
void R_ComputeStats(const R_CommandList *list, R_RenderStats *stats);
#ifdef __cplusplus
}
#endif
#endif
