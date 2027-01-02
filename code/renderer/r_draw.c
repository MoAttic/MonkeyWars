/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "r_draw.h"
#include "qcommon/com_hash.h"
#include "r_normals.h"
#include <math.h>
#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* The registry. Entries are allocated one by one so a pointer to a texture stays stable while the tables grow. A
 * table of slots holds entry index plus one and doubles at half full, so lookups stay constant time with no cap. */

/* The pixels of a texture. The place that has it registered holds them, and so does every table that names them, so a table
 * can be read whatever the registry lets go meanwhile. The last holder frees them. The lock guards the count. */
struct R_Texels {
    uint64_t holders;
    size_t bytes; /* of rgba8 */
    uint8_t rgba8[];
};

typedef struct {
    R_Texture texture;
    struct R_Texels *texels; /* what texture.rgba8 points into, NULL for an empty place */
    uint64_t hash;
    uint64_t uses; /* registrations not given back, 0 for an empty place */
    size_t next_empty; /* of an empty place, the one emptied before it, or NO_PLACE */
} TextureEntry;
typedef struct {
    R_MaterialSpec def;
    uint64_t hash;
} MaterialEntry;
typedef struct {
    uint32_t *slots;
    size_t slot_count;
    size_t used;
} Index;

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static TextureEntry **textures;
static size_t texture_count, texture_capacity;
#define NO_PLACE SIZE_MAX
static size_t texture_empty = NO_PLACE; /* the place emptied last, which the next new texture takes */
static uint64_t texture_serial; /* the last serial given out. It never goes back, so no serial names two textures */
static Index texture_index;
static MaterialEntry **materials;
static size_t material_count, material_capacity;
static Index material_index;
static uint64_t registry_generation; /* moves whenever a texture is added or the registry is cleared */
static uint64_t registry_epoch;      /* moves only when the registry is cleared, so a table that grows keeps its epoch */
static size_t texel_bytes;           /* of every texel block not freed, those only a table holds too */

/* What an empty place shows, since a table has no holes. */
static const uint8_t empty_pixel[4];

/* Gives back one hold of the pixels. The caller holds the lock. */
static void texels_drop(struct R_Texels *texels) {
    if (--texels->holders)
        return;
    texel_bytes -= texels->bytes;
    free(texels);
}

/* One FNV style step over a whole word. The fold brings the high bits down, because the index uses the low ones. */
static uint64_t hash_word(uint64_t hash, uint64_t word) {
    hash = Com_Fnv64(hash, word);
    return hash ^ (hash >> 32u);
}

/* Texel data is hashed eight bytes a step: a model registration hashes every one of its images. Equality is confirmed
 * byte for byte, so the hash only has to spread. */
static uint64_t hash_bytes(uint64_t hash, const uint8_t *bytes, size_t size) {
    for (; size >= sizeof(uint64_t); bytes += sizeof(uint64_t), size -= sizeof(uint64_t)) {
        uint64_t word;
        memcpy(&word, bytes, sizeof(word));
        hash = hash_word(hash, word);
    }
    uint64_t tail = 0;
    memcpy(&tail, bytes, size);
    return size ? hash_word(hash, tail) : hash;
}

static uint64_t fnv_u32(uint64_t hash, uint32_t value) { return hash_word(hash, value); }

static uint64_t fnv_float(uint64_t hash, float value) {
    uint32_t bits;
    memcpy(&bits, &value, sizeof(bits));
    return fnv_u32(hash, bits);
}

static void index_release(Index *index) {
    free(index->slots);
    *index = (Index){0};
}

/* Finds the slot where a probe for hash ends: the slot holding a match, or the first empty one. match(entry) tells a
 * hit. Returns the slot position. */
static size_t probe(const Index *index, uint64_t hash, bool (*match)(uint32_t entry, const void *key),
                    const void *key) {
    const size_t mask = index->slot_count - 1;
    size_t at = (size_t)hash & mask;
    while (index->slots[at]) {
        if (match(index->slots[at] - 1, key))
            return at;
        at = (at + 1) & mask;
    }
    return at;
}

static bool rebuild(Index *index, size_t entry_count, uint64_t (*hash_of)(uint32_t entry), bool (*lives)(uint32_t entry)) {
    const size_t slot_count = index->slot_count ? index->slot_count * 2 : 64;
    uint32_t *slots = calloc(slot_count, sizeof(*slots));
    if (!slots)
        return false;
    const size_t mask = slot_count - 1;
    for (uint32_t i = 0; i < entry_count; ++i) {
        if (!lives(i))
            continue;
        size_t at = (size_t)hash_of(i) & mask;
        while (slots[at])
            at = (at + 1) & mask;
        slots[at] = i + 1;
    }
    free(index->slots);
    index->slots = slots;
    index->slot_count = slot_count;
    return true;
}

static uint64_t texture_hash_of(uint32_t entry) { return textures[entry]->hash; }
static uint64_t material_hash_of(uint32_t entry) { return materials[entry]->hash; }
static bool texture_lives(uint32_t entry) { return textures[entry]->uses > 0; }
static bool material_lives(uint32_t entry) { return entry < material_count; }

/* Empties a slot. Each entry the probe walks past it to reach moves up, so none is cut off from its hash. */
static void vacate(Index *index, size_t at, uint64_t (*hash_of)(uint32_t entry)) {
    const size_t mask = index->slot_count - 1;
    for (size_t next = (at + 1) & mask; index->slots[next]; next = (next + 1) & mask) {
        const size_t home = (size_t)hash_of(index->slots[next] - 1) & mask;
        if (((next - home) & mask) >= ((next - at) & mask)) {
            index->slots[at] = index->slots[next];
            at = next;
        }
    }
    index->slots[at] = 0;
    --index->used;
}

typedef struct {
    uint32_t width, height;
    const uint8_t *rgba8;
} TextureKey;

static bool texture_match(uint32_t entry, const void *key_) {
    const TextureKey *key = key_;
    const R_Texture *texture = &textures[entry]->texture;
    return texture->width == key->width && texture->height == key->height &&
           !memcmp(texture->rgba8, key->rgba8, (size_t)key->width * key->height * 4u);
}

/* Finds a texture of the registry and counts one more use of it. R_TEXTURE_NONE when it is new. The caller holds the lock. */
static R_TextureHandle texture_reuse(uint64_t hash, const TextureKey *key) {
    if (!texture_index.slot_count)
        return R_TEXTURE_NONE;
    const size_t at = probe(&texture_index, hash, texture_match, key);
    if (!texture_index.slots[at])
        return R_TEXTURE_NONE;
    const R_TextureHandle handle = texture_index.slots[at] - 1;
    ++textures[handle]->uses;
    return handle;
}

/* Makes room for one more texture behind the last. False when memory ran out. The caller holds the lock. */
static bool texture_grow(void) {
    const size_t capacity = texture_capacity ? texture_capacity * 2 : 64;
    if (capacity > UINT32_MAX - 1 || capacity > SIZE_MAX / sizeof(*textures))
        return false;
    TextureEntry **grown = (TextureEntry **)realloc((void *)textures, capacity * sizeof(*grown));
    if (!grown)
        return false;
    textures = grown;
    texture_capacity = capacity;
    return true;
}

