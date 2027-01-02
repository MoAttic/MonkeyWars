/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module In-match 2D HUD renderer. R_HudBegin opens a player viewport, fills, images and text collect as quads in view
 * pixels, and R_HudEnd or R_HudDepthClear hands them to the frame as one R_Pass through R_FramePass. Depth test and
 * write are off, so later quads cover earlier ones. The mesh arrays of a pass stay borrowed until the frame ends, so a
 * submitted segment is kept on a retired list and freed when player 0 opens the next frame.
 */
#include "renderer/r_hud.h"

#include "qcommon/com_hash.h"
#include "renderer/r_draw.h"
#include "renderer/r_font.h"
#include "renderer/r_glyph.h"
#include "renderer/r_plugin.h"
#include "renderer/r_present.h"
#include "sys/sys_engine.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/** The mesh storage of one pass while it is collected, and of a submitted pass until the next frame. */
typedef struct Segment {
    R_Vertex *vertices;
    uint32_t *indices;
    R_Material *materials;
    R_DrawState *states;
    R_Batch *batches;
    size_t vertex_count, vertex_capacity;
    size_t index_count, index_capacity;
    size_t material_count, material_capacity;
    size_t state_count, state_capacity;
    size_t batch_count, batch_capacity;
    struct Segment *next;
} Segment;

/** One glyph texture of the font cache registered with the renderer. */
typedef struct {
    uint64_t print; /* of the glyph the texture was made from */
    unsigned generation; /* R_FontGeneration when the glyph was last seen to have that print */
    R_TextureHandle texture; /* R_TEXTURE_NONE before its first draw */
} GlyphTexture;

/** The HUD pass in flight, the retired segments of the frame and the glyph texture cache. */
static struct {
    bool open;
    int player;
    R_Viewport view;
    Segment *current;
    Segment *retired;
    GlyphTexture *glyphs; /* by the number of the glyph in the font cache */
    size_t glyph_count, glyph_capacity;
    MoTechGlyphPlace *places; /* room for the line that is drawn */
    size_t place_capacity;
    uint64_t glyph_epoch;
    bool have_epoch;
} hud;

/**
 * Reports a failure through the host log and returns its status.
 * @param status MoTechStatus code to return.
 * @param message What was refused and why.
 * @return status, unchanged.
 */
static int fail(int status, const char *message) {
    const MoTechHost *host = Sys_Host();
    if (host && host->log)
        host->log(host, MOTECH_LOG_ERROR, message);
    else
        (void)fprintf(stderr, "hud: %s\n", message);
    return status;
}

/**
 * Grows an array to hold one more element.
 * @param array Address of the array pointer.
 * @param capacity Address of the element capacity.
 * @param count Elements in use.
 * @param extra Elements about to be added.
 * @param element Size of one element in bytes.
 * @return True when room for the additional elements exists.
 */
static bool reserve(void **array, size_t *capacity, size_t count, size_t extra, size_t element) {
    if (extra > SIZE_MAX - count)
        return false;
    const size_t need = count + extra;
    if (need <= *capacity)
        return true;
    size_t next = *capacity ? *capacity : 16;
    while (next < need) {
        if (next > SIZE_MAX / 2)
            return false;
        next *= 2;
    }
    if (next > SIZE_MAX / element)
        return false;
    void *bigger = realloc(*array, next * element);
    if (!bigger)
        return false;
    *array = bigger;
    *capacity = next;
    return true;
}

/**
 * Frees one segment and its arrays.
 * @param segment Segment to free, may be NULL.
 */
static void segment_free(Segment *segment) {
    if (!segment)
        return;
    free(segment->vertices);
    free(segment->indices);
    free(segment->materials);
    free(segment->states);
    free(segment->batches);
    free(segment);
}

/**
 * Frees every retired segment. Only a new frame may call it, since a submitted pass borrows these arrays.
 */
static void retired_free(void) {
    while (hud.retired) {
        Segment *next = hud.retired->next;
        segment_free(hud.retired);
        hud.retired = next;
    }
}

