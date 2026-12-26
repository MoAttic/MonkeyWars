/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Native model, ribbon and sky submission over R_FramePass, with R_Interp owner poses.
 *
 * R_ModelRegister copies a Pack_Model into one compact mesh per part and registers the material images. The dynamic lights
 * read the authored normals of a part its draw lights. A part the game lights itself or no light shades has the flat
 * normal of each face instead, so light stops at a sharp corner. That normal follows the winding of the face as it is
 * placed, so a placement that mirrors the model turns it round. A draw shades the lit vertices with the colours the
 * caller computed (vertex_light) or with the ambient and directional term of its R_LightState.
 * A material keeps the image of every texture variation, and each draw names the one it shows.
 * Every draw submits one R_Pass of the open frame with its vertices already placed in the world, so the draws of one view
 * share one camera matrix and the command list joins them. A draw whose owner is not zero draws the newest pose the game
 * published for that owner (R_InterpGlobalRecord), so the built frame is the same at any display rate and for any number
 * of viewports. A level piece stands still, so it is placed and welded once and every view of every frame draws the kept
 * vertices (Placed). The frame's dynamic point lights and shadow
 * casters of r_lights.c travel with every lit pass. All storage a pass points at lives until the next R_FrameBegin.
 */
#include "renderer/r_model.h"

#include "renderer/r_interp.h"
#include "renderer/r_lights.h"
#include "renderer/r_plugin.h"
#include "renderer/r_rig.h"
#include "renderer/r_weld.h"
#include "sys/sys_engine.h"

#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/** Largest number of vertices a single model, ribbon or sky draw may hold, so every index fits in 32 bits. */
#define R_MODEL_LIMIT UINT32_MAX

/** One part of a registered model: a compact mesh with its own vertices, indices and normals. */
typedef struct ModelPart {
    R_Vertex *vertices;
    float (*normals)[3];       /* what the dynamic lights read, unit length */
    float (*mirrored)[3];      /* the flat face normals under a mirrored placement, nullptr for authored normals */
    float (*shade_normals)[3]; /* what the light state of a draw reads, zero takes the ambient term only */
    uint8_t *lit; /* per vertex, 0 for a vertex whose colour is stored, which only the dynamic lights reach */
    uint32_t *slots; /* per vertex, its entry of R_ModelState vertex_light, PACK_LIT_NONE for a vertex with none */
    uint32_t *indices;
    uint16_t *bones; /* per-vertex bone index when a part spans multiple bones, else nullptr */
    uint32_t vertex_count;
    uint32_t index_count;
    uint32_t material;
    uint32_t bone;
} ModelPart;

/** The registered image of every texture variation of one material. */
typedef struct Variations {
    R_TextureHandle *textures; /* nullptr for an untextured material */
    uint32_t count;
    uint32_t frame_ticks;
} Variations;

/** An image path the source has loaded, and the texture it registered as. */
typedef struct Loaded {
    char *path;
    R_TextureHandle texture;
} Loaded;

/** One registered model. */
typedef struct Model {
    bool used;
    bool retired; /* released, kept until the next frame begins because the open frame may still point into it */
    ModelPart *parts;
    uint32_t part_count;
    R_Material *materials;
    Variations *variations; /* one entry for each material */
    R_DrawState *states;
    uint32_t material_count;
    uint32_t bone_count;
    uint32_t lit_count;
} Model;

/** The matrices one player view was set to. */
typedef struct View {
    int player;
    float projection[16];
    float modelview[16];
    float clip[16]; /* projection by modelview, with the depth range of the GPU */
} View;

/**
 * One part of a level piece as it stands in the world: the level is placed once and drawn from here for every view of
 * every frame. The colours follow the light of the piece, the positions and the normals never change.
 */
typedef struct Placed {
    struct Placed *next; /* the next one of its bucket */
    uint64_t hash;
    uint64_t frame; /* the last frame that drew it */
    size_t model;
    uint32_t part;
    float matrix[16];
    R_Vertex *vertices;
    float (*normals)[3];       /* nullptr until a light reaches the piece */
    uint8_t (*vertex_light)[3]; /* the light the colours were made with */
    uint32_t vertex_light_count;
    bool vertex_lit;
    R_LightState lights;
    bool shaded;
    bool known; /* a frame validated the arrays */
} Placed;

/** The storage a pass of the frame points at, besides the arena of the frame. */
typedef struct DrawSlot {
    R_Material material;
    R_Batch batch;
    R_DrawState state;
} DrawSlot;

/** One block of the frame arena. */
typedef struct Chunk {
    unsigned char *base;
    size_t size;
    size_t used;
} Chunk;

/** The angle between two faces up to which the dynamic lights see one smooth surface: cos 60 degrees. */
static constexpr float CREASE_COSINE = 0.5f;

/** The level rig's lights and the dynamic lights of the frame as the lit passes read them. */
typedef struct FrameLights {
    R_LightSet set;
    R_PointLight lights[R_RIG_MAX_LIGHTS + R_MAX_DYNAMIC_LIGHTS];
    R_ShadowCaster casters[R_MAX_SHADOW_CASTERS];
    bool weapon_lighting; /* off, the first person weapon takes no dynamic light and keeps its baked shade */
    bool ready;
} FrameLights;

/** Everything one draw needs to become a pass. */
typedef struct DrawArgs {
    const R_Vertex *vertices; /* in the world, the space the lights are in */
    const float (*normals)[3];
    const uint32_t *indices;
    uint32_t vertex_count;
    uint32_t index_count;
    const R_Material *material;
    const R_DrawState *base;
    bool sky;              /* the view keeps its rotation and loses its translation, and nothing writes depth */
    const R_ModelState *state;
    bool inward; /* the normals are the turned round ones of a mirrored placement */
    bool body;   /* the mesh is a part of a boned model */
    bool *known; /* for arrays kept between frames, whether a frame validated them, else nullptr */
} DrawArgs;

/** Frames a placed level piece is kept without being drawn, and how often the kept ones are looked through. */
enum { PLACED_KEEP_FRAMES = 90, PLACED_SWEEP_FRAMES = 32 };

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static Model *models;
static size_t model_count, model_capacity;
static View *views;
static size_t view_count, view_capacity;
static int active_player = -1;
static R_ModelImageSource images;
static Loaded *loaded;
static size_t loaded_count, loaded_capacity;
static uint64_t loaded_epoch; /* the registry epoch the handles of loaded belong to */
static bool weapon_pass;
static Chunk *chunks;
static size_t chunk_count, chunk_capacity, chunk_current;
static FrameLights frame_lights;
static Placed **placed_table; /* buckets by hash, a power of two of them */
static size_t placed_buckets, placed_count;
static uint64_t frame_serial = 1;

/**
 * Reports a failure through the host log and returns its status.
 *
 * @param status MoTechStatus code to return.
 * @param message What was refused and why.
 * @return status, unchanged.
 */
static int fail(int status, const char *message) {
    const MoTechHost *host = Sys_Host();
    if (host && host->log)
        host->log(host, MOTECH_LOG_ERROR, message);
    else
        (void)fprintf(stderr, "renderer: %s\n", message);
    return status;
}

/**
 * Checks that every float of an array is finite.
 *
 * @param values First float.
 * @param count Number of floats.
 * @return True when all are finite.
 */
static bool all_finite(const float *values, size_t count) {
    for (size_t i = 0; i < count; ++i)
        if (!isfinite(values[i]))
            return false;
    return true;
}

/**
 * Takes bytes from the frame arena, which lives until the next R_FrameBegin. The arena keeps its blocks between frames.
 *
 * @param bytes Size wanted.
 * @return Memory aligned to 16 bytes, or nullptr when memory ran out.
 */
static void *arena_alloc(size_t bytes) {
    if (bytes > SIZE_MAX - 15u)
        return nullptr;
    bytes = (bytes + 15u) & ~(size_t)15u;
    while (chunk_current < chunk_count) {
        Chunk *chunk = &chunks[chunk_current];
        if (chunk->size - chunk->used >= bytes) {
            void *memory = chunk->base + chunk->used;
            chunk->used += bytes;
            return memory;
        }
        ++chunk_current;
    }
    if (chunk_count == chunk_capacity) {
        const size_t next = chunk_capacity ? chunk_capacity * 2 : 8;
        Chunk *bigger = realloc(chunks, next * sizeof *bigger);
        if (!bigger)
            return nullptr;
        chunks = bigger;
        chunk_capacity = next;
    }
    const size_t floor = (size_t)1 << 16u;
    const size_t size = bytes > floor ? bytes : floor;
    unsigned char *base = malloc(size);
    if (!base)
        return nullptr;
    chunks[chunk_count] = (Chunk){base, size, bytes};
    chunk_current = chunk_count++;
    return base;
}

/**
 * Frees the storage of one part.
 *
 * @param part Part to empty.
 */
static void part_free(ModelPart *part) {
    free(part->vertices);
    free(part->normals);
    free(part->mirrored);
    free(part->shade_normals);
    free(part->lit);
    free(part->slots);
    free(part->indices);
    free(part->bones);
    *part = (ModelPart){0};
}

/**
 * Frees the storage of one model.
 *
 * @param model Model to empty. The slot becomes free.
 */
static void model_free(Model *model) {
    for (uint32_t i = 0; i < model->part_count; ++i)
        part_free(&model->parts[i]);
    free(model->parts);
    for (uint32_t i = 0; model->variations && i < model->material_count; ++i)
        free(model->variations[i].textures);
    free(model->variations);
    free(model->materials);
    free(model->states);
    *model = (Model){0};
}

/**
 * Builds area weighted unit vertex normals of a triangle list. A vertex no triangle reaches faces +z.
 *
 * @param vertices Vertices of the mesh.
 * @param vertex_count Number of vertices.
 * @param indices Triangle list.
 * @param index_count Number of indices, a multiple of 3.
 * @param normals Receives vertex_count normals, which the caller zeroed.
 */
