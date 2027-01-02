/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The static level on MoTech World. Each prop part is one piece with a group and a material number of its own,
 * both its number, so a view hides or fades one part alone. The mesh goes to the GPU once. r_model.c builds the
 * vertices, shades them and turns each range World draws into a pass. A light that changed sends the colours of its part
 * alone, before the next draw.
 */
#include "renderer/r_world.h"

#include <stdlib.h>
#include <string.h>

/** A prop part as it was added, with the light and the look it has now. */
typedef struct Prop {
    R_ModelHandle model;
    uint32_t part;
    float world[16];
    R_ModelState look;   /* vertex_light points at light below */
    uint8_t (*light)[3]; /* the copy of the vertex light, or nullptr */
    /* Of the built world. */
    uint32_t vertex_count;
    const MoTechWorldChunk *chunk;
    bool mirrored, inward;
    bool baked; /* its colours hold places in the baked images and never change */
    bool stale; /* its colours are not on the GPU */
    bool hidden; /* R_WorldShow hid it, which a new build keeps */
} Prop;

static R_WorldGpu gpu;
static bool gpu_bound;
static Prop *props;
static size_t prop_count, prop_capacity;
static MoTechWorld *world;
static uint32_t *shown; /* one bit for each prop */
static uint32_t mesh_vertices;
static uint64_t built_stamp; /* R_ModelLevelStamp at the build */
static uint64_t shade_stamp; /* R_ModelShadeStamp of the colours on the GPU */
static bool stale_any;       /* whether a prop may be stale */
static const R_ModelState *frame_state; /* the view of the draw that runs */

static int create_mesh(void *self, const MoTechWorldMesh *mesh, uint32_t *out) {
    (void)self;
    mesh_vertices = mesh->vertex_count;
    return gpu.create_mesh(gpu.self, mesh, out);
}

static int recolor(void *self, uint32_t mesh, uint32_t first_vertex, const float *rgba, uint32_t count) {
    (void)self;
    return gpu.recolor(gpu.self, mesh, first_vertex, rgba, count);
}

static void destroy_mesh(void *self, uint32_t mesh) {
    (void)self;
    gpu.destroy_mesh(gpu.self, mesh);
}

static int begin_view(void *self, size_t index, const MoTechWorldView *view) {
    (void)self;
    (void)index;
    (void)view;
    return MOTECH_OK;
}

static int draw_range(void *self, const MoTechWorldDraw *draw) {
    (void)self;
    if (draw->material >= prop_count)
        return MOTECH_ERR_CONTRACT;
    const Prop *prop = &props[draw->material];
    R_ModelState state = prop->look;
    state.view = frame_state->view;
    state.scissor = frame_state->scissor;
    state.fog = frame_state->fog;
    state.clock = frame_state->clock;
    state.slides = frame_state->slides;
    memcpy(state.step, frame_state->step, sizeof state.step);
    const R_ModelStaticDraw range = {.model = prop->model,
                                     .part = prop->part,
                                     .state = &state,
                                     .mirrored = prop->mirrored,
                                     .inward = prop->inward,
                                     .baked = prop->baked,
                                     .mesh = draw->mesh,
                                     .first_index = draw->first_index,
                                     .index_count = draw->index_count,
                                     .vertex_count = mesh_vertices,
                                     .box = prop->chunk->box,
                                     .faces = prop->chunk->faces};
    return R_ModelStaticSubmit(&range);
}

/** Destroys the built world and keeps the props. */
static void world_drop(void) {
    motech_world_destroy(world);
    world = nullptr;
    free(shown);
    shown = nullptr;
    mesh_vertices = 0;
}

void R_WorldForget(void) {
    world_drop();
    for (size_t i = 0; i < prop_count; ++i)
        free(props[i].light);
    free(props);
    props = nullptr;
    prop_count = prop_capacity = 0;
}