/**
 * Releases retired HUD segments from the previous frame. Called once per frame from R_FrameBegin and on shutdown.
 * A pass still open belongs to a frame that is gone, so it is dropped unsubmitted.
 */
void R_HudFrameBegin(void) {
    segment_free(hud.current);
    hud.current = NULL;
    hud.open = false;
    retired_free();
}

/**
 * Finds or adds the draw state of a quad kind.
 * @param segment Segment collecting quads.
 * @param blend R_BlendMode of the quad.
 * @param combiner R_CombinerMode of the quad.
 * @param shadow Glyph shadow strength, 0 for none.
 * @param filter R_Filter of the quad.
 * @return The state index, or SIZE_MAX when memory ran out.
 */
static size_t state_index(Segment *segment, R_BlendMode blend, R_CombinerMode combiner, float shadow, R_Filter filter) {
    for (size_t i = 0; i < segment->state_count; ++i) {
        const R_DrawState *s = &segment->states[i];
        const bool moded = s->blend_mode == (uint32_t)blend && s->combiner_mode == (uint32_t)combiner;
        const bool sampled = s->glyph_shadow_strength == shadow && s->sampler.filter == (uint32_t)filter;
        if (moded && sampled)
            return i;
    }
    if (!reserve((void **)&segment->states, &segment->state_capacity, segment->state_count, 1, sizeof *segment->states))
        return SIZE_MAX;
    R_DrawState state = {0};
    state.blend_mode = (uint32_t)blend;
    state.combiner_mode = (uint32_t)combiner;
    state.glyph_shadow_strength = shadow;
    state.sampler = (R_SamplerState){R_WRAP_CLAMP, R_WRAP_CLAMP, filter};
    segment->states[segment->state_count] = state;
    return segment->state_count++;
}

/**
 * Gives the material of a quad that shows one texture whole.
 * @param texture Registered texture, or R_TEXTURE_NONE for a flat fill.
 * @return The material.
 */
static R_Material material_of(R_TextureHandle texture) {
    return (R_Material){.texture_index = texture, .wrap_u = R_WRAP_CLAMP, .wrap_v = R_WRAP_CLAMP, .filter = R_FILTER_LINEAR,
                        .alpha_mode = R_ALPHA_BLEND};
}

/**
 * Tells whether two materials of quads show the same images in every picture of the frame.
 * @param a A material of material_of, with a play or without.
 * @param b Another one.
 * @return True when one can stand for the other.
 */
static bool same_material(const R_Material *a, const R_Material *b) {
    const bool images = a->texture_index == b->texture_index && a->later_texture[0] == b->later_texture[0] &&
                        a->later_texture[1] == b->later_texture[1];
    return images && a->clock_place == b->clock_place && a->clock_rate == b->clock_rate;
}

/**
 * Finds or adds a material.
 * @param segment Segment collecting quads.
 * @param material The material, of material_of.
 * @param status Receives MOTECH_OK, MOTECH_ERR_NOT_FOUND for an unknown texture or MOTECH_ERR_NOMEM.
 * @return The material index.
 */
static size_t material_index(Segment *segment, const R_Material *material, int *status) {
    *status = MOTECH_OK;
    if (material->texture_index != R_TEXTURE_NONE && !R_TextureFromHandle(material->texture_index)) {
        *status = fail(MOTECH_ERR_NOT_FOUND, "the HUD image names a texture the registry does not hold");
        return 0;
    }
    for (size_t i = 0; i < segment->material_count; ++i)
        if (same_material(&segment->materials[i], material))
            return i;
    if (!reserve((void **)&segment->materials, &segment->material_capacity, segment->material_count, 1,
                 sizeof *segment->materials)) {
        *status = fail(MOTECH_ERR_NOMEM, "no memory for a HUD material");
        return 0;
    }
    segment->materials[segment->material_count] = *material;
    return segment->material_count++;
}