static void derive_normals(const R_Vertex *vertices, uint32_t vertex_count, const uint32_t *indices,
                           uint32_t index_count, float (*normals)[3]) {
    for (uint32_t t = 0; t + 2 < index_count; t += 3) {
        const float *a = vertices[indices[t]].position;
        const float *b = vertices[indices[t + 1]].position;
        const float *c = vertices[indices[t + 2]].position;
        const float e1[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]};
        const float e2[3] = {c[0] - a[0], c[1] - a[1], c[2] - a[2]};
        /* The cross product's length is twice the area, so a bigger face weighs more. */
        const float n[3] = {e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2],
                            e1[0] * e2[1] - e1[1] * e2[0]};
        for (uint32_t k = 0; k < 3; ++k)
            for (int axis = 0; axis < 3; ++axis)
                normals[indices[t + k]][axis] += n[axis];
    }
    for (uint32_t i = 0; i < vertex_count; ++i) {
        const float len = sqrtf(normals[i][0] * normals[i][0] + normals[i][1] * normals[i][1] +
                                normals[i][2] * normals[i][2]);
        if (isfinite(len) && len > 1e-12f) {
            for (int axis = 0; axis < 3; ++axis)
                normals[i][axis] /= len;
        } else {
            normals[i][0] = 0.0f;
            normals[i][1] = 0.0f;
            normals[i][2] = 1.0f;
        }
    }
}

/**
 * Checks one pack material against the enums the draw state takes.
 *
 * @param material Pack material.
 * @return True when every field is in range, every image has a path that ends inside its buffer and several images have a
 *         time to show.
 */
static bool material_ok(const R_MaterialDef *material) {
    if (material->image_count && (!material->images || (material->image_count > 1 && !material->frame_ticks)))
        return false;
    for (uint32_t i = 0; i < material->image_count; ++i)
        if (!material->images[i][0] || !memchr(material->images[i], '\0', sizeof material->images[i]))
            return false;
    return material->wrap_u <= R_WRAP_MIRROR && material->wrap_v <= R_WRAP_MIRROR &&
           material->filter <= R_FILTER_LINEAR && material->alpha_mode <= R_ALPHA_BLEND &&
           material->blend_mode <= R_BLEND_SCREEN && material->cull_mode <= R_CULL_BACK &&
           isfinite(material->alpha_cutoff) && material->alpha_cutoff >= 0.0f && material->alpha_cutoff <= 1.0f;
}

/** Drops the remembered image paths. The caller holds the lock. */
static void loaded_drop(void) {
    for (size_t i = 0; i < loaded_count; ++i)
        free(loaded[i].path);
    free(loaded);
    loaded = nullptr;
    loaded_count = loaded_capacity = 0;
}

/**
 * Finds the texture an image path registered as, in the registry of this epoch.
 *
 * @param path Pack path of the image.
 * @return The texture, or R_TEXTURE_NONE when the path has not been loaded.
 */
static R_TextureHandle loaded_find(const char *path) {
    R_TextureHandle found = R_TEXTURE_NONE;
    pthread_mutex_lock(&lock);
    const uint64_t epoch = R_RegistryEpoch();
    if (loaded_epoch != epoch) {
        loaded_drop();
        loaded_epoch = epoch;
    }
    for (size_t i = 0; i < loaded_count && found == R_TEXTURE_NONE; ++i)
        if (strcmp(loaded[i].path, path) == 0)
            found = loaded[i].texture;
    pthread_mutex_unlock(&lock);
    return found;
}

/**
 * Remembers the texture an image path registered as.
 *
 * @param path Pack path of the image.
 * @param texture Its texture.
 * @return True, or false when memory ran out.
 */
static bool loaded_keep(const char *path, R_TextureHandle texture) {
    const size_t bytes = strlen(path) + 1u;
    char *copy = malloc(bytes);
    if (!copy)
        return false;
    memcpy(copy, path, bytes);
    pthread_mutex_lock(&lock);
    if (loaded_count == loaded_capacity) {
        const size_t next = loaded_capacity ? loaded_capacity * 2 : 64;
        Loaded *bigger = realloc(loaded, next * sizeof *bigger);
        if (!bigger) {
            pthread_mutex_unlock(&lock);
            free(copy);
            return false;
        }
        loaded = bigger;
        loaded_capacity = next;
    }
    loaded[loaded_count++] = (Loaded){copy, texture};
    pthread_mutex_unlock(&lock);
    return true;
}

/**
 * Loads and registers one image of a pack material. A path loads once: the models of a level share their images, and a
 * second decode of one costs a read of the pack.
 *
 * @param path Pack path of the image.
 * @param texture Receives the texture handle.
 * @return MOTECH_OK, MOTECH_ERR_CONTRACT without a bound source, the failure of the load, or MOTECH_ERR_NOMEM.
 */
static int material_texture(const char *path, R_TextureHandle *texture) {
    *texture = loaded_find(path);
    if (*texture != R_TEXTURE_NONE)
        return MOTECH_OK;
    if (!images.load || !images.release)
        return fail(MOTECH_ERR_CONTRACT, "a model has a textured material and no image source is bound");
    Pack_Image image = {0};
    const int status = images.load(images.user, path, &image);
    if (status != MOTECH_OK)
        return fail(status < 0 ? status : MOTECH_ERR_IO, "a material image could not be loaded");
    int result = MOTECH_OK;
    if (!image.rgba || image.width == 0 || image.height == 0) {
        result = fail(MOTECH_ERR_INVALID, "a material image has no pixels");
    } else {
        *texture = R_RegisterTexture(image.width, image.height, image.rgba);
        if (*texture == R_TEXTURE_NONE)
            result = fail(MOTECH_ERR_NOMEM, "the texture registry refused a material image");
        else if (!loaded_keep(path, *texture))
            result = fail(MOTECH_ERR_NOMEM, "no memory to remember a material image");
    }
    images.release(images.user, &image);
    return result;
}

/**
 * Loads and registers the image of every texture variation of a pack material.
 *
 * @param material Pack material that material_ok accepts.
 * @param out Receives the variations, empty for an untextured material. The caller frees its textures, also on failure.
 * @return MOTECH_OK, MOTECH_ERR_NOMEM or the failure of material_texture.
 */
static int variations_load(const R_MaterialDef *material, Variations *out) {
    *out = (Variations){.frame_ticks = material->frame_ticks};
    if (!material->image_count)
        return MOTECH_OK;
    out->textures = malloc((size_t)material->image_count * sizeof *out->textures);
    if (!out->textures)
        return MOTECH_ERR_NOMEM;
    for (; out->count < material->image_count; ++out->count) {
        const int status = material_texture(material->images[out->count], &out->textures[out->count]);
        if (status != MOTECH_OK)
            return status;
    }
    return MOTECH_OK;
}

/**
 * Picks the image a draw shows of a material.
 *
 * @param v Variations of the material.
 * @param state Draw state that names the variation, and the clock R_VARIATION_CYCLE steps by.
 * @return The texture, or R_TEXTURE_NONE for an untextured material.
 */
static R_TextureHandle variation_texture(const Variations *v, const R_ModelState *state) {
    if (!v->count)
        return R_TEXTURE_NONE;
    if (v->count == 1)
        return v->textures[0];
    if (state->variation >= 0)
        return v->textures[(uint32_t)state->variation % v->count];
    return v->textures[state->clock / v->frame_ticks % v->count];
}

/**
 * Checks the shape of a pack model: every part, index and material reference must land inside its array.
 *
 * @param model Pack model.
 * @return True when the model can be registered.
 */
static bool pack_model_ok(const Pack_Model *model) {
    if (!model->vertices || !model->indices || !model->parts || !model->materials || model->vertex_count == 0 ||
        model->index_count == 0 || model->part_count == 0 || model->material_count == 0)
        return false;
    for (uint32_t i = 0; i < model->index_count; ++i)
        if (model->indices[i] >= model->vertex_count)
            return false;
    for (uint32_t i = 0; i < model->vertex_count; ++i) {
        const R_Vertex *v = &model->vertices[i];
        if (!all_finite(v->position, 3) || !all_finite(v->color, 4) || !all_finite(v->uv, 2))
            return false;
    }
    for (uint32_t i = 0; model->lit_slots && i < model->vertex_count; ++i)
        if (model->lit_slots[i] != PACK_LIT_NONE && model->lit_slots[i] >= model->lit_count)
            return false;
    if (model->vertex_bones) {
        if (model->bone_count == 0)
            return false;
        for (uint32_t i = 0; i < model->vertex_count; ++i)
            if (model->vertex_bones[i] >= model->bone_count)
                return false;
    }
    for (uint32_t i = 0; i < model->part_count; ++i) {
        const Pack_ModelPart *part = &model->parts[i];
        if (part->index_count == 0 || part->index_count % 3 != 0 || part->first_index > model->index_count ||
            part->index_count > model->index_count - part->first_index || part->material >= model->material_count ||
            (model->bone_count != 0 && part->bone >= model->bone_count))
            return false;
    }
    for (uint32_t i = 0; i < model->material_count; ++i)
        if (!material_ok(&model->materials[i]))
            return false;
    return true;
}

/**
 * Computes the unit normal of one face from its winding. A face with no area faces up.
 *
 * @param model Pack model.
 * @param corner The three indices of the face.
 * @param normal Receives the normal.
 */
static void face_normal(const Pack_Model *model, const uint16_t corner[3], float normal[3]) {
    const float *a = model->vertices[corner[0]].position;
    const float *b = model->vertices[corner[1]].position;
    const float *c = model->vertices[corner[2]].position;
    const float e1[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]};
    const float e2[3] = {c[0] - a[0], c[1] - a[1], c[2] - a[2]};
    const float n[3] = {e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0]};
    const float len = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
    for (int axis = 0; axis < 3; ++axis)
        normal[axis] = isfinite(len) && len > 1e-12f ? n[axis] / len : (axis == 1 ? 1.0f : 0.0f);
}

/** A vertex and where it stands, for finding the vertices a seam split apart. */
typedef struct Weld {
    float position[3];
    uint32_t vertex;
} Weld;

static int weld_order(const void *left, const void *right) {
    return memcmp(((const Weld *)left)->position, ((const Weld *)right)->position, sizeof(float[3]));
}

/**
 * Smooths the normals of the vertices that share a position, across UV seams and split faces, where their faces meet at
 * less than the crease angle. Harder edges stay hard.
 *
 * @param vertices Vertices of the mesh.
 * @param count Number of vertices.
 * @param normals Unit normals, one a vertex, rewritten in place.
 * @return False when there was no memory.
 */