/* Copies a new texture into the registry. R_TEXTURE_NONE when memory ran out. The caller holds the lock. */
static R_TextureHandle texture_add(uint64_t hash, const TextureKey *key) {
    if ((texture_index.used + 1) * 2 > texture_index.slot_count &&
        !rebuild(&texture_index, texture_count, texture_hash_of, texture_lives))
        return R_TEXTURE_NONE;
    /* The place of a released texture, the last emptied first, else the first after the last. */
    const size_t place = texture_empty != NO_PLACE ? texture_empty : texture_count;
    if (place >= texture_capacity && !texture_grow())
        return R_TEXTURE_NONE;
    const size_t bytes = (size_t)key->width * key->height * 4u;
    struct R_Texels *texels = malloc(sizeof(*texels) + bytes);
    if (!texels)
        return R_TEXTURE_NONE;
    if (place == texture_count) {
        TextureEntry *entry = malloc(sizeof(*entry));
        if (!entry) {
            free(texels);
            return R_TEXTURE_NONE;
        }
        textures[texture_count++] = entry;
    } else {
        texture_empty = textures[place]->next_empty;
    }
    texels->holders = 1;
    texels->bytes = bytes;
    texel_bytes += bytes;
    memcpy(texels->rgba8, key->rgba8, bytes);
    *textures[place] = (TextureEntry){.texture = {.width = key->width,
                                                  .height = key->height,
                                                  .rgba8 = texels->rgba8,
                                                  .serial = ++texture_serial},
                                      .texels = texels,
                                      .hash = hash,
                                      .uses = 1};
    const size_t at = probe(&texture_index, hash, texture_match, key);
    /* The probe matched the new entry's own bytes only if it were in the table: it is not, so it ends empty. */
    texture_index.slots[at] = (uint32_t)place + 1;
    ++texture_index.used;
    ++registry_generation;
    return (R_TextureHandle)place;
}

R_TextureHandle R_RegisterTexture(uint32_t width, uint32_t height, const uint8_t *rgba8) {
    /* The texels and the count of their holders are one allocation, so the count must fit beside them. */
    const bool asked = rgba8 && width && height;
    if (!asked || width > (SIZE_MAX - sizeof(struct R_Texels)) / 4u / height)
        return R_TEXTURE_NONE;
    uint64_t hash = COM_FNV64_OFFSET;
    hash = fnv_u32(hash, width);
    hash = fnv_u32(hash, height);
    hash = hash_bytes(hash, rgba8, (size_t)width * height * 4u);
    const TextureKey key = {width, height, rgba8};
    pthread_mutex_lock(&lock);
    R_TextureHandle handle = texture_reuse(hash, &key);
    if (handle == R_TEXTURE_NONE)
        handle = texture_add(hash, &key);
    pthread_mutex_unlock(&lock);
    return handle;
}

void R_ReleaseTexture(R_TextureHandle texture) {
    pthread_mutex_lock(&lock);
    TextureEntry *entry = texture < texture_count ? textures[texture] : NULL;
    const bool last = entry && entry->uses == 1;
    if (entry && entry->uses)
        --entry->uses;
    if (last) {
        const TextureKey key = {entry->texture.width, entry->texture.height, entry->texture.rgba8};
        vacate(&texture_index, probe(&texture_index, entry->hash, texture_match, &key), texture_hash_of);
        texels_drop(entry->texels);
        entry->texels = NULL;
        entry->texture = (R_Texture){.width = 1, .height = 1, .rgba8 = empty_pixel, .serial = ++texture_serial};
        entry->next_empty = texture_empty;
        texture_empty = texture;
        ++registry_generation;
    }
    pthread_mutex_unlock(&lock);
}

bool R_TexturesKept(void) { return true; }

const R_Texture *R_TextureFromHandle(R_TextureHandle texture) {
    const R_Texture *found = NULL;
    pthread_mutex_lock(&lock);
    if (texture < texture_count)
        found = &textures[texture]->texture;
    pthread_mutex_unlock(&lock);
    return found;
}

bool R_TexturesHeld(const R_TextureHandle *handles, size_t count) {
    for (size_t i = 0; i < count; ++i)
        if (!R_TextureFromHandle(handles[i]))
            return false;
    return true;
}

R_MaterialSpec R_MaterialDefault(R_TextureHandle texture) {
    R_MaterialSpec def = {.texture = texture};
    def.state = R_DrawStateFromMaterial(&(R_Material){.texture_index = texture});
    return def;
}

/* A definition hashed and compared field by field, so padding never matters. */
static uint64_t material_hash(const R_MaterialSpec *def) {
    uint64_t hash = COM_FNV64_OFFSET;
    const R_DrawState *s = &def->state;
    hash = fnv_u32(hash, def->texture);
    hash = fnv_u32(hash, s->depth_test);
    hash = fnv_u32(hash, s->depth_write);
    hash = fnv_u32(hash, s->cull_mode);
    hash = fnv_u32(hash, s->blend_mode);
    hash = fnv_u32(hash, s->alpha_compare);
    hash = fnv_float(hash, s->alpha_cutoff);
    hash = fnv_u32(hash, s->combiner_mode);
    hash = fnv_float(hash, s->glyph_shadow_strength);
    hash = fnv_u32(hash, s->sampler.wrap_u);
    hash = fnv_u32(hash, s->sampler.wrap_v);
    hash = fnv_u32(hash, s->sampler.filter);
    hash = fnv_u32(hash, s->tile_shift_s);
    hash = fnv_u32(hash, s->tile_shift_t);
    hash = fnv_u32(hash, s->two_cycle);
    for (size_t i = 0; i < 4; ++i) {
        hash = fnv_float(hash, s->prim_color[i]);
        hash = fnv_float(hash, s->env_color[i]);
    }
    for (size_t i = 0; i < R_COMBINE_SLOTS; ++i)
        hash = fnv_u32(hash, s->combine[i]);
    for (size_t i = 0; i < 3; ++i)
        hash = fnv_float(hash, s->tint_color[i]);
    hash = fnv_float(hash, s->tint_amount);
    hash = fnv_float(hash, s->soft);
    return hash;
}

/* Bit equality, the way material_hash reads a float, so equal definitions always hash alike. */
static bool same_bits(const float *a, const float *b, size_t count) {
    for (size_t i = 0; i < count; ++i) {
        uint32_t left, right;
        memcpy(&left, &a[i], sizeof(left));
        memcpy(&right, &b[i], sizeof(right));
        if (left != right)
            return false;
    }
    return true;
}

/* True when two draw states choose the same pipeline and the same sampler. */
static bool same_modes(const R_DrawState *a, const R_DrawState *b) {
    if (a->depth_test != b->depth_test || a->depth_write != b->depth_write || a->cull_mode != b->cull_mode)
        return false;
    if (a->blend_mode != b->blend_mode || a->alpha_compare != b->alpha_compare)
        return false;
    if (a->combiner_mode != b->combiner_mode || a->two_cycle != b->two_cycle)
        return false;
    if (a->sampler.wrap_u != b->sampler.wrap_u || a->sampler.wrap_v != b->sampler.wrap_v)
        return false;
    return a->sampler.filter == b->sampler.filter && a->tile_shift_s == b->tile_shift_s &&
           a->tile_shift_t == b->tile_shift_t;
}

bool R_DrawStateEqual(const R_DrawState *a, const R_DrawState *b) {
    if (!same_modes(a, b))
        return false;
    if (a->alpha_cutoff != b->alpha_cutoff || a->glyph_shadow_strength != b->glyph_shadow_strength)
        return false;
    if (a->tint_amount != b->tint_amount || !same_bits(a->tint_color, b->tint_color, 3))
        return false;
    if (a->soft != b->soft)
        return false;
    return same_bits(a->prim_color, b->prim_color, 4) && same_bits(a->env_color, b->env_color, 4) &&
           !memcmp(a->combine, b->combine, sizeof(a->combine));
}