int R_WorldDeviceBind(const R_WorldGpu *device) {
    if (device) {
        const bool whole = device->create_mesh && device->recolor && device->destroy_mesh;
        if (!whole)
            return MOTECH_ERR_CONTRACT;
    }
    R_WorldForget();
    gpu = device ? *device : (R_WorldGpu){0};
    gpu_bound = device != nullptr;
    return MOTECH_OK;
}

/**
 * Keeps the light of a draw state for a prop.
 * @param prop Prop to change.
 * @param from State whose lights and vertex_light it takes.
 * @return MOTECH_OK or MOTECH_ERR_NOMEM.
 */
static int prop_light(Prop *prop, const R_ModelState *from) {
    const size_t bytes = from->vertex_light ? (size_t)from->vertex_light_count * sizeof *prop->light : 0u;
    if (bytes != 0) {
        void *copy = realloc(prop->light, bytes);
        if (!copy)
            return MOTECH_ERR_NOMEM;
        memcpy(copy, from->vertex_light, bytes);
        prop->light = copy;
    }
    prop->look.lights = from->lights;
    prop->look.vertex_light = bytes != 0 ? (const uint8_t (*)[3])prop->light : nullptr;
    prop->look.vertex_light_count = bytes != 0 ? from->vertex_light_count : 0u;
    return MOTECH_OK;
}

int R_WorldAdd(R_ModelHandle model, uint32_t part, const float matrix[16], const R_ModelState *look, uint32_t *prop) {
    if (!matrix || !look || !prop)
        return MOTECH_ERR_INVALID;
    const int known = R_ModelStaticCheck(model, part, matrix, look);
    if (known != MOTECH_OK)
        return known;
    if (prop_count == prop_capacity) {
        const size_t next = prop_capacity ? prop_capacity * 2u : 64u;
        Prop *bigger = next < UINT32_MAX ? realloc(props, next * sizeof *bigger) : nullptr;
        if (!bigger)
            return MOTECH_ERR_NOMEM;
        /* The chunks the old world noted stay, since only the array of the props moved. */
        props = bigger;
        prop_capacity = next;
    }
    Prop added = {.model = model, .part = part, .look = *look};
    memcpy(added.world, matrix, sizeof added.world);
    added.look.level = true;
    added.look.owner = 0;
    added.look.vertex_light = nullptr;
    const int status = prop_light(&added, look);
    if (status != MOTECH_OK)
        return status;
    world_drop();
    *prop = (uint32_t)prop_count;
    props[prop_count++] = added;
    return MOTECH_OK;
}

/** The arrays of the level while World takes it. */
typedef struct Gather {
    MoTechWorldPiece *list;
    R_ModelStaticMesh *meshes;
} Gather;

/**
 * Makes the piece of each prop part.
 * @param g Arrays with room for every prop.
 * @return MOTECH_OK or the failure of R_ModelStaticBuild.
 */
static int gather(Gather *g) {
    for (size_t i = 0; i < prop_count; ++i) {
        Prop *prop = &props[i];
        R_ModelStaticMesh *mesh = &g->meshes[i];
        const int status = R_ModelStaticBuild(prop->model, prop->part, prop->world, &prop->look, mesh);
        if (status != MOTECH_OK)
            return status;
        g->list[i] = (MoTechWorldPiece){.vertices = mesh->vertices,
                                        .indices = mesh->indices,
                                        .vertex_count = mesh->vertex_count,
                                        .index_count = mesh->index_count,
                                        .material = (uint32_t)i,
                                        .group = (uint32_t)i,
                                        .recolor = mesh->baked ? 0u : 1u};
        prop->vertex_count = mesh->vertex_count;
        prop->mirrored = mesh->mirrored;
        prop->inward = mesh->inward;
        prop->baked = mesh->baked;
        prop->stale = !mesh->baked;
    }
    stale_any = true;
    return MOTECH_OK;
}

/**
 * Loads the gathered pieces into World and notes the chunk of each prop.
 * @param g The pieces.
 * @return MOTECH_OK or the refusal of World or the device.
 */