static bool crease_smooth(const R_Vertex *vertices, uint32_t count, float (*normals)[3]) {
    Weld *welds = malloc((size_t)count * sizeof *welds);
    float (*before)[3] = malloc((size_t)count * sizeof *before);
    const bool ok = welds && before;
    if (ok) {
        memcpy(before, normals, (size_t)count * sizeof *before);
        for (uint32_t i = 0; i < count; ++i) {
            /* Adding zero turns -0 into +0, so both sides of an axis compare equal. */
            for (int axis = 0; axis < 3; ++axis)
                welds[i].position[axis] = vertices[i].position[axis] + 0.0f;
            welds[i].vertex = i;
        }
        qsort(welds, count, sizeof *welds, weld_order);
        for (uint32_t first = 0, end = 0; first < count; first = end) {
            for (end = first + 1; end < count && weld_order(&welds[first], &welds[end]) == 0; ++end) {
            }
            for (uint32_t i = first; i < end; ++i) {
                const float *own = before[welds[i].vertex];
                float sum[3] = {0};
                for (uint32_t j = first; j < end; ++j) {
                    const float *other = before[welds[j].vertex];
                    if (own[0] * other[0] + own[1] * other[1] + own[2] * other[2] > CREASE_COSINE)
                        for (int axis = 0; axis < 3; ++axis)
                            sum[axis] += other[axis];
                }
                const float length = sqrtf(sum[0] * sum[0] + sum[1] * sum[1] + sum[2] * sum[2]);
                if (length > 1e-6f)
                    for (int axis = 0; axis < 3; ++axis)
                        normals[welds[i].vertex][axis] = sum[axis] / length;
            }
        }
    }
    free(welds);
    free(before);
    return ok;
}

/**
 * Copies one part of a pack model into a compact mesh with its own normals. The faces of a part the game lights itself,
 * or no light shades, keep their own flat normals: a vertex two such faces share is split unless the faces lie in one
 * plane. The faces of any other part share their vertices. The game's own shade reads those normals. The dynamic lights
 * read them smoothed up to the crease angle, unless the part was authored with smooth normals.
 *
 * @param model Pack model.
 * @param source Part to copy.
 * @param head Scratch of model->vertex_count entries.
 * @param out Receives the compact part.
 * @return True on success. On failure out holds nothing to free.
 */
static bool part_build(const Pack_Model *model, const Pack_ModelPart *source, uint32_t *head, ModelPart *out) {
    const bool faceted = ((uint32_t)source->flags & ((uint32_t)PACK_PART_CPU_LIT | (uint32_t)PACK_PART_UNSHADED)) != 0;
    const size_t corners = source->index_count;
    ModelPart part = {.index_count = source->index_count, .material = source->material, .bone = source->bone};
    uint32_t *from = malloc(corners * sizeof *from); /* the pack vertex of each compact vertex */
    uint32_t *next = malloc(corners * sizeof *next); /* the next compact vertex split from the same pack vertex */
    part.indices = malloc(corners * sizeof *part.indices);
    part.normals = calloc(corners, sizeof *part.normals);
    if (!from || !next || !part.indices || !part.normals)
        goto fail;
    memset(head, 0xff, (size_t)model->vertex_count * sizeof *head);
    for (uint32_t i = 0; i < source->index_count; ++i) {
        const uint16_t *face = &model->indices[source->first_index + i - i % 3u];
        const uint32_t v = face[i % 3u];
        float normal[3] = {0};
        if (faceted)
            face_normal(model, face, normal);
        uint32_t at = head[v];
        while (faceted && at != UINT32_MAX) {
            const float *n = part.normals[at];
            if (n[0] * normal[0] + n[1] * normal[1] + n[2] * normal[2] > 0.9999f)
                break;
            at = next[at];
        }
        if (at == UINT32_MAX) {
            at = part.vertex_count++;
            from[at] = v;
            next[at] = head[v];
            head[v] = at;
            memcpy(part.normals[at], normal, sizeof normal);
        }
        part.indices[i] = at;
    }
    const uint32_t used = part.vertex_count;
    part.vertices = malloc((size_t)used * sizeof *part.vertices);
    part.shade_normals = calloc(used, sizeof *part.shade_normals);
    part.lit = malloc(used);
    part.slots = malloc((size_t)used * sizeof *part.slots);
    if (!part.vertices || !part.shade_normals || !part.lit || !part.slots)
        goto fail;
    bool multi_bone = false;
    for (uint32_t i = 0; i < used; ++i) {
        part.vertices[i] = model->vertices[from[i]];
        part.slots[i] = model->lit_slots ? model->lit_slots[from[i]] : PACK_LIT_NONE;
        multi_bone = multi_bone || (model->vertex_bones && model->vertex_bones[from[i]] != source->bone);
    }
    if (multi_bone) {
        part.bones = malloc((size_t)used * sizeof *part.bones);
        if (!part.bones)
            goto fail;
        for (uint32_t i = 0; i < used; ++i)
            part.bones[i] = model->vertex_bones[from[i]];
    }
    if (!faceted)
        derive_normals(part.vertices, used, part.indices, part.index_count, part.normals);
    /* A zero normal marks a stored colour only in a part the game lights or no light shades. In a part its draw lights it
     * faces no directional light, so the vertex takes the ambient term. */
    for (uint32_t i = 0; i < used; ++i) {
        part.lit[i] = 1;
        if (!model->normals) {
            memcpy(part.shade_normals[i], part.normals[i], sizeof part.shade_normals[i]);
            continue;
        }
        const float *a = model->normals[from[i]];
        /* In double, so a huge normal keeps its direction. One that is not finite counts as none. */
        const double len =
            all_finite(a, 3) ? sqrt((double)a[0] * a[0] + (double)a[1] * a[1] + (double)a[2] * a[2]) : 0.0;
        if (len > 1e-6) {
            for (int axis = 0; axis < 3; ++axis)
                part.shade_normals[i][axis] = (float)(a[axis] / len);
            if (!faceted)
                memcpy(part.normals[i], part.shade_normals[i], sizeof part.normals[i]);
        } else {
            part.lit[i] = !faceted || part.slots[i] != PACK_LIT_NONE;
        }
    }
    if ((faceted || !model->normals) && !crease_smooth(part.vertices, used, part.normals))
        goto fail;
    if (faceted) {
        part.mirrored = malloc((size_t)used * sizeof *part.mirrored);
        if (!part.mirrored)
            goto fail;
        for (uint32_t i = 0; i < used; ++i)
            for (int axis = 0; axis < 3; ++axis)
                part.mirrored[i][axis] = -part.normals[i][axis];
    }
    free(from);
    free(next);
    *out = part;
    return true;
fail:
    free(from);
    free(next);
    part_free(&part);
    return false;
}

/**
 * Registers a loaded Pack_Model for native 3D rendering.
 *
 * @param model Loaded pack model geometry and materials. Nothing of it is kept.
 * @return Non-zero R_ModelHandle, or R_MODEL_INVALID when the model is malformed, an image is missing or memory ran out.
 */
R_ModelHandle R_ModelRegister(const Pack_Model *model) {
    if (!model || !pack_model_ok(model)) {
        (void)fail(MOTECH_ERR_INVALID, "the pack model is missing data or refers outside its arrays");
        return R_MODEL_INVALID;
    }
    Model built = {.part_count = model->part_count, .material_count = model->material_count,
                   .bone_count = model->bone_count, .lit_count = model->lit_slots ? model->lit_count : 0u};
    built.parts = calloc(model->part_count, sizeof *built.parts);
    built.materials = calloc(model->material_count, sizeof *built.materials);
    built.variations = calloc(model->material_count, sizeof *built.variations);
    built.states = calloc(model->material_count, sizeof *built.states);
    uint32_t *remap = malloc((size_t)model->vertex_count * sizeof *remap);
    bool ok = built.parts && built.materials && built.variations && built.states && remap;
    uint32_t parts_done = 0;
    for (uint32_t i = 0; ok && i < model->material_count; ++i) {
        const R_MaterialDef *pack = &model->materials[i];
        if (variations_load(pack, &built.variations[i]) != MOTECH_OK) {
            ok = false;
            break;
        }
        /* The first image makes the draw state a textured one. Each draw then puts in the image of its own variation. */
        const Variations *v = &built.variations[i];
        built.materials[i] = (R_Material){.texture_index = v->count ? v->textures[0] : R_TEXTURE_NONE,
                                          .wrap_u = pack->wrap_u,
                                          .wrap_v = pack->wrap_v,
                                          .filter = pack->filter,
                                          .alpha_mode = pack->alpha_mode,
                                          .alpha_cutoff = pack->alpha_cutoff};
        built.states[i] = R_DrawStateFromMaterial(&built.materials[i]);
        built.states[i].cull_mode = pack->cull_mode;
        if (pack->blend_mode != R_BLEND_NONE)
            built.states[i].blend_mode = pack->blend_mode;
    }
    for (uint32_t i = 0; ok && i < model->part_count; ++i) {
        ok = part_build(model, &model->parts[i], remap, &built.parts[i]);
        if (ok)
            ++parts_done;
    }
    free(remap);
    if (!ok) {
        built.part_count = parts_done;
        model_free(&built);
        (void)fail(MOTECH_ERR_NOMEM, "the model could not be registered");
        return R_MODEL_INVALID;
    }
    built.used = true;
    pthread_mutex_lock(&lock);
    size_t slot = model_count;
    for (size_t i = 0; i < model_count; ++i)
        if (!models[i].used) {
            slot = i;
            break;
        }
    if (slot == model_count) {
        if (model_count == model_capacity) {
            const size_t next = model_capacity ? model_capacity * 2 : 16;
            Model *bigger = next < R_MODEL_LIMIT ? realloc(models, next * sizeof *bigger) : nullptr;
            if (!bigger) {
                pthread_mutex_unlock(&lock);
                model_free(&built);
                (void)fail(MOTECH_ERR_NOMEM, "no room for another model");
                return R_MODEL_INVALID;
            }
            models = bigger;
            model_capacity = next;
        }
        ++model_count;
    }
    models[slot] = built;
    pthread_mutex_unlock(&lock);
    return (R_ModelHandle)(slot + 1u);
}