/**
 * Tells whether a quad can be placed.
 * @param quad Destination rectangle in view pixels and UV bounds, or NULL.
 * @return True when every bound is finite.
 */
static bool quad_ok(const R_Quad *quad) {
    if (!quad || !isfinite(quad->x0) || !isfinite(quad->y0))
        return false;
    if (!isfinite(quad->x1) || !isfinite(quad->y1))
        return false;
    const bool first_uv = isfinite(quad->u0) && isfinite(quad->v0);
    return first_uv && isfinite(quad->u1) && isfinite(quad->v1);
}

/**
 * Moves the corners of a quad from pixels to clip space: x right, y down, over the view size.
 * @param quad The quad.
 * @param clip Receives the corners from the top left one clockwise.
 * @return False when a huge quad over a tiny view leaves the range of a float.
 */
static bool quad_clip(const R_Quad *quad, float clip[4][2]) {
    const float w = hud.view.width, h = hud.view.height;
    const float px[4][2] = {{quad->x0, quad->y0}, {quad->x1, quad->y0}, {quad->x1, quad->y1}, {quad->x0, quad->y1}};
    for (size_t k = 0; k < 4; ++k) {
        clip[k][0] = 2.0f * px[k][0] / w - 1.0f;
        clip[k][1] = 1.0f - 2.0f * px[k][1] / h;
        if (!isfinite(clip[k][0]) || !isfinite(clip[k][1]))
            return false;
    }
    return true;
}

/**
 * Makes room for one more quad in a segment.
 * @param seg The segment.
 * @return False when memory or the range of an index ran out.
 */
static bool quad_room(Segment *seg) {
    const bool held =
        reserve((void **)&seg->vertices, &seg->vertex_capacity, seg->vertex_count, 4, sizeof *seg->vertices) &&
        reserve((void **)&seg->indices, &seg->index_capacity, seg->index_count, 6, sizeof *seg->indices);
    return held && seg->vertex_count <= UINT32_MAX - 4 && seg->index_count <= UINT32_MAX - 6;
}

/**
 * Appends one quad to the current segment.
 * @param surface The material, of material_of.
 * @param quad Destination rectangle in view pixels and UV bounds.
 * @param rgba Vertex color bytes.
 * @param blend Blend mode.
 * @param combiner Combiner mode.
 * @param shadow Glyph shadow strength.
 * @param filter R_Filter of the quad.
 * @return MOTECH_OK, MOTECH_ERR_CONTRACT without an open pass, MOTECH_ERR_INVALID, MOTECH_ERR_NOT_FOUND or MOTECH_ERR_NOMEM.
 */
static int emit_quad(R_Material surface, const R_Quad *quad, const uint8_t rgba[4], R_BlendMode blend,
                     R_CombinerMode combiner, float shadow, R_Filter filter) {
    if (!hud.open)
        return fail(MOTECH_ERR_CONTRACT, "no HUD pass is open");
    if (!rgba || !quad_ok(quad))
        return fail(MOTECH_ERR_INVALID, "the HUD quad is missing or not finite");
    float clip[4][2];
    if (!quad_clip(quad, clip))
        return fail(MOTECH_ERR_INVALID, "the HUD quad lies past the range of the viewport");
    Segment *seg = hud.current;
    int status;
    const size_t material = material_index(seg, &surface, &status);
    if (status != MOTECH_OK)
        return status;
    const size_t state = state_index(seg, blend, combiner, shadow, filter);
    if (state == SIZE_MAX || !quad_room(seg))
        return fail(MOTECH_ERR_NOMEM, "no memory for a HUD quad");
    const bool same = seg->batch_count > 0 && seg->batches[seg->batch_count - 1].material_index == material &&
                      seg->batches[seg->batch_count - 1].draw_state_index == state;
    if (!same && !reserve((void **)&seg->batches, &seg->batch_capacity, seg->batch_count, 1, sizeof *seg->batches))
        return fail(MOTECH_ERR_NOMEM, "no memory for a HUD batch");
    const float uv[4][2] = {{quad->u0, quad->v0}, {quad->u1, quad->v0}, {quad->u1, quad->v1}, {quad->u0, quad->v1}};
    const uint32_t base = (uint32_t)seg->vertex_count;
    for (size_t k = 0; k < 4; ++k) {
        R_Vertex *v = &seg->vertices[seg->vertex_count++];
        v->position[0] = clip[k][0];
        v->position[1] = clip[k][1];
        v->position[2] = 0.0f;
        for (size_t c = 0; c < 4; ++c)
            v->color[c] = (float)rgba[c] / 255.0f;
        v->uv[0] = uv[k][0];
        v->uv[1] = uv[k][1];
    }
    const uint32_t order[6] = {base, base + 1, base + 2, base, base + 2, base + 3};
    const size_t first = seg->index_count;
    memcpy(&seg->indices[seg->index_count], order, sizeof order);
    seg->index_count += 6;
    if (same) {
        seg->batches[seg->batch_count - 1].index_count += 6;
    } else {
        seg->batches[seg->batch_count++] =
            (R_Batch){(uint32_t)first, 6, (uint32_t)material, (uint32_t)state};
    }
    return MOTECH_OK;
}

