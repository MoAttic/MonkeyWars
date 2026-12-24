/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "r_public.h"
#include <math.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static_assert(sizeof(R_Vertex) == 9 * sizeof(float), "vertex layout must be packed");

void R_Free(R_CommandList *list) {
    if (!list)
        return;
    free(list->passes);
    *list = (R_CommandList){0};
}

static bool finite_array(const float *values, size_t count) {
    if (!values)
        return false;
    for (size_t i = 0; i < count; ++i)
        if (!isfinite(values[i]))
            return false;
    return true;
}

void R_Begin(R_CommandList *list, const float clear[4]) {
    if (!list)
        return;
    *list = (R_CommandList){0};
    if (clear)
        memcpy(list->clear, clear, sizeof(list->clear));
}

void R_BeginKeep(R_CommandList *list, const float clear[4]) {
    if (!list)
        return;
    R_Pass *passes = list->passes;
    const size_t pass_capacity = list->pass_capacity;
    R_Begin(list, clear);
    list->passes = passes;
    list->pass_capacity = pass_capacity;
}

static _Thread_local const R_Texture *known_textures;
static _Thread_local size_t known_texture_count;

bool R_ValidateMesh(const R_Mesh *mesh) {
    if (!mesh || !mesh->vertices || !mesh->indices || !mesh->vertex_count || !mesh->index_count ||
        (uint64_t)mesh->vertex_count > UINT32_MAX || (uint64_t)mesh->index_count > UINT32_MAX ||
        mesh->index_count % 3 || (mesh->texture_count && !mesh->textures) || !mesh->materials ||
        !mesh->material_count || !mesh->batches || !mesh->batch_count)
        return false;

    size_t total_bytes = 0;
    /* The passes of one list share one texture table. Once a pass of the list being checked has validated it, the
     * following passes with the same table skip the walk over every texture. */
    const bool table_known = mesh->textures && mesh->textures == known_textures && mesh->texture_count == known_texture_count;
    for (size_t i = 0; !table_known && i < mesh->texture_count; ++i) {
        const R_Texture *texture = &mesh->textures[i];
        if (!texture->rgba8 || !texture->width || !texture->height ||
            texture->width > (SIZE_MAX - total_bytes) / ((size_t)4 * texture->height))
            return false;
        total_bytes += (size_t)texture->width * texture->height * 4u;
    }
    for (size_t i = 0; i < mesh->material_count; ++i) {
        const R_Material *material = &mesh->materials[i];
        if ((material->texture_index != R_TEXTURE_NONE &&
             material->texture_index >= mesh->texture_count) ||
            material->wrap_u > R_WRAP_MIRROR || material->wrap_v > R_WRAP_MIRROR ||
            material->filter > R_FILTER_LINEAR || material->alpha_mode > R_ALPHA_BLEND ||
            !isfinite(material->alpha_cutoff) || material->alpha_cutoff < 0.0f ||
            material->alpha_cutoff > 1.0f)
            return false;
    }
    size_t cursor = 0;
    for (size_t i = 0; i < mesh->batch_count; ++i) {
        const R_Batch *batch = &mesh->batches[i];
        if (batch->first_index != cursor || !batch->index_count || batch->index_count % 3 ||
            batch->index_count > mesh->index_count - cursor ||
            batch->material_index >= mesh->material_count)
            return false;
        cursor += batch->index_count;
    }
    if (cursor != mesh->index_count)
        return false;
    for (size_t i = 0; i < mesh->vertex_count; ++i)
        if (!finite_array(mesh->vertices[i].position, 3) ||
            !finite_array(mesh->vertices[i].color, 4) || !finite_array(mesh->vertices[i].uv, 2))
            return false;
    for (size_t i = 0; i < mesh->index_count; ++i)
        if (mesh->indices[i] >= mesh->vertex_count)
            return false;
    return true;
}

void R_PassInit(R_Pass *pass) {
    if (!pass)
        return;
    *pass = (R_Pass){0};
    pass->clear_depth = 1.0f;
    pass->projection.matrix[0] = 1.0f;
    pass->projection.matrix[5] = 1.0f;
    pass->projection.matrix[10] = 1.0f;
    pass->projection.matrix[15] = 1.0f;
    pass->model[0] = 1.0f;
    pass->model[5] = 1.0f;
    pass->model[10] = 1.0f;
    pass->model[15] = 1.0f;
}