/**
 * Looks up a live model. The caller holds the lock.
 *
 * @param handle Handle from R_ModelRegister.
 * @return The model, or nullptr for an unknown, zero or released handle.
 */
static Model *model_at(R_ModelHandle handle) {
    if (handle == R_MODEL_INVALID || handle > model_count)
        return nullptr;
    Model *model = &models[handle - 1u];
    return model->used && !model->retired ? model : nullptr;
}

/**
 * Releases a registered render model handle. Its storage stays until the next R_FrameBegin, because passes of the open
 * frame may still point into it. An unknown or released handle does nothing.
 *
 * @param model Handle previously returned by R_ModelRegister.
 */
void R_ModelRelease(R_ModelHandle model) {
    pthread_mutex_lock(&lock);
    Model *found = model_at(model);
    if (found)
        found->retired = true;
    pthread_mutex_unlock(&lock);
}

/**
 * Frees a placed level piece.
 *
 * @param at Piece to free.
 */
static void placed_free(Placed *at) {
    free(at->vertices);
    free(at->normals);
    free(at->vertex_light);
    free(at);
}

/**
 * Frees the placed level pieces no frame needs: those of a released model and those that were not drawn for a while, as
 * a door that moved on leaves them. The caller holds the lock.
 *
 * @param all True to free every one.
 */
static void placed_sweep(bool all) {
    for (size_t i = 0; i < placed_buckets; ++i) {
        for (Placed **link = &placed_table[i]; *link;) {
            Placed *at = *link;
            if (!all && !models[at->model].retired && at->frame + PLACED_KEEP_FRAMES >= frame_serial) {
                link = &at->next;
                continue;
            }
            *link = at->next;
            placed_free(at);
            --placed_count;
        }
    }
    if (all) {
        free((void *)placed_table);
        placed_table = nullptr;
        placed_buckets = 0;
    }
}

/**
 * Starts a frame: the frame's draw storage and the lights of the last frame are dropped, and the models released since
 * are freed with their placed pieces.
 */
void R_ModelFrameBegin(void) {
    pthread_mutex_lock(&lock);
    ++frame_serial;
    bool sweep = frame_serial % PLACED_SWEEP_FRAMES == 0;
    for (size_t i = 0; !sweep && i < model_count; ++i)
        sweep = models[i].used && models[i].retired;
    if (sweep)
        placed_sweep(false);
    for (size_t i = 0; i < chunk_count; ++i)
        chunks[i].used = 0;
    chunk_current = 0;
    frame_lights.ready = false;
    for (size_t i = 0; i < model_count; ++i)
        if (models[i].used && models[i].retired)
            model_free(&models[i]);
    pthread_mutex_unlock(&lock);
}

/**
 * Releases every model, the stored views and the frame storage, and clears the image source, the alpha and the weapon flag.
 */
void R_ModelShutdown(void) {
    pthread_mutex_lock(&lock);
    placed_sweep(true);
    for (size_t i = 0; i < model_count; ++i)
        if (models[i].used)
            model_free(&models[i]);
    free(models);
    models = nullptr;
    model_count = model_capacity = 0;
    free(views);
    views = nullptr;
    view_count = view_capacity = 0;
    active_player = -1;
    for (size_t i = 0; i < chunk_count; ++i)
        free(chunks[i].base);
    free(chunks);
    chunks = nullptr;
    chunk_count = chunk_capacity = chunk_current = 0;
    images = (R_ModelImageSource){0};
    loaded_drop();
    weapon_pass = false;
    frame_lights.ready = false;
    pthread_mutex_unlock(&lock);
}

/**
 * Binds the source of material images.
 *
 * @param source Source to bind, or nullptr to unbind. The struct is copied.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID when a source lacks load or release.
 */
int R_ModelBindImages(const R_ModelImageSource *source) {
    if (source && (!source->load || !source->release))
        return fail(MOTECH_ERR_INVALID, "an image source needs both load and release");
    pthread_mutex_lock(&lock);
    images = source ? *source : (R_ModelImageSource){0};
    loaded_drop();
    pthread_mutex_unlock(&lock);
    return MOTECH_OK;
}

void R_ModelImagesForget(void) {
    pthread_mutex_lock(&lock);
    loaded_drop();
    pthread_mutex_unlock(&lock);
}

/**
 * Marks the following draws as the first person weapon.
 *
 * @param weapon True to start the weapon pass, false to end it.
 */
void R_ModelWeaponSet(bool weapon) {
    pthread_mutex_lock(&lock);
    weapon_pass = weapon;
    pthread_mutex_unlock(&lock);
}

/**
 * Finds the stored view of a player. The caller holds the lock.
 *
 * @param player Player index.
 * @return The view, or nullptr when the player never set one.
 */
static View *view_of(int player) {
    for (size_t i = 0; i < view_count; ++i)
        if (views[i].player == player)
            return &views[i];
    return nullptr;
}

/**
 * Folds a view into the one matrix its draws are placed on the screen with.
 *
 * @param projection Column-major projection.
 * @param modelview Column-major modelview.
 * @param clip Receives the matrix.
 */
static void view_fold(const float projection[16], const float modelview[16], float clip[16]) {
    float fix[16], unfixed[16];
    R_MatrixMultiply(unfixed, projection, modelview);
    /* GL clip depth runs from -w to w. The GPU backend's runs from 0 to w. */
    R_MatrixIdentity(fix);
    fix[10] = 0.5f;
    fix[14] = 0.5f;
    R_MatrixMultiply(clip, fix, unfixed);
}

/**
 * Sets the projection and modelview of one player view, and makes that player the active view of the draws.
 *
 * @param player Zero-based player viewport index.
 * @param projection Column-major 4x4 projection matrix.
 * @param modelview Column-major 4x4 modelview matrix.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a negative player, a missing matrix or a value that is not finite.
 */
int R_ViewSet(int player, const float projection[16], const float modelview[16]) {
    if (player < 0 || !projection || !modelview || !all_finite(projection, 16) || !all_finite(modelview, 16))
        return fail(MOTECH_ERR_INVALID, "a view needs a player index and two finite matrices");
    pthread_mutex_lock(&lock);
    View *view = view_of(player);
    if (!view) {
        if (view_count == view_capacity) {
            const size_t next = view_capacity ? view_capacity * 2 : 8;
            View *bigger = realloc(views, next * sizeof *bigger);
            if (!bigger) {
                pthread_mutex_unlock(&lock);
                return fail(MOTECH_ERR_NOMEM, "no memory for the view");
            }
            views = bigger;
            view_capacity = next;
        }
        view = &views[view_count++];
        view->player = player;
    }
    memcpy(view->projection, projection, sizeof view->projection);
    memcpy(view->modelview, modelview, sizeof view->modelview);
    view_fold(projection, modelview, view->clip);
    active_player = player;
    pthread_mutex_unlock(&lock);
    return MOTECH_OK;
}

/**
 * Reads back the matrices R_ViewSet stored for a player.
 *
 * @param player Zero-based player viewport index.
 * @param projection Receives the column-major projection, or nullptr.
 * @param modelview Receives the column-major modelview, or nullptr.
 * @return MOTECH_OK, or MOTECH_ERR_NOT_FOUND when the player never set a view.
 */
int R_ViewGet(int player, float projection[16], float modelview[16]) {
    pthread_mutex_lock(&lock);
    const View *view = view_of(player);
    if (view) {
        if (projection)
            memcpy(projection, view->projection, sizeof view->projection);
        if (modelview)
            memcpy(modelview, view->modelview, sizeof view->modelview);
    }
    pthread_mutex_unlock(&lock);
    return view ? MOTECH_OK : MOTECH_ERR_NOT_FOUND;
}

/**
 * Packs one rig light the way the rig shading reads it (R_LightSet).
 *
 * @param light Rig light.
 * @param out Receives the packed light.
 */
static void rig_light_pack(const R_RigLight *light, R_PointLight *out) {
    const bool placed = light->type != R_RIG_DIRECTIONAL;
    *out = (R_PointLight){.inv_radius = placed ? 1.0f / light->range : 0.0f,
                          .intensity = light->shadow ? 1.0f : 0.0f,
                          .falloff = light->direction[0],
                          .shadow = light->direction[1],
                          .wrap = light->direction[2],
                          .spec_scale = light->type == R_RIG_SPOT ? cosf(light->cone) : -2.0f};
    for (int axis = 0; axis < 3; ++axis) {
        out->position[axis] = light->position[axis];
        out->color[axis] = light->color[axis] * light->intensity;
    }
}

/**
 * Packs the frame's lights and shadow casters once per frame: the level rig's lights when Level Lighting is Dynamic,
 * then the world's dynamic lights and the viewmodel lights, so a pass that is not the weapon pass takes the first
 * world_light_count. The caller holds the lock.
 */