static bool material_match(uint32_t entry, const void *key) {
    const R_MaterialSpec *def = key;
    return materials[entry]->def.texture == def->texture && R_DrawStateEqual(&materials[entry]->def.state, &def->state);
}

R_MaterialHandle R_RegisterMaterial(const R_MaterialSpec *def) {
    if (!def || !R_ValidateDrawState(&def->state))
        return R_MATERIAL_NONE;
    const uint64_t hash = material_hash(def);
    pthread_mutex_lock(&lock);
    R_MaterialHandle handle = R_MATERIAL_NONE;
    if (def->texture != R_TEXTURE_NONE && def->texture >= texture_count)
        goto done;
    if (material_index.slot_count) {
        const size_t at = probe(&material_index, hash, material_match, def);
        if (material_index.slots[at]) {
            handle = material_index.slots[at] - 1;
            goto done;
        }
    }
    if ((material_index.used + 1) * 2 > material_index.slot_count &&
        !rebuild(&material_index, material_count, material_hash_of, material_lives))
        goto done;
    if (material_count >= material_capacity) {
        const size_t capacity = material_capacity ? material_capacity * 2 : 64;
        if (capacity > UINT32_MAX - 1 || capacity > SIZE_MAX / sizeof(*materials))
            goto done;
        MaterialEntry **grown = (MaterialEntry **)realloc((void *)materials, capacity * sizeof(*grown));
        if (!grown)
            goto done;
        materials = grown;
        material_capacity = capacity;
    }
    MaterialEntry *entry = malloc(sizeof(*entry));
    if (!entry)
        goto done;
    entry->def = *def;
    entry->hash = hash;
    materials[material_count] = entry;
    const size_t at = probe(&material_index, hash, material_match, def);
    material_index.slots[at] = (uint32_t)material_count + 1;
    ++material_index.used;
    handle = (R_MaterialHandle)material_count++;
done:
    pthread_mutex_unlock(&lock);
    return handle;
}

bool R_MaterialFromHandle(R_MaterialHandle material, R_MaterialSpec *out) {
    bool found = false;
    pthread_mutex_lock(&lock);
    if (material < material_count) {
        if (out)
            *out = materials[material]->def;
        found = true;
    }
    pthread_mutex_unlock(&lock);
    return found;
}

void R_RegistryClear(void) {
    pthread_mutex_lock(&lock);
    for (size_t i = 0; i < texture_count; ++i) {
        if (textures[i]->texels)
            texels_drop(textures[i]->texels);
        free(textures[i]);
    }
    for (size_t i = 0; i < material_count; ++i)
        free(materials[i]);
    free((void *)textures);
    free((void *)materials);
    textures = NULL;
    materials = NULL;
    texture_count = texture_capacity = material_count = material_capacity = 0;
    texture_empty = NO_PLACE;
    index_release(&texture_index);
    index_release(&material_index);
    ++registry_generation;
    ++registry_epoch;
    pthread_mutex_unlock(&lock);
}

uint64_t R_RegistryEpoch(void) {
    pthread_mutex_lock(&lock);
    const uint64_t epoch = registry_epoch;
    pthread_mutex_unlock(&lock);
    return epoch;
}

uint64_t R_RegistryGeneration(void) {
    pthread_mutex_lock(&lock);
    const uint64_t generation = registry_generation;
    pthread_mutex_unlock(&lock);
    return generation;
}

size_t R_RegistryTextureCount(void) {
    pthread_mutex_lock(&lock);
    const size_t count = texture_count;
    pthread_mutex_unlock(&lock);
    return count;
}

size_t R_RegistryTexelBytes(void) {
    pthread_mutex_lock(&lock);
    const size_t bytes = texel_bytes;
    pthread_mutex_unlock(&lock);
    return bytes;
}

uint64_t R_TextureUses(R_TextureHandle texture) {
    pthread_mutex_lock(&lock);
    const uint64_t uses = texture < texture_count ? textures[texture]->uses : 0;
    pthread_mutex_unlock(&lock);
    return uses;
}

size_t R_RegistryMaterialCount(void) {
    pthread_mutex_lock(&lock);
    const size_t count = material_count;
    pthread_mutex_unlock(&lock);
    return count;
}

void R_MatrixIdentity(float out[16]) {
    memset(out, 0, 16 * sizeof(float));
    out[0] = out[5] = out[10] = out[15] = 1.0f;
}

void R_MatrixMultiply(float out[16], const float a[16], const float b[16]) {
    for (int col = 0; col < 4; ++col)
        for (int row = 0; row < 4; ++row) {
            float sum = 0.0f;
            for (int k = 0; k < 4; ++k)
                sum += a[k * 4 + row] * b[col * 4 + k];
            out[col * 4 + row] = sum;
        }
}

void R_DrawInit(R_Draw *draw) {
    if (!draw)
        return;
    *draw = (R_Draw){.material = R_MATERIAL_NONE};
    R_MatrixIdentity(draw->model);
    R_MatrixIdentity(draw->view);
    R_MatrixIdentity(draw->projection);
}

static bool finite_all(const float *values, size_t count) {
    for (size_t i = 0; i < count; ++i)
        if (!isfinite(values[i]))
            return false;
    return true;
}

/* The arrays of a draw and how many entries they hold. */
static bool draw_arrays_ok(const R_Draw *draw) {
    if (!draw->vertices || !draw->indices)
        return false;
    if (!draw->vertex_count || !draw->index_count || draw->index_count % 3)
        return false;
    if ((uint64_t)draw->vertex_count > UINT32_MAX || (uint64_t)draw->index_count > UINT32_MAX)
        return false;
    const bool unshaded = draw->lit && !draw->normals;
    const bool unfactored = draw->model_factor_count && !draw->model_factors;
    if (unshaded || unfactored)
        return false;
    return !draw->projection_factor_count || draw->projection_factors;
}

/* The matrices of a draw and the design surface it is placed on. */
static bool draw_place_ok(const R_Draw *draw) {
    if (!finite_all(draw->model, 16) || !finite_all(draw->view, 16) || !finite_all(draw->projection, 16))
        return false;
    if (!isfinite(draw->ref_width) || !isfinite(draw->ref_height))
        return false;
    if (draw->ref_width < 0.0f || draw->ref_height < 0.0f)
        return false;
    return (draw->ref_width > 0.0f) == (draw->ref_height > 0.0f);
}

/* The colours a draw puts in place of those of its material. */
static bool draw_colors_ok(const R_Draw *draw) {
    if (!draw->override_colors)
        return true;
    if (!finite_all(draw->prim_color, 4) || !finite_all(draw->env_color, 4) || !finite_all(draw->tint_color, 3))
        return false;
    return isfinite(draw->tint_amount) && draw->tint_amount >= 0.0f && draw->tint_amount <= 1.0f;
}

/* The boxes a draw is cut to. */
static bool draw_boxes_ok(const R_Draw *draw) {
    const bool cut = draw->scissor.width && draw->scissor.height;
    if (draw->scissor.enabled && !cut)
        return false;
    const float *box = draw->frame_box;
    const bool framed = finite_all(box, 4) && box[2] > 0.0f && box[3] > 0.0f;
    if (draw->has_frame_box && !framed)
        return false;
    const float *limit = draw->scissor_limit;
    const bool limited = finite_all(limit, 4) && limit[2] > limit[0] && limit[3] > limit[1];
    return limited || !draw->has_scissor_limit;
}