/**
 * Starts an empty current segment.
 * @return MOTECH_OK or MOTECH_ERR_NOMEM.
 */
static int segment_start(void) {
    hud.current = calloc(1, sizeof *hud.current);
    return hud.current ? MOTECH_OK : fail(MOTECH_ERR_NOMEM, "no memory for a HUD segment");
}

/**
 * Builds the pass shell of the open viewport: pixel space projection, the view as viewport and scissor, no depth use.
 * @param pass Receives the initialized pass.
 */
static void pass_shell(R_Pass *pass) {
    R_PassInit(pass);
    pass->ui = true;
    pass->viewport = hud.view;
    pass->viewport.enabled = true;
    pass->viewport.min_depth = 0.0f;
    pass->viewport.max_depth = 1.0f;
    /* R_HudBegin accepted the view only with a cover. */
    if (!R_ViewportCover(&pass->viewport, &pass->scissor))
        abort();
}

/**
 * Submits the current segment as one pass and retires its arrays until the frame ends. An empty segment submits nothing.
 * @return MOTECH_OK or the failure of R_FramePass.
 */
static int segment_flush(void) {
    Segment *seg = hud.current;
    hud.current = NULL;
    if (seg->batch_count == 0) {
        segment_free(seg);
        return MOTECH_OK;
    }
    const R_Texture *table = NULL;
    size_t table_count = 0;
    const int status = R_FrameTextures(&table, &table_count);
    if (status != MOTECH_OK) {
        segment_free(seg);
        return status;
    }
    seg->next = hud.retired;
    hud.retired = seg;
    R_Pass pass;
    pass_shell(&pass);
    pass.draw_states = seg->states;
    pass.draw_state_count = seg->state_count;
    pass.has_mesh = true;
    pass.mesh = (R_Mesh){.vertices = seg->vertices,
                         .vertex_count = seg->vertex_count,
                         .indices = seg->indices,
                         .index_count = seg->index_count,
                         .textures = table,
                         .texture_count = table_count,
                         .materials = seg->materials,
                         .material_count = seg->material_count,
                         .batches = seg->batches,
                         .batch_count = seg->batch_count};
    return R_FramePass(&pass);
}

/**
 * Tells whether a HUD can be drawn in a viewport.
 * @param view Viewport in window pixels, or NULL.
 * @return True for a finite place and a finite area.
 */
static bool view_usable(const R_Viewport *view) {
    if (!view || !isfinite(view->x) || !isfinite(view->y))
        return false;
    if (!(view->width > 0.0f) || !(view->height > 0.0f))
        return false;
    return isfinite(view->width) && isfinite(view->height);
}

