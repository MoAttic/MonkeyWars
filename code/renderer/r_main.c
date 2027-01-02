/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "motech/status.h"
#include "r_draw.h"
#include "r_public.h"
#include "motech/fill.h"
#include <math.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static_assert(sizeof(R_Vertex) == 9 * sizeof(float), "vertex layout must be packed");

/* The arrays of one joined pass. They are kept when the list is emptied, so a steady frame allocates nothing. */
typedef struct {
    R_Vertex *vertices;
    float (*normals)[3];
    uint32_t *indices;
    R_Batch *batches;
    R_Material *materials;
    R_DrawState *states;
    uint32_t *spare; /* what a grouping of the batches works in */
    size_t vertex_capacity, normal_capacity, index_capacity, batch_capacity, material_capacity, state_capacity;
    size_t spare_capacity;
} Joined;

/* The one allocation behind list->passes: the joined arrays, then the passes. */
typedef struct {
    Joined *slots;
    size_t made, capacity, used;
    R_Pass passes[];
} PassBlock;

static PassBlock *block_of(const R_CommandList *list) {
    return list->passes ? (PassBlock *)(void *)((unsigned char *)list->passes - offsetof(PassBlock, passes)) : NULL;
}

void R_Free(R_CommandList *list) {
    if (!list)
        return;
    PassBlock *block = block_of(list);
    for (size_t i = 0; block && i < block->made; ++i) {
        Joined *slot = &block->slots[i];
        free(slot->vertices);
        free(slot->normals);
        free(slot->indices);
        free(slot->batches);
        free(slot->materials);
        free(slot->states);
        free(slot->spare);
    }
    if (block)
        free(block->slots);
    free(block);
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

/* The texture table of a mesh. The passes of one list share one table. Once a pass of the list being checked has validated
 * it, the following passes with the same table skip the walk over every texture. */
static bool mesh_table_ok(const R_Mesh *mesh) {
    if (mesh->texture_count && !mesh->textures)
        return false;
    if (mesh->textures && mesh->textures == known_textures && mesh->texture_count == known_texture_count)
        return true;
    size_t total_bytes = 0;
    for (size_t i = 0; i < mesh->texture_count; ++i) {
        const R_Texture *texture = &mesh->textures[i];
        if (!texture->rgba8 || !texture->width || !texture->height)
            return false;
        if (texture->width > (SIZE_MAX - total_bytes) / ((size_t)4 * texture->height))
            return false;
        total_bytes += (size_t)texture->width * texture->height * 4u;
    }
    return true;
}

/* True for a number from 0 to 1. */
static bool in_unit(float value) { return isfinite(value) && value >= 0.0f && value <= 1.0f; }

/* The arrays of one kept mesh, which data points at. */
typedef struct {
    R_WorldData data;
    R_Vertex *vertices;
    float (*normals)[3];
    uint32_t *indices;
    R_VertexRange *recolored;
    size_t recolored_capacity;
} KeptMesh;

/* Every kept mesh. Written only while no device draws (r_public.h). */
static struct {
    KeptMesh **meshes;
    size_t count, capacity;
    uint32_t last_id;
} kept;

static size_t kept_at(uint32_t id) {
    size_t at = 0;
    while (at < kept.count && kept.meshes[at]->data.id != id)
        ++at;
    return at;
}

const R_WorldData *R_WorldMeshFind(uint32_t id) {
    const size_t at = kept_at(id);
    return at < kept.count ? &kept.meshes[at]->data : NULL;
}

static void kept_free(KeptMesh *mesh) {
    if (!mesh)
        return;
    free(mesh->vertices);
    free(mesh->normals);
    free(mesh->indices);
    free(mesh->recolored);
    free(mesh);
}

/* Copies the caller's vertices into the layout the devices draw. False for a value that is not finite. */
static bool kept_fill(KeptMesh *mesh, const MoTechSceneVertex *vertices, size_t count) {
    for (size_t i = 0; i < count; ++i) {
        const MoTechSceneVertex *from = &vertices[i];
        R_Vertex *to = &mesh->vertices[i];
        *to = (R_Vertex){.position = {from->position.x, from->position.y, from->position.z},
                         .uv = {from->u, from->v}};
        memcpy(to->color, from->color, sizeof to->color);
        mesh->normals[i][0] = from->normal.x;
        mesh->normals[i][1] = from->normal.y;
        mesh->normals[i][2] = from->normal.z;
        const bool placed = finite_array(to->position, 3) && finite_array(mesh->normals[i], 3);
        const bool painted = finite_array(to->color, 4) && finite_array(to->uv, 2);
        if (!placed || !painted)
            return false;
    }
    return true;
}

static bool kept_room(void) {
    if (kept.count < kept.capacity)
        return true;
    const size_t next = kept.capacity ? kept.capacity * 2u : 8u;
    KeptMesh **grown = realloc((void *)kept.meshes, next * sizeof *grown);
    if (!grown)
        return false;
    kept.meshes = grown;
    kept.capacity = next;
    return true;
}

/* MOTECH_OK for triangles whose corners are all there. */
static int kept_check(size_t vertex_count, const uint32_t *indices, size_t index_count) {
    if (!vertex_count || !index_count || index_count % 3)
        return MOTECH_ERR_INVALID;
    if ((uint64_t)vertex_count > UINT32_MAX || (uint64_t)index_count > UINT32_MAX)
        return MOTECH_ERR_FULL;
    for (size_t i = 0; i < index_count; ++i)
        if (indices[i] >= vertex_count)
            return MOTECH_ERR_INVALID;
    return MOTECH_OK;
}

/* A mesh with room for its arrays and its place in the list, or NULL without memory. */
static KeptMesh *kept_new(size_t vertex_count, size_t index_count) {
    KeptMesh *mesh = calloc(1, sizeof *mesh);
    if (!mesh)
        return NULL;
    mesh->vertices = calloc(vertex_count, sizeof *mesh->vertices);
    mesh->normals = calloc(vertex_count, sizeof *mesh->normals);
    mesh->indices = calloc(index_count, sizeof *mesh->indices);
    const bool corners = mesh->vertices && mesh->normals;
    if (!corners || !mesh->indices || !kept_room()) {
        kept_free(mesh);
        return NULL;
    }
    return mesh;
}

int R_WorldMeshCreate(const MoTechSceneVertex *vertices, size_t vertex_count, const uint32_t *indices, size_t index_count,
                      uint32_t *out) {
    if (!vertices || !indices || !out)
        return MOTECH_ERR_INVALID;
    const int checked = kept_check(vertex_count, indices, index_count);
    if (checked != MOTECH_OK)
        return checked;
    if (kept.last_id == UINT32_MAX)
        return MOTECH_ERR_FULL;
    KeptMesh *mesh = kept_new(vertex_count, index_count);
    if (!mesh)
        return MOTECH_ERR_NOMEM;
    if (!kept_fill(mesh, vertices, vertex_count)) {
        kept_free(mesh);
        return MOTECH_ERR_INVALID;
    }
    memcpy(mesh->indices, indices, index_count * sizeof *indices);
    mesh->data = (R_WorldData){.id = ++kept.last_id,
                               .vertices = mesh->vertices,
                               .normals = (const float(*)[3])mesh->normals,
                               .indices = mesh->indices,
                               .vertex_count = vertex_count,
                               .index_count = index_count};
    kept.meshes[kept.count++] = mesh;
    *out = mesh->data.id;
    return MOTECH_OK;
}

/* Notes a range whose colours change, once. */
static bool kept_note(KeptMesh *mesh, uint32_t first, uint32_t count) {
    for (size_t i = 0; i < mesh->data.recolored_count; ++i)
        if (mesh->recolored[i].first == first && mesh->recolored[i].count == count)
            return true;
    if (mesh->data.recolored_count == mesh->recolored_capacity) {
        const size_t next = mesh->recolored_capacity ? mesh->recolored_capacity * 2u : 8u;
        R_VertexRange *grown = realloc(mesh->recolored, next * sizeof *grown);
        if (!grown)
            return false;
        mesh->recolored = grown;
        mesh->recolored_capacity = next;
        mesh->data.recolored = grown;
    }
    mesh->recolored[mesh->data.recolored_count++] = (R_VertexRange){first, count};
    return true;
}

int R_WorldMeshRecolor(uint32_t id, uint32_t first_vertex, const float *rgba, uint32_t count) {
    const size_t at = kept_at(id);
    if (at == kept.count)
        return MOTECH_ERR_NOT_FOUND;
    KeptMesh *mesh = kept.meshes[at];
    if (!rgba || !count || (uint64_t)first_vertex + count > mesh->data.vertex_count)
        return MOTECH_ERR_INVALID;
    if (!finite_array(rgba, (size_t)count * 4u))
        return MOTECH_ERR_INVALID;
    if (!kept_note(mesh, first_vertex, count))
        return MOTECH_ERR_NOMEM;
    for (size_t i = 0; i < count; ++i)
        memcpy(mesh->vertices[first_vertex + i].color, rgba + i * 4u, sizeof mesh->vertices->color);
    ++mesh->data.colors;
    return MOTECH_OK;
}

void R_WorldMeshDestroy(uint32_t id) {
    const size_t at = kept_at(id);
    if (at == kept.count)
        return;
    kept_free(kept.meshes[at]);
    kept.meshes[at] = kept.meshes[--kept.count];
    if (!kept.count) {
        free((void *)kept.meshes);
        kept.meshes = NULL;
        kept.capacity = 0;
    }
}

/* True for a box whose low corner is at most its high one on every axis. A number that is not finite fails. */
static bool box_ok(const MoTechLightBox *box) {
    const float low[3] = {box->low.x, box->low.y, box->low.z}, high[3] = {box->high.x, box->high.y, box->high.z};
    if (!finite_array(low, 3) || !finite_array(high, 3))
        return false;
    return low[0] <= high[0] && low[1] <= high[1] && low[2] <= high[2];
}

/* True for a range inside a mesh that is kept, named without arrays of its own. */
static bool kept_range_ok(const R_Mesh *mesh) {
    const bool arrays = mesh->vertices || mesh->indices || mesh->normals;
    const bool boxes = box_ok(&mesh->box) && box_ok(&mesh->faces);
    if (arrays || mesh->first_index % 3 || !boxes)
        return false;
    const R_WorldData *data = R_WorldMeshFind(mesh->world_mesh);
    return data && mesh->vertex_count == data->vertex_count &&
           (uint64_t)mesh->first_index + mesh->index_count <= data->index_count;
}

bool R_PassResolve(const R_Pass *pass, R_Pass *out) {
    *out = *pass;
    if (!pass->has_mesh || !pass->mesh.world_mesh)
        return true;
    const R_WorldData *data = R_WorldMeshFind(pass->mesh.world_mesh);
    if (!data || (uint64_t)pass->mesh.first_index + pass->mesh.index_count > data->index_count)
        return false;
    out->mesh.vertices = data->vertices;
    out->mesh.indices = data->indices + pass->mesh.first_index;
    out->mesh.normals = pass->lit ? data->normals : NULL;
    return true;
}

bool R_ListResolve(const R_CommandList *list, R_CommandList *out, R_Pass **scratch, size_t *capacity) {
    *out = *list;
    size_t at = 0;
    while (at < list->pass_count && !(list->passes[at].has_mesh && list->passes[at].mesh.world_mesh))
        ++at;
    if (at == list->pass_count)
        return true;
    if (*capacity < list->pass_count) {
        R_Pass *grown = realloc(*scratch, list->pass_count * sizeof *grown);
        if (!grown)
            return false;
        *scratch = grown;
        *capacity = list->pass_count;
    }
    for (size_t p = 0; p < list->pass_count; ++p)
        if (!R_PassResolve(&list->passes[p], &(*scratch)[p]))
            return false;
    out->passes = *scratch;
    out->pass_capacity = list->pass_count;
    return true;
}

/* The arrays of a mesh and how many entries they hold. */
static bool mesh_arrays_ok(const R_Mesh *mesh) {
    if (!mesh)
        return false;
    const bool held = mesh->world_mesh ? kept_range_ok(mesh) : mesh->vertices && mesh->indices && !mesh->first_index;
    if (!held)
        return false;
    if (!mesh->vertex_count || !mesh->index_count || mesh->index_count % 3)
        return false;
    if ((uint64_t)mesh->vertex_count > UINT32_MAX || (uint64_t)mesh->index_count > UINT32_MAX)
        return false;
    if (!mesh->materials || !mesh->material_count)
        return false;
    return mesh->batches && mesh->batch_count;
}

/* The images a material fades into: none, or two of the table with a normal map on every image or on none. */
static bool material_later_ok(const R_Mesh *mesh, const R_Material *material) {
    const bool fades = material->later_texture[0] != 0;
    for (int i = 0; i < 2; ++i) {
        if ((material->later_texture[i] != 0) != fades || material->later_texture[i] > mesh->texture_count)
            return false;
        const bool bumped = fades && material->normal_map != 0;
        if ((material->later_normal[i] != 0) != bumped || material->later_normal[i] > mesh->texture_count)
            return false;
    }
    return !fades || material->texture_index != R_TEXTURE_NONE;
}

/* The images a material of the mesh names. */
static bool material_textures_ok(const R_Mesh *mesh, const R_Material *material) {
    if (material->texture_index != R_TEXTURE_NONE && material->texture_index >= mesh->texture_count)
        return false;
    return material->normal_map <= mesh->texture_count && material_later_ok(mesh, material);
}

bool R_ImagePlayOk(const R_ImagePlay *play) {
    const bool placed = play->place >= -R_PLAY_RATE_MAX && play->place <= 1.0f;
    return placed && play->rate >= 0.0f && play->rate <= R_PLAY_RATE_MAX;
}

void R_MaterialPlay(R_Material *material, const R_ImagePlay *play) {
    material->texture_index = play->images[0];
    material->later_texture[0] = play->images[1] + 1u;
    material->later_texture[1] = play->images[2] + 1u;
    material->clock_place = play->place;
    material->clock_rate = play->rate;
}

static bool material_ok(const R_Mesh *mesh, const R_Material *material) {
    if (!material_textures_ok(mesh, material))
        return false;
    if (material->wrap_u > R_WRAP_MIRROR || material->wrap_v > R_WRAP_MIRROR)
        return false;
    if (material->filter > R_FILTER_LINEAR || material->alpha_mode > R_ALPHA_BLEND)
        return false;
    const R_ImagePlay clock = {.place = material->clock_place, .rate = material->clock_rate};
    return in_unit(material->alpha_cutoff) && R_ImagePlayOk(&clock);
}

/* True when the batches cover the indices of the mesh in order, with no gap. */
static bool batches_ok(const R_Mesh *mesh) {
    size_t cursor = 0;
    for (size_t i = 0; i < mesh->batch_count; ++i) {
        const R_Batch *batch = &mesh->batches[i];
        if (batch->first_index != cursor || !batch->index_count || batch->index_count % 3)
            return false;
        if (batch->index_count > mesh->index_count - cursor || batch->material_index >= mesh->material_count)
            return false;
        cursor += batch->index_count;
    }
    return cursor == mesh->index_count;
}

/* The arrays of a mesh, its texture table, its materials and its batches. It reads no vertex and no index. */
static bool mesh_shape_ok(const R_Mesh *mesh) {
    if (!mesh_arrays_ok(mesh) || !mesh_table_ok(mesh))
        return false;
    for (size_t i = 0; i < mesh->material_count; ++i)
        if (!material_ok(mesh, &mesh->materials[i]))
            return false;
    return batches_ok(mesh);
}

/* The values of the vertices and the indices of a mesh whose shape is right. */
static bool mesh_values_ok(const R_Mesh *mesh) {
    if (mesh->world_mesh)
        return true; /* checked when the mesh was made and recoloured */
    for (size_t i = 0; i < mesh->vertex_count; ++i)
        if (!finite_array(mesh->vertices[i].position, 3) ||
            !finite_array(mesh->vertices[i].color, 4) || !finite_array(mesh->vertices[i].uv, 2))
            return false;
    for (size_t i = 0; i < mesh->index_count; ++i)
        if (mesh->indices[i] >= mesh->vertex_count)
            return false;
    return true;
}

bool R_ValidateMesh(const R_Mesh *mesh) {
    return mesh_shape_ok(mesh) && mesh_values_ok(mesh);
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

/* The colours of a draw state and how much of its tint shows. */
static bool state_colors_ok(const R_DrawState *state) {
    for (size_t i = 0; i < 4; ++i)
        if (!isfinite(state->prim_color[i]) || !isfinite(state->env_color[i]))
            return false;
    for (size_t i = 0; i < 3; ++i)
        if (!isfinite(state->tint_color[i]))
            return false;
    return in_unit(state->tint_amount);
}

/* The modes of a draw state that choose the pipeline and the sampler. */
static bool state_modes_ok(const R_DrawState *state) {
    if (state->cull_mode > R_CULL_BACK || state->blend_mode > R_BLEND_SCREEN)
        return false;
    if (state->tile_shift_s > 15u || state->tile_shift_t > 15u)
        return false;
    if (state->alpha_compare > R_ALPHA_COMPARE_DITHER || state->combiner_mode > R_COMBINER_FXAA)
        return false;
    if (state->sampler.wrap_u > R_WRAP_MIRROR || state->sampler.wrap_v > R_WRAP_MIRROR)
        return false;
    return state->sampler.filter <= R_FILTER_PICTURE;
}

bool R_ValidateDrawState(const R_DrawState *state) {
    if (!state)
        return false;
    for (size_t i = 0; i < R_COMBINE_SLOTS; ++i)
        if (state->combine[i] >= R_CI_COUNT)
            return false;
    if (!state_colors_ok(state) || !state_modes_ok(state))
        return false;
    if (!isfinite(state->soft) || state->soft < 0.0f)
        return false;
    return in_unit(state->alpha_cutoff) && in_unit(state->glyph_shadow_strength);
}

bool R_ValidateViewport(const R_Viewport *viewport) {
    if (!viewport)
        return false;
    if (!viewport->enabled)
        return true;
    if (!isfinite(viewport->x) || !isfinite(viewport->y))
        return false;
    if (!isfinite(viewport->width) || !isfinite(viewport->height))
        return false;
    if (viewport->x < 0.0f || viewport->y < 0.0f)
        return false;
    if (viewport->width <= 0.0f || viewport->height <= 0.0f)
        return false;
    return in_unit(viewport->min_depth) && in_unit(viewport->max_depth) && viewport->min_depth <= viewport->max_depth;
}

bool R_ValidateScissor(const R_Scissor *scissor) {
    if (!scissor)
        return false;
    if (!scissor->enabled)
        return true;
    const bool placed = scissor->x >= 0 && scissor->y >= 0;
    const bool sized = scissor->width > 0 && scissor->height > 0;
    if (!placed || !sized)
        return false;
    return scissor->width <= (uint32_t)INT32_MAX - (uint32_t)scissor->x &&
           scissor->height <= (uint32_t)INT32_MAX - (uint32_t)scissor->y;
}

static atomic_int g_fog_level = R_FOG_LEVEL_OFF;

bool R_FogSetLevel(int level) {
    if (level < R_FOG_LEVEL_OFF || level > R_FOG_LEVEL_ENHANCED)
        return false;
    atomic_store(&g_fog_level, level);
    return true;
}

int R_FogGetLevel(void) {
    return atomic_load(&g_fog_level);
}

R_FogState R_FogResolve(const R_FogState *submitted) {
    if (!submitted)
        return (R_FogState){0};
    R_FogState fog = *submitted;
    const int level = R_FogGetLevel();
    if (level == R_FOG_LEVEL_OFF || !fog.enabled) {
        fog.enabled = false;
    } else if (level == R_FOG_LEVEL_LINEAR) {
        if (fog.mode == R_FOG_ENHANCED)
            fog.enabled = false;
    } else if (fog.mode == R_FOG_LINEAR_DEPTH) {
        fog.mode = R_FOG_ENHANCED;
    }
    return fog;
}

bool R_ValidateFog(const R_FogState *fog) {
    if (!fog)
        return false;
    if (fog->mode > R_FOG_ENHANCED || fog->mix > R_FOG_MIX_ALPHA)
        return false;
    if (!fog->enabled)
        return true;
    if (!finite_array(fog->color, 4))
        return false;
    for (size_t i = 0; i < 4; ++i)
        if (fog->color[i] < 0.0f || fog->color[i] > 1.0f)
            return false;
    return isfinite(fog->near_plane) && isfinite(fog->far_plane) &&
           fog->far_plane > fog->near_plane;
}

/* Tells whether the light behind a surface is one the shaders take: a grey of 0 to 1 and a direction in the unit box. */
static bool rim_valid(const R_LightState *light) {
    if (!(light->rim >= 0.0f) || light->rim > 1.0f || !finite_array(light->rim_direction, 3))
        return false;
    return fabsf(light->rim_direction[0]) <= 1.0f && fabsf(light->rim_direction[1]) <= 1.0f &&
           fabsf(light->rim_direction[2]) <= 1.0f;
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
        const bool ambient_out = light->ambient[i] < 0.0f || light->ambient[i] > 1.0f;
        const bool diffuse_out = light->diffuse_color[i] < 0.0f || light->diffuse_color[i] > 1.0f;
        const bool direction_out = light->diffuse_direction[i] < -1.0f || light->diffuse_direction[i] > 1.0f;
        if (ambient_out || diffuse_out || direction_out)
            return false;
    }
    return rim_valid(light);
}

void R_LightShadeVertex(const R_LightState *light, const float normal[3], float color[4]) {
    if (!light || !normal || !color)
        return;
    const float length = sqrtf(normal[0] * normal[0] + normal[1] * normal[1] + normal[2] * normal[2]);
    float facing = 0.0f;
    /* A normal that is not finite, or whose length overflows, gets the ambient term alone: inf / inf is NaN. */
    if (length > 1e-12f && isfinite(length)) {
        const float *d = light->diffuse_direction;
        facing = fmaxf((normal[0] * d[0] + normal[1] * d[1] + normal[2] * d[2]) / length, 0.0f);
    }
    for (int k = 0; k < 3; ++k) {
        float shade = light->ambient[k] + light->diffuse_color[k] * facing;
        if (shade > 1.0f)
            shade = 1.0f;
        color[k] *= shade;
    }
}

/* True for a sound texture table that every material of a checked pass names a texture of. The table can change while the rest
 * of the pass stays, and only a shorter one than the materials were checked against can lack a texture. */
static bool pass_textures_ok(const R_Pass *pass) {
    const R_Mesh *mesh = &pass->mesh;
    if (!mesh_table_ok(mesh))
        return false;
    if (pass->checked_textures && mesh->texture_count >= pass->checked_textures)
        return true;
    for (size_t i = 0; i < mesh->material_count; ++i)
        if (!material_textures_ok(mesh, &mesh->materials[i]))
            return false;
    return true;
}

static bool same_view(const R_Pass *a, const R_Pass *b) {
    return memcmp(&a->projection, &b->projection, sizeof a->projection) == 0 &&
           memcmp(&a->viewport, &b->viewport, sizeof a->viewport) == 0 &&
           memcmp(&a->scissor, &b->scissor, sizeof a->scissor) == 0;
}

/* The view a pass is seen through. The draws of a view follow each other, so most hold the bytes of last, a pass that was
 * checked, and equal bytes are as sound. */
static bool pass_view_ok(const R_Pass *pass, const R_Pass *last) {
    if (last && same_view(pass, last))
        return true;
    return finite_array(pass->projection.matrix, 16) && R_ValidateViewport(&pass->viewport) &&
           R_ValidateScissor(&pass->scissor);
}

/* The fog and the light of a pass, as pass_view_ok. */
static bool pass_air_ok(const R_Pass *pass, const R_Pass *last) {
    if (last && memcmp(&pass->fog, &last->fog, sizeof pass->fog) == 0 &&
        memcmp(&pass->lighting, &last->lighting, sizeof pass->lighting) == 0)
        return true;
    return R_ValidateFog(&pass->fog) && R_ValidateLight(&pass->lighting);
}

/* What a pass clears and how it is placed on the target. */
static bool pass_target_ok(const R_Pass *pass, const R_Pass *last) {
    if ((pass->clear_flags & ~(uint32_t)R_CLEAR_ALL) != 0)
        return false;
    if (!finite_array(pass->clear_color, 4) || !in_unit(pass->clear_depth))
        return false;
    return finite_array(pass->step, 3) && finite_array(pass->turn, 2) && pass_view_ok(pass, last);
}

/* The state of a pass beside its target, its light set and its mesh. */
static bool pass_state_ok(const R_Pass *pass, const R_Pass *last) {
    if (!pass_air_ok(pass, last))
        return false;
    if (pass->texture_filter > R_TEXFILTER_POINT)
        return false;
    const bool shadowed = pass->own_shadow || pass->own_shots;
    const bool shaded = pass->relief || pass->pickup || shadowed;
    if (shaded && !pass->lit)
        return false;
    return !pass->draw_state_count || pass->draw_states;
}

/* How many lights and tiles a light set names, and that it holds them. */
static bool light_counts_ok(const R_LightSet *set) {
    const bool lights = set->light_count || set->preview_count || set->outline_count;
    const bool unheld = lights && !set->lights;
    if (set->world_light_count > set->light_count || unheld)
        return false;
    const bool tiles = set->tiles && set->atlas_side;
    if (set->tile_count && !tiles)
        return false;
    if (set->rig_count > set->world_light_count || set->room_count > set->world_light_count - set->rig_count)
        return false;
    return set->rig_count + set->room_count <= (set->linear ? (size_t)R_LEVEL_LIGHTS : set->world_light_count);
}

/* The colours, directions and amounts of a light set. */
static bool light_values_ok(const R_LightSet *set) {
    if (!finite_array(set->camera, 3) || !finite_array(set->rig_sky, 3) || !finite_array(set->rig_ground, 3))
        return false;
    if (!finite_array(set->rig_shadow_tint, 3) || !finite_array(set->rig_rim, 3))
        return false;
    if (!finite_array(set->rig_rim_direction, 3))
        return false;
    return isfinite(set->rig_ceiling) && isfinite(set->exposure) && isfinite(set->bake_scale);
}

/* A preview that shades itself names a light row of its own, after the lights of the frame. */
static bool own_shadow_ok(const R_Pass *pass, const R_LightSet *set) {
    if (!pass->own_shadow)
        return true;
    if (pass->rig || !pass->lighting.enabled)
        return false;
    return pass->own_shadow > set->light_count && pass->own_shadow <= set->light_count + set->preview_count;
}

/* The light behind a preview shows on the outline of its body alone, so a lit pass has both or none. */
static bool outline_ok(const R_Pass *pass, const R_LightSet *set) {
    const bool rimmed = pass->lighting.enabled && pass->lighting.rim > 0.0f;
    return rimmed ? pass->outline > 0 && pass->outline <= set->outline_count : pass->outline == 0;
}

/* What a pass takes from the rig and from the baked images of its level. */
static bool pass_rig_ok(const R_Pass *pass, const R_LightSet *set) {
    const bool rig_missing = pass->rig && !set->rig_on;
    const bool pickup_unrigged = pass->pickup && !pass->rig;
    if (rig_missing || pickup_unrigged)
        return false;
    const bool placed = pass->baked || pass->body_light;
    if (pass->rig && set->linear && !placed)
        return false;
    if (!pass->baked)
        return true;
    return set->linear && set->bake_light < pass->mesh.texture_count && set->bake_visibility < pass->mesh.texture_count;
}

/* The light set of a lit pass. The lit passes of a frame name one set, so it is checked beside the first of them and not again. */
static bool pass_set_ok(const R_Pass *pass, const R_Pass *last) {
    if (last && last->lit && last->lights == pass->lights)
        return true;
    return light_counts_ok(pass->lights) && light_values_ok(pass->lights);
}

/* The light set of a lit pass and the normals it reads. */
static bool pass_lit_ok(const R_Pass *pass, R_Checked known, const R_Pass *last) {
    const R_LightSet *set = pass->lights;
    const bool normals = pass->mesh.normals || pass->mesh.world_mesh;
    if (!set || !pass->has_mesh || !normals)
        return false;
    if (!finite_array(pass->model, 16) || !pass_set_ok(pass, last))
        return false;
    if (!pass_rig_ok(pass, set) || !own_shadow_ok(pass, set) || !outline_ok(pass, set))
        return false;
    for (size_t i = 0; known == R_CHECKED_NONE && pass->mesh.normals && i < pass->mesh.vertex_count; ++i)
        if (!finite_array(pass->mesh.normals[i], 3))
            return false;
    return true;
}

/* A kept mesh stands where it is. */
static bool kept_pass_ok(const R_Pass *pass) {
    static const float identity[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    for (size_t i = 0; i < 16; ++i)
        if (pass->model[i] != identity[i])
            return false;
    return !pass->moves && kept_range_ok(&pass->mesh);
}

/* The mesh of a pass, and that each batch names a draw state the pass has. */
static bool pass_mesh_ok(const R_Pass *pass, R_Checked known) {
    /* A kept mesh can go while a pass still names it, so a checked mark does not cover it. */
    if (pass->mesh.world_mesh && !kept_pass_ok(pass))
        return false;
    if (known == R_CHECKED_ALL)
        return pass_textures_ok(pass);
    if (!mesh_shape_ok(&pass->mesh))
        return false;
    if (known == R_CHECKED_NONE && !mesh_values_ok(&pass->mesh))
        return false;
    /* A pass with no draw states takes those of its materials, which its batches name by 0. */
    const size_t states = pass->draw_state_count > 0 ? pass->draw_state_count : 1u;
    for (size_t i = 0; i < pass->mesh.batch_count; ++i)
        if (pass->mesh.batches[i].draw_state_index >= states)
            return false;
    return true;
}

/* Validates a pass but for what known says was validated before, beside last, a checked pass or NULL. */
static bool pass_ok(const R_Pass *pass, R_Checked known, const R_Pass *last) {
    if (!pass_target_ok(pass, last) || !pass_state_ok(pass, last))
        return false;
    for (size_t i = 0; known != R_CHECKED_ALL && i < pass->draw_state_count; ++i)
        if (!R_ValidateDrawState(&pass->draw_states[i]))
            return false;
    if (pass->lit && !pass_lit_ok(pass, known, last))
        return false;
    return !pass->has_mesh || pass_mesh_ok(pass, known);
}

bool R_ValidatePass(const R_Pass *pass) {
    return pass && pass_ok(pass, R_CHECKED_NONE, NULL);
}

/* Validates what the checked mark of a pass leaves open. */
static bool pass_open_ok(const R_Pass *pass, const R_Pass *last) {
    return pass->checked <= R_CHECKED_ALL && pass_ok(pass, (R_Checked)pass->checked, last);
}

/* Marks a pass whose every part was checked, against the texture table it holds now. */
static void checked_mark(R_Pass *pass) {
    const size_t textures = pass->has_mesh ? pass->mesh.texture_count : 0;
    pass->checked = R_CHECKED_ALL;
    pass->checked_textures = textures <= UINT32_MAX ? (uint32_t)textures : 0;
}

bool R_CheckPass(R_Pass *pass, bool table_known, const R_Pass *last) {
    if (!pass)
        return false;
    if (table_known && pass->has_mesh) {
        known_textures = pass->mesh.textures;
        known_texture_count = pass->mesh.texture_count;
    }
    const bool ok = pass_open_ok(pass, last);
    known_textures = NULL;
    known_texture_count = 0;
    if (ok)
        checked_mark(pass);
    return ok;
}

static bool floats_equal(const float *a, const float *b, size_t count) {
    for (size_t i = 0; i < count; ++i)
        if (a[i] != b[i])
            return false;
    return true;
}

static bool viewport_equal(const R_Viewport *a, const R_Viewport *b) {
    if (a->enabled != b->enabled)
        return false;
    if (!a->enabled)
        return true;
    const bool placed = a->x == b->x && a->y == b->y;
    const bool sized = a->width == b->width && a->height == b->height;
    const bool deep = a->min_depth == b->min_depth && a->max_depth == b->max_depth;
    return placed && sized && deep;
}

static bool scissor_equal(const R_Scissor *a, const R_Scissor *b) {
    if (a->enabled != b->enabled)
        return false;
    if (!a->enabled)
        return true;
    const bool placed = a->x == b->x && a->y == b->y;
    return placed && a->width == b->width && a->height == b->height;
}

static bool fog_equal(const R_FogState *a, const R_FogState *b) {
    if (a->enabled != b->enabled)
        return false;
    if (!a->enabled)
        return true;
    const bool moded = a->mode == b->mode && a->mix == b->mix;
    const bool reached = a->near_plane == b->near_plane && a->far_plane == b->far_plane;
    return moded && reached && floats_equal(a->color, b->color, 4);
}

static R_DrawState batch_state(const R_Pass *pass, const R_Batch *batch) {
    return pass->draw_state_count > 0 ? pass->draw_states[batch->draw_state_index]
                                      : R_DrawStateFromMaterial(&pass->mesh.materials[batch->material_index]);
}

static bool is_joined(const PassBlock *block, const R_Pass *last) {
    return block->used && last->has_mesh && last->mesh.vertices == block->slots[block->used - 1].vertices;
}

static bool light_equal(const R_LightState *a, const R_LightState *b) {
    const bool coloured = a->enabled == b->enabled && floats_equal(a->ambient, b->ambient, 3) &&
                          floats_equal(a->diffuse_color, b->diffuse_color, 3);
    const bool aimed = coloured && floats_equal(a->diffuse_direction, b->diffuse_direction, 3);
    return aimed && floats_equal(&a->rim, &b->rim, 1) && floats_equal(a->rim_direction, b->rim_direction, 3);
}

/* True when two passes are of one kind, so nothing between them has to end the first one. */
static bool same_kind(const R_Pass *last, const R_Pass *next) {
    if (last->moves || next->moves || next->clear_flags != R_CLEAR_NONE)
        return false;
    if (last->mesh.world_mesh || next->mesh.world_mesh)
        return false;
    if (last->overlay != next->overlay || last->ui != next->ui)
        return false;
    if (last->composite || next->composite)
        return false;
    if (last->weapon_pass != next->weapon_pass || last->held != next->held || last->body != next->body)
        return false;
    return last->texture_filter == next->texture_filter;
}

/* True when a backend reads the light state of next: for relief, for a shade of its own or for a rim of either pass. */
static bool reads_light(const R_Pass *last, const R_Pass *next) {
    const bool rimmed = last->lighting.rim > 0.0f || next->lighting.rim > 0.0f;
    const bool outlined = next->lit && rimmed;
    return next->relief || next->own_shadow || outlined;
}

/* True when the lights of the frame reach both passes the same way. */
static bool same_light_use(const R_Pass *last, const R_Pass *next) {
    if (last->lit != next->lit || last->shadow_caster != next->shadow_caster)
        return false;
    if (last->baked != next->baked || last->body_light != next->body_light)
        return false;
    if (last->rig != next->rig || last->rig_inward != next->rig_inward || last->self_lit != next->self_lit)
        return false;
    if (last->pickup != next->pickup || last->own_shadow != next->own_shadow || last->outline != next->outline)
        return false;
    if (last->own_shots != next->own_shots || last->relief != next->relief)
        return false;
    return !reads_light(last, next) || light_equal(&last->lighting, &next->lighting);
}

/* True when the meshes share one texture table and their sum still has 32 bit indices. */
static bool same_table(const R_Mesh *last, const R_Mesh *next) {
    if (last->textures != next->textures || last->texture_count != next->texture_count)
        return false;
    return (uint64_t)last->vertex_count + next->vertex_count <= UINT32_MAX &&
           (uint64_t)last->index_count + next->index_count <= UINT32_MAX;
}

/* True when both passes are placed on the same part of the target, in the same view and fog. */
static bool same_place(const R_Pass *last, const R_Pass *next) {
    if (last->view != next->view || last->slides != next->slides)
        return false;
    if (!floats_equal(last->projection.matrix, next->projection.matrix, 16) || !floats_equal(last->step, next->step, 3) ||
        !floats_equal(last->turn, next->turn, 2))
        return false;
    return viewport_equal(&last->viewport, &next->viewport) && scissor_equal(&last->scissor, &next->scissor) &&
           fog_equal(&last->fog, &next->fog);
}

/* True when next draws exactly as it would at the end of last. lighting is compared for relief, for a rim and for
 * a pass that shades itself: the light state of any other pass is already in its vertex colours and no backend reads it. */
static bool joins(const R_Pass *last, const R_Pass *next) {
    if (!last->has_mesh || !next->has_mesh || !same_kind(last, next))
        return false;
    if (!same_light_use(last, next) || !same_table(&last->mesh, &next->mesh) || !same_place(last, next))
        return false;
    if (!next->lit)
        return true;
    return last->lights == next->lights && floats_equal(last->model, next->model, 16);
}

static bool reserve(void **items, size_t *capacity, size_t need, size_t item_size) {
    if (need <= *capacity)
        return true;
    size_t grown = *capacity ? *capacity : 64u;
    while (grown < need) {
        if (grown > SIZE_MAX / 2u)
            return false;
        grown *= 2u;
    }
    if (grown > SIZE_MAX / item_size)
        return false;
    void *bigger = realloc(*items, grown * item_size);
    if (!bigger)
        return false;
    *items = bigger;
    *capacity = grown;
    return true;
}

static bool joined_reserve(Joined *slot, size_t vertices, size_t indices, size_t batches, bool lit) {
    bool room = reserve((void **)&slot->vertices, &slot->vertex_capacity, vertices, sizeof(*slot->vertices));
    if (room && lit)
        room = reserve((void **)&slot->normals, &slot->normal_capacity, vertices, sizeof(*slot->normals));
    const bool indexed = room &&
                         reserve((void **)&slot->indices, &slot->index_capacity, indices, sizeof(*slot->indices)) &&
                         reserve((void **)&slot->batches, &slot->batch_capacity, batches, sizeof(*slot->batches));
    return indexed &&
           reserve((void **)&slot->materials, &slot->material_capacity, batches, sizeof(*slot->materials)) &&
           reserve((void **)&slot->states, &slot->state_capacity, batches, sizeof(*slot->states));
}

/* Points a pass at its joined arrays. Each batch has its own material and draw state entry, at its own index. */
static void joined_point(R_Pass *pass, const Joined *slot) {
    pass->mesh.vertices = slot->vertices;
    pass->mesh.normals = pass->lit ? (const float(*)[3])slot->normals : NULL;
    pass->mesh.indices = slot->indices;
    pass->mesh.batches = slot->batches;
    pass->mesh.materials = slot->materials;
    pass->mesh.material_count = pass->mesh.batch_count;
    pass->draw_states = slot->states;
    pass->draw_state_count = pass->mesh.batch_count;
}

/* True when two materials show the same images in every picture of the frame. */
static bool same_images(const R_Material *a, const R_Material *b) {
    if (a->texture_index != b->texture_index || a->normal_map != b->normal_map)
        return false;
    for (int i = 0; i < 2; ++i)
        if (a->later_texture[i] != b->later_texture[i] || a->later_normal[i] != b->later_normal[i])
            return false;
    return a->clock_place == b->clock_place && a->clock_rate == b->clock_rate;
}

/* Copies the mesh of from behind what into already holds in slot, which has room for it. */
static void joined_append(Joined *slot, R_Pass *into, const R_Pass *from) {
    const size_t base_vertex = into->mesh.vertex_count, base_index = into->mesh.index_count;
    memcpy(slot->vertices + base_vertex, from->mesh.vertices, from->mesh.vertex_count * sizeof(*slot->vertices));
    if (from->lit)
        memcpy(slot->normals + base_vertex, from->mesh.normals, from->mesh.vertex_count * sizeof(*slot->normals));
    for (size_t i = 0; i < from->mesh.index_count; ++i)
        slot->indices[base_index + i] = from->mesh.indices[i] + (uint32_t)base_vertex;
    size_t count = into->mesh.batch_count;
    for (size_t i = 0; i < from->mesh.batch_count; ++i) {
        const R_Batch *batch = &from->mesh.batches[i];
        const R_Material *material = &from->mesh.materials[batch->material_index];
        const R_DrawState state = batch_state(from, batch);
        if (count && same_images(&slot->materials[count - 1], material) &&
            R_DrawStateEqual(&slot->states[count - 1], &state)) {
            slot->batches[count - 1].index_count += batch->index_count;
            continue;
        }
        slot->materials[count] = *material;
        slot->states[count] = state;
        slot->batches[count] = (R_Batch){.first_index = (uint32_t)base_index + batch->first_index,
                                         .index_count = batch->index_count,
                                         .material_index = (uint32_t)count,
                                         .draw_state_index = (uint32_t)count};
        ++count;
    }
    into->mesh.vertex_count += from->mesh.vertex_count;
    into->mesh.index_count += from->mesh.index_count;
    into->mesh.batch_count = count;
}

/* Joins next into the last pass of the list. False when memory ran out, with the list drawing what it drew before. */
static bool join_pass(R_CommandList *list, const R_Pass *next) {
    PassBlock *block = block_of(list);
    R_Pass *last = &list->passes[list->pass_count - 1];
    const bool owned = is_joined(block, last);
    if (!owned && block->used == block->made) {
        const size_t had = block->capacity;
        if (!reserve((void **)&block->slots, &block->capacity, block->made + 1, sizeof(*block->slots)))
            return false;
        memset(block->slots + had, 0, (block->capacity - had) * sizeof(*block->slots));
        ++block->made;
    }
    Joined *slot = &block->slots[owned ? block->used - 1 : block->used];
    const bool room = joined_reserve(slot, last->mesh.vertex_count + next->mesh.vertex_count,
                                     last->mesh.index_count + next->mesh.index_count,
                                     last->mesh.batch_count + next->mesh.batch_count, next->lit);
    if (owned)
        joined_point(last, slot); /* a grown array moved, whether or not all of them grew */
    if (!room)
        return false;
    if (!owned) {
        const R_Pass own = *last;
        last->mesh.vertex_count = last->mesh.index_count = last->mesh.batch_count = 0;
        joined_append(slot, last, &own);
        ++block->used;
    }
    joined_append(slot, last, next);
    joined_point(last, slot);
    checked_mark(last); /* its arrays are the list's own copies of checked ones, and both passes name one table */
    return true;
}

/* True when the depth buffer alone decides what a batch leaves on the screen, so it may trade places with another such. */
static bool any_order(const R_DrawState *state) {
    return state->blend_mode == R_BLEND_NONE && state->depth_test && state->depth_write;
}

/* True when two batches of a joined pass draw alike, so that they can be one. */
static bool same_draw(const Joined *slot, size_t a, size_t b) {
    const R_Material *one = &slot->materials[a], *other = &slot->materials[b];
    const bool sampled = one->wrap_u == other->wrap_u && one->wrap_v == other->wrap_v && one->filter == other->filter;
    const bool cut = one->alpha_mode == other->alpha_mode && one->alpha_cutoff == other->alpha_cutoff;
    const bool shown = sampled && cut && same_images(one, other);
    return shown && R_DrawStateEqual(&slot->states[a], &slot->states[b]);
}

/* Moves the batch at place from, with its material and state, down to place to. It then holds count indices from first. */
static void batch_keep(Joined *slot, size_t to, size_t from, size_t first, size_t count) {
    slot->materials[to] = slot->materials[from];
    slot->states[to] = slot->states[from];
    slot->batches[to] = (R_Batch){.first_index = (uint32_t)first,
                                  .index_count = (uint32_t)count,
                                  .material_index = (uint32_t)to,
                                  .draw_state_index = (uint32_t)to};
}

/* Makes one batch of all the batches from begin to end that draw alike, which come in any order. The kinds stand in the
 * order they first appear and the triangles of one kind keep their order. The result starts at place out, at or below
 * begin, and the place behind it is returned. spare holds the indices of the run and three numbers a batch. */
static size_t group_run(Joined *slot, size_t begin, size_t end, size_t out, uint32_t *spare) {
    const size_t count = end - begin, first = slot->batches[begin].first_index;
    size_t indices = 0;
    for (size_t i = begin; i < end; ++i)
        indices += slot->batches[i].index_count;
    uint32_t *kind_of = spare + indices, *head = kind_of + count, *place = head + count;
    size_t kinds = 0;
    for (size_t i = 0; i < count; ++i) {
        size_t k = 0;
        while (k < kinds && !same_draw(slot, head[k], begin + i))
            ++k;
        if (k == kinds) {
            head[kinds] = (uint32_t)(begin + i);
            place[kinds++] = 0;
        }
        kind_of[i] = (uint32_t)k;
        place[k] += slot->batches[begin + i].index_count;
    }
    /* place turns from the size of each kind into where its indices go. */
    size_t at = 0;
    for (size_t k = 0; k < kinds; ++k) {
        const size_t size = place[k];
        place[k] = (uint32_t)at;
        at += size;
    }
    memcpy(spare, slot->indices + first, indices * sizeof(*spare));
    for (size_t i = 0; i < count; ++i) {
        const R_Batch *batch = &slot->batches[begin + i];
        memcpy(slot->indices + first + place[kind_of[i]], spare + (batch->first_index - first),
               batch->index_count * sizeof(*spare));
        place[kind_of[i]] += batch->index_count;
    }
    /* Each place now stands at the end of its kind, and a kind's first batch is never below its place in the result. */
    size_t from = 0;
    for (size_t k = 0; k < kinds; ++k) {
        batch_keep(slot, out++, head[k], first + from, place[k] - from);
        from = place[k];
    }
    return out;
}

static bool group_pass(Joined *slot, R_Pass *pass) {
    const size_t batches = pass->mesh.batch_count;
    if (!reserve((void **)&slot->spare, &slot->spare_capacity, pass->mesh.index_count + batches * 3, sizeof(*slot->spare)))
        return false;
    size_t out = 0;
    for (size_t begin = 0; begin < batches;) {
        size_t end = begin, next = slot->batches[begin].first_index;
        while (end < batches && any_order(&slot->states[end]) && slot->batches[end].first_index == next)
            next += slot->batches[end++].index_count;
        if (end > begin) {
            out = group_run(slot, begin, end, out, slot->spare);
            begin = end;
        } else {
            batch_keep(slot, out++, begin, slot->batches[begin].first_index, slot->batches[begin].index_count);
            ++begin;
        }
    }
    pass->mesh.batch_count = out;
    joined_point(pass, slot);
    return true;
}

bool R_ListGroupBatches(R_CommandList *list) {
    const PassBlock *block = list ? block_of(list) : NULL;
    if (!block)
        return true;
    size_t joined = 0;
    for (size_t i = 0; i < list->pass_count && joined < block->used; ++i) {
        R_Pass *pass = &list->passes[i];
        if (!pass->has_mesh || pass->mesh.vertices != block->slots[joined].vertices)
            continue; /* a lone pass draws from its caller's arrays, which the list does not write */
        if (!group_pass(&block->slots[joined++], pass))
            return false;
    }
    return true;
}

/* True for a viewport that is the whole target of width by height pixels, or that is off. */
static bool viewport_whole(const R_Viewport *v, uint32_t width, uint32_t height) {
    if (!v->enabled)
        return true;
    const bool starts = v->x == 0.0f && v->y == 0.0f;
    const bool sized = v->width == (float)width && v->height == (float)height;
    return starts && sized;
}

/* True for a scissor that leaves no pixel of the target out, or that is off. */
static bool scissor_whole(const R_Scissor *s, uint32_t width, uint32_t height) {
    if (!s->enabled)
        return true;
    const bool starts = s->x <= 0 && s->y <= 0;
    const bool ends_across = (int64_t)s->x + s->width >= width;
    const bool ends_down = (int64_t)s->y + s->height >= height;
    return starts && ends_across && ends_down;
}

/* True for a draw that writes its vertex colour and nothing else, on every pixel it covers. */
static bool paints_plain(const R_Pass *pass, const R_DrawState *state) {
    const bool solid = state->blend_mode == R_BLEND_NONE || state->blend_mode == R_BLEND_ALPHA;
    const bool coloured = state->combiner_mode == R_COMBINER_UNTEXTURED && state->alpha_compare == R_ALPHA_COMPARE_NONE;
    const bool whole = state->cull_mode == R_CULL_NONE && !state->depth_write;
    const bool untinted = state->tint_amount <= 0.0f && state->soft <= 0.0f;
    const bool unlit = !pass->fog.enabled && !pass->lit;
    const bool untouched = untinted && unlit;
    const bool drawn = coloured && whole;
    return solid && untouched && drawn;
}

/* True when a mesh is one rectangle that gives every pixel of the target one opaque colour. */
static bool covers_target(const R_Mesh *mesh, const float projection[16], uint32_t width, uint32_t height) {
    const bool held = mesh->vertices && mesh->indices;
    const bool rectangle = mesh->vertex_count == MOTECH_FILL_CORNERS && mesh->index_count == MOTECH_FILL_INDICES;
    if (!held || !rectangle)
        return false;
    MoTechFill fill = {.width = width, .height = height};
    memcpy(fill.index, mesh->indices, sizeof fill.index);
    for (size_t i = 0; i < MOTECH_FILL_CORNERS; ++i) {
        const float *at = mesh->vertices[i].position;
        memcpy(fill.corner[i].color, mesh->vertices[i].color, sizeof fill.corner[i].color);
        for (size_t row = 0; row < 4; ++row)
            fill.corner[i].clip[row] = projection[row] * at[0] + projection[4 + row] * at[1] + projection[8 + row] * at[2] +
                                       projection[12 + row];
    }
    return motech_fill_covers(&fill);
}

static bool is_fill(const R_Pass *pass, uint32_t width, uint32_t height) {
    if (pass->composite || pass->mesh.batch_count != 1)
        return false;
    const R_Batch *batch = &pass->mesh.batches[0];
    const R_DrawState state = pass->draw_state_count ? pass->draw_states[batch->draw_state_index]
                                                     : R_DrawStateFromMaterial(&pass->mesh.materials[batch->material_index]);
    const bool placed = viewport_whole(&pass->viewport, width, height) && scissor_whole(&pass->scissor, width, height);
    return placed && paints_plain(pass, &state) && covers_target(&pass->mesh, pass->projection.matrix, width, height);
}

void R_ListFoldFills(R_CommandList *list, uint32_t width, uint32_t height) {
    if (!list)
        return;
    for (size_t i = 0; i < list->pass_count; ++i) {
        R_Pass *pass = &list->passes[i];
        if (pass->clear_depth < 1.0f)
            return; /* a depth nearer than the far plane may hide a part of a fill */
        if (!pass->has_mesh)
            continue;
        if (!is_fill(pass, width, height))
            return;
        memcpy(pass->clear_color, pass->mesh.vertices[0].color, sizeof pass->clear_color);
        pass->clear_flags |= (uint32_t)R_CLEAR_COLOR;
        pass->has_mesh = false;
        pass->mesh = (R_Mesh){0};
    }
}

static bool append_pass(R_CommandList *list, const R_Pass *pass) {
    PassBlock *block = block_of(list);
    if (block && !list->pass_count)
        block->used = 0; /* the list was emptied: its joined arrays are free again */
    if (list->pass_count >= list->pass_capacity) {
        const size_t capacity = list->pass_capacity ? list->pass_capacity * 2 : 4;
        if (capacity <= list->pass_capacity || capacity > (SIZE_MAX - sizeof(PassBlock)) / sizeof(R_Pass))
            return false;
        PassBlock *grown = realloc(block, sizeof(PassBlock) + capacity * sizeof(R_Pass));
        if (!grown)
            return false;
        if (!block)
            *grown = (PassBlock){0};
        list->passes = grown->passes;
        list->pass_capacity = capacity;
    }
    list->passes[list->pass_count++] = *pass;
    return true;
}

R_MaterialImages R_MaterialShown(const R_Material *material, float clock_passed) {
    R_MaterialImages shown = {.texture = material->texture_index,
                              .next_texture = material->texture_index,
                              .normal_map = material->normal_map,
                              .next_normal = material->normal_map};
    if (material->later_texture[0] == 0)
        return shown;
    const float place = fminf(fmaxf(material->clock_place + clock_passed * material->clock_rate, 0.0f), 2.0f);
    const bool second = place >= 1.0f;
    if (second) {
        shown.texture = material->later_texture[0] - 1u;
        shown.normal_map = material->later_normal[0];
    }
    shown.next_texture = material->later_texture[second ? 1 : 0] - 1u;
    shown.next_normal = material->later_normal[second ? 1 : 0];
    shown.share = second ? place - 1.0f : place;
    return shown;
}

uint32_t R_MaterialCaster(const R_Material *material, float clock_passed) {
    const R_MaterialImages shown = R_MaterialShown(material, clock_passed);
    return shown.share < 0.5f ? shown.texture : shown.next_texture;
}

bool R_SubmitPass(R_CommandList *list, const R_Pass *pass) {
    if (!list || !pass)
        return false;
    /* A pass with the texture table of the pass before it, in the same list, need not walk the table again. */
    const R_Pass *last = list->pass_count ? &list->passes[list->pass_count - 1] : NULL;
    if (last && pass->has_mesh && last->has_mesh) {
        known_textures = last->mesh.textures;
        known_texture_count = last->mesh.texture_count;
    }
    const bool valid = pass_open_ok(pass, last);
    known_textures = NULL;
    known_texture_count = 0;
    if (!valid)
        return false;
    if (list->pass_count && joins(&list->passes[list->pass_count - 1], pass))
        return join_pass(list, pass);
    return append_pass(list, pass);
}

R_ListMark R_ListMarkGet(const R_CommandList *list) {
    R_ListMark mark = {.pass_count = list ? list->pass_count : 0};
    if (!mark.pass_count)
        return mark;
    const PassBlock *block = block_of(list);
    mark.last = list->passes[list->pass_count - 1];
    mark.joined = block->used;
    mark.owned = is_joined(block, &mark.last);
    if (mark.last.has_mesh)
        mark.batch = mark.last.mesh.batches[mark.last.mesh.batch_count - 1];
    return mark;
}

void R_ListRewind(R_CommandList *list, const R_ListMark *mark) {
    if (!list || !mark)
        return;
    list->pass_count = mark->pass_count;
    if (!mark->pass_count)
        return;
    PassBlock *block = block_of(list);
    R_Pass *last = &list->passes[mark->pass_count - 1];
    block->used = mark->joined;
    if (!mark->owned) {
        *last = mark->last; /* back on its caller's arrays */
        return;
    }
    Joined *slot = &block->slots[mark->joined - 1];
    last->mesh.vertex_count = mark->last.mesh.vertex_count;
    last->mesh.index_count = mark->last.mesh.index_count;
    last->mesh.batch_count = mark->last.mesh.batch_count;
    slot->batches[mark->last.mesh.batch_count - 1].index_count = mark->batch.index_count;
    joined_point(last, slot);
}

static size_t mesh_texture_bytes(const R_Mesh *mesh) {
    size_t bytes = 0;
    for (size_t i = 0; i < mesh->texture_count; ++i)
        bytes += (size_t)mesh->textures[i].width * mesh->textures[i].height * 4u;
    return bytes;
}

/* What a list holds beside its passes. */
static bool list_frame_ok(const R_CommandList *list) {
    if (!list || !finite_array(list->clear, 4))
        return false;
    const bool unheld = list->pass_count && !list->passes;
    const bool half_world = !list->world_width != !list->world_height;
    if (unheld || half_world)
        return false;
    return list->clock_passed >= 0.0f && list->clock_passed <= 2.0f;
}

bool R_Validate(const R_CommandList *list) {
    if (!list_frame_ok(list))
        return false;
    bool ok = true;
    for (size_t i = 0; ok && i < list->pass_count; ++i) {
        ok = pass_open_ok(&list->passes[i], i > 0 ? &list->passes[i - 1] : NULL);
        if (ok && list->passes[i].has_mesh) {
            known_textures = list->passes[i].mesh.textures;
            known_texture_count = list->passes[i].mesh.texture_count;
        }
    }
    known_textures = NULL;
    known_texture_count = 0;
    return ok;
}

/* The texture tables R_ComputeStats remembers. */
enum { STATS_TABLES = 8 };

typedef struct {
    const R_Texture *textures;
    size_t count;
} TableKey;

/* True when a pass before the one at place at has its texture table. Each distinct table counts once. Lists share one
 * table, so a short list of the tables seen so far answers without walking every earlier pass. A list with more than
 * STATS_TABLES tables falls back to the walk. */
static bool table_counted(const R_CommandList *list, size_t at, const TableKey *tables, size_t table_count) {
    const R_Mesh *mesh = &list->passes[at].mesh;
    bool seen = false;
    for (size_t k = 0; k < table_count && !seen; ++k)
        seen = tables[k].textures == mesh->textures && tables[k].count == mesh->texture_count;
    if (seen || table_count < STATS_TABLES)
        return seen;
    for (size_t prev = 0; prev < at && !seen; ++prev) {
        const R_Pass *earlier = &list->passes[prev];
        seen = earlier->has_mesh && earlier->mesh.textures == mesh->textures &&
               earlier->mesh.texture_count == mesh->texture_count;
    }
    return seen;
}

void R_ComputeStats(const R_CommandList *list, R_RenderStats *stats) {
    if (!stats)
        return;
    *stats = (R_RenderStats){0};
    if (!list)
        return;
    stats->retired_gbi_commands = list->retired_gbi_commands;
    stats->pass_count = (uint32_t)list->pass_count;
    TableKey tables[STATS_TABLES];
    size_t table_count = 0;
    for (size_t i = 0; i < list->pass_count; ++i) {
        const R_Pass *pass = &list->passes[i];
        if (!pass->has_mesh)
            continue;
        stats->batch_count += (uint32_t)pass->mesh.batch_count;
        stats->triangle_count += (uint32_t)(pass->mesh.index_count / 3u);
        if (table_counted(list, i, tables, table_count))
            continue;
        if (table_count < STATS_TABLES)
            tables[table_count++] = (TableKey){pass->mesh.textures, pass->mesh.texture_count};
        stats->texture_bytes += (uint64_t)mesh_texture_bytes(&pass->mesh);
    }
}