/* The matrices that interpolation reads. */
static bool factors_ok(const R_InterpFactor *factors, size_t count) {
    for (size_t i = 0; i < count; ++i)
        if (!finite_all(factors[i].prev, 16) || !finite_all(factors[i].curr, 16))
            return false;
    return true;
}

/* The values of the vertices, the normals and the indices of a draw. */
static bool draw_values_ok(const R_Draw *draw) {
    for (size_t i = 0; i < draw->vertex_count; ++i) {
        const R_Vertex *v = &draw->vertices[i];
        if (!finite_all(v->position, 3) || !finite_all(v->color, 4) || !finite_all(v->uv, 2))
            return false;
        if (draw->normals && !finite_all(draw->normals[i], 3))
            return false;
    }
    for (size_t i = 0; i < draw->index_count; ++i)
        if (draw->indices[i] >= draw->vertex_count)
            return false;
    return true;
}

bool R_ValidateDraw(const R_Draw *draw) {
    if (!draw || !draw_arrays_ok(draw) || !draw_place_ok(draw))
        return false;
    if (!R_MaterialFromHandle(draw->material, NULL) || !R_ValidateViewport(&draw->viewport) || !R_ValidateFog(&draw->fog))
        return false;
    if (!draw_colors_ok(draw) || !draw_boxes_ok(draw))
        return false;
    return factors_ok(draw->model_factors, draw->model_factor_count) &&
           factors_ok(draw->projection_factors, draw->projection_factor_count) && draw_values_ok(draw);
}

/* The bytes a draw takes at the start of its block. */
static constexpr size_t DRAW_HEAD = (sizeof(R_Draw) + 15u) & ~(size_t)15u;

/* One block holds a copied draw: the draw, then vertices, normals, indices and the interpolation factors, each aligned for
 * its type. */
typedef struct {
    size_t vertex_bytes, normal_bytes, index_bytes, model_bytes, projection_bytes;
    size_t factor_at; /* where the factors begin */
} CloneLayout;

static CloneLayout clone_layout(const R_Draw *draw) {
    CloneLayout at = {.vertex_bytes = draw->vertex_count * sizeof(R_Vertex),
                      .normal_bytes = draw->normals ? draw->vertex_count * 3 * sizeof(float) : 0,
                      .index_bytes = draw->index_count * sizeof(uint32_t),
                      .model_bytes = draw->model_factor_count * sizeof(R_InterpFactor),
                      .projection_bytes = draw->projection_factor_count * sizeof(R_InterpFactor)};
    at.factor_at = (DRAW_HEAD + at.vertex_bytes + at.normal_bytes + at.index_bytes + 15u) & ~(size_t)15u;
    return at;
}

size_t R_DrawCloneBytes(const R_Draw *draw) {
    if (!draw)
        return 0;
    const bool mesh_huge = draw->vertex_count > SIZE_MAX / sizeof(R_Vertex) / 2 ||
                           draw->index_count > SIZE_MAX / sizeof(uint32_t) / 2;
    const bool factors_huge = draw->model_factor_count > SIZE_MAX / sizeof(R_InterpFactor) / 4 ||
                              draw->projection_factor_count > SIZE_MAX / sizeof(R_InterpFactor) / 4;
    if (mesh_huge || factors_huge)
        return 0;
    const CloneLayout at = clone_layout(draw);
    return (at.factor_at + at.model_bytes + at.projection_bytes + 15u) & ~(size_t)15u;
}

R_Draw *R_DrawClone(const R_Draw *draw) {
    const size_t bytes = R_ValidateDraw(draw) ? R_DrawCloneBytes(draw) : 0;
    void *block = bytes ? malloc(bytes) : NULL;
    R_Draw *copy = block ? R_DrawCloneInto(block, draw) : NULL;
    if (!copy)
        free(block);
    return copy;
}

R_Draw *R_DrawCloneInto(void *memory, const R_Draw *draw) {
    if (!memory || !R_ValidateDraw(draw))
        return NULL;
    const CloneLayout at = clone_layout(draw);
    unsigned char *block = memory;
    R_Draw *copy = memory;
    *copy = *draw;
    R_Vertex *vertices = (R_Vertex *)(void *)(block + DRAW_HEAD);
    float(*normals)[3] = (float(*)[3])(void *)(block + DRAW_HEAD + at.vertex_bytes);
    uint32_t *indices = (uint32_t *)(void *)(block + DRAW_HEAD + at.vertex_bytes + at.normal_bytes);
    memcpy(vertices, draw->vertices, at.vertex_bytes);
    if (draw->normals)
        memcpy(normals, draw->normals, at.normal_bytes);
    memcpy(indices, draw->indices, at.index_bytes);
    copy->vertices = vertices;
    copy->normals = draw->normals ? (const float(*)[3])normals : NULL;
    copy->indices = indices;
    R_InterpFactor *model = (R_InterpFactor *)(void *)(block + at.factor_at);
    R_InterpFactor *projection = (R_InterpFactor *)(void *)(block + at.factor_at + at.model_bytes);
    if (at.model_bytes)
        memcpy(model, draw->model_factors, at.model_bytes);
    if (at.projection_bytes)
        memcpy(projection, draw->projection_factors, at.projection_bytes);
    copy->model_factors = at.model_bytes ? model : NULL;
    copy->projection_factors = at.projection_bytes ? projection : NULL;
    return copy;
}

void R_DrawFree(R_Draw *draw) { free(draw); }

R_Draw *R_DrawDepthClear(void) {
    R_Draw *draw = malloc(sizeof *draw);
    if (!draw)
        return NULL;
    R_DrawInit(draw);
    draw->depth_clear = true;
    return draw;
}

size_t R_DrawQuadsBytes(size_t count) {
    if (!count || count > SIZE_MAX / 4 / sizeof(R_Vertex) / 2 || count > UINT32_MAX / 6)
        return 0;
    return (DRAW_HEAD + count * 4 * sizeof(R_Vertex) + count * 6 * sizeof(uint32_t) + 15u) & ~(size_t)15u;
}

R_Draw *R_DrawFromQuads(const R_DrawQuad *quads, size_t count, R_MaterialHandle material,
                                    float ref_width, float ref_height, const R_Scissor *scissor) {
    const size_t bytes = R_DrawQuadsBytes(count);
    void *block = bytes ? malloc(bytes) : NULL;
    R_Draw *draw = block ? R_DrawFromQuadsInto(block, quads, count, material, ref_width, ref_height, scissor) : NULL;
    if (!draw)
        free(block);
    return draw;
}

/* The design surface quads are placed on and the texture they show, or NULL. */
typedef struct {
    float width, height;
    const R_Texture *texture;
} QuadSurface;

/* Writes the four corners of a quad, from its top left one clockwise. */
static void quad_corners(const R_DrawQuad *q, const QuadSurface *on, R_Vertex out[4]) {
    const float x0 = 2.0f * q->x / on->width - 1.0f;
    const float x1 = 2.0f * (q->x + q->width) / on->width - 1.0f;
    const float y0 = 1.0f - 2.0f * q->y / on->height;
    const float y1 = 1.0f - 2.0f * (q->y + q->height) / on->height;
    float u0 = 0.0f, u1 = 1.0f, v0 = 0.0f, v1 = 1.0f;
    if (on->texture) {
        const float tw = (float)on->texture->width, th = (float)on->texture->height;
        u0 = q->src_x / tw;
        u1 = (q->src_x + q->src_width) / tw;
        v0 = q->src_y / th;
        v1 = (q->src_y + q->src_height) / th;
    }
    const float px[4][2] = {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}};
    const float uv[4][2] = {{u0, v0}, {u1, v0}, {u1, v1}, {u0, v1}};
    for (size_t k = 0; k < 4; ++k) {
        out[k] = (R_Vertex){.position = {px[k][0], px[k][1], 0.0f}, .uv = {uv[k][0], uv[k][1]}};
        memcpy(out[k].color, q->color, sizeof(out[k].color));
    }
}