static int world_load(const Gather *g) {
    const MoTechWorldLevel level = {.table = MOTECH_TABLE_HEADER(MoTechWorldLevel),
                                    .pieces = g->list,
                                    .piece_count = (uint32_t)prop_count,
                                    .group_count = (uint32_t)prop_count};
    const MoTechWorldDevice device = {.table = MOTECH_TABLE_HEADER(MoTechWorldDevice),
                                      .create_mesh = create_mesh,
                                      .recolor = recolor,
                                      .begin_view = begin_view,
                                      .draw = draw_range,
                                      .destroy_mesh = destroy_mesh};
    const int status = motech_world_create(&level, &device, &world);
    if (status != MOTECH_OK)
        return status;
    for (size_t i = 0; i < motech_world_chunk_count(world); ++i) {
        const MoTechWorldChunk *chunk = motech_world_chunk(world, i);
        props[chunk->group].chunk = chunk;
    }
    return MOTECH_OK;
}

int R_WorldBuild(void) {
    if (!gpu_bound)
        return MOTECH_ERR_CONTRACT;
    if (prop_count == 0)
        return MOTECH_ERR_INVALID;
    world_drop();
    const size_t words = (prop_count + 31u) / 32u;
    Gather g = {0};
    g.list = calloc(prop_count, sizeof *g.list);
    g.meshes = calloc(prop_count, sizeof *g.meshes);
    shown = malloc(words * sizeof *shown);
    built_stamp = R_ModelLevelStamp();
    const bool room = g.list && g.meshes && shown;
    int status = room ? gather(&g) : MOTECH_ERR_NOMEM;
    if (status == MOTECH_OK)
        status = world_load(&g);
    for (size_t i = 0; g.meshes && i < prop_count; ++i)
        R_ModelStaticFree(&g.meshes[i]);
    free(g.meshes);
    free(g.list);
    if (status != MOTECH_OK) {
        world_drop();
        return status;
    }
    memset(shown, 0, words * sizeof *shown);
    for (size_t i = 0; i < prop_count; ++i)
        if (!props[i].hidden)
            shown[i / 32u] |= (uint32_t)1 << (i % 32u);
    return MOTECH_OK;
}

bool R_WorldBuilt(void) { return world != nullptr; }

/** Tells whether two states are lit by the same ambient and diffuse light, bit for bit. */
static bool same_lights(const R_ModelState *a, const R_ModelState *b) {
    if (a->lights.enabled != b->lights.enabled)
        return false;
    if (memcmp(a->lights.ambient, b->lights.ambient, sizeof a->lights.ambient) != 0)
        return false;
    if (memcmp(a->lights.diffuse_color, b->lights.diffuse_color, sizeof a->lights.diffuse_color) != 0)
        return false;
    return memcmp(a->lights.diffuse_direction, b->lights.diffuse_direction, sizeof a->lights.diffuse_direction) == 0;
}

/** Marks the colours of a prop as not on the GPU, unless they hold places in the baked images. */
static void stale_mark(Prop *prop) {
    prop->stale = !prop->baked;
    stale_any = stale_any || prop->stale;
}

int R_WorldShade(uint32_t prop, const R_ModelState *light) {
    if (!light)
        return MOTECH_ERR_INVALID;
    if (prop >= prop_count)
        return MOTECH_ERR_NOT_FOUND;
    Prop *at = &props[prop];
    const bool lit = light->vertex_light != nullptr;
    bool same = lit == (at->look.vertex_light != nullptr);
    if (same && lit)
        same = at->look.vertex_light_count == light->vertex_light_count &&
               memcmp(at->light, light->vertex_light, (size_t)light->vertex_light_count * sizeof *at->light) == 0;
    /* A changed bit is a changed light. The rim is in no vertex. */
    if (same && same_lights(&at->look, light))
        return MOTECH_OK;
    const int status = prop_light(at, light);
    if (status == MOTECH_OK)
        stale_mark(at);
    return status;
}

