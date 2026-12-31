/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Splits a built frame into the passes of the world target and those of the UI over it (r_composite.h).
 */
#include "renderer/r_composite.h"

#include "motech/status.h"

#include <math.h>
#include <stdlib.h>

/** A rectangle of target pixels, empty when an edge does not lie past its opposite one. */
typedef struct Area {
    float x0, y0, x1, y1;
} Area;

/** The two triangles of the composite pass over the whole target, the top row of the world picture at the top. */
static const R_Vertex k_quad[4] = {
    {.position = {-1.0f, 1.0f, 0.0f}, .color = {1.0f, 1.0f, 1.0f, 1.0f}, .uv = {0.0f, 0.0f}},
    {.position = {1.0f, 1.0f, 0.0f}, .color = {1.0f, 1.0f, 1.0f, 1.0f}, .uv = {1.0f, 0.0f}},
    {.position = {1.0f, -1.0f, 0.0f}, .color = {1.0f, 1.0f, 1.0f, 1.0f}, .uv = {1.0f, 1.0f}},
    {.position = {-1.0f, -1.0f, 0.0f}, .color = {1.0f, 1.0f, 1.0f, 1.0f}, .uv = {0.0f, 1.0f}},
};
static const uint32_t k_indices[6] = {0, 1, 2, 0, 2, 3};
static const R_Material k_material = {.texture_index = R_TEXTURE_NONE};
static const R_Batch k_batch = {.first_index = 0, .index_count = 6, .material_index = 0, .draw_state_index = 0};
static const R_DrawState k_state = {.depth_test = false,
                                    .depth_write = false,
                                    .cull_mode = R_CULL_NONE,
                                    .blend_mode = R_BLEND_NONE,
                                    .alpha_compare = R_ALPHA_COMPARE_NONE,
                                    .combiner_mode = R_COMBINER_MODULATE,
                                    .sampler = {.wrap_u = R_WRAP_CLAMP,
                                                .wrap_v = R_WRAP_CLAMP,
                                                .filter = R_FILTER_NEAREST}};

/* The same draw with the edges smoothed, which reads between the pixels of the world picture. */
static const R_DrawState k_state_fxaa = {.depth_test = false,
                                         .depth_write = false,
                                         .cull_mode = R_CULL_NONE,
                                         .blend_mode = R_BLEND_NONE,
                                         .alpha_compare = R_ALPHA_COMPARE_NONE,
                                         .combiner_mode = R_COMBINER_FXAA,
                                         .sampler = {.wrap_u = R_WRAP_CLAMP,
                                                     .wrap_v = R_WRAP_CLAMP,
                                                     .filter = R_FILTER_LINEAR}};

/**
 * Cuts an area to the viewport and the scissor of a pass, which cover the whole target when they are off.
 *
 * @param pass The pass.
 * @param area Area to cut.
 */
static void cut(const R_Pass *pass, Area *area) {
    if (pass->viewport.enabled) {
        area->x0 = fmaxf(area->x0, pass->viewport.x);
        area->y0 = fmaxf(area->y0, pass->viewport.y);
        area->x1 = fminf(area->x1, pass->viewport.x + pass->viewport.width);
        area->y1 = fminf(area->y1, pass->viewport.y + pass->viewport.height);
    }
    if (pass->scissor.enabled) {
        area->x0 = fmaxf(area->x0, (float)pass->scissor.x);
        area->y0 = fmaxf(area->y0, (float)pass->scissor.y);
        area->x1 = fminf(area->x1, (float)pass->scissor.x + (float)pass->scissor.width);
        area->y1 = fminf(area->y1, (float)pass->scissor.y + (float)pass->scissor.height);
    }
}

/**
 * The area a UI pass draws in: the bounds of its projected vertices, cut to its viewport and scissor. A vertex at or
 * behind the eye gives the whole viewport.
 *
 * @param pass A pass with a mesh.
 * @param width Target width.
 * @param height Target height.
 * @return The area.
 */
static Area drawn_area(const R_Pass *pass, float width, float height) {
    const float *m = pass->projection.matrix;
    const float vx = pass->viewport.enabled ? pass->viewport.x : 0.0f;
    const float vy = pass->viewport.enabled ? pass->viewport.y : 0.0f;
    const float vw = pass->viewport.enabled ? pass->viewport.width : width;
    const float vh = pass->viewport.enabled ? pass->viewport.height : height;
    Area area = {width, height, 0.0f, 0.0f};
    bool behind = false;
    for (size_t i = 0; i < pass->mesh.vertex_count && !behind; ++i) {
        const float *p = pass->mesh.vertices[i].position;
        const float w = m[3] * p[0] + m[7] * p[1] + m[11] * p[2] + m[15];
        behind = !(w > 0.0f);
        if (behind)
            break;
        const float x = vx + ((m[0] * p[0] + m[4] * p[1] + m[8] * p[2] + m[12]) / w + 1.0f) * 0.5f * vw;
        const float y = vy + (1.0f - (m[1] * p[0] + m[5] * p[1] + m[9] * p[2] + m[13]) / w) * 0.5f * vh;
        area.x0 = fminf(area.x0, x);
        area.y0 = fminf(area.y0, y);
        area.x1 = fmaxf(area.x1, x);
        area.y1 = fmaxf(area.y1, y);
    }
    if (behind)
        area = (Area){0.0f, 0.0f, width, height};
    cut(pass, &area);
    return area;
}