static void lights_fill(void) {
    if (frame_lights.ready)
        return;
    R_LightFrame lf;
    memset(&frame_lights, 0, sizeof frame_lights);
    memset(&lf, 0, sizeof lf);
    R_LightsSnapshot(&lf);
    size_t at = 0;
    R_Rig rig;
    if (lf.mode == R_LIGHT_MODE_DYNAMIC && R_RigSnapshot(&rig)) {
        for (uint32_t i = 0; i < rig.light_count; ++i)
            rig_light_pack(&rig.lights[i], &frame_lights.lights[at++]);
        frame_lights.set.rig_on = true;
        frame_lights.set.rig_count = at;
        frame_lights.set.rig_bump = lf.bump_maps;
        frame_lights.set.rig_fog_near = rig.fog_near;
        frame_lights.set.rig_fog_far = rig.fog_far;
        memcpy(frame_lights.set.rig_ambient, rig.ambient, sizeof frame_lights.set.rig_ambient);
        memcpy(frame_lights.set.rig_fog_color, rig.fog_color, sizeof frame_lights.set.rig_fog_color);
    }
    frame_lights.set.shadow_quality = (uint32_t)lf.shadow_quality;
    frame_lights.weapon_lighting = lf.weapon_lighting;
    size_t world = at;
    if (lf.count > 0) {
        const size_t count = lf.count < R_MAX_DYNAMIC_LIGHTS ? (size_t)lf.count : (size_t)R_MAX_DYNAMIC_LIGHTS;
        for (int pass = 0; pass < 2; ++pass) {
            for (size_t i = 0; i < count; ++i) {
                const R_DynamicLight *light = &lf.lights[i];
                if (((light->flags & R_LIGHT_VIEWMODEL) != 0) != (pass == 1))
                    continue;
                R_PointLight *p = &frame_lights.lights[at++];
                memcpy(p->position, light->pos, sizeof p->position);
                p->inv_radius = 1.0f / (light->radius > 1.0f ? light->radius : 1.0f);
                memcpy(p->color, light->color, sizeof p->color);
                p->intensity = light->intensity;
                p->falloff = light->falloff > 0.0f ? light->falloff : R_LIGHT_FALLOFF_DEFAULT;
                /* 1 casts a shadow, plus 2 for a gun flash (a viewmodel light of the muzzle kind). */
                p->shadow = ((light->flags & R_LIGHT_SHADOW) ? 1.0f : 0.0f) +
                            ((light->flags & (R_LIGHT_VIEWMODEL | R_LIGHT_MUZZLE)) ==
                                     (R_LIGHT_VIEWMODEL | R_LIGHT_MUZZLE)
                                 ? 2.0f
                                 : 0.0f);
                p->wrap = light->wrap;
                p->spec_scale = light->spec_scale;
            }
            if (pass == 0)
                world = at;
        }
    }
    frame_lights.set.lights = frame_lights.lights;
    frame_lights.set.light_count = at;
    frame_lights.set.world_light_count = world;
    size_t casters = 0;
    /* Off draws no dynamic shadow, so no caster reaches the shaders. */
    if (lf.caster_count > 0 && lf.shadow_quality != R_SHADOW_OFF) {
        casters = lf.caster_count < R_MAX_SHADOW_CASTERS ? (size_t)lf.caster_count : (size_t)R_MAX_SHADOW_CASTERS;
        for (size_t i = 0; i < casters; ++i)
            frame_lights.casters[i] = lf.casters[i];
    }
    frame_lights.set.casters = frame_lights.casters;
    frame_lights.set.caster_count = casters;
    memcpy(frame_lights.set.camera, lf.camera_pos, sizeof frame_lights.set.camera);
    frame_lights.ready = true;
}

/**
 * Turns a pose into the matrix to draw with. An owner of zero draws the given matrix as it is. A tracked owner draws the
 * newest pose it published, so the given matrix is not read. A frame is built once and shown until the next one, so no
 * pose in it depends on a picture's place between two ticks.
 *
 * @param owner Engine identity of the draw, or zero for an untracked draw.
 * @param kind R_InterpKind the owner published the pose under.
 * @param sub Sub index the owner published the pose under.
 * @param given Matrix the caller passed, column major.
 * @param out Receives the matrix to draw with.
 * @return MOTECH_OK, or MOTECH_ERR_NOT_FOUND when a tracked owner published no such pose.
 */
static int pose_for(uint64_t owner, uint32_t kind, uint32_t sub, const float given[16], float out[16]) {
    if (owner == 0) {
        memcpy(out, given, 16u * sizeof(float));
        return MOTECH_OK;
    }
    R_InterpSample sample;
    if (!R_InterpGlobalLookupOwner(owner, kind, sub, &sample))
        return fail(MOTECH_ERR_NOT_FOUND, "the owner of a model draw published no pose");
    memcpy(out, sample.curr, sizeof sample.curr);
    return MOTECH_OK;
}

/** The four inputs of one combiner channel, (A - B) * C + D. */
typedef struct Slots {
    uint8_t input[4];
} Slots;

/** Both channels of one combiner cycle. */
typedef struct Cycle {
    Slots color;
    Slots alpha;
} Cycle;

#define SLOTS(a, b, c, d) {{R_CI_##a, R_CI_##b, R_CI_##c, R_CI_##d}}

/** Passes the first cycle on. */
#define SLOTS_KEEP SLOTS(ZERO, ZERO, ZERO, COMBINED)

/** The first cycle of every R_ColorMix. */
static const Cycle mix_first[R_MIX_COUNT] = {
    [R_MIX_MODULATE] = {SLOTS(TEXEL, ZERO, SHADE, ZERO), SLOTS(TEXEL, ZERO, SHADE, ZERO)},
    [R_MIX_FLAT] = {SLOTS(ZERO, ZERO, ZERO, PRIM), SLOTS(ZERO, ZERO, ZERO, PRIM)},
    [R_MIX_FLAT_LIT] = {SLOTS(PRIM, ZERO, SHADE, ZERO), SLOTS(ZERO, ZERO, ZERO, PRIM)},
    [R_MIX_TEXEL] = {SLOTS(ZERO, ZERO, ZERO, TEXEL), SLOTS(TEXEL, ZERO, PRIM, ZERO)},
    [R_MIX_TEXEL_LIT] = {SLOTS(TEXEL, ZERO, SHADE, ZERO), SLOTS(TEXEL, ZERO, PRIM, ZERO)},
    [R_MIX_DUOTONE] = {SLOTS(PRIM, ENV, TEXEL, ENV), SLOTS(TEXEL, ZERO, PRIM, ZERO)},
    [R_MIX_DUOTONE_LIT] = {SLOTS(PRIM, ENV, TEXEL, ENV), SLOTS(TEXEL, ZERO, PRIM, ZERO)},
    [R_MIX_DUOTONE_FADED] = {SLOTS(PRIM, ENV, TEXEL, ENV), SLOTS(TEXEL, ZERO, SHADE, ZERO)},
    [R_MIX_MASK] = {SLOTS(ZERO, ZERO, ZERO, ZERO), SLOTS(TEXEL, ZERO, PRIM, ZERO)},
};

/** The second cycle of every R_ColorFill. */
static const Cycle fill_second[R_FILL_COUNT] = {
    [R_FILL_NONE] = {SLOTS_KEEP, SLOTS_KEEP},
    [R_FILL_FADE] = {SLOTS_KEEP, SLOTS(COMBINED, ZERO, ENV, ZERO)},
    [R_FILL_TINT] = {SLOTS(ENV, COMBINED, ENV_ALPHA, COMBINED), SLOTS_KEEP},
    [R_FILL_TINT_FADE] = {SLOTS(ENV, COMBINED, ENV_ALPHA, COMBINED), SLOTS(COMBINED, ZERO, PRIM, ZERO)},
};

/**
 * Tells whether a mix takes a fill.
 *
 * @param mix The mix.
 * @return True for the mixes that leave env and the second cycle free.
 */
static bool mix_takes_fill(R_ColorMix mix) {
    return mix == R_MIX_FLAT_LIT || mix == R_MIX_TEXEL || mix == R_MIX_TEXEL_LIT;
}

/**
 * Tells whether a mix colours its surface by the shade. The others are self lit: what they show is their own colour.
 *
 * @param mix The mix.
 * @return True for the mixes whose colour has a shade term.
 */
static bool mix_shaded(R_ColorMix mix) {
    return mix == R_MIX_MODULATE || mix == R_MIX_FLAT_LIT || mix == R_MIX_TEXEL_LIT || mix == R_MIX_DUOTONE_LIT;
}

/**
 * Writes one combiner cycle. A surface with no texture reads one for the texel.
 *
 * @param ds Draw state to write.
 * @param cycle Which cycle, 0 or 1.
 * @param from The inputs.
 * @param textured True when the surface has a texture.
 */
static void cycle_set(R_DrawState *ds, uint32_t cycle, const Cycle *from, bool textured) {
    const Slots *channels[2] = {&from->color, &from->alpha};
    for (uint32_t channel = 0; channel < 2; ++channel)
        for (uint32_t slot = 0; slot < 4; ++slot) {
            const uint32_t input = channels[channel]->input[slot];
            ds->combine[R_COMBINE_SLOT(cycle, channel, slot)] = input == R_CI_TEXEL && !textured ? R_CI_ONE : input;
        }
}

/**
 * Sets the combiner of a draw from its mix, its fill and its colours. The two mixes that need no colour of the draw keep
 * the plain fragment bodies: an opaque lit texel is the texel times the shade, and an opaque texel is the texel alone.
 *
 * @param s Draw state of the caller.
 * @param textured True when the surface has a texture.
 * @param ds Draw state of the pass.
 */
static void mix_set(const R_ModelState *s, bool textured, R_DrawState *ds) {
    static const Cycle by_prim = {SLOTS(COMBINED, ZERO, PRIM, ZERO), SLOTS(COMBINED, ZERO, PRIM, ZERO)};
    static const Cycle by_shade = {SLOTS(COMBINED, ZERO, SHADE, ZERO), SLOTS_KEEP};
    for (int i = 0; i < 4; ++i) {
        ds->prim_color[i] = (float)s->prim[i] / 255.0f;
        ds->env_color[i] = (float)s->env[i] / 255.0f;
    }
    const bool opaque = s->prim[3] == 255 && s->fill == R_FILL_NONE;
    if (s->mix == R_MIX_MODULATE && opaque && s->prim[0] == 255 && s->prim[1] == 255 && s->prim[2] == 255)
        return;
    if (s->mix == R_MIX_TEXEL_LIT && opaque)
        return;
    if (s->mix == R_MIX_TEXEL && opaque && textured) {
        ds->combiner_mode = R_COMBINER_TEXTURE_ONLY;
        return;
    }
    ds->combiner_mode = R_COMBINER_GUEST;
    ds->two_cycle = true;
    cycle_set(ds, 0, &mix_first[s->mix], textured);
    cycle_set(ds, 1, s->mix == R_MIX_MODULATE      ? &by_prim
                     : s->mix == R_MIX_DUOTONE_LIT ? &by_shade
                                                   : &fill_second[s->fill],
              textured);
}

/**
 * Builds the pass of one draw and records it in the open frame. The caller holds the lock.
 *
 * @param args What to draw.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND without a view, MOTECH_ERR_INVALID for a pass the renderer refuses or no open
 *         frame, or MOTECH_ERR_NOMEM.
 */