R_Draw *R_DrawFromQuadsInto(void *memory, const R_DrawQuad *quads, size_t count, R_MaterialHandle material,
                                        float ref_width, float ref_height, const R_Scissor *scissor) {
    R_MaterialSpec def;
    if (!memory || !quads || !R_DrawQuadsBytes(count))
        return NULL;
    if (!isfinite(ref_width) || !isfinite(ref_height))
        return NULL;
    if (ref_width <= 0.0f || ref_height <= 0.0f || !R_MaterialFromHandle(material, &def))
        return NULL;
    const QuadSurface on = {.width = ref_width, .height = ref_height,
                            .texture = def.texture == R_TEXTURE_NONE ? NULL : R_TextureFromHandle(def.texture)};
    /* One block, laid out as R_DrawClone lays a draw out: the draw, then its vertices and indices. */
    R_Vertex *vertices = (R_Vertex *)(void *)((unsigned char *)memory + DRAW_HEAD);
    uint32_t *indices = (uint32_t *)(void *)((unsigned char *)memory + DRAW_HEAD + count * 4 * sizeof(R_Vertex));
    for (size_t i = 0; i < count; ++i) {
        quad_corners(&quads[i], &on, &vertices[i * 4]);
        const uint32_t base = (uint32_t)(i * 4);
        const uint32_t order[6] = {base, base + 1, base + 2, base, base + 2, base + 3};
        memcpy(&indices[i * 6], order, sizeof(order));
    }
    R_Draw draw;
    R_DrawInit(&draw);
    draw.vertices = vertices;
    draw.vertex_count = count * 4;
    draw.indices = indices;
    draw.index_count = count * 6;
    draw.material = material;
    draw.ref_width = ref_width;
    draw.ref_height = ref_height;
    if (scissor)
        draw.scissor = *scissor;
    *(R_Draw *)memory = draw;
    return R_ValidateDraw(&draw) ? (R_Draw *)memory : NULL;
}

/* Native draws as renderer passes. Each draw is submitted as one pass with its own matrices, viewport, scissor and fog,
 * and R_SubmitPass joins the neighbours that share them. The texture table is the registry in handle order, so a material's texture handle is its table index and the
 * table only changes when a texture is added. */

/* A new frame hands its normal blocks back for reuse. They are kept, so a steady frame allocates none. */
static void free_normals(R_Build *build) { build->normal_block_count = 0; }

/* Frees the table and gives back the pixels it holds. */
static void table_release(R_Build *build) {
    pthread_mutex_lock(&lock);
    for (size_t i = 0; i < build->table_count; ++i)
        if (build->table_texels[i])
            texels_drop(build->table_texels[i]);
    pthread_mutex_unlock(&lock);
    free((void *)build->table_texels);
    free(build->table);
    build->table_texels = NULL;
    build->table = NULL;
    build->table_count = 0;
}

void R_BuildRelease(R_Build *build) {
    if (!build)
        return;
    table_release(build);
    free(build->materials);
    free(build->batches);
    free(build->states);
    for (size_t i = 0; i < build->normal_block_made; ++i)
        free(build->normal_blocks[i]);
    free((void *)build->normal_blocks);
    free(build->normal_block_verts);
    *build = (R_Build){0};
}

void R_BuildSetLights(R_Build *build, const R_LightSet *lights) {
    if (!build)
        return;
    free_normals(build); /* a new frame: the last frame's derived normals are drawn */
    build->lights = lights;
}

/* Makes room for one more normal block. False when memory ran out. */
static bool normal_blocks_grow(R_Build *build) {
    const size_t grown = build->normal_block_capacity ? build->normal_block_capacity * 2 : 16;
    float (**blocks)[3] = (float (**)[3])realloc((void *)build->normal_blocks, grown * sizeof(*blocks));
    if (!blocks)
        return false;
    build->normal_blocks = blocks;
    size_t *verts = realloc(build->normal_block_verts, grown * sizeof(*verts));
    if (!verts)
        return false;
    build->normal_block_verts = verts;
    build->normal_block_capacity = grown;
    return true;
}

/* The next free normal block, with room for so many vertices, or NULL when memory ran out. It is not taken yet. */
static float (*normal_block(R_Build *build, size_t vertex_count))[3] {
    if (build->normal_block_count == build->normal_block_made) {
        if (build->normal_block_made == build->normal_block_capacity && !normal_blocks_grow(build))
            return NULL;
        build->normal_blocks[build->normal_block_made] = NULL;
        build->normal_block_verts[build->normal_block_made++] = 0;
    }
    const size_t slot = build->normal_block_count;
    if (build->normal_block_verts[slot] < vertex_count) {
        float (*bigger)[3] = realloc(build->normal_blocks[slot], vertex_count * sizeof(float[3]));
        if (!bigger)
            return NULL;
        build->normal_blocks[slot] = bigger;
        build->normal_block_verts[slot] = vertex_count;
    }
    return build->normal_blocks[slot];
}

/* Area weighted vertex normals of a triangle list, unit length, in the draw's model space. A vertex no triangle reaches,
 * or a degenerate one, takes +Z. Triangles with an index outside the vertices add nothing. Linear in the triangle count. */
static float (*world_normals(R_Build *build, const R_Draw *draw))[3] {
    if (!draw->vertex_count || draw->vertex_count > SIZE_MAX / sizeof(float[3]))
        return NULL;
    float (*normals)[3] = normal_block(build, draw->vertex_count);
    if (!normals)
        return NULL;
    memset(normals, 0, draw->vertex_count * sizeof(float[3]));
    for (size_t t = 0; t + 2 < draw->index_count; t += 3) {
        const uint32_t *corner = &draw->indices[t];
        if (corner[0] >= draw->vertex_count || corner[1] >= draw->vertex_count || corner[2] >= draw->vertex_count)
            continue;
        float n[3];
        R_FaceCross(draw->vertices[corner[0]].position, draw->vertices[corner[1]].position,
                    draw->vertices[corner[2]].position, n);
        if (!finite_all(n, 3))
            continue;
        for (int k = 0; k < 3; ++k)
            for (int axis = 0; axis < 3; ++axis)
                normals[corner[k]][axis] += n[axis];
    }
    R_NormalsFinish(normals, draw->vertex_count);
    ++build->normal_block_count;
    return normals;
}

/* How many textures a new table has at the places of the last one, up to the first texture that is new. */
static size_t table_kept(const R_Build *build, const R_Texture *table, size_t count) {
    size_t both = build->table_ready ? build->table_count : 0;
    if (both > count)
        both = count;
    size_t kept = 0;
    while (kept < both && table[kept].serial == build->table[kept].serial)
        ++kept;
    return kept;
}

/* Copies the registry into a new table that holds the pixels it names. A texture that stays at its place takes the hold of
 * the last table over, so only the places that changed cost one. The caller holds the lock. */
static void table_fill(R_Build *build, R_Texture *table, struct R_Texels **texels) {
    for (size_t i = 0; i < texture_count; ++i) {
        table[i] = textures[i]->texture;
        texels[i] = textures[i]->texels;
        if (i < build->table_count && build->table[i].serial == table[i].serial)
            build->table_texels[i] = NULL;
        else if (texels[i])
            ++texels[i]->holders;
    }
}