/**
 * Opens an in-match 2D HUD pass for one player viewport.
 * @param player Zero-based player index.
 * @param view Target viewport in window pixels.
 * @return MOTECH_OK, MOTECH_ERR_INVALID, MOTECH_ERR_CONTRACT when a pass is already open or MOTECH_ERR_NOMEM.
 */
int R_HudBegin(int player, const R_Viewport *view) {
    if (hud.open)
        return fail(MOTECH_ERR_CONTRACT, "a HUD pass is already open");
    if (player < 0 || !view_usable(view))
        return fail(MOTECH_ERR_INVALID, "the HUD viewport is missing or empty");
    {
        R_Viewport enabled = *view;
        enabled.enabled = true;
        R_Scissor cover;
        if (!R_ViewportCover(&enabled, &cover))
            return fail(MOTECH_ERR_INVALID, "the HUD viewport is past the range of a scissor");
    }
    const int status = segment_start();
    if (status != MOTECH_OK)
        return status;
    hud.open = true;
    hud.player = player;
    hud.view = *view;
    return MOTECH_OK;
}

/**
 * Closes the active HUD pass and submits its draw commands through R_FramePass.
 * @return MOTECH_OK, MOTECH_ERR_CONTRACT when no HUD pass is open, or the failure of R_FramePass.
 */
int R_HudEnd(void) {
    if (!hud.open)
        return fail(MOTECH_ERR_CONTRACT, "no HUD pass is open to end");
    hud.open = false;
    return segment_flush();
}

/**
 * Clears the depth buffer inside the active HUD viewport. Quads collected so far are submitted first, so a 3D draw the
 * caller makes after this call lands after them and over a cleared depth.
 * @return MOTECH_OK, MOTECH_ERR_CONTRACT when no HUD pass is open, or the failure of R_FramePass.
 */
int R_HudDepthClear(void) {
    if (!hud.open)
        return fail(MOTECH_ERR_CONTRACT, "no HUD pass is open to clear depth in");
    int status = segment_flush();
    if (status == MOTECH_OK)
        status = segment_start();
    if (status != MOTECH_OK) {
        hud.open = false;
        return status;
    }
    R_Pass pass;
    pass_shell(&pass);
    pass.clear_flags = R_CLEAR_DEPTH;
    return R_FramePass(&pass);
}

/**
 * Emits a solid color rectangle in active view pixels.
 * @param x0 Left edge in view pixels.
 * @param y0 Top edge in view pixels.
 * @param x1 Right edge in view pixels.
 * @param y1 Bottom edge in view pixels.
 * @param rgba Red, green, blue and alpha bytes.
 * @return MOTECH_OK or a negative MoTechStatus error code.
 */
int R_HudFill(float x0, float y0, float x1, float y1, const uint8_t rgba[4]) {
    const R_Quad quad = {x0, y0, x1, y1, 0.0f, 0.0f, 1.0f, 1.0f};
    return emit_quad(material_of(R_TEXTURE_NONE), &quad, rgba, R_BLEND_ALPHA, R_COMBINER_UNTEXTURED, 0.0f,
                     R_FILTER_LINEAR);
}

/**
 * Emits a textured quad in active view pixels.
 * @param texture Registered texture handle.
 * @param quad Destination rectangle and UV bounds.
 * @param rgba Tint color and alpha bytes.
 * @param blend Blend mode for the quad.
 * @return MOTECH_OK or a negative MoTechStatus error code.
 */
int R_HudImage(R_TextureHandle texture, const R_Quad *quad, const uint8_t rgba[4], R_BlendMode blend) {
    if (texture == R_TEXTURE_NONE)
        return fail(MOTECH_ERR_INVALID, "the HUD image has no texture");
    return emit_quad(material_of(texture), quad, rgba, blend, R_COMBINER_MODULATE, 0.0f, R_FILTER_LINEAR);
}

/**
 * Emits a whole 2D picture in active view pixels, alpha blended.
 * @param texture Registered texture handle of the picture.
 * @param quad Destination rectangle and UV bounds.
 * @param rgba Tint color and alpha bytes.
 * @return MOTECH_OK or a negative MoTechStatus error code.
 */