static int submit(const DrawArgs *args) {
    const R_ModelState *s = args->state;
    const View *view = active_player >= 0 ? view_of(active_player) : nullptr;
    if (!view)
        return fail(MOTECH_ERR_NOT_FOUND, "no view was set before the draw");
    const R_Texture *table = nullptr;
    size_t table_count = 0;
    int status = R_FrameTextures(&table, &table_count);
    if (status != MOTECH_OK)
        return status;
    DrawSlot *slot = arena_alloc(sizeof *slot);
    if (!slot)
        return fail(MOTECH_ERR_NOMEM, "no memory for the draw");
    slot->material = *args->material;
    slot->batch = (R_Batch){.first_index = 0, .index_count = args->index_count, .material_index = 0,
                            .draw_state_index = 0};
    slot->state = *args->base;
    R_DrawState *ds = &slot->state;
    ds->depth_test = ds->depth_write = s->zbuffer && !args->sky;
    if (s->blend != R_BLEND_NONE) {
        ds->blend_mode = s->blend;
        ds->depth_write = false;
    }
    mix_set(s, args->material->texture_index != R_TEXTURE_NONE, ds);

    R_Pass pass;
    R_PassInit(&pass);
    if (args->sky) {
        float modelview[16];
        memcpy(modelview, view->modelview, sizeof modelview);
        modelview[12] = modelview[13] = modelview[14] = 0.0f;
        view_fold(view->projection, modelview, pass.projection.matrix);
    } else {
        memcpy(pass.projection.matrix, view->clip, sizeof view->clip);
    }
    pass.checked = args->known && *args->known ? R_CHECKED_MESH : R_CHECKED_NONE;
    pass.viewport = s->view;
    pass.scissor = s->scissor;
    pass.fog = R_FogResolve(&s->fog);
    pass.lighting = s->lights;
    pass.clear_flags = R_CLEAR_NONE;
    pass.overlay = s->overlay;
    pass.mesh = (R_Mesh){.vertices = args->vertices,
                         .vertex_count = args->vertex_count,
                         .indices = args->indices,
                         .index_count = args->index_count,
                         .textures = table,
                         .texture_count = table_count,
                         .materials = &slot->material,
                         .material_count = 1,
                         .batches = &slot->batch,
                         .batch_count = 1};
    pass.has_mesh = true;
    pass.draw_states = &slot->state;
    pass.draw_state_count = 1;
    if (args->normals) {
        lights_fill();
    }
    if (args->normals && (!weapon_pass || frame_lights.weapon_lighting)) {
        /* The rig lights the level's world, not the menu's previews. */
        pass.rig = frame_lights.set.rig_on && !s->overlay;
        pass.rig_inward = pass.rig && args->inward;
        pass.self_lit = pass.rig && !mix_shaded(s->mix);
        /* The weapon keeps its key light with no light in the frame, so its shade does not jump with the first one. */
        if (frame_lights.set.light_count > 0 || pass.rig || weapon_pass) {
            pass.lit = true;
            pass.weapon_pass = weapon_pass;
            pass.body = args->body && !weapon_pass;
            pass.lights = &frame_lights.set;
            pass.mesh.normals = args->normals;
        }
    }
    status = R_FramePass(&pass);
    if (status == MOTECH_OK && args->known)
        *args->known = true;
    return status;
}

/**
 * Checks the draw state every draw needs.
 *
 * @param state Draw state, or nullptr.
 * @return True when it is present, its colors and enums are in range and its mix takes its fill.
 */
static bool state_ok(const R_ModelState *state) {
    return state && state->blend <= R_BLEND_SCREEN && (uint32_t)state->mix < R_MIX_COUNT &&
           (uint32_t)state->fill < R_FILL_COUNT && (state->fill == R_FILL_NONE || mix_takes_fill(state->mix)) &&
           R_ValidateViewport(&state->view) &&
           R_ValidateScissor(&state->scissor) && R_ValidateFog(&state->fog) && R_ValidateLight(&state->lights);
}

/**
 * Shades one vertex colour of a draw: by the light the caller computed for the vertex, else by the light state.
 *
 * @param p Part the vertex belongs to.
 * @param v Index of the vertex.
 * @param m Matrix the vertex is placed with, column major.
 * @param state Draw state.
 * @param color Colour of the vertex, whose rgb is multiplied by the shade.
 */
static void vertex_shade(const ModelPart *p, uint32_t v, const float m[16], const R_ModelState *state, float color[4]) {
    if (!p->lit[v])
        return;
    if (state->vertex_light && p->slots[v] != PACK_LIT_NONE) {
        const uint8_t *light = state->vertex_light[p->slots[v]];
        for (int k = 0; k < 3; ++k)
            color[k] *= (float)light[k] / 255.0f;
        return;
    }
    if (!state->lights.enabled)
        return;
    const float *n = p->shade_normals[v];
    const float n_world[3] = {m[0] * n[0] + m[4] * n[1] + m[8] * n[2], m[1] * n[0] + m[5] * n[1] + m[9] * n[2],
                              m[2] * n[0] + m[6] * n[1] + m[10] * n[2]};
    R_LightShadeVertex(&state->lights, n_world, color);
}

/**
 * Tells whether a matrix mirrors what it places: the winding of a face then runs the other way round.
 *
 * @param m Matrix, column major.
 * @return True for a negative determinant of its upper three rows and columns.
 */
static bool mirrors(const float m[16]) {
    return m[0] * (m[5] * m[10] - m[9] * m[6]) - m[4] * (m[1] * m[10] - m[9] * m[2]) +
               m[8] * (m[1] * m[6] - m[5] * m[2]) <
           0.0f;
}

/**
 * Checks that a model draw names a texture variation the renderer knows.
 *
 * @param state Draw state.
 * @return True for a variation from 0 up and R_VARIATION_CYCLE.
 */
static bool variation_ok(const R_ModelState *state) { return state->variation >= R_VARIATION_CYCLE; }

/**
 * Checks that the computed vertex light of a draw covers the model.
 *
 * @param model Live model.
 * @param state Draw state.
 * @return True when the draw has none or exactly one entry for each lit slot.
 */
static bool vertex_light_ok(const Model *model, const R_ModelState *state) {
    return !state->vertex_light || state->vertex_light_count == model->lit_count;
}

/**
 * Moves a position by an affine matrix.
 *
 * @param m Matrix, column major.
 * @param from Position to move.
 * @param to Receives the moved position. It may be from.
 */
static void place(const float m[16], const float from[3], float to[3]) {
    const float x = from[0], y = from[1], z = from[2];
    to[0] = m[0] * x + m[4] * y + m[8] * z + m[12];
    to[1] = m[1] * x + m[5] * y + m[9] * z + m[13];
    to[2] = m[2] * x + m[6] * y + m[10] * z + m[14];
}

/**
 * Turns a normal by the upper three rows and columns of a matrix and makes it unit length. A normal the matrix flattens
 * faces +z.
 *
 * @param m Matrix, column major.
 * @param n Normal to turn.
 * @param out Receives the turned normal.
 */
static void turn(const float m[16], const float n[3], float out[3]) {
    const float r[3] = {m[0] * n[0] + m[4] * n[1] + m[8] * n[2], m[1] * n[0] + m[5] * n[1] + m[9] * n[2],
                        m[2] * n[0] + m[6] * n[1] + m[10] * n[2]};
    const float len = sqrtf(r[0] * r[0] + r[1] * r[1] + r[2] * r[2]);
    for (int axis = 0; axis < 3; ++axis)
        out[axis] = isfinite(len) && len > 1e-12f ? r[axis] / len : (axis == 2 ? 1.0f : 0.0f);
}

/** The matrices that place the vertices of a part. */
typedef struct Placement {
    const uint16_t *bones;       /* the matrix of each vertex, or nullptr when the first matrix places them all */
    const float (*matrices)[16];
    const uint8_t *mirrored;     /* for each matrix, 1 when it turns the face normals round */
} Placement;

/**
 * Hashes where a part of a level piece stands.
 *
 * @param model Slot of the model.
 * @param part Index of the part.
 * @param m Matrix the part is placed with.
 * @return The hash.
 */
static uint64_t placed_hash(size_t model, uint32_t part, const float m[16]) {
    uint64_t words[8], hash = (uint64_t)model << 32u ^ part;
    static_assert(sizeof words == 16 * sizeof(float), "the matrix fills the words");
    memcpy(words, m, sizeof words);
    for (int i = 0; i < 8; ++i) {
        hash = (hash ^ words[i]) * UINT64_C(0x9E3779B97F4A7C15);
        hash ^= hash >> 32u;
    }
    return hash;
}

/**
 * Tells whether a placed piece was shaded with the light of a draw.
 *
 * @param at Placed piece.
 * @param state Draw state.
 * @return True when its colours are the ones the draw asks for.
 */
static bool placed_shade_same(const Placed *at, const R_ModelState *state) {
    const bool lit = state->vertex_light != nullptr;
    if (!at->shaded || at->vertex_lit != lit || at->lights.enabled != state->lights.enabled)
        return false;
    if (lit && (at->vertex_light_count != state->vertex_light_count ||
                memcmp(at->vertex_light, state->vertex_light, (size_t)at->vertex_light_count * sizeof *at->vertex_light) != 0))
        return false;
    return !at->lights.enabled ||
           (memcmp(at->lights.ambient, state->lights.ambient, sizeof at->lights.ambient) == 0 &&
            memcmp(at->lights.diffuse_color, state->lights.diffuse_color, sizeof at->lights.diffuse_color) == 0 &&
            memcmp(at->lights.diffuse_direction, state->lights.diffuse_direction, sizeof at->lights.diffuse_direction) == 0);
}

/**
 * Shades a placed piece with the light of a draw and remembers that light.
 *
 * @param at Placed piece.
 * @param p Its part.
 * @param state Draw state.
 * @return True, or false when memory ran out. The piece then has no shade.
 */
