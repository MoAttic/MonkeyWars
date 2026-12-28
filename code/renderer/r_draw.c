/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "r_draw.h"
#include "qcommon/com_hash.h"
#include <math.h>
#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* The registry. Entries are allocated one by one so a pointer to a texture stays stable while the tables grow. A
 * table of slots holds entry index plus one and doubles at half full, so lookups stay constant time with no cap. */

typedef struct {
    R_Texture texture; /* rgba8 points at the bytes after this struct */
    uint64_t hash;
    uint64_t uses; /* registrations not given back, 0 for an empty place */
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
static size_t texture_empty;    /* places of released textures, which the next new ones take */
static uint64_t texture_serial; /* the last serial given out. It never goes back, so no serial names two textures */
static Index texture_index;
static MaterialEntry **materials;
static size_t material_count, material_capacity;
static Index material_index;
static uint64_t registry_generation; /* moves whenever a texture is added or the registry is cleared */
static uint64_t registry_epoch;      /* moves only when the registry is cleared, so a table that grows keeps its epoch */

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

R_TextureHandle R_RegisterTexture(uint32_t width, uint32_t height, const uint8_t *rgba8) {
    /* The texels and their entry are one allocation, so the entry must fit beside them. */
    const bool asked = rgba8 && width && height;
    if (!asked || width > (SIZE_MAX - sizeof(TextureEntry)) / 4u / height)
        return R_TEXTURE_NONE;
    const size_t bytes = (size_t)width * height * 4u;
    uint64_t hash = COM_FNV64_OFFSET;
    hash = fnv_u32(hash, width);
    hash = fnv_u32(hash, height);
    hash = hash_bytes(hash, rgba8, bytes);
    const TextureKey key = {width, height, rgba8};
    pthread_mutex_lock(&lock);
    R_TextureHandle handle = R_TEXTURE_NONE;
    if (texture_index.slot_count) {
        const size_t at = probe(&texture_index, hash, texture_match, &key);
        if (texture_index.slots[at]) {
            handle = texture_index.slots[at] - 1;
            ++textures[handle]->uses;
            goto done;
        }
    }
    if ((texture_index.used + 1) * 2 > texture_index.slot_count &&
        !rebuild(&texture_index, texture_count, texture_hash_of, texture_lives))
        goto done;
    size_t place = texture_count;
    for (size_t i = 0; texture_empty && place == texture_count && i < texture_count; ++i)
        if (!textures[i]->uses)
            place = i;
    if (place >= texture_capacity) {
        const size_t capacity = texture_capacity ? texture_capacity * 2 : 64;
        if (capacity > UINT32_MAX - 1 || capacity > SIZE_MAX / sizeof(*textures))
            goto done;
        TextureEntry **grown = (TextureEntry **)realloc((void *)textures, capacity * sizeof(*grown));
        if (!grown)
            goto done;
        textures = grown;
        texture_capacity = capacity;
    }
    TextureEntry *entry = malloc(sizeof(*entry) + bytes);
    if (!entry)
        goto done;
    uint8_t *copy = (uint8_t *)(entry + 1);
    memcpy(copy, rgba8, bytes);
    entry->texture = (R_Texture){.width = width, .height = height, .rgba8 = copy, .serial = ++texture_serial};
    entry->hash = hash;
    entry->uses = 1;
    if (place < texture_count) {
        free(textures[place]);
        --texture_empty;
    } else {
        ++texture_count;
    }
    textures[place] = entry;
    const size_t at = probe(&texture_index, hash, texture_match, &key);
    /* The probe matched the new entry's own bytes only if it were in the table: it is not, so it ends empty. */
    texture_index.slots[at] = (uint32_t)place + 1;
    ++texture_index.used;
    handle = (R_TextureHandle)place;
    ++registry_generation;
done:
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
        /* One clear pixel holds the place, since a table has no holes. An entry has room for it: it held a pixel at least. */
        TextureEntry *smaller = realloc(entry, sizeof(*entry) + 4u);
        if (smaller)
            entry = smaller;
        uint8_t *pixel = (uint8_t *)(entry + 1);
        memset(pixel, 0, 4u);
        entry->texture = (R_Texture){.width = 1, .height = 1, .rgba8 = pixel, .serial = ++texture_serial};
        textures[texture] = entry;
        ++texture_empty;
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

bool R_DrawStateEqual(const R_DrawState *a, const R_DrawState *b) {
    return a->depth_test == b->depth_test && a->depth_write == b->depth_write && a->cull_mode == b->cull_mode &&
           a->blend_mode == b->blend_mode && a->alpha_compare == b->alpha_compare &&
           a->alpha_cutoff == b->alpha_cutoff && a->combiner_mode == b->combiner_mode &&
           a->glyph_shadow_strength == b->glyph_shadow_strength && a->sampler.wrap_u == b->sampler.wrap_u &&
           a->sampler.wrap_v == b->sampler.wrap_v && a->sampler.filter == b->sampler.filter &&
           a->tile_shift_s == b->tile_shift_s && a->tile_shift_t == b->tile_shift_t && a->two_cycle == b->two_cycle &&
           a->tint_amount == b->tint_amount && same_bits(a->tint_color, b->tint_color, 3) &&
           same_bits(a->prim_color, b->prim_color, 4) && same_bits(a->env_color, b->env_color, 4) &&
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
    for (size_t i = 0; i < texture_count; ++i)
        free(textures[i]);
    for (size_t i = 0; i < material_count; ++i)
        free(materials[i]);
    free((void *)textures);
    free((void *)materials);
    textures = NULL;
    materials = NULL;
    texture_count = texture_capacity = texture_empty = material_count = material_capacity = 0;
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

bool R_ValidateDraw(const R_Draw *draw) {
    if (!draw || !draw->vertices || !draw->indices || !draw->vertex_count || !draw->index_count ||
        draw->index_count % 3 || (uint64_t)draw->vertex_count > UINT32_MAX ||
        (uint64_t)draw->index_count > UINT32_MAX ||
        (draw->lit && !draw->normals) || !finite_all(draw->model, 16) || !finite_all(draw->view, 16) ||
        !finite_all(draw->projection, 16) || !R_MaterialFromHandle(draw->material, NULL) ||
        !isfinite(draw->ref_width) || !isfinite(draw->ref_height) || draw->ref_width < 0.0f ||
        draw->ref_height < 0.0f || (draw->ref_width > 0.0f) != (draw->ref_height > 0.0f) ||
        !R_ValidateViewport(&draw->viewport) || !R_ValidateFog(&draw->fog))
        return false;
    if (draw->override_colors &&
        (!finite_all(draw->prim_color, 4) || !finite_all(draw->env_color, 4) || !finite_all(draw->tint_color, 3) ||
         !isfinite(draw->tint_amount) || draw->tint_amount < 0.0f || draw->tint_amount > 1.0f))
        return false;
    if (draw->scissor.enabled && (!draw->scissor.width || !draw->scissor.height))
        return false;
    if (draw->has_frame_box &&
        (!finite_all(draw->frame_box, 4) || !(draw->frame_box[2] > 0.0f) || !(draw->frame_box[3] > 0.0f)))
        return false;
    if (draw->has_scissor_limit &&
        (!finite_all(draw->scissor_limit, 4) || !(draw->scissor_limit[2] > draw->scissor_limit[0]) ||
         !(draw->scissor_limit[3] > draw->scissor_limit[1])))
        return false;
    if ((draw->model_factor_count && !draw->model_factors) ||
        (draw->projection_factor_count && !draw->projection_factors))
        return false;
    for (size_t i = 0; i < draw->model_factor_count; ++i)
        if (!finite_all(draw->model_factors[i].prev, 16) || !finite_all(draw->model_factors[i].curr, 16))
            return false;
    for (size_t i = 0; i < draw->projection_factor_count; ++i)
        if (!finite_all(draw->projection_factors[i].prev, 16) || !finite_all(draw->projection_factors[i].curr, 16))
            return false;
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

size_t R_DrawCloneBytes(const R_Draw *draw) {
    if (!draw || draw->vertex_count > SIZE_MAX / sizeof(R_Vertex) / 2 ||
        draw->index_count > SIZE_MAX / sizeof(uint32_t) / 2 ||
        draw->model_factor_count > SIZE_MAX / sizeof(R_InterpFactor) / 4 ||
        draw->projection_factor_count > SIZE_MAX / sizeof(R_InterpFactor) / 4)
        return 0;
    const size_t vertex_bytes = draw->vertex_count * sizeof(R_Vertex);
    const size_t normal_bytes = draw->normals ? draw->vertex_count * 3 * sizeof(float) : 0;
    const size_t index_bytes = draw->index_count * sizeof(uint32_t);
    const size_t model_bytes = draw->model_factor_count * sizeof(R_InterpFactor);
    const size_t projection_bytes = draw->projection_factor_count * sizeof(R_InterpFactor);
    /* One block: the draw, then vertices, normals, indices and the interpolation factors, each aligned for its type. */
    const size_t head = (sizeof(R_Draw) + 15u) & ~(size_t)15u;
    const size_t factor_at = (head + vertex_bytes + normal_bytes + index_bytes + 15u) & ~(size_t)15u;
    return (factor_at + model_bytes + projection_bytes + 15u) & ~(size_t)15u;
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
    const size_t vertex_bytes = draw->vertex_count * sizeof(R_Vertex);
    const size_t normal_bytes = draw->normals ? draw->vertex_count * 3 * sizeof(float) : 0;
    const size_t index_bytes = draw->index_count * sizeof(uint32_t);
    const size_t model_bytes = draw->model_factor_count * sizeof(R_InterpFactor);
    const size_t projection_bytes = draw->projection_factor_count * sizeof(R_InterpFactor);
    const size_t head = (sizeof(R_Draw) + 15u) & ~(size_t)15u;
    const size_t factor_at = (head + vertex_bytes + normal_bytes + index_bytes + 15u) & ~(size_t)15u;
    unsigned char *block = memory;
    R_Draw *copy = (R_Draw *)block;
    *copy = *draw;
    R_Vertex *vertices = (R_Vertex *)(block + head);
    float(*normals)[3] = (float(*)[3])(block + head + vertex_bytes);
    uint32_t *indices = (uint32_t *)(block + head + vertex_bytes + normal_bytes);
    memcpy(vertices, draw->vertices, vertex_bytes);
    if (draw->normals)
        memcpy(normals, draw->normals, normal_bytes);
    memcpy(indices, draw->indices, index_bytes);
    copy->vertices = vertices;
    copy->normals = draw->normals ? (const float(*)[3])normals : NULL;
    copy->indices = indices;
    R_InterpFactor *model = (R_InterpFactor *)(block + factor_at);
    R_InterpFactor *projection = (R_InterpFactor *)(block + factor_at + model_bytes);
    if (model_bytes)
        memcpy(model, draw->model_factors, model_bytes);
    if (projection_bytes)
        memcpy(projection, draw->projection_factors, projection_bytes);
    copy->model_factors = model_bytes ? model : NULL;
    copy->projection_factors = projection_bytes ? projection : NULL;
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
    const size_t head = (sizeof(R_Draw) + 15u) & ~(size_t)15u;
    return (head + count * 4 * sizeof(R_Vertex) + count * 6 * sizeof(uint32_t) + 15u) & ~(size_t)15u;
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

R_Draw *R_DrawFromQuadsInto(void *memory, const R_DrawQuad *quads, size_t count, R_MaterialHandle material,
                                        float ref_width, float ref_height, const R_Scissor *scissor) {
    R_MaterialSpec def;
    if (!memory || !quads || !R_DrawQuadsBytes(count) || !isfinite(ref_width) || !isfinite(ref_height) ||
        ref_width <= 0.0f || ref_height <= 0.0f || !R_MaterialFromHandle(material, &def))
        return NULL;
    const R_Texture *texture =
        def.texture == R_TEXTURE_NONE ? NULL : R_TextureFromHandle(def.texture);
    const float tw = texture ? (float)texture->width : 1.0f;
    const float th = texture ? (float)texture->height : 1.0f;
    /* One block, laid out as R_DrawClone lays a draw out: the draw, then its vertices and indices. */
    const size_t head = (sizeof(R_Draw) + 15u) & ~(size_t)15u;
    R_Draw *result = NULL;
    R_Vertex *vertices = (R_Vertex *)((unsigned char *)memory + head);
    uint32_t *indices = (uint32_t *)((unsigned char *)memory + head + count * 4 * sizeof(R_Vertex));
    {
        for (size_t i = 0; i < count; ++i) {
            const R_DrawQuad *q = &quads[i];
            const float x0 = 2.0f * q->x / ref_width - 1.0f;
            const float x1 = 2.0f * (q->x + q->width) / ref_width - 1.0f;
            const float y0 = 1.0f - 2.0f * q->y / ref_height;
            const float y1 = 1.0f - 2.0f * (q->y + q->height) / ref_height;
            const float u0 = texture ? q->src_x / tw : 0.0f;
            const float u1 = texture ? (q->src_x + q->src_width) / tw : 1.0f;
            const float v0 = texture ? q->src_y / th : 0.0f;
            const float v1 = texture ? (q->src_y + q->src_height) / th : 1.0f;
            const float px[4][2] = {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}};
            const float uv[4][2] = {{u0, v0}, {u1, v0}, {u1, v1}, {u0, v1}};
            for (size_t k = 0; k < 4; ++k) {
                R_Vertex *out = &vertices[i * 4 + k];
                *out = (R_Vertex){.position = {px[k][0], px[k][1], 0.0f}, .uv = {uv[k][0], uv[k][1]}};
                memcpy(out->color, q->color, sizeof(out->color));
            }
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
        result = R_ValidateDraw(&draw) ? (R_Draw *)memory : NULL;
    }
    return result;
}

/* Native draws as renderer passes. Each draw is submitted as one pass with its own matrices, viewport, scissor and fog,
 * and R_SubmitPass joins the neighbours that share them. The texture table is the registry in handle order, so a material's texture handle is its table index and the
 * table only changes when a texture is added. */

/* A new frame hands its normal blocks back for reuse. They are kept, so a steady frame allocates none. */
static void free_normals(R_Build *build) { build->normal_block_count = 0; }

void R_BuildRelease(R_Build *build) {
    if (!build)
        return;
    free(build->table);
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

/* Area weighted vertex normals of a triangle list, unit length, in the draw's model space. A vertex no triangle reaches,
 * or a degenerate one, takes +Z. Triangles with an index outside the vertices add nothing. Linear in the triangle count. */
static float (*world_normals(R_Build *build, const R_Draw *draw))[3] {
    if (!draw->vertex_count || draw->vertex_count > SIZE_MAX / sizeof(float[3]))
        return NULL;
    if (build->normal_block_count == build->normal_block_made) {
        if (build->normal_block_made == build->normal_block_capacity) {
            const size_t grown = build->normal_block_capacity ? build->normal_block_capacity * 2 : 16;
            float (**blocks)[3] = (float (**)[3])realloc((void *)build->normal_blocks, grown * sizeof(*blocks));
            if (!blocks)
                return NULL;
            build->normal_blocks = blocks;
            size_t *verts = realloc(build->normal_block_verts, grown * sizeof(*verts));
            if (!verts)
                return NULL;
            build->normal_block_verts = verts;
            build->normal_block_capacity = grown;
        }
        build->normal_blocks[build->normal_block_made] = NULL;
        build->normal_block_verts[build->normal_block_made++] = 0;
    }
    const size_t slot = build->normal_block_count;
    if (build->normal_block_verts[slot] < draw->vertex_count) {
        float (*bigger)[3] = realloc(build->normal_blocks[slot], draw->vertex_count * sizeof(float[3]));
        if (!bigger)
            return NULL;
        build->normal_blocks[slot] = bigger;
        build->normal_block_verts[slot] = draw->vertex_count;
    }
    float (*normals)[3] = build->normal_blocks[slot];
    memset(normals, 0, draw->vertex_count * sizeof(float[3]));
    for (size_t t = 0; t + 2 < draw->index_count; t += 3) {
        const uint32_t ia = draw->indices[t], ib = draw->indices[t + 1], ic = draw->indices[t + 2];
        if (ia >= draw->vertex_count || ib >= draw->vertex_count || ic >= draw->vertex_count)
            continue;
        const float *a = draw->vertices[ia].position, *b = draw->vertices[ib].position, *c = draw->vertices[ic].position;
        const float u[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]}, v[3] = {c[0] - a[0], c[1] - a[1], c[2] - a[2]};
        const float n[3] = {u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]};
        if (!finite_all(n, 3))
            continue;
        const uint32_t corner[3] = {ia, ib, ic};
        for (int k = 0; k < 3; ++k)
            for (int axis = 0; axis < 3; ++axis)
                normals[corner[k]][axis] += n[axis]; /* the cross product's length is twice the area */
    }
    for (size_t i = 0; i < draw->vertex_count; ++i) {
        const float len = sqrtf(normals[i][0] * normals[i][0] + normals[i][1] * normals[i][1] + normals[i][2] * normals[i][2]);
        if (len > 1e-12f && isfinite(len)) {
            for (int axis = 0; axis < 3; ++axis)
                normals[i][axis] /= len;
        } else {
            normals[i][0] = 0.0f;
            normals[i][1] = 0.0f;
            normals[i][2] = 1.0f;
        }
    }
    ++build->normal_block_count;
    return normals;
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
    R_Texture *table = !current && count && count <= SIZE_MAX / sizeof(*table) ? malloc(count * sizeof(*table)) : NULL;
    for (size_t i = 0; table && i < count; ++i)
        table[i] = textures[i]->texture;
    pthread_mutex_unlock(&lock);
    if (current)
        return true;
    if (count && !table)
        return false;
    /* What the last table has at the same place stays there, up to the first texture that is new. */
    size_t both = build->table_ready ? build->table_count : 0;
    if (both > count)
        both = count;
    build->first_new = 0;
    while (build->first_new < both && table[build->first_new].serial == build->table[build->first_new].serial)
        ++build->first_new;
    free(build->table);
    build->table = table;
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
    R_Material *materials = realloc(build->materials, count * sizeof(*materials));
    if (materials)
        build->materials = materials;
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
    return projection && (fabsf(projection[3]) > 1e-6f || fabsf(projection[7]) > 1e-6f || fabsf(projection[11]) > 1e-6f);
}

bool R_AspectCorrection(float out[16], const float projection[16], float ref_aspect, float vp_aspect) {
    R_MatrixIdentity(out);
    if (!R_IsPerspective(projection) || !(ref_aspect > 0.0f) || !(vp_aspect > 0.0f) || !isfinite(ref_aspect) ||
        !isfinite(vp_aspect))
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

bool R_BuildPasses(R_CommandList *list, R_Build *build, const R_Draw *const *draws, size_t count,
                         uint32_t target_width, uint32_t target_height, const float clear[4],
                         uint32_t texture_filter) {
    if (!list || !build || (count && !draws) || !target_width || !target_height || target_width > INT32_MAX ||
        target_height > INT32_MAX || texture_filter > R_TEXFILTER_POINT)
        return false;
    build->table_changed = false;
    /* A draw the backend cannot yet make faithfully refuses the whole list, before the list is touched. */
    for (size_t i = 0; i < count; ++i) {
        R_MaterialSpec def;
        if (draws[i] && draws[i]->depth_clear)
            continue; /* a marker holds no mesh */
        if (!draws[i] || !R_ValidateDraw(draws[i]) || draws[i]->use_guest_matrices || (draws[i]->lit && !build->lights) ||
            !R_MaterialFromHandle(draws[i]->material, &def))
            return false;
    }
    if (!build_table(build) || !build_grow(build, count))
        return false;
    float fix[16];
    clip_fix(fix);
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
        if (!R_MaterialFromHandle(draw->material, &def) ||
            (def.texture != R_TEXTURE_NONE && def.texture >= build->table_count))
            goto fail;
        R_Pass pass;
        R_PassInit(&pass);
        if (clear && list->pass_count == 0) {
            pass.clear_flags = R_CLEAR_ALL;
            memcpy(pass.clear_color, clear, sizeof(pass.clear_color));
        } else if (clear_depth_next && list->pass_count != 0) {
            pass.clear_flags = R_CLEAR_DEPTH; /* the colour stays: the pass loads what the earlier passes drew */
        }
        float view_model[16], proj_view_model[16];
        R_MatrixMultiply(view_model, draw->view, draw->model);
        R_MatrixMultiply(proj_view_model, draw->projection, view_model);
        /* Viewport and scissor are in a design space of ref_width by ref_height, or in surface pixels when it is 0. */
        /* A menu preview lives in the centred frame of the design aspect: the largest such rectangle that fits the target,
         * in any shape of target, with no cap. dfx and dfy are the frame's top left, dfw and dfh its size in double so
         * scaled scissor edges never drift past an exact target boundary by float32 rounding error. */
        double dfx = 0.0, dfy = 0.0, dfw = (double)target_width, dfh = (double)target_height;
        const bool framed = draw->fit_frame && draw->ref_width > 0.0f && draw->ref_height > 0.0f;
        if (framed) {
            if (draw->has_frame_box) {
                dfx = draw->frame_box[0];
                dfy = draw->frame_box[1];
                dfw = draw->frame_box[2];
                dfh = draw->frame_box[3];
            } else {
                const double design = (double)draw->ref_width / draw->ref_height;
                if ((double)target_width / target_height > design)
                    dfw = (double)target_height * design;
                else
                    dfh = (double)target_width / design;
                dfx = ((double)target_width - dfw) * 0.5;
                dfy = ((double)target_height - dfh) * 0.5;
            }
        }
        const float fx = (float)dfx, fy = (float)dfy, fw = (float)dfw, fh = (float)dfh;
        const float sx = draw->ref_width > 0.0f ? (float)(dfw / (double)draw->ref_width) : 1.0f;
        const float sy = draw->ref_height > 0.0f ? (float)(dfh / (double)draw->ref_height) : 1.0f;
        /* The cartridge's own viewport and scissor stop a guest pixel short of the screen on each side. A world draw
         * (perspective, in the guest's quarter pixel design space) is opened to the screen edge it comes within a guest
         * pixel of, so the clear colour never shows as a one pixel line down a side or along the top or bottom. */
        R_Viewport view = draw->viewport;
        R_Scissor clip = draw->scissor;
        if (!framed && draw->ref_width > 0.0f && draw->ref_height > 0.0f && R_IsPerspective(draw->projection)) {
            if (view.enabled) {
                open_edges(&view.x, &view.width, draw->ref_width);
                open_edges(&view.y, &view.height, draw->ref_height);
            }
            if (clip.enabled) {
                open_edges_i(&clip.x, &clip.width, draw->ref_width);
                open_edges_i(&clip.y, &clip.height, draw->ref_height);
            }
        }
        double vp_w = fw, vp_h = fh;
        if (view.enabled) {
            pass.viewport = view;
            pass.viewport.x = pass.viewport.x * sx + fx;
            pass.viewport.y = pass.viewport.y * sy + fy;
            pass.viewport.width *= sx;
            pass.viewport.height *= sy;
            vp_w = pass.viewport.width;
            vp_h = pass.viewport.height;
        } else if (framed) {
            pass.viewport = (R_Viewport){.x = fx, .y = fy, .width = fw, .height = fh, .min_depth = 0.0f, .max_depth = 1.0f,
                                         .enabled = true};
        }
        /* A perspective draw is corrected to the pixel aspect of the viewport it really fills, so a world pixel is square
         * on any surface and in any split screen panel. Orthographic draws are left to their own placement. */
        float aspect[16], corrected[16], clip_model[16];
        const float vp_aspect = vp_h > 0.0 ? (float)(vp_w / vp_h) : 0.0f;
        const float ref_aspect = R_ReferenceAspect(draw);
        const bool corrected_ok = draw->weapon ? R_WeaponAnchor(aspect, draw->projection, ref_aspect, vp_aspect)
                                               : R_AspectCorrection(aspect, draw->projection, ref_aspect, vp_aspect);
        if (corrected_ok) {
            R_MatrixMultiply(corrected, aspect, proj_view_model);
            R_MatrixMultiply(clip_model, fix, corrected);
            memcpy(pass.projection.matrix, clip_model, sizeof(clip_model));
        } else {
            R_MatrixMultiply(pass.projection.matrix, fix, proj_view_model);
        }
        /* Portrait reflow or shifted rail frame boxes can place the virtual full-screen viewport partially past x < 0 or
         * y < 0. Fold that virtual viewport into NDC over the valid surface viewport [0, 0, target_w, target_h] so
         * R_ValidateViewport and Vulkan/GLES3 always receive non-negative viewports while scissor clips to the bay. */
        if (pass.viewport.enabled && (pass.viewport.x < 0.0f || pass.viewport.y < 0.0f)) {
            const float tw = (float)target_width, th = (float)target_height;
            float remap[16] = {0};
            remap[0] = pass.viewport.width / tw;
            remap[5] = pass.viewport.height / th;
            remap[10] = 1.0f;
            remap[12] = (2.0f * pass.viewport.x + pass.viewport.width) / tw - 1.0f;
            remap[13] = 1.0f - (2.0f * pass.viewport.y + pass.viewport.height) / th;
            remap[15] = 1.0f;
            float remapped[16];
            R_MatrixMultiply(remapped, remap, pass.projection.matrix);
            memcpy(pass.projection.matrix, remapped, sizeof(remapped));
            pass.viewport.x = 0.0f;
            pass.viewport.y = 0.0f;
            pass.viewport.width = tw;
            pass.viewport.height = th;
        }
        if (clip.enabled || draw->has_scissor_limit) {
            /* In double, and cut to the surface's pixel range: a scissor scaled to a very large target must not
             * overflow the signed pixel type, and one outside the surface is clipped by it anyway. A menu preview's box
             * rounds inward: its bay's own art covers the box exactly, so a pixel taken outward shows as a hairline box
             * around the picture. Every other draw rounds outward so no pixel of it is lost. A scissor limit cuts the
             * scissor first and always rounds inward, so the draw stays strictly inside it. */
            double lo_x = dfx, lo_y = dfy;
            double hi_x, hi_y;
            if (clip.enabled) {
                lo_x = draw->ref_width > 0.0f ? (double)clip.x * dfw / (double)draw->ref_width + dfx
                                              : (double)clip.x + dfx;
                lo_y = draw->ref_height > 0.0f ? (double)clip.y * dfh / (double)draw->ref_height + dfy
                                               : (double)clip.y + dfy;
                const double right = (double)clip.x + clip.width;
                const double bottom = (double)clip.y + clip.height;
                hi_x = draw->ref_width > 0.0f ? right * dfw / (double)draw->ref_width + dfx : right + dfx;
                hi_y = draw->ref_height > 0.0f ? bottom * dfh / (double)draw->ref_height + dfy : bottom + dfy;
            } else {
                hi_x = dfx + dfw;
                hi_y = dfy + dfh;
            }
            if (draw->has_scissor_limit) {
                lo_x = lo_x > draw->scissor_limit[0] ? lo_x : (double)draw->scissor_limit[0];
                lo_y = lo_y > draw->scissor_limit[1] ? lo_y : (double)draw->scissor_limit[1];
                hi_x = hi_x < draw->scissor_limit[2] ? hi_x : (double)draw->scissor_limit[2];
                hi_y = hi_y < draw->scissor_limit[3] ? hi_y : (double)draw->scissor_limit[3];
            }
            const bool inward = framed || draw->has_scissor_limit;
            const double x0 = scissor_pixel(inward ? ceil(lo_x) : floor(lo_x));
            const double y0 = scissor_pixel(inward ? ceil(lo_y) : floor(lo_y));
            const double x1 = scissor_pixel(inward ? floor(hi_x) : ceil(hi_x));
            const double y1 = scissor_pixel(inward ? floor(hi_y) : ceil(hi_y));
            if (!(x1 > x0 && y1 > y0))
                continue; /* the scissor lies outside the surface, so the draw shows nothing */
            pass.scissor = (R_Scissor){.x = (int32_t)x0, .y = (int32_t)y0, .width = (uint32_t)(x1 - x0),
                                       .height = (uint32_t)(y1 - y0), .enabled = true};
        }
        pass.fog = R_FogResolve(&draw->fog);
        pass.texture_filter = texture_filter;
        pass.ui = true;
        build->materials[i] = (R_Material){.texture_index = def.texture,
                                           .wrap_u = def.state.sampler.wrap_u,
                                           .wrap_v = def.state.sampler.wrap_v,
                                           .filter = def.state.sampler.filter,
                                           .alpha_mode = R_ALPHA_OPAQUE,
                                           .alpha_cutoff = def.state.alpha_cutoff};
        build->states[i] = def.state;
        if (draw->override_colors) {
            memcpy(build->states[i].prim_color, draw->prim_color, sizeof(draw->prim_color));
            memcpy(build->states[i].env_color, draw->env_color, sizeof(draw->env_color));
            memcpy(build->states[i].tint_color, draw->tint_color, sizeof(draw->tint_color));
            build->states[i].tint_amount = draw->tint_amount;
        }
        build->batches[i] = (R_Batch){.first_index = 0, .index_count = (uint32_t)draw->index_count,
                                      .material_index = 0, .draw_state_index = 0};
        pass.mesh = (R_Mesh){.vertices = draw->vertices,
                             .vertex_count = draw->vertex_count,
                             .indices = draw->indices,
                             .index_count = draw->index_count,
                             .textures = build->table,
                             .texture_count = build->table_count,
                             .materials = &build->materials[i],
                             .material_count = 1,
                             .batches = &build->batches[i],
                             .batch_count = 1};
        pass.has_mesh = true;
        const float (*normals)[3] = draw->normals;
        bool lit = draw->lit;
        if (!lit && draw->world_lit && build->lights && build->lights->light_count > 0) {
            /* A vertex coloured world draw has no normals: derive them from its triangles so the frame's lights reach it.
             * When memory runs out the draw stays as its baked colours. */
            normals = world_normals(build, draw);
            lit = normals != NULL;
        }
        if (lit) {
            /* The lights are in the space the model matrix writes, so the pass keeps it beside the folded one. */
            pass.lit = true;
            pass.weapon_pass = draw->lit && draw->weapon_pass;
            pass.body = draw->lit && draw->body;
            memcpy(pass.model, draw->model, sizeof(pass.model));
            pass.lights = build->lights;
            pass.mesh.normals = normals;
        }
        pass.draw_states = &build->states[i];
        pass.draw_state_count = 1;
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