int R_HudPicture(R_TextureHandle texture, const R_Quad *quad, const uint8_t rgba[4]) {
    if (texture == R_TEXTURE_NONE)
        return fail(MOTECH_ERR_INVALID, "the HUD picture has no texture");
    return emit_quad(material_of(texture), quad, rgba, R_BLEND_ALPHA, R_COMBINER_MODULATE, 0.0f, R_FILTER_PICTURE);
}

int R_HudPicturePlay(R_TextureHandle texture, const R_ImagePlay *play, const R_Quad *quad, const uint8_t rgba[4]) {
    if (texture == R_TEXTURE_NONE)
        return fail(MOTECH_ERR_INVALID, "the HUD animation has no texture");
    if (!play || !(play->rate > 0.0f) || !R_ImagePlayOk(play))
        return fail(MOTECH_ERR_INVALID, "the HUD animation has no clock");
    if (!R_TexturesHeld(play->images, 3))
        return fail(MOTECH_ERR_NOT_FOUND, "the HUD animation plays a texture the registry does not hold");
    R_Material surface = material_of(texture);
    if (R_ModelTextureInterp())
        R_MaterialPlay(&surface, play);
    return emit_quad(surface, quad, rgba, R_BLEND_ALPHA, R_COMBINER_MODULATE, 0.0f, R_FILTER_PICTURE);
}

/**
 * Registers the image of a font glyph as a texture.
 * @param glyph The glyph.
 * @return The texture handle, or R_TEXTURE_NONE after a report when memory ran out or the renderer refused it.
 */
static R_TextureHandle glyph_register(const R_FontGlyph *glyph) {
    uint8_t *rgba = malloc((size_t)glyph->width * (size_t)glyph->height * 4u);
    R_TextureHandle handle = R_TEXTURE_NONE;
    if (rgba && R_GlyphExpandI4(glyph->texels, glyph->width, glyph->height, rgba))
        handle = R_RegisterTexture((uint32_t)glyph->width, (uint32_t)glyph->height, rgba);
    free(rgba);
    if (handle == R_TEXTURE_NONE)
        (void)fail(MOTECH_ERR_NOMEM, "no memory for a glyph image, or the renderer refused its texture");
    return handle;
}

/**
 * Finds or registers the texture of one font glyph. The cache follows the registry epoch and the glyph's contents, which are
 * read again only after R_FontClear.
 * @param language The game's text language.
 * @param code Unicode scalar value.
 * @param number The number of the glyph in the font cache.
 * @param generation R_FontGeneration of that number.
 * @param texture Receives the texture handle.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for a glyph the game never drew, or MOTECH_ERR_NOMEM.
 */
static int glyph_texture(int language, unsigned code, uint32_t number, unsigned generation, R_TextureHandle *texture) {
    const uint64_t epoch = R_RegistryEpoch();
    if (!hud.have_epoch || hud.glyph_epoch != epoch) {
        hud.glyph_count = 0;
        hud.glyph_epoch = epoch;
        hud.have_epoch = true;
    }
    GlyphTexture *held = number < hud.glyph_count ? &hud.glyphs[number] : NULL;
    if (held && held->texture == R_TEXTURE_NONE)
        held = NULL;
    if (held && held->generation == generation) {
        *texture = held->texture;
        return MOTECH_OK;
    }
    R_FontGlyph glyph;
    if (!R_FontLookup(language, code, &glyph))
        return fail(MOTECH_ERR_NOT_FOUND, "the game never drew a glyph of the HUD text");
    /* A print of its size and texels, so a texture made before R_FontClear is not drawn for the glyph remembered
     * after it. */
    const size_t bytes = ((size_t)glyph.width * (size_t)glyph.height + 1u) / 2u;
    const uint64_t sized =
        Com_Fnv64(Com_Fnv64(COM_FNV64_OFFSET, (uint64_t)glyph.width), (uint64_t)glyph.height);
    const uint64_t print = Com_Fnv64Bytes(sized, glyph.texels, bytes);
    if (held && held->print == print) {
        held->generation = generation;
        *texture = held->texture;
        return MOTECH_OK;
    }
    const R_TextureHandle handle = glyph_register(&glyph);
    if (handle == R_TEXTURE_NONE)
        return MOTECH_ERR_NOMEM;
    if (!reserve((void **)&hud.glyphs, &hud.glyph_capacity, number, 1, sizeof *hud.glyphs))
        return fail(MOTECH_ERR_NOMEM, "no memory for the glyph textures");
    while (hud.glyph_count <= number)
        hud.glyphs[hud.glyph_count++] = (GlyphTexture){.texture = R_TEXTURE_NONE};
    hud.glyphs[number] = (GlyphTexture){print, generation, handle};
    *texture = handle;
    return MOTECH_OK;
}