R_DrawState R_DrawStateFromMaterial(const R_Material *material) {
    R_DrawState state = {.depth_test = true,
                         .depth_write = true,
                         .cull_mode = R_CULL_NONE,
                         .blend_mode = R_BLEND_NONE,
                         .alpha_compare = R_ALPHA_COMPARE_NONE,
                         .alpha_cutoff = 0.0f,
                         .combiner_mode = R_COMBINER_MODULATE,
                         .sampler = {.wrap_u = R_WRAP_REPEAT,
                                     .wrap_v = R_WRAP_REPEAT,
                                     .filter = R_FILTER_NEAREST}};
    if (!material)
        return state;
    state.combiner_mode =
        material->texture_index == R_TEXTURE_NONE ? R_COMBINER_UNTEXTURED : R_COMBINER_MODULATE;
    state.sampler.wrap_u = material->wrap_u;
    state.sampler.wrap_v = material->wrap_v;
    state.sampler.filter = material->filter;
    state.alpha_cutoff = material->alpha_cutoff;
    if (material->alpha_mode == R_ALPHA_MASK) {
        state.alpha_compare = R_ALPHA_COMPARE_THRESHOLD;
    } else if (material->alpha_mode == R_ALPHA_BLEND) {
        state.depth_write = false;
        state.blend_mode = R_BLEND_ALPHA;
    }
    return state;
}

bool R_ValidateDrawState(const R_DrawState *state) {
    if (!state)
        return false;
    for (size_t i = 0; i < R_COMBINE_SLOTS; ++i)
        if (state->combine[i] >= R_CI_COUNT)
            return false;
    for (size_t i = 0; i < 4; ++i)
        if (!isfinite(state->prim_color[i]) || !isfinite(state->env_color[i]))
            return false;
    for (size_t i = 0; i < 3; ++i)
        if (!isfinite(state->tint_color[i]))
            return false;
    if (!isfinite(state->tint_amount) || state->tint_amount < 0.0f || state->tint_amount > 1.0f)
        return false;
    return state->cull_mode <= R_CULL_BACK && state->blend_mode <= R_BLEND_SCREEN &&
           state->tile_shift_s <= 15u && state->tile_shift_t <= 15u &&
           state->alpha_compare <= R_ALPHA_COMPARE_DITHER && isfinite(state->alpha_cutoff) &&
           state->alpha_cutoff >= 0.0f && state->alpha_cutoff <= 1.0f &&
           state->combiner_mode <= R_COMBINER_GUEST && isfinite(state->glyph_shadow_strength) &&
           state->glyph_shadow_strength >= 0.0f && state->glyph_shadow_strength <= 1.0f &&
           state->sampler.wrap_u <= R_WRAP_MIRROR && state->sampler.wrap_v <= R_WRAP_MIRROR &&
           state->sampler.filter <= R_FILTER_LINEAR;
}

bool R_ValidateViewport(const R_Viewport *viewport) {
    if (!viewport)
        return false;
    if (!viewport->enabled)
        return true;
    return isfinite(viewport->x) && isfinite(viewport->y) && isfinite(viewport->width) &&
           isfinite(viewport->height) && isfinite(viewport->min_depth) &&
           isfinite(viewport->max_depth) && viewport->x >= 0.0f && viewport->y >= 0.0f &&
           viewport->width > 0.0f && viewport->height > 0.0f &&
           viewport->min_depth >= 0.0f && viewport->min_depth <= 1.0f &&
           viewport->max_depth >= 0.0f && viewport->max_depth <= 1.0f &&
           viewport->min_depth <= viewport->max_depth;
}

bool R_ValidateScissor(const R_Scissor *scissor) {
    if (!scissor)
        return false;
    if (!scissor->enabled)
        return true;
    return scissor->x >= 0 && scissor->y >= 0 && scissor->width > 0 && scissor->height > 0 &&
           scissor->width <= (uint32_t)INT32_MAX - (uint32_t)scissor->x &&
           scissor->height <= (uint32_t)INT32_MAX - (uint32_t)scissor->y;
}

static atomic_int g_fog_level = R_FOG_LEVEL_OFF;

bool R_FogSetLevel(int level) {
    if (level < R_FOG_LEVEL_OFF || level > R_FOG_LEVEL_VOLUMETRIC)
        return false;
    atomic_store(&g_fog_level, level);
    return true;
}

int R_FogGetLevel(void) {
    return atomic_load(&g_fog_level);
}

