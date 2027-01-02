/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef R_DRAW_H
#define R_DRAW_H
#include "r_public.h"
#ifdef __cplusplus
extern "C" {
#endif

/* The native submission API. The game registers textures and materials once, then submits draws that the renderer
 * places in the frame in order with the guest's own draws. Nothing here has a fixed count: storage grows with use.
 * Handles stay valid until R_RegistryClear, but for a texture its owner releases. */

typedef uint32_t R_TextureHandle;
typedef uint32_t R_MaterialHandle;
#define R_MATERIAL_NONE UINT32_MAX

/* Registers RGBA8 texels (row 0 on top) and returns a handle. The texels are copied. The same content registers once:
 * a second call with equal size and bytes returns the first handle, found by a 64 bit content hash and confirmed
 * byte for byte. R_TEXTURE_NONE on a bad size or when memory ran out. Thread safe. */
R_TextureHandle R_RegisterTexture(uint32_t width, uint32_t height, const uint8_t *rgba8);
/* Gives back one registration of a texture. After the last one the registry lets its texels go and the next new texture takes
 * its place, so its handle is dead. A material stays and names the place, so whoever draws with a material holds a
 * registration of its texture or registers the material again first. The table of an R_Build that names the texels still holds them.
 * Call it on the thread that builds the frames, where no recorded pass holds the texture. A handle that names no texture does
 * nothing. */
void R_ReleaseTexture(R_TextureHandle texture);
/* Whether this renderer keeps what R_RegisterTexture takes. A host that shows nothing answers false, and a caller then
 * reads no picture for it ahead of time. */
bool R_TexturesKept(void);
/* The registered image. The pointer and its texels stay stable until the last registration is given back or R_RegistryClear.
 * NULL for a bad handle. */
const R_Texture *R_TextureFromHandle(R_TextureHandle texture);
/* True when every one of count handles names a registered image. */
bool R_TexturesHeld(const R_TextureHandle *handles, size_t count);

/* A material is a texture and the draw state that shades it: combiner, blend, alpha compare, cull, depth and sampler
 * (filter and wrap). Equal definitions register once. */
typedef struct {
    R_TextureHandle texture; /* R_TEXTURE_NONE draws untextured */
    R_DrawState state;
} R_MaterialSpec;
/* R_DrawState defaults for a material: depth tested and written, no cull, opaque, modulate. */
R_MaterialSpec R_MaterialDefault(R_TextureHandle texture);
R_MaterialHandle R_RegisterMaterial(const R_MaterialSpec *def);
bool R_MaterialFromHandle(R_MaterialHandle material, R_MaterialSpec *out);

/* True when two draw states set the pipeline and the shader alike, compared field by field so padding never matters. */
bool R_DrawStateEqual(const R_DrawState *a, const R_DrawState *b);

/* R_SubmitPass joins a pass into the last pass of the list when both draw with the same camera, viewport, scissor, fog,
 * lighting set, texture table, filter and depth use, and the new one clears nothing. The order of the triangles is kept,
 * and neighbouring batches with one texture and draw state become one. The list then holds its own copy of the joined
 * arrays until it is emptied or freed. A submitted pass must not point into the list itself.
 *
 * A mark is the state of a list's end, so a caller that submits several passes can take all of them back. It holds for
 * a rewind past passes submitted after it. */
typedef struct {
    size_t pass_count;
    size_t joined; /* joined passes the list held */
    bool owned;    /* the last pass already drew from the list's own arrays */
    R_Pass last;
    R_Batch batch; /* the last batch of the last pass, which a later pass may lengthen */
} R_ListMark;
R_ListMark R_ListMarkGet(const R_CommandList *list);
void R_ListRewind(R_CommandList *list, const R_ListMark *mark);

/* Makes one batch of the batches of each joined pass that have one texture and draw state and come in any order: opaque
 * ones that test and write depth. No batch moves past one of another sort. Two surfaces at exactly one depth keep the
 * first drawn only within one kind. Call it once the list holds all its passes. False when memory ran out, with the list
 * drawing what it drew before. */
bool R_ListGroupBatches(R_CommandList *list);

/* Turns each fill at the start of a list into its clear colour: one rectangle in one solid colour, with no image and no fog,
 * over the whole target of width by height pixels. Only clears and other such fills may stand before it. The picture stays the
 * same, and no pixel is painted that the next surface covers again. Call it once the list holds all its passes. */
void R_ListFoldFills(R_CommandList *list, uint32_t width, uint32_t height);

/* Drops every texture and material. Handles from before are dead. For shutdown and tests. */
void R_RegistryClear(void);
/* A number that moves whenever a texture is added or released or the registry is cleared. */
uint64_t R_RegistryGeneration(void);
/* A number that moves only when the registry is cleared. */
uint64_t R_RegistryEpoch(void);
/* The places of the texture table, the empty ones of released textures too. */
size_t R_RegistryTextureCount(void);
size_t R_RegistryMaterialCount(void);
/* The bytes of texels the process holds for textures: those of the registry and those only the table of an R_Build still
 * holds. */
size_t R_RegistryTexelBytes(void);
/* The registrations of a texture not given back, 0 for an empty place or a bad handle. */
uint64_t R_TextureUses(R_TextureHandle texture);

/* One factor of a draw's model or projection matrix that the engine moves between simulation ticks (code/renderer/r_interp.h):
 * the matrix the previous tick and the current tick published, in the guest's row major layout, and its interpolation kind
 * (R_InterpKind). A matrix the game builds from several loaded and multiplied matrices is the product of its factors, so
 * the draw keeps each factor and the picture at alpha multiplies the factors evaluated at alpha, never the blend of the
 * products. An untracked factor has prev equal to curr and moved false. */
typedef struct {
    float prev[16];
    float curr[16];
    uint32_t kind;
    uint8_t moved;
    uint8_t snapped;
} R_InterpFactor;

/* One mesh draw, borrowed by the caller until it is submitted. Matrices are column major (OpenGL). Clip depth is what
 * the interpreter's own draws write, so native and guest draws depth test against each other in the guest surface.
 * Positions run model, view, projection. Lighting and fog use the model space result. */
typedef struct {
    float model[16];
    float view[16];
    float projection[16];
    /* When set the interpreter draws with its own current model view and projection, the ones the guest list
     * loaded before the draw's tag, and the three matrices above are ignored. For a draw that sits inside a guest
     * view, such as the sky fan, which loads only its model view and keeps the camera projection. */
    bool use_guest_matrices;
    uint8_t pad_use_guest_matrices[sizeof(void *) - sizeof(bool)]; /* this and the other pad_ fields name alignment gaps */
    const R_Vertex *vertices;
    size_t vertex_count;
    /* Optional model space normals, one per vertex. Needed only when lit. */
    const float (*normals)[3];
    const uint32_t *indices; /* triangle list */
    size_t index_count;
    R_MaterialHandle material;
    /* Fog. Linear depth mode measures encoded depth 0..1 (clip depth * 0.5 + 0.5). Vertex factor mode takes the
     * vertex colour alpha as the factor and draws alpha 1. */
    R_FogState fog;
    /* Applies the frame's dynamic point lights (r_lights.c) to the shaded colour, as the interpreter does. The
     * lights are in the space the model matrix writes. Needs normals. */
    bool lit;
    /* A vertex coloured world draw (the arena's walls and floors: baked colours, F3DEX2 lighting off, so no normals).
     * When the frame has lights, the build derives area weighted face normals from the triangles and lights the draw
     * like a lit one, so lava glow, weapon flashes and inferred fixtures fall on the world and not on actors alone. The
     * baked colour stays as it is and the dynamic light adds to it. Ignored when lit is set. */
    bool world_lit;
    /* A lit draw of the first person weapon: it is shaded by every light, with its own highlight. */
    bool weapon_pass;
    /* A lit draw of a boned body, whose dynamic light rolls off (R_Pass body). */
    bool body;
    /* A draw between the first person weapon's begin and end tags, lit or not. A weapon draw keeps its place at the
     * right hand edge of the picture on any surface shape (R_WeaponAnchor) instead of sliding toward the middle. */
    bool weapon;
    /* A depth clear marker, not a mesh: the next draw's pass clears the depth buffer and keeps the colour (the game filled
     * the depth image mid frame, before the first person weapon or the next split screen panel). Every other field is
     * ignored. A marker with no draw after it clears nothing. Make one with R_DrawDepthClear. */
    bool depth_clear;
    uint8_t pad_depth_clear[3];
    /* Viewport and scissor in a design space of ref_width x ref_height with the origin at the top left, scaled to the
     * target surface at draw time. With ref_width 0 they are in surface pixels. A disabled viewport covers the
     * whole surface. */
    float ref_width;
    float ref_height;
    R_Viewport viewport;
    R_Scissor scissor;
    /* The draw's own picture is the centred frame of the design aspect (ref_width by ref_height) that fits inside the
     * target, as a menu's 2D panels are. Its viewport and scissor map into that frame instead of across the whole target,
     * and a disabled viewport is the frame. For a menu's 3D preview, never for a world view or a split screen panel. */
    bool fit_frame;
    /* When fit_frame and has_frame_box are both set, frame_box [x, y, width, height] in target pixels overrides the
     * default centred 4:3 frame (used by the Container layout to lock 3D preview bays to solved rail cutouts). */
    bool has_frame_box;
    uint8_t pad_has_frame_box[2];
    float frame_box[4];
    /* When has_scissor_limit is set, scissor_limit [x0, y0, x1, y1] in target pixels cuts the draw's scissor, or becomes
     * its scissor when it has none (a menu 3D preview kept strictly inside the inner bezel of its bay). */
    bool has_scissor_limit;
    uint8_t pad_has_scissor_limit[3];
    float scissor_limit[4];
    /* Per draw colour constants for an animated combiner. With override_colors set they replace the material's primitive
     * colour, environment colour and tint for this draw only. They are not part of the material, so a colour that changes
     * every frame registers no new material. Keep the material's own values when the flag is clear. */
    bool override_colors;
    uint8_t pad_override_colors[3];
    float prim_color[4];
    float env_color[4];
    float tint_color[3];
    float tint_amount; /* 0 to 1 */
    /* The engine tracked factors of the model and projection matrices, newest first: the matrix is the first factor times
     * the second and so on (row vector order, as the guest multiplies). Counts of zero mean the matrices are fixed for
     * the frame. Set only when some factor moves. The model and projection above are the current tick's product. */
    const R_InterpFactor *model_factors;
    size_t model_factor_count;
    const R_InterpFactor *projection_factors;
    size_t projection_factor_count;
} R_Draw;

/* Identity matrices, no mesh, no fog, whole surface. */
void R_DrawInit(R_Draw *draw);
bool R_ValidateDraw(const R_Draw *draw);
/* Deep copy into one block. Free with R_DrawFree. NULL when the draw is invalid or memory ran out. */
R_Draw *R_DrawClone(const R_Draw *draw);
/* The bytes R_DrawClone takes for a draw, a multiple of 16, or 0 when the draw cannot be cloned. */
size_t R_DrawCloneBytes(const R_Draw *draw);
/* R_DrawClone into memory the caller owns: at least R_DrawCloneBytes bytes, aligned to 16. The result is the
 * memory itself and is never freed with R_DrawFree. NULL when the draw is invalid. */
R_Draw *R_DrawCloneInto(void *memory, const R_Draw *draw);
void R_DrawFree(R_Draw *draw);
/* An owned depth clear marker (see R_Draw.depth_clear), freed with R_DrawFree. NULL when memory ran out. */
R_Draw *R_DrawDepthClear(void);

/* Column major 4x4 helpers: out = a * b. out may alias neither input. */
void R_MatrixMultiply(float out[16], const float a[16], const float b[16]);
void R_MatrixIdentity(float out[16]);

/* True for a perspective projection, also when it is P * V: any of the column major elements 3, 7 and 11 is nonzero. */
bool R_IsPerspective(const float projection[16]);
/* The aspect the draw's matrices were authored for: its design viewport, else its design surface, else 0.0f. */
float R_ReferenceAspect(const R_Draw *draw);
/* Writes the matrix that makes a perspective projection authored for ref_aspect draw with square pixels in a viewport of
 * vp_aspect (width over height). Hor+ scales clip x by ref/vp when vp is wider. Vert+ scales clip y by vp/ref when it is
 * taller. There is no cap. Writes identity and returns false for a non perspective projection or a bad aspect. */
bool R_AspectCorrection(float out[16], const float projection[16], float ref_aspect, float vp_aspect);
/* The same correction for the first person weapon, anchored to the hand: Hor+ scales clip x by ref/vp about the right edge
 * of the picture (clip x of 1), so the gun keeps its distance from the right edge in square world pixels and never drifts
 * toward the middle as the picture widens. Vert+ scales clip y by vp/ref about the bottom edge. The weapon lens never takes
 * the field of view setting, so the placement holds for every setting. Writes identity and returns false for a non
 * perspective projection or a bad aspect. */
bool R_WeaponAnchor(float out[16], const float projection[16], float ref_aspect, float vp_aspect);

/* A textured or flat 2D quad for UI and fonts, in design pixels (origin top left, y down). Source is in texels
 * of the material's texture and ignored when it has none. */
typedef struct {
    float x, y, width, height;
    float src_x, src_y, src_width, src_height;
    float color[4];
} R_DrawQuad;
/* Builds an owned draw of count quads in the design space ref_width x ref_height under one material. Depth is
 * off in the draw's own state, so the material should be registered with depth_test false. Later quads cover earlier
 * ones. scissor, when enabled, is in the same design pixels. NULL when invalid. */
R_Draw *R_DrawFromQuads(const R_DrawQuad *quads, size_t count, R_MaterialHandle material,
                                    float ref_width, float ref_height, const R_Scissor *scissor);
/* The bytes R_DrawFromQuadsInto takes for count quads, a multiple of 16, or 0 for a count that cannot be built. */
size_t R_DrawQuadsBytes(size_t count);
/* R_DrawFromQuads into memory the caller owns: at least R_DrawQuadsBytes(count) bytes, aligned to 16. The
 * result is the memory itself and is never freed with R_DrawFree. NULL when invalid. */
R_Draw *R_DrawFromQuadsInto(void *memory, const R_DrawQuad *quads, size_t count, R_MaterialHandle material,
                                        float ref_width, float ref_height, const R_Scissor *scissor);
/* Native draws as passes of a renderer command list, for the GPU backend (Sys_Render). Each draw is submitted as one pass
 * (which R_SubmitPass may join to the one before it) with its own matrices (model, view and projection folded into one, with depth moved from GL clip to GPU clip), viewport,
 * scissor and fog. A build holds the arrays those passes point into and the texture table, so keep it alive until the
 * list is drawn. It grows with use and has no fixed count. Start it zeroed. */
typedef struct {
    R_Texture *table;      /* the registry in handle order: a material's texture handle is its index here */
    struct R_Texels **table_texels; /* the pixels the table points at. It holds them, so they stay readable until the next
                                       table or R_BuildRelease, whatever any thread releases or registers meanwhile */
    size_t table_count;
    R_Material *materials; /* one per draw of the last build */
    R_Batch *batches;
    R_DrawState *states;
    size_t capacity;
    const R_LightSet *lights; /* the frame's lights for lit draws, borrowed until the list is drawn */
    /* Normals the build derived for world_lit draws. They live until the next R_BuildSetLights (one per frame) or
     * the release, so the passes of the frame can point into them. */
    float (**normal_blocks)[3];
    size_t normal_block_count, normal_block_capacity;
    /* The blocks are kept between frames and only grow, so a steady frame derives its normals with no allocation:
     * normal_block_count of them are in use this frame, normal_block_made exist, and normal_block_verts[i] is how many
     * vertices block i holds. */
    size_t normal_block_made;
    size_t *normal_block_verts;
    uint64_t generation;
    size_t first_new;   /* when table_changed: the textures before this index are the previous table's, unchanged. One
                           after it with the serial of the previous table at its place is unchanged too */
    bool table_ready;
    bool table_held; /* a list that points at the table is being built: a texture registered since waits for the next one */
    bool table_changed; /* the last build made a new table: hand R_BuildResources to Sys_UpdateRenderResources
                           with first_new, so only the new textures upload */
    /* Sys_SetRenderResources checks a whole mesh, so the resource mesh carries one placeholder triangle. */
    R_Vertex placeholder_vertices[3];
    uint32_t placeholder_indices[3];
    R_Material placeholder_material;
    R_Batch placeholder_batch;
} R_Build;
void R_BuildRelease(R_Build *build);
/* Sets the frame's lights. A lit draw is refused while none are set. Pass NULL to clear them. */
void R_BuildSetLights(R_Build *build, const R_LightSet *lights);
/* Submits one pass per draw to the list, which must hold no mesh. The first pass of an empty list clears colour and
 * depth to clear when it is given. A draw the backend cannot make yet (the guest's own matrices, dynamic lights) or an
 * invalid draw refuses the whole call and leaves the list as it was. The draws are borrowed until the list is drawn. */
bool R_BuildPasses(R_CommandList *list, R_Build *build, const R_Draw *const *draws, size_t count,
                         uint32_t target_width, uint32_t target_height, const float clear[4],
                         uint32_t texture_filter /* R_TextureFilterMode */);
/* The texture table as the mesh Sys_SetRenderResources takes: the table and a placeholder triangle that draws nothing. */
R_Mesh R_BuildResources(R_Build *build);
#ifdef __cplusplus
}
#endif
#endif