/* Brings the texture table up to the registry. Sets table_changed when it was rebuilt. */
static bool build_table(R_Build *build) {
    if (build->table_ready && build->table_held)
        return true;
    /* One lock for the whole copy: a loading thread may take an empty place meanwhile. */
    pthread_mutex_lock(&lock);
    const uint64_t generation = registry_generation;
    const size_t count = texture_count;
    const bool current = build->table_ready && build->generation == generation && build->table_count == count;
    const bool wanted = !current && count && count <= SIZE_MAX / sizeof(R_Texture);
    R_Texture *table = wanted ? malloc(count * sizeof(*table)) : NULL;
    struct R_Texels **texels = wanted ? (struct R_Texels **)malloc(count * sizeof(*texels)) : NULL;
    const bool made = table && texels;
    if (made)
        table_fill(build, table, texels);
    pthread_mutex_unlock(&lock);
    if (current)
        return true;
    if (count && !made) {
        free(table);
        free((void *)texels);
        return false;
    }
    build->first_new = table_kept(build, table, count);
    table_release(build);
    build->table = table;
    build->table_texels = texels;
    build->table_count = count;
    build->generation = generation;
    build->table_ready = true;
    build->table_changed = true;
    return true;
}

static bool build_grow(R_Build *build, size_t count) {
    if (count <= build->capacity)
        return true;
    if (count > SIZE_MAX / sizeof(R_Material) || count > SIZE_MAX / sizeof(R_Batch) || count > SIZE_MAX / sizeof(R_DrawState))
        return false;
    R_Material *grown = realloc(build->materials, count * sizeof(*grown));
    if (grown)
        build->materials = grown;
    R_Batch *batches = realloc(build->batches, count * sizeof(*batches));
    if (batches)
        build->batches = batches;
    R_DrawState *states = realloc(build->states, count * sizeof(*states));
    if (states)
        build->states = states;
    if (!materials || !batches || !states)
        return false;
    build->capacity = count;
    return true;
}

/* GL clip depth runs from -w to w. The GPU backend's runs from 0 to w, so depth is halved and moved by half of w. */
static void clip_fix(float out[16]) {
    R_MatrixIdentity(out);
    out[10] = 0.5f;
    out[14] = 0.5f;
}

/* The cartridge's perspective matrices are built for its own 4:3 picture. The game loads P * V (projection times camera view)
 * as its projection, so element 15 is nonzero from the camera translation. What marks perspective is the w row's x, y and z
 * terms (column major indices 3, 7 and 11), which hold the camera's forward vector. An orthographic matrix has them all 0. */
bool R_IsPerspective(const float projection[16]) {
    if (!projection)
        return false;
    return fabsf(projection[3]) > 1e-6f || fabsf(projection[7]) > 1e-6f || fabsf(projection[11]) > 1e-6f;
}

bool R_AspectCorrection(float out[16], const float projection[16], float ref_aspect, float vp_aspect) {
    R_MatrixIdentity(out);
    const bool positive = ref_aspect > 0.0f && vp_aspect > 0.0f;
    const bool bounded = isfinite(ref_aspect) && isfinite(vp_aspect);
    if (!R_IsPerspective(projection) || !positive || !bounded)
        return false;
    /* Square world pixels need clip x scaled by ref/vp against clip y. Hor+ narrows x when the viewport is wider than the
     * reference. Vert+ narrows y when it is taller, so the world's width is kept and more of it shows above and below. */
    if (vp_aspect > ref_aspect)
        out[0] = ref_aspect / vp_aspect;
    else if (vp_aspect < ref_aspect)
        out[5] = vp_aspect / ref_aspect;
    return true;
}

bool R_WeaponAnchor(float out[16], const float projection[16], float ref_aspect, float vp_aspect) {
    if (!R_AspectCorrection(out, projection, ref_aspect, vp_aspect))
        return false;
    /* Column major: element 12 adds a multiple of w to clip x and 13 to clip y. x' = s x + (1 - s) w keeps x = w fixed. */
    out[12] = 1.0f - out[0];
    out[13] = out[5] - 1.0f;
    return true;
}

/* The aspect the draw's matrices were built for: its design viewport, else its whole design surface.
 * Returns 0.0f when no design surface was declared (no silent 4:3 fallback). */
float R_ReferenceAspect(const R_Draw *draw) {
    if (!draw || !(draw->ref_width > 0.0f) || !(draw->ref_height > 0.0f))
        return 0.0f;
    if (draw->viewport.enabled && draw->viewport.width > 0.0f && draw->viewport.height > 0.0f)
        return draw->viewport.width / draw->viewport.height;
    return draw->ref_width / draw->ref_height;
}

/* One guest pixel in the quarter pixel design space the lists keep their viewports and scissors in. */
#define R_UNITS_PER_PIXEL 4.0f

/* Opens one axis of a viewport or scissor (pos and size in the design space of extent ref) to the edge of the surface it
 * comes within a guest pixel of. An edge past the surface, or farther in, stays where it is. */
static void open_edges(float *pos, float *size, float ref) {
    float lo = *pos, hi = *pos + *size;
    if (lo >= 0.0f && lo <= R_UNITS_PER_PIXEL)
        lo = 0.0f;
    if (hi < ref && hi >= ref - R_UNITS_PER_PIXEL)
        hi = ref;
    *pos = lo;
    *size = hi - lo;
}

static void open_edges_i(int32_t *pos, uint32_t *size, float ref) {
    float p = (float)*pos, s = (float)*size;
    open_edges(&p, &s, ref);
    /* A float rounds the largest integers up past their type, which a cast must not see. */
    *pos = p < 2147483648.0f ? (int32_t)p : INT32_MAX;
    *size = s < 4294967296.0f ? (uint32_t)s : UINT32_MAX;
}

static double scissor_pixel(double value) {
    if (value < 0.0)
        return 0.0;
    return value > (double)INT32_MAX ? (double)INT32_MAX : value;
}

/* The surface a list is built for. */
typedef struct {
    uint32_t width, height;
    uint32_t texture_filter;
    float fix[16]; /* clip_fix */
} BuildTarget;

/* The part of the surface a draw's design space fills, in pixels. It is in double, so scaled scissor edges never drift past
 * an exact target boundary by float32 rounding error. */
typedef struct {
    double x, y, w, h;
    bool framed; /* the draw is a menu preview in the centred frame of its design aspect */
} DrawFrame;

/* One axis of a draw's design space: its extent, 0 for a space in surface pixels, and where it lies on the surface. */
typedef struct {
    float ref;
    double at, size;
} DrawAxis;

static bool target_ok(uint32_t width, uint32_t height, uint32_t texture_filter) {
    if (!width || !height || texture_filter > R_TEXFILTER_POINT)
        return false;
    return width <= INT32_MAX && height <= INT32_MAX;
}

/* False for a draw the backend cannot yet make faithfully. It refuses the whole list, before the list is touched. */
static bool draw_buildable(const R_Build *build, const R_Draw *draw) {
    if (!draw)
        return false;
    if (draw->depth_clear)
        return true; /* a marker holds no mesh */
    if (!R_ValidateDraw(draw) || draw->use_guest_matrices)
        return false;
    R_MaterialSpec def;
    const bool lights_held = !draw->lit || build->lights;
    return lights_held && R_MaterialFromHandle(draw->material, &def);
}

/* A menu preview lives in the centred frame of the design aspect: the largest such rectangle that fits the target, in any
 * shape of target, with no cap. Any other draw has the whole target. */