R_FogState R_FogResolve(const R_FogState *submitted) {
    R_FogState fog = *submitted;
    const int level = R_FogGetLevel();
    if (level == R_FOG_LEVEL_OFF || !fog.enabled) {
        fog.enabled = false;
    } else if (level == R_FOG_LEVEL_LINEAR) {
        if (fog.mode == R_FOG_VOLUMETRIC)
            fog.enabled = false;
    } else if (fog.mode == R_FOG_LINEAR_DEPTH) {
        fog.mode = R_FOG_VOLUMETRIC;
        fog.near_plane = (float)R_FOG_VOLUMETRIC_DENSITY_PER_MILLION * 1e-6f;
        fog.far_plane = (float)R_FOG_VOLUMETRIC_FALLOFF_PER_MILLION * 1e-6f;
    }
    return fog;
}

bool R_ValidateFog(const R_FogState *fog) {
    if (!fog)
        return false;
    if (fog->mode > R_FOG_VOLUMETRIC || fog->mix > R_FOG_MIX_ALPHA)
        return false;
    if (!fog->enabled)
        return true;
    if (!finite_array(fog->color, 4))
        return false;
    for (size_t i = 0; i < 4; ++i)
        if (fog->color[i] < 0.0f || fog->color[i] > 1.0f)
            return false;
    if (fog->mode == R_FOG_VOLUMETRIC)
        return isfinite(fog->near_plane) && isfinite(fog->far_plane) && fog->near_plane >= 0.0f &&
               fog->far_plane >= 0.0f;
    return isfinite(fog->near_plane) && isfinite(fog->far_plane) &&
           fog->far_plane > fog->near_plane;
}

bool R_ValidateLight(const R_LightState *light) {
    if (!light)
        return false;
    if (!light->enabled)
        return true;
    if (!finite_array(light->ambient, 3) || !finite_array(light->diffuse_color, 3) ||
        !finite_array(light->diffuse_direction, 3))
        return false;
    for (size_t i = 0; i < 3; ++i) {
        if (light->ambient[i] < 0.0f || light->ambient[i] > 1.0f ||
            light->diffuse_color[i] < 0.0f || light->diffuse_color[i] > 1.0f ||
            light->diffuse_direction[i] < -1.0f || light->diffuse_direction[i] > 1.0f)
            return false;
    }
    return true;
}

void R_LightShadeVertex(const R_LightState *light, const float normal[3], float color[4]) {
    const float length = sqrtf(normal[0] * normal[0] + normal[1] * normal[1] + normal[2] * normal[2]);
    float facing = 0.0f;
    if (length > 1e-12f) {
        const float *d = light->diffuse_direction;
        facing = (normal[0] * d[0] + normal[1] * d[1] + normal[2] * d[2]) / length;
        if (facing < 0.0f)
            facing = 0.0f;
    }
    for (int k = 0; k < 3; ++k) {
        float shade = light->ambient[k] + light->diffuse_color[k] * facing;
        if (shade > 1.0f)
            shade = 1.0f;
        color[k] *= shade;
    }
}

bool R_ValidatePass(const R_Pass *pass) {
    if (!pass)
        return false;
    if ((pass->clear_flags & ~(uint32_t)R_CLEAR_ALL) != 0 || !finite_array(pass->clear_color, 4) ||
        !isfinite(pass->clear_depth) || pass->clear_depth < 0.0f || pass->clear_depth > 1.0f ||
        !finite_array(pass->projection.matrix, 16) || !R_ValidateViewport(&pass->viewport) ||
        !R_ValidateScissor(&pass->scissor) || !R_ValidateFog(&pass->fog) ||
        !R_ValidateLight(&pass->lighting) || pass->texture_filter > R_TEXFILTER_POINT ||
        (pass->draw_state_count > 0 && !pass->draw_states))
        return false;
    for (size_t i = 0; i < pass->draw_state_count; ++i)
        if (!R_ValidateDrawState(&pass->draw_states[i]))
            return false;
    if (pass->lit) {
        const R_LightSet *set = pass->lights;
        if (!set || !pass->has_mesh || !pass->mesh.normals || !finite_array(pass->model, 16) ||
            set->world_light_count > set->light_count || (set->light_count && !set->lights) ||
            (set->caster_count && !set->casters) || !finite_array(set->camera, 3))
            return false;
        for (size_t i = 0; i < pass->mesh.vertex_count; ++i)
            if (!finite_array(pass->mesh.normals[i], 3))
                return false;
    }
    if (pass->has_mesh) {
        if (!R_ValidateMesh(&pass->mesh))
            return false;
        for (size_t i = 0; i < pass->mesh.batch_count; ++i) {
            const R_Batch *batch = &pass->mesh.batches[i];
            if (pass->draw_state_count > 0) {
                if (batch->draw_state_index >= pass->draw_state_count)
                    return false;
            } else if (batch->draw_state_index != 0) {
                return false;
            }
        }
    }
    return true;
}