static bool placed_shade(Placed *at, const ModelPart *p, const R_ModelState *state) {
    at->shaded = false;
    at->known = false;
    at->vertex_lit = state->vertex_light != nullptr;
    at->lights = state->lights;
    if (at->vertex_lit) {
        const size_t bytes = (size_t)state->vertex_light_count * sizeof *at->vertex_light;
        if (at->vertex_light_count != state->vertex_light_count || !at->vertex_light) {
            free(at->vertex_light);
            at->vertex_light = malloc(bytes ? bytes : 1u);
            at->vertex_light_count = at->vertex_light ? state->vertex_light_count : 0u;
            if (!at->vertex_light)
                return false;
        }
        memcpy(at->vertex_light, state->vertex_light, bytes);
    }
    for (uint32_t v = 0; v < p->vertex_count; ++v) {
        memcpy(at->vertices[v].color, p->vertices[v].color, sizeof at->vertices[v].color);
        vertex_shade(p, v, at->matrix, state, at->vertices[v].color);
    }
    at->shaded = true;
    return true;
}

/**
 * Doubles the buckets when the placed pieces fill them.
 *
 * @return True when a piece can be added.
 */
static bool placed_room(void) {
    if (placed_count < placed_buckets)
        return true;
    const size_t buckets = placed_buckets ? placed_buckets * 2u : 256u;
    Placed **grown = (Placed **)calloc(buckets, sizeof *grown);
    if (!grown)
        return false;
    for (size_t i = 0; i < placed_buckets; ++i)
        for (Placed *at = placed_table[i], *next; at; at = next) {
            next = at->next;
            at->next = grown[at->hash & (buckets - 1u)];
            grown[at->hash & (buckets - 1u)] = at;
        }
    free((void *)placed_table);
    placed_table = grown;
    placed_buckets = buckets;
    return true;
}

/**
 * Places a part of a level piece in the world, welded to the level lattice, and keeps it.
 *
 * @param model Slot of the model.
 * @param part Index of the part.
 * @param m Matrix the part is placed with.
 * @param hash Hash of the three.
 * @return The piece without a shade, or nullptr when memory ran out.
 */
static Placed *placed_add(size_t model, uint32_t part, const float m[16], uint64_t hash) {
    const ModelPart *p = &models[model].parts[part];
    Placed *at = placed_room() ? calloc(1, sizeof *at) : nullptr;
    R_Vertex *vertices = at ? malloc((size_t)p->vertex_count * sizeof *vertices) : nullptr;
    if (!vertices) {
        free(at);
        return nullptr;
    }
    for (uint32_t v = 0; v < p->vertex_count; ++v) {
        vertices[v] = p->vertices[v];
        R_WeldPlace(m, p->vertices[v].position, vertices[v].position);
    }
    at->hash = hash;
    at->model = model;
    at->part = part;
    memcpy(at->matrix, m, sizeof at->matrix);
    at->vertices = vertices;
    at->next = placed_table[hash & (placed_buckets - 1u)];
    placed_table[hash & (placed_buckets - 1u)] = at;
    ++placed_count;
    return at;
}

/**
 * Finds a part of a level piece as it stands in the world, or places it.
 *
 * @param model Live model.
 * @param part Index of the part.
 * @param at The placement of a part with one matrix.
 * @param state Draw state.
 * @param lit True when the draw needs normals.
 * @return The piece in the shade of the draw, or nullptr when memory ran out or the open frame already shows the piece in
 *         another shade. The draw then places its own vertices.
 */
static Placed *placed_level(const Model *model, uint32_t part, const Placement *at, const R_ModelState *state, bool lit) {
    const ModelPart *p = &model->parts[part];
    const float *m = at->matrices[0];
    const size_t slot = (size_t)(model - models);
    const uint64_t hash = placed_hash(slot, part, m);
    Placed *found = placed_buckets ? placed_table[hash & (placed_buckets - 1u)] : nullptr;
    while (found && (found->hash != hash || found->model != slot || found->part != part ||
                     memcmp(found->matrix, m, sizeof found->matrix) != 0))
        found = found->next;
    if (!found)
        found = placed_add(slot, part, m, hash);
    if (!found)
        return nullptr;
    if (!placed_shade_same(found, state) && ((found->shaded && found->frame == frame_serial) || !placed_shade(found, p, state)))
        return nullptr;
    if (lit && !found->normals) {
        found->normals = malloc((size_t)p->vertex_count * sizeof *found->normals);
        if (!found->normals)
            return nullptr;
        for (uint32_t v = 0; v < p->vertex_count; ++v) /* turn writes a finite normal whatever it reads */
            turn(m, p->mirrored && at->mirrored[0] ? p->mirrored[v] : p->normals[v], found->normals[v]);
    }
    found->frame = frame_serial;
    return found;
}

/**
 * Places the vertices of one part in the world, shades them and draws them. A level piece is drawn from its kept
 * placement. The caller holds the lock.
 *
 * @param model Live model.
 * @param part Index of the part.
 * @param at The placement, which covers every bone it names.
 * @param state Draw state.
 * @return MOTECH_OK, MOTECH_ERR_NOMEM or the failure of submit.
 */
static int draw_placed(const Model *model, uint32_t part, const Placement *at, const R_ModelState *state) {
    const ModelPart *p = &model->parts[part];
    lights_fill();
    const bool lit = frame_lights.set.light_count > 0 || frame_lights.set.rig_on ||
                     (weapon_pass && frame_lights.weapon_lighting);
    Placed *kept = state->level && !at->bones ? placed_level(model, part, at, state, lit) : nullptr;
    R_Vertex *vertices = kept ? kept->vertices : arena_alloc((size_t)p->vertex_count * sizeof *vertices);
    float (*normals)[3] = !lit   ? nullptr
                          : kept ? kept->normals
                                 : arena_alloc((size_t)p->vertex_count * sizeof *normals);
    if (!vertices || (lit && !normals))
        return fail(MOTECH_ERR_NOMEM, "no memory for the placed vertices");
    for (uint32_t v = 0; !kept && v < p->vertex_count; ++v) {
        const uint32_t b = at->bones ? at->bones[v] : 0u;
        const float *m = at->matrices[b];
        vertices[v] = p->vertices[v];
        if (state->level)
            R_WeldPlace(m, p->vertices[v].position, vertices[v].position);
        else
            place(m, p->vertices[v].position, vertices[v].position);
        if (lit)
            turn(m, p->mirrored && at->mirrored[b] ? p->mirrored[v] : p->normals[v], normals[v]);
        vertex_shade(p, v, m, state, vertices[v].color);
    }
    R_Material material = model->materials[p->material];
    material.texture_index = variation_texture(&model->variations[p->material], state);
    const DrawArgs args = {.vertices = vertices,
                           .normals = (const float(*)[3])normals,
                           .indices = p->indices,
                           .vertex_count = p->vertex_count,
                           .index_count = p->index_count,
                           .material = &material,
                           .base = &model->states[p->material],
                           .sky = false,
                           .state = state,
                           /* The bones of one part share their handedness, so the first vertex speaks for all. */
                           .inward = p->mirrored && at->mirrored[at->bones ? at->bones[0] : 0u],
                           .body = model->bone_count != 0,
                           .known = kept ? &kept->known : nullptr};
    return submit(&args);
}

/**
 * Draws one part of a registered model with one matrix. The caller holds the lock.
 *
 * @param model Live model.
 * @param part Index of the part.
 * @param world Matrix the part is drawn with, column major.
 * @param state Draw state.
 * @return MOTECH_OK or the failure of draw_placed.
 */
static int draw_part(const Model *model, uint32_t part, const float world[16], const R_ModelState *state) {
    float matrix[1][16];
    memcpy(matrix[0], world, sizeof matrix[0]);
    const uint8_t mirrored = mirrors(world) ? 1u : 0u;
    const Placement at = {.bones = nullptr, .matrices = (const float(*)[16])matrix, .mirrored = &mirrored};
    return draw_placed(model, part, &at, state);
}

/**
 * Draws one skinned or articulated part of a registered model. The part is placed by the matrix of its bone. A state with
 * an owner draws the newest pose the owner published for that bone (R_INTERP_ACTOR_BONE, sub = bone), and the bones the
 * caller passed only have to cover the part's bone.
 *
 * @param model Registered model handle.
 * @param part Part index within the model.
 * @param bones Array of column-major 4x4 bone matrices, which are the final skinning matrices.
 * @param bone_count Number of matrices in bones.
 * @param state Draw state, lighting, fog, and interpolation owner key.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a bad argument or a refused pass, MOTECH_ERR_NOT_FOUND for an unknown model,
 *         a missing view or an owner that published no pose, or MOTECH_ERR_NOMEM.
 */
static int draw_part_skinned(const Model *model, uint32_t part, const float (*bones)[16], uint32_t bone_count,
                             const R_ModelState *state) {
    const ModelPart *p = &model->parts[part];
    float (*world_bones)[16] = arena_alloc((size_t)bone_count * sizeof *world_bones);
    uint8_t *ready = arena_alloc((size_t)bone_count);
    uint8_t *mirrored = arena_alloc((size_t)bone_count);
    if (!world_bones || !ready || !mirrored)
        return fail(MOTECH_ERR_NOMEM, "no memory for the bone matrices");
    memset(ready, 0, (size_t)bone_count);
    for (uint32_t v = 0; v < p->vertex_count; ++v) {
        const uint32_t b = p->bones[v];
        if (b >= bone_count)
            return fail(MOTECH_ERR_INVALID, "the bones do not cover a vertex bone of the part");
        if (ready[b])
            continue;
        if (!all_finite(bones[b], 16))
            return fail(MOTECH_ERR_INVALID, "a bone matrix is not finite");
        const int status = pose_for(state->owner, R_INTERP_ACTOR_BONE, b, bones[b], world_bones[b]);
        if (status != MOTECH_OK)
            return status;
        mirrored[b] = mirrors(world_bones[b]) ? 1u : 0u;
        ready[b] = 1u;
    }
    const Placement at = {.bones = p->bones, .matrices = (const float(*)[16])world_bones, .mirrored = mirrored};
    return draw_placed(model, part, &at, state);
}