static DrawFrame draw_frame(const R_Draw *draw, const BuildTarget *target) {
    DrawFrame frame = {.w = (double)target->width, .h = (double)target->height,
                       .framed = draw->fit_frame && draw->ref_width > 0.0f && draw->ref_height > 0.0f};
    if (!frame.framed)
        return frame;
    if (draw->has_frame_box) {
        frame.x = (double)draw->frame_box[0];
        frame.y = (double)draw->frame_box[1];
        frame.w = (double)draw->frame_box[2];
        frame.h = (double)draw->frame_box[3];
        return frame;
    }
    const double design = (double)draw->ref_width / (double)draw->ref_height;
    if ((double)target->width / target->height > design)
        frame.w = (double)target->height * design;
    else
        frame.h = (double)target->width / design;
    frame.x = ((double)target->width - frame.w) * 0.5;
    frame.y = ((double)target->height - frame.h) * 0.5;
    return frame;
}

/* The cartridge's own viewport and scissor stop a guest pixel short of the screen on each side. A world draw
 * (perspective, in the guest's quarter pixel design space) is opened to the screen edge it comes within a guest
 * pixel of, so the clear colour never shows as a one pixel line down a side or along the top or bottom. */
static void open_world(const R_Draw *draw, const DrawFrame *frame, R_Viewport *view, R_Scissor *clip) {
    const bool designed = draw->ref_width > 0.0f && draw->ref_height > 0.0f;
    if (frame->framed || !designed || !R_IsPerspective(draw->projection))
        return;
    if (view->enabled) {
        open_edges(&view->x, &view->width, draw->ref_width);
        open_edges(&view->y, &view->height, draw->ref_height);
    }
    if (clip->enabled) {
        open_edges_i(&clip->x, &clip->width, draw->ref_width);
        open_edges_i(&clip->y, &clip->height, draw->ref_height);
    }
}

/* Viewport and scissor are in a design space of ref_width by ref_height, or in surface pixels when it is 0. */
static R_Viewport surface_viewport(const R_Draw *draw, const DrawFrame *frame, const R_Viewport *view) {
    const float fx = (float)frame->x, fy = (float)frame->y;
    if (!view->enabled)
        return (R_Viewport){.x = fx, .y = fy, .width = (float)frame->w, .height = (float)frame->h, .min_depth = 0.0f,
                            .max_depth = 1.0f, .enabled = frame->framed};
    const float sx = draw->ref_width > 0.0f ? (float)(frame->w / (double)draw->ref_width) : 1.0f;
    const float sy = draw->ref_height > 0.0f ? (float)(frame->h / (double)draw->ref_height) : 1.0f;
    R_Viewport out = *view;
    out.x = out.x * sx + fx;
    out.y = out.y * sy + fy;
    out.width *= sx;
    out.height *= sy;
    return out;
}

/* A perspective draw is corrected to the pixel aspect of the viewport it really fills, so a world pixel is square on any
 * surface and in any split screen panel. Orthographic draws are left to their own placement. */
static void surface_projection(const R_Draw *draw, const R_Viewport *filled, const float fix[16], float out[16]) {
    float view_model[16], placed[16], aspect[16];
    R_MatrixMultiply(view_model, draw->view, draw->model);
    R_MatrixMultiply(placed, draw->projection, view_model);
    const double width = (double)filled->width, height = (double)filled->height;
    const float vp_aspect = height > 0.0 ? (float)(width / height) : 0.0f;
    const float ref_aspect = R_ReferenceAspect(draw);
    const bool corrected = draw->weapon ? R_WeaponAnchor(aspect, draw->projection, ref_aspect, vp_aspect)
                                        : R_AspectCorrection(aspect, draw->projection, ref_aspect, vp_aspect);
    if (!corrected) {
        R_MatrixMultiply(out, fix, placed);
        return;
    }
    float square[16];
    R_MatrixMultiply(square, aspect, placed);
    R_MatrixMultiply(out, fix, square);
}

/* Portrait reflow or shifted rail frame boxes can place the virtual full-screen viewport partially past x < 0 or
 * y < 0. Fold that virtual viewport into NDC over the valid surface viewport [0, 0, target_w, target_h] so
 * R_ValidateViewport and Vulkan/GLES3 always receive non-negative viewports while scissor clips to the bay. */
static void fold_viewport(R_Pass *pass, const BuildTarget *target) {
    R_Viewport *view = &pass->viewport;
    const bool outside = view->x < 0.0f || view->y < 0.0f;
    if (!view->enabled || !outside)
        return;
    const float tw = (float)target->width, th = (float)target->height;
    float remap[16] = {0};
    remap[0] = view->width / tw;
    remap[5] = view->height / th;
    remap[10] = 1.0f;
    remap[12] = (2.0f * view->x + view->width) / tw - 1.0f;
    remap[13] = 1.0f - (2.0f * view->y + view->height) / th;
    remap[15] = 1.0f;
    float remapped[16];
    R_MatrixMultiply(remapped, remap, pass->projection.matrix);
    memcpy(pass->projection.matrix, remapped, sizeof(remapped));
    view->x = 0.0f;
    view->y = 0.0f;
    view->width = tw;
    view->height = th;
}

static double axis_pixel(const DrawAxis *axis, double value) {
    return axis->ref > 0.0f ? value * axis->size / (double)axis->ref + axis->at : value + axis->at;
}

static double scissor_edge(double value, bool up) { return scissor_pixel(up ? ceil(value) : floor(value)); }

static double higher(double a, double b) { return a > b ? a : b; }
static double lower(double a, double b) { return a < b ? a : b; }

/* Cuts a pass to the scissor of its draw. False when the scissor lies outside the surface, so the draw shows nothing.
 *
 * In double, and cut to the surface's pixel range: a scissor scaled to a very large target must not
 * overflow the signed pixel type, and one outside the surface is clipped by it anyway. A menu preview's box
 * rounds inward: its bay's own art covers the box exactly, so a pixel taken outward shows as a hairline box
 * around the picture. Every other draw rounds outward so no pixel of it is lost. A scissor limit cuts the
 * scissor first and always rounds inward, so the draw stays strictly inside it. */
static bool surface_scissor(const R_Draw *draw, const DrawFrame *frame, const R_Scissor *clip, R_Scissor *out) {
    if (!clip->enabled && !draw->has_scissor_limit)
        return true;
    double lo_x = frame->x, lo_y = frame->y;
    double hi_x = frame->x + frame->w, hi_y = frame->y + frame->h;
    if (clip->enabled) {
        const DrawAxis across = {draw->ref_width, frame->x, frame->w}, down = {draw->ref_height, frame->y, frame->h};
        lo_x = axis_pixel(&across, (double)clip->x);
        lo_y = axis_pixel(&down, (double)clip->y);
        hi_x = axis_pixel(&across, (double)clip->x + clip->width);
        hi_y = axis_pixel(&down, (double)clip->y + clip->height);
    }
    if (draw->has_scissor_limit) {
        lo_x = higher(lo_x, (double)draw->scissor_limit[0]);
        lo_y = higher(lo_y, (double)draw->scissor_limit[1]);
        hi_x = lower(hi_x, (double)draw->scissor_limit[2]);
        hi_y = lower(hi_y, (double)draw->scissor_limit[3]);
    }
    const bool inward = frame->framed || draw->has_scissor_limit;
    const double x0 = scissor_edge(lo_x, inward), y0 = scissor_edge(lo_y, inward);
    const double x1 = scissor_edge(hi_x, !inward), y1 = scissor_edge(hi_y, !inward);
    if (!(x1 > x0 && y1 > y0))
        return false;
    *out = (R_Scissor){.x = (int32_t)x0, .y = (int32_t)y0, .width = (uint32_t)(x1 - x0), .height = (uint32_t)(y1 - y0),
                       .enabled = true};
    return true;
}