bool R_SubmitPass(R_CommandList *list, const R_Pass *pass) {
    if (!list)
        return false;
    /* A pass with the texture table of the pass before it, in the same list, need not walk the table again. */
    if (pass && pass->has_mesh && list->pass_count && list->passes[list->pass_count - 1].has_mesh) {
        known_textures = list->passes[list->pass_count - 1].mesh.textures;
        known_texture_count = list->passes[list->pass_count - 1].mesh.texture_count;
    }
    const bool valid = R_ValidatePass(pass);
    known_textures = NULL;
    known_texture_count = 0;
    if (!valid)
        return false;
    if (list->pass_count >= list->pass_capacity) {
        const size_t capacity = list->pass_capacity ? list->pass_capacity * 2 : 4;
        if (capacity <= list->pass_capacity || capacity > SIZE_MAX / sizeof(R_Pass))
            return false;
        R_Pass *grown = realloc(list->passes, capacity * sizeof(R_Pass));
        if (!grown)
            return false;
        list->passes = grown;
        list->pass_capacity = capacity;
    }
    list->passes[list->pass_count++] = *pass;
    return true;
}

static size_t mesh_texture_bytes(const R_Mesh *mesh) {
    size_t bytes = 0;
    for (size_t i = 0; i < mesh->texture_count; ++i)
        bytes += (size_t)mesh->textures[i].width * mesh->textures[i].height * 4u;
    return bytes;
}

bool R_Validate(const R_CommandList *list) {
    if (!list || !finite_array(list->clear, 4) || (list->pass_count && !list->passes))
        return false;
    bool ok = true;
    for (size_t i = 0; ok && i < list->pass_count; ++i) {
        ok = R_ValidatePass(&list->passes[i]);
        if (ok && list->passes[i].has_mesh) {
            known_textures = list->passes[i].mesh.textures;
            known_texture_count = list->passes[i].mesh.texture_count;
        }
    }
    known_textures = NULL;
    known_texture_count = 0;
    return ok;
}

void R_ComputeStats(const R_CommandList *list, R_RenderStats *stats) {
    if (!stats)
        return;
    *stats = (R_RenderStats){0};
    if (!list)
        return;
    stats->retired_gbi_commands = list->retired_gbi_commands;
    if (list->pass_count > 0) {
        typedef struct {
            const R_Texture *textures;
            size_t count;
        } TableKey;
        TableKey tables[8];
        size_t table_seen = 0;
        stats->pass_count = (uint32_t)list->pass_count;
        for (size_t i = 0; i < list->pass_count; ++i) {
            const R_Pass *pass = &list->passes[i];
            if (!pass->has_mesh)
                continue;
            stats->batch_count += (uint32_t)pass->mesh.batch_count;
            stats->triangle_count += (uint32_t)(pass->mesh.index_count / 3u);
            /* Each distinct texture table counts once. Lists share one table, so a short list of the tables seen so far
             * answers without walking every earlier pass. A list with more than eight tables falls back to the walk. */
            bool seen = false;
            for (size_t k = 0; k < table_seen && !seen; ++k)
                seen = tables[k].textures == pass->mesh.textures && tables[k].count == pass->mesh.texture_count;
            if (!seen && table_seen == 8u) {
                for (size_t prev = 0; prev < i && !seen; ++prev)
                    seen = list->passes[prev].has_mesh && list->passes[prev].mesh.textures == pass->mesh.textures &&
                           list->passes[prev].mesh.texture_count == pass->mesh.texture_count;
            }
            if (!seen) {
                if (table_seen < 8u)
                    tables[table_seen++] = (TableKey){pass->mesh.textures, pass->mesh.texture_count};
                stats->texture_bytes += (uint64_t)mesh_texture_bytes(&pass->mesh);
            }
        }
    }
}