/**
 * Hides or shows a prop part and builds the world when it is not there.
 * @param prop Number R_WorldAdd gave.
 * @param on True to show it.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND or the failure of a build.
 */
static int prop_turn(uint32_t prop, bool on) {
    if (prop >= prop_count)
        return MOTECH_ERR_NOT_FOUND;
    if (!world) {
        const int built = R_WorldBuild();
        if (built != MOTECH_OK)
            return built;
    }
    const uint32_t bit = (uint32_t)1 << (prop % 32u);
    props[prop].hidden = !on;
    if (on)
        shown[prop / 32u] |= bit;
    else
        shown[prop / 32u] &= ~bit;
    return MOTECH_OK;
}

int R_WorldReveal(uint32_t prop) { return prop_turn(prop, true); }

int R_WorldShow(uint32_t prop, const R_ModelState *look) {
    const int turned = prop_turn(prop, look != nullptr);
    if (turned != MOTECH_OK || !look)
        return turned;
    R_ModelState *kept = &props[prop].look;
    /* The mix and its colours decide whether the vertices take the shade of the original (r_model.c). */
    if (kept->mix != look->mix || kept->fill != look->fill || memcmp(kept->prim, look->prim, sizeof kept->prim) != 0)
        stale_mark(&props[prop]);
    kept->mix = look->mix;
    kept->fill = look->fill;
    memcpy(kept->prim, look->prim, sizeof kept->prim);
    memcpy(kept->env, look->env, sizeof kept->env);
    kept->blend = look->blend;
    kept->soft = look->soft;
    kept->zbuffer = look->zbuffer;
    kept->solid = look->solid;
    kept->variation = look->variation;
    kept->play = look->play;
    return MOTECH_OK;
}

/**
 * Sends the colours of a prop part.
 * @param i Its number, which is that of its piece.
 * @return MOTECH_OK, MOTECH_ERR_NOMEM or the failure of the device.
 */
static int prop_send(uint32_t i) {
    const Prop *prop = &props[i];
    float *rgba = malloc((size_t)prop->vertex_count * 4u * sizeof *rgba);
    if (!rgba)
        return MOTECH_ERR_NOMEM;
    int status = R_ModelStaticColors(prop->model, prop->part, prop->world, &prop->look, rgba, prop->vertex_count);
    if (status == MOTECH_OK)
        status = motech_world_color(world, i, rgba, prop->vertex_count);
    free(rgba);
    return status;
}

int R_WorldDraw(const R_ModelState *frame) {
    if (!frame)
        return MOTECH_ERR_INVALID;
    if (prop_count == 0)
        return MOTECH_ERR_NOT_FOUND;
    if (R_ModelFrameSkips())
        return MOTECH_OK;
    /* The level light decides which walls are baked, so a new one builds the world anew from the kept props. */
    if (!world || R_ModelLevelStamp() != built_stamp) {
        const int rebuilt = R_WorldBuild();
        if (rebuilt != MOTECH_OK)
            return rebuilt;
    }
    const uint64_t shades = R_ModelShadeStamp();
    const bool any_due = stale_any || shades != shade_stamp;
    for (size_t i = 0; any_due && i < prop_count; ++i) {
        Prop *prop = &props[i];
        const bool faded = !prop->baked && shades != shade_stamp;
        const bool due = prop->stale || faded;
        if (!due)
            continue;
        const int sent = prop_send((uint32_t)i);
        if (sent != MOTECH_OK)
            return sent;
        prop->stale = false;
    }
    shade_stamp = shades;
    stale_any = false;
    MoTechWorldView view = {.groups = shown};
    const int seen = R_ModelViewClip(view.world_to_clip);
    if (seen != MOTECH_OK)
        return seen;
    frame_state = frame;
    const int status = motech_world_draw(world, &view, 1, 1.0f);
    frame_state = nullptr;
    return status;
}