/** Tells whether two drawn areas share pixels. */
static bool areas_meet(const Area *a, const Area *b) {
    const bool across = a->x0 < b->x1 && b->x0 < a->x1;
    const bool down = a->y0 < b->y1 && b->y0 < a->y1;
    return across && down;
}

/**
 * Tells whether a UI pass lies under a world pass that comes after it.
 *
 * @param source The built frame.
 * @param in_world The marks of the passes after this one.
 * @param at Index of the pass.
 * @param width Target width.
 * @param height Target height.
 * @return True when the two share pixels.
 */
static bool under_world(const R_CommandList *source, const unsigned char *in_world, size_t at, float width, float height) {
    const Area mine = drawn_area(&source->passes[at], width, height);
    for (size_t j = at + 1; j < source->pass_count; ++j) {
        if (!in_world[j] || !source->passes[j].has_mesh)
            continue;
        Area theirs = {0.0f, 0.0f, width, height};
        cut(&source->passes[j], &theirs);
        if (areas_meet(&mine, &theirs))
            return true;
    }
    return false;
}

/**
 * Marks the passes of the world target, from the last to the first, so a UI pass under a later world pass keeps its place
 * under it.
 *
 * @param source The built frame.
 * @param in_world Receives one mark for each pass.
 * @param width Target width.
 * @param height Target height.
 * @return True when a mesh pass is world.
 */
static bool mark_world(const R_CommandList *source, unsigned char *in_world, float width, float height) {
    bool any = false;
    for (size_t i = source->pass_count; i-- > 0;) {
        const R_Pass *pass = &source->passes[i];
        const bool scene = !pass->ui && !pass->overlay;
        bool world = !pass->has_mesh || scene;
        if (!world && !pass->overlay && any)
            world = under_world(source, in_world, i, width, height);
        in_world[i] = world ? 1 : 0;
        const bool world_mesh = world && pass->has_mesh;
        any = any || world_mesh;
    }
    return any;
}

int R_CompositeStage(R_Composite *composite, const R_CommandList *source, uint32_t width, uint32_t height, bool fxaa) {
    if (source->pass_count > composite->capacity) {
        unsigned char *grown = realloc(composite->in_world, source->pass_count);
        if (!grown)
            return MOTECH_ERR_NOMEM;
        composite->in_world = grown;
        composite->capacity = source->pass_count;
    }
    if (!mark_world(source, composite->in_world, (float)width, (float)height))
        return MOTECH_ERR_NOT_FOUND;
    R_BeginKeep(&composite->list, source->clear);
    composite->list.retired_gbi_commands = source->retired_gbi_commands;
    composite->list.clock_passed = source->clock_passed;
    for (size_t i = 0; i < source->pass_count; ++i)
        if (composite->in_world[i] && !R_SubmitPass(&composite->list, &source->passes[i]))
            return MOTECH_ERR_CONTRACT;
    composite->world_count = composite->list.pass_count;

    R_Pass over;
    R_PassInit(&over);
    over.composite = true;
    over.clear_flags = R_CLEAR_ALL;
    over.draw_states = fxaa ? &k_state_fxaa : &k_state;
    over.draw_state_count = 1;
    over.has_mesh = true;
    over.mesh = (R_Mesh){.vertices = k_quad,
                         .vertex_count = 4,
                         .indices = k_indices,
                         .index_count = 6,
                         .materials = &k_material,
                         .material_count = 1,
                         .batches = &k_batch,
                         .batch_count = 1};
    if (!R_SubmitPass(&composite->list, &over))
        return MOTECH_ERR_CONTRACT;

    for (size_t i = 0; i < source->pass_count; ++i) {
        const R_Pass *pass = &source->passes[i];
        const bool drawn_in_world = pass->has_mesh || !((uint32_t)pass->clear_flags & (uint32_t)R_CLEAR_DEPTH);
        if (composite->in_world[i] && drawn_in_world)
            continue;
        R_Pass shown = *pass;
        shown.clear_flags &= ~(uint32_t)R_CLEAR_COLOR;
        if (!R_SubmitPass(&composite->list, &shown))
            return MOTECH_ERR_CONTRACT;
    }
    return MOTECH_OK;
}

void R_CompositeFree(R_Composite *composite) {
    R_Free(&composite->list);
    free(composite->in_world);
    *composite = (R_Composite){0};
}