int R_ModelDraw(R_ModelHandle model, uint32_t part, const float (*bones)[16], uint32_t bone_count,
                const R_ModelState *state) {
    if (!state_ok(state) || !variation_ok(state) || !bones)
        return fail(MOTECH_ERR_INVALID, "a model draw needs a state, a known texture variation and bones");
    pthread_mutex_lock(&lock);
    const Model *m = model_at(model);
    int status = MOTECH_OK;
    if (!m) {
        status = fail(MOTECH_ERR_NOT_FOUND, "the model handle is not registered");
    } else if (part >= m->part_count) {
        status = fail(MOTECH_ERR_INVALID, "the part index is outside the model");
    } else if (!vertex_light_ok(m, state)) {
        status = fail(MOTECH_ERR_INVALID, "the vertex light does not cover the lit vertices of the model");
    } else if (m->parts[part].bones != nullptr) {
        status = draw_part_skinned(m, part, bones, bone_count, state);
    } else if (m->parts[part].bone >= bone_count) {
        status = fail(MOTECH_ERR_INVALID, "the bones do not cover the bone of the part");
    } else if (!all_finite(bones[m->parts[part].bone], 16)) {
        status = fail(MOTECH_ERR_INVALID, "a bone matrix is not finite");
    } else {
        float world[16];
        status = pose_for(state->owner, R_INTERP_ACTOR_BONE, m->parts[part].bone, bones[m->parts[part].bone], world);
        if (status == MOTECH_OK)
            status = draw_part(m, part, world, state);
    }
    pthread_mutex_unlock(&lock);
    return status;
}

/**
 * Draws all parts of a static registered model under one world transform. A state with an owner draws the newest pose the
 * owner published (R_INTERP_SIMPLE, sub 0).
 *
 * @param model Registered model handle.
 * @param world Column-major 4x4 world transform matrix.
 * @param state Draw state, lighting, fog, and interpolation owner key.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a bad argument or a refused pass, MOTECH_ERR_NOT_FOUND for an unknown model,
 *         a missing view or an owner that published no pose, or MOTECH_ERR_NOMEM.
 */
int R_ModelDrawStatic(R_ModelHandle model, const float world[16], const R_ModelState *state) {
    if (!state_ok(state) || !variation_ok(state) || !world || !all_finite(world, 16))
        return fail(MOTECH_ERR_INVALID, "a static model draw needs a state, a known texture variation and a finite world matrix");
    pthread_mutex_lock(&lock);
    const Model *m = model_at(model);
    int status = MOTECH_OK;
    float pose[16] = {0};
    if (!m)
        status = fail(MOTECH_ERR_NOT_FOUND, "the model handle is not registered");
    else if (!vertex_light_ok(m, state))
        status = fail(MOTECH_ERR_INVALID, "the vertex light does not cover the lit vertices of the model");
    else
        status = pose_for(state->owner, R_INTERP_SIMPLE, 0, world, pose);
    for (uint32_t i = 0; status == MOTECH_OK && m && i < m->part_count; ++i)
        status = draw_part(m, i, pose, state);
    pthread_mutex_unlock(&lock);
    return status;
}

/**
 * Copies caller vertices into the frame arena with the triangle list of a strip or a fan.
 *
 * @param vertices Caller vertices.
 * @param count Number of vertices, at least 3.
 * @param fan True for a fan around vertex 0, false for a strip.
 * @param out_vertices Receives the arena copy.
 * @param out_indices Receives the arena index list.
 * @param out_index_count Receives the number of indices.
 * @return True on success.
 */
static bool strip_copy(const R_Vertex *vertices, uint32_t count, bool fan, R_Vertex **out_vertices,
                       uint32_t **out_indices, uint32_t *out_index_count) {
    const size_t triangles = (size_t)count - 2u;
    R_Vertex *copy = arena_alloc((size_t)count * sizeof *copy);
    uint32_t *indices = arena_alloc(triangles * 3u * sizeof *indices);
    if (!copy || !indices)
        return false;
    memcpy(copy, vertices, (size_t)count * sizeof *copy);
    for (size_t t = 0; t < triangles; ++t) {
        if (fan) {
            indices[t * 3 + 0] = 0;
            indices[t * 3 + 1] = (uint32_t)t + 1u;
            indices[t * 3 + 2] = (uint32_t)t + 2u;
        } else {
            /* Every second triangle of a strip flips so all of them keep one winding. */
            indices[t * 3 + 0] = (uint32_t)t;
            indices[t * 3 + 1] = (uint32_t)t + 1u + (uint32_t)(t & 1u);
            indices[t * 3 + 2] = (uint32_t)t + 2u - (uint32_t)(t & 1u);
        }
    }
    *out_vertices = copy;
    *out_indices = indices;
    *out_index_count = (uint32_t)(triangles * 3u);
    return true;
}

/**
 * Checks the vertices of a ribbon or a sky fan.
 *
 * @param vertices Caller vertices.
 * @param count Number of vertices.
 * @return True when there are at least three and all are finite.
 */
static bool strip_ok(const R_Vertex *vertices, uint32_t count) {
    /* A strip or fan of count vertices takes three indices for each of count - 2 triangles, counted in 32 bits. */
    if (!vertices || count < 3 || count - 2u > R_MODEL_LIMIT / 3u)
        return false;
    for (uint32_t i = 0; i < count; ++i)
        if (!all_finite(vertices[i].position, 3) || !all_finite(vertices[i].color, 4) || !all_finite(vertices[i].uv, 2))
            return false;
    return true;
}

/**
 * Draws a dynamic particle or effect ribbon strip. With an owner the vertices are in the owner's space and the owner's
 * published pose (R_INTERP_RIBBON, sub 0) places them. Without one the vertices are in world space.
 *
 * @param vertices Vertex array forming the ribbon as a triangle strip.
 * @param count Number of vertices, at least 3.
 * @param material Registered material handle.
 * @param state Draw state, fog, and interpolation owner key.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a bad argument or a refused pass, MOTECH_ERR_NOT_FOUND for an unknown material,
 *         a missing view or an owner that published no pose, or MOTECH_ERR_NOMEM.
 */
int R_RibbonDraw(const R_Vertex *vertices, uint32_t count, R_MaterialHandle material, const R_ModelState *state) {
    if (!state_ok(state) || !strip_ok(vertices, count))
        return fail(MOTECH_ERR_INVALID, "a ribbon needs a state and at least three finite vertices");
    R_MaterialSpec spec;
    if (!R_MaterialFromHandle(material, &spec))
        return fail(MOTECH_ERR_NOT_FOUND, "the ribbon material is not registered");
    const R_Material surface = {.texture_index = spec.texture,
                                .wrap_u = spec.state.sampler.wrap_u,
                                .wrap_v = spec.state.sampler.wrap_v,
                                .filter = spec.state.sampler.filter,
                                .alpha_mode = R_ALPHA_OPAQUE,
                                .alpha_cutoff = spec.state.alpha_cutoff};
    pthread_mutex_lock(&lock);
    R_Vertex *copy = nullptr;
    uint32_t *indices = nullptr;
    uint32_t index_count = 0;
    float identity[16], pose[16];
    R_MatrixIdentity(identity);
    int status = pose_for(state->owner, R_INTERP_RIBBON, 0, identity, pose);
    if (status == MOTECH_OK && !strip_copy(vertices, count, false, &copy, &indices, &index_count))
        status = fail(MOTECH_ERR_NOMEM, "no memory for the ribbon");
    if (status == MOTECH_OK) {
        for (uint32_t i = 0; i < count; ++i)
            place(pose, copy[i].position, copy[i].position);
        const DrawArgs args = {.vertices = copy, .normals = nullptr, .indices = indices, .vertex_count = count,
                               .index_count = index_count, .material = &surface, .base = &spec.state, .sky = false,
                               .state = state};
        status = submit(&args);
    }
    pthread_mutex_unlock(&lock);
    return status;
}

/**
 * Tints a sky from the atmosphere's horizon colour to its top colour by how high each vertex stands.
 *
 * @param vertices Sky vertices around the eye.
 * @param count Number of vertices.
 */
static void sky_tint(R_Vertex *vertices, uint32_t count) {
    R_Rig rig;
    if (R_LightsMode() != R_LIGHT_MODE_DYNAMIC || !R_RigSnapshot(&rig))
        return;
    for (uint32_t i = 0; i < count; ++i) {
        const float *p = vertices[i].position;
        const float length = sqrtf(p[0] * p[0] + p[1] * p[1] + p[2] * p[2]);
        const float up = length > 1e-6f ? fminf(fmaxf(p[1] / length, 0.0f), 1.0f) : 0.0f;
        for (int k = 0; k < 3; ++k)
            vertices[i].color[k] *= rig.sky_horizon[k] + (rig.sky_top[k] - rig.sky_horizon[k]) * up;
    }
}

/**
 * Draws a native sky fan with a registered sky texture. The sky keeps the rotation of the view and none of its
 * translation, and writes no depth, so draw it before the world.
 *
 * @param fan Vertex array forming the sky as a triangle fan around vertex 0.
 * @param count Number of vertices, at least 3.
 * @param texture Registered sky texture handle, or R_TEXTURE_NONE for a flat sky.
 * @param state Draw state and fog.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a bad argument or a refused pass, MOTECH_ERR_NOT_FOUND without a view, or
 *         MOTECH_ERR_NOMEM.
 */
int R_SkyDraw(const R_Vertex *fan, uint32_t count, R_TextureHandle texture, const R_ModelState *state) {
    if (!state_ok(state) || !strip_ok(fan, count))
        return fail(MOTECH_ERR_INVALID, "a sky needs a state and at least three finite vertices");
    const R_Material surface = {.texture_index = texture,
                                .wrap_u = R_WRAP_REPEAT,
                                .wrap_v = R_WRAP_CLAMP,
                                .filter = R_FILTER_LINEAR,
                                .alpha_mode = R_ALPHA_OPAQUE,
                                .alpha_cutoff = 0.0f};
    const R_DrawState base = R_DrawStateFromMaterial(&surface);
    pthread_mutex_lock(&lock);
    R_Vertex *copy = nullptr;
    uint32_t *indices = nullptr;
    uint32_t index_count = 0;
    int status = MOTECH_OK;
    if (!strip_copy(fan, count, true, &copy, &indices, &index_count))
        status = fail(MOTECH_ERR_NOMEM, "no memory for the sky");
    if (status == MOTECH_OK) {
        sky_tint(copy, count);
        const DrawArgs args = {.vertices = copy, .normals = nullptr, .indices = indices, .vertex_count = count,
                               .index_count = index_count, .material = &surface, .base = &base, .sky = true,
                               .state = state};
        status = submit(&args);
    }
    pthread_mutex_unlock(&lock);
    return status;
}