int R_HudGlyphRegister(int language, unsigned code) {
    R_FontGlyph glyph;
    if (!R_FontLookup(language, code, &glyph))
        return fail(MOTECH_ERR_NOT_FOUND, "the game never drew a glyph of the HUD text");
    R_TextureHandle texture = R_TEXTURE_NONE;
    return glyph_texture(language, code, glyph.number, R_FontGeneration(), &texture);
}

/**
 * Emits fractional-kerning UTF-8 HUD text in active view pixels. The pen moves by the exact glyph cell width times the
 * scale, so digits of one number keep one advance at every size. The language is R_FontLanguage.
 * @param utf8 Null-terminated UTF-8 text string.
 * @param x Left origin in view pixels.
 * @param y Top origin in view pixels.
 * @param scale Uniform glyph scale factor.
 * @param rgba Text color and alpha bytes.
 * @return MOTECH_OK or a negative MoTechStatus error code. A glyph the game never drew refuses the whole line.
 */
int R_HudTextXY(const char *utf8, float x, float y, float scale_x, float scale_y, const uint8_t rgba[4]) {
    if (!hud.open)
        return fail(MOTECH_ERR_CONTRACT, "no HUD pass is open");
    if (!rgba)
        return fail(MOTECH_ERR_INVALID, "the HUD text has no color");
    const int language = R_FontLanguage();
    /* A letter has one byte or more, so the bytes bound the places. */
    if (utf8 && !reserve((void **)&hud.places, &hud.place_capacity, strlen(utf8), 0, sizeof *hud.places))
        return fail(MOTECH_ERR_NOMEM, "no memory for the HUD text layout");
    size_t count = 0;
    int status = R_FontLayoutXY(language, utf8, x, y, scale_x, scale_y, hud.places, hud.place_capacity, &count);
    if (status != MOTECH_OK)
        return fail(status, "the HUD text cannot be laid out: bad UTF-8, scale or a glyph the game never drew");
    const MoTechGlyphPlace *places = hud.places;
    const unsigned generation = R_FontGeneration();
    const uint8_t rgb[3] = {rgba[0], rgba[1], rgba[2]};
    const float shadow = R_GlyphShadowStrength(rgb, rgb, rgba[3]);
    for (size_t i = 0; status == MOTECH_OK && i < count; ++i) {
        R_TextureHandle texture;
        status = glyph_texture(language, places[i].code, places[i].number, generation, &texture);
        if (status != MOTECH_OK)
            break;
        const R_Quad quad = {places[i].x, places[i].y, places[i].x + places[i].w, places[i].y + places[i].h,
                             0.0f, 0.0f, 1.0f, 1.0f};
        status = emit_quad(material_of(texture), &quad, rgba, R_BLEND_PREMULTIPLIED, R_COMBINER_GLYPH, shadow,
                           R_FILTER_LINEAR);
    }
    return status;
}

int R_HudText(const char *utf8, float x, float y, float scale, const uint8_t rgba[4]) {
    return R_HudTextXY(utf8, x, y, scale, scale, rgba);
}