/* Places a pass on the surface. False when its draw shows nothing there. */
static bool pass_place(R_Pass *pass, const R_Draw *draw, const BuildTarget *target) {
    const DrawFrame frame = draw_frame(draw, target);
    R_Viewport view = draw->viewport;
    R_Scissor clip = draw->scissor;
    open_world(draw, &frame, &view, &clip);
    const R_Viewport filled = surface_viewport(draw, &frame, &view);
    if (filled.enabled)
        pass->viewport = filled;
    surface_projection(draw, &filled, target->fix, pass->projection.matrix);
    fold_viewport(pass, target);
    return surface_scissor(draw, &frame, &clip, &pass->scissor);
}

/* Gives a pass the lights of the frame when its draw takes them. */
static void pass_light(R_Pass *pass, R_Build *build, const R_Draw *draw) {
    const float (*normals)[3] = draw->normals;
    bool lit = draw->lit;
    const bool frame_lights = build->lights && build->lights->light_count > 0;
    if (!lit && draw->world_lit && frame_lights) {
        /* A vertex coloured world draw has no normals: derive them from its triangles so the frame's lights reach it.
         * When memory runs out the draw stays as its baked colours. */
        normals = world_normals(build, draw);
        lit = normals != NULL;
    }
    if (!lit)
        return;
    /* The lights are in the space the model matrix writes, so the pass keeps it beside the folded one. A draw the lights of
     * the frame reach stands in the world, and a pass of the menus takes none of them (Sys_GpuLightsUsed). */
    pass->lit = true;
    pass->ui = false;
    pass->weapon_pass = draw->lit && draw->weapon_pass;
    pass->body = draw->lit && draw->body;
    memcpy(pass->model, draw->model, sizeof(pass->model));
    pass->lights = build->lights;
    pass->mesh.normals = normals;
}

/* Fills a pass with the mesh of the draw at place i, its material and its state. */
static void pass_fill(R_Pass *pass, R_Build *build, size_t i, const R_Draw *draw, const R_MaterialSpec *def) {
    pass->fog = R_FogResolve(&draw->fog);
    pass->ui = true;
    build->materials[i] = (R_Material){.texture_index = def->texture,
                                       .wrap_u = def->state.sampler.wrap_u,
                                       .wrap_v = def->state.sampler.wrap_v,
                                       .filter = def->state.sampler.filter,
                                       .alpha_mode = R_ALPHA_OPAQUE,
                                       .alpha_cutoff = def->state.alpha_cutoff};
    R_DrawState *state = &build->states[i];
    *state = def->state;
    if (draw->override_colors) {
        memcpy(state->prim_color, draw->prim_color, sizeof(draw->prim_color));
        memcpy(state->env_color, draw->env_color, sizeof(draw->env_color));
        memcpy(state->tint_color, draw->tint_color, sizeof(draw->tint_color));
        state->tint_amount = draw->tint_amount;
    }
    build->batches[i] = (R_Batch){.first_index = 0, .index_count = (uint32_t)draw->index_count,
                                  .material_index = 0, .draw_state_index = 0};
    pass->mesh = (R_Mesh){.vertices = draw->vertices,
                          .vertex_count = draw->vertex_count,
                          .indices = draw->indices,
                          .index_count = draw->index_count,
                          .textures = build->table,
                          .texture_count = build->table_count,
                          .materials = &build->materials[i],
                          .material_count = 1,
                          .batches = &build->batches[i],
                          .batch_count = 1};
    pass->has_mesh = true;
    pass->draw_states = state;
    pass->draw_state_count = 1;
    pass_light(pass, build, draw);
}

/* What a pass clears: the whole target for the first one of a list with a clear colour, else the depth after a marker. */
static void pass_clear(R_Pass *pass, bool first, const float clear[4], bool depth) {
    if (clear && first) {
        pass->clear_flags = R_CLEAR_ALL;
        memcpy(pass->clear_color, clear, sizeof(pass->clear_color));
    } else if (depth && !first) {
        pass->clear_flags = R_CLEAR_DEPTH; /* the colour stays: the pass loads what the earlier passes drew */
    }
}

/* Finds the material of a draw. False when the texture table does not hold its texture. */
static bool draw_material(const R_Build *build, const R_Draw *draw, R_MaterialSpec *def) {
    if (!R_MaterialFromHandle(draw->material, def))
        return false;
    return def->texture == R_TEXTURE_NONE || def->texture < build->table_count;
}

bool R_BuildPasses(R_CommandList *list, R_Build *build, const R_Draw *const *draws, size_t count,
                         uint32_t target_width, uint32_t target_height, const float clear[4],
                         uint32_t texture_filter) {
    if (!list || !build || !target_ok(target_width, target_height, texture_filter))
        return false;
    if (count && !draws)
        return false;
    build->table_changed = false;
    for (size_t i = 0; i < count; ++i)
        if (!draw_buildable(build, draws[i]))
            return false;
    if (!build_table(build) || !build_grow(build, count))
        return false;
    BuildTarget target = {.width = target_width, .height = target_height, .texture_filter = texture_filter};
    clip_fix(target.fix);
    const R_ListMark mark = R_ListMarkGet(list);
    bool clear_depth_next = false;
    for (size_t i = 0; i < count; ++i) {
        const R_Draw *draw = draws[i];
        if (draw->depth_clear) {
            /* The pass of the next draw clears the depth and keeps the colour: a clear that ends the earlier draws' depth
             * where the game's depth fill did, so a weapon never clips into the wall it was drawn after and a split
             * screen panel never tests against the panel before it. */
            clear_depth_next = true;
            continue;
        }
        R_MaterialSpec def;
        if (!draw_material(build, draw, &def))
            goto fail;
        R_Pass pass;
        R_PassInit(&pass);
        pass_clear(&pass, list->pass_count == 0, clear, clear_depth_next);
        if (!pass_place(&pass, draw, &target))
            continue;
        pass.texture_filter = target.texture_filter;
        pass_fill(&pass, build, i, draw, &def);
        if (!R_SubmitPass(list, &pass))
            goto fail;
        clear_depth_next = false;
    }
    return true;
fail:
    R_ListRewind(list, &mark);
    return false;
}

R_Mesh R_BuildResources(R_Build *build) {
    R_Mesh mesh = {0};
    if (!build)
        return mesh;
    memset(build->placeholder_vertices, 0, sizeof(build->placeholder_vertices));
    build->placeholder_indices[0] = 0;
    build->placeholder_indices[1] = 1;
    build->placeholder_indices[2] = 2;
    build->placeholder_material = (R_Material){.texture_index = R_TEXTURE_NONE};
    build->placeholder_batch = (R_Batch){.first_index = 0, .index_count = 3, .material_index = 0, .draw_state_index = 0};
    mesh = (R_Mesh){.vertices = build->placeholder_vertices,
                    .vertex_count = 3,
                    .indices = build->placeholder_indices,
                    .index_count = 3,
                    .textures = build->table,
                    .texture_count = build->table_count,
                    .materials = &build->placeholder_material,
                    .material_count = 1,
                    .batches = &build->placeholder_batch,
                    .batch_count = 1};
    return mesh;
}
