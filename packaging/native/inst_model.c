/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The ROM model decoder of inst_model.h. */
#include "packaging/native/inst_model.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "packaging/native/inst_glb.h"
#include "packaging/native/inst_images.h"
#include "packaging/native/inst_model_uv.h"
#include "packaging/native/inst_sprite.h"
#include "packaging/native/inst_world.h"

enum { RECORD_BYTES = 16, VERTEX_HEADER = 8, BAKED_HEADER = 8, MATERIAL_BYTES = 24, SLOTS = 32, TEXTURE_GROUP_NONE = -1 };

/* The most images one material cycles through: a damaged texture's frame and palette counts can ask for billions. */
enum { VARIATIONS_MAX = 4096 };

/* The N64 part flag bits the importer reads here. The addressing and scale bits are in inst_model_uv.h. */
enum { FLAG_TRANSLUCENT = 0x700 };

/** What the decode collects. */
typedef struct {
    InstGlbVertex *vertices;
    size_t vertex_count, vertex_capacity;
    uint16_t *indices;
    size_t index_count, index_capacity;
    InstGlbPart *parts;
    InstGlbMaterial *materials;
    uint32_t part_count; /* parts that draw a triangle */
    uint32_t part_total; /* room in parts and materials */
    uint32_t bones;
    size_t record;
    const uint8_t *baked; /* one packed word for each vertex record, nullptr for a model with no baked light */
} Mesh;

/**
 * Reads a big endian 16 bit word.
 * @param p Two readable bytes.
 * @return The word.
 */
static uint16_t be16(const uint8_t *p)
{
    return (uint16_t)(p[0] << 8 | p[1]);
}

/**
 * Reads a big endian 32 bit word.
 * @param p Four readable bytes.
 * @return The word.
 */
static uint32_t be32(const uint8_t *p)
{
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

/**
 * Releases what a decode collected.
 * @param m The collection.
 */
static void mesh_free(Mesh *m)
{
    free(m->vertices);
    free(m->indices);
    free(m->parts);
    for (uint32_t i = 0; m->materials && i < m->part_total; ++i) free(m->materials[i].images);
    free(m->materials);
    *m = (Mesh){0};
}

void inst_model_baked_light(uint32_t word, float baked[3])
{
    for (int k = 0; k < 3; ++k) baked[k] = (float)((int8_t)(uint8_t)(word >> (16 - 8 * k)) * 2);
}

void inst_model_vertex_look(const uint8_t *record, uint32_t flags, uint8_t color[4], float normal[3])
{
    /* The combiner of an unshaded part never reads the shade, so its vertex bytes are neither a colour nor a normal. The
     * game's CPU lighting skips a vertex that keeps its colour, so the RDP shades it with the colour the record stores.
     * Every other vertex holds a normal, which the RSP lights (G_LIGHTING on) or the game lights on the CPU: it starts
     * white and the renderer shades it, never reading the bytes as a colour. */
    const bool unshaded = flags & INST_MODEL_FLAG_UNSHADED;
    const bool kept = !unshaded && (flags & INST_MODEL_FLAG_CPU_LIT) && (be16(record + 6) & INST_MODEL_VERTEX_KEEP_COLOR);
    for (int k = 0; k < 3; ++k) {
        color[k] = kept ? record[12 + k] : 255;
        normal[k] = unshaded || kept ? 0.0f : (float)(int8_t)record[12 + k] / 127.0f;
    }
    color[3] = 255;
}

/**
 * Appends one vertex built from a section 0 record.
 * @param m The collection.
 * @param record The 16 byte record.
 * @param bone The bone selected when the vertex loaded.
 * @param st Replacement s and t in s10.5, or nullptr for the record's own.
 * @param tex_w The texture's width in pixels, 0 when untextured.
 * @param tex_h Its height in pixels.
 * @param scale_s The u0.16 gSPTexture s scale of the part (inst_uv_scale), 0x10000 for a replacement s and t.
 * @param scale_t Its t scale.
 * @param flags The part material flag word that says how the vertex bytes are read.
 * @return The vertex index, -1 when memory is gone or the model has too many vertices.
 */
static int32_t add_vertex(Mesh *m, const uint8_t *record, uint16_t bone, const int16_t *st, uint32_t tex_w,
                          uint32_t tex_h, uint32_t scale_s, uint32_t scale_t, uint32_t flags)
{
    if (m->vertex_count >= 65535u) return -1;
    if (m->vertex_count == m->vertex_capacity) {
        const size_t capacity = m->vertex_capacity ? 2 * m->vertex_capacity : 256;
        InstGlbVertex *grown = realloc(m->vertices, capacity * sizeof *grown);
        if (!grown) return -1;
        m->vertices = grown;
        m->vertex_capacity = capacity;
    }
    InstGlbVertex *v = &m->vertices[m->vertex_count];
    *v = (InstGlbVertex){0};
    for (int k = 0; k < 3; ++k) v->position[k] = (float)(int16_t)be16(record + 2 * k);
    const int16_t s = st ? st[0] : (int16_t)be16(record + 8);
    const int16_t t = st ? st[1] : (int16_t)be16(record + 10);
    v->uv[0] = inst_uv_coord(s, scale_s, tex_w);
    v->uv[1] = inst_uv_coord(t, scale_t, tex_h);
    inst_model_vertex_look(record, flags, v->color, v->normal);
    v->baked[3] = (flags & INST_MODEL_FLAG_CPU_LIT) && !(flags & INST_MODEL_FLAG_UNSHADED) &&
                          !(be16(record + 6) & INST_MODEL_VERTEX_KEEP_COLOR)
                      ? 1.0f
                      : 0.0f;
    v->joints[0] = bone;
    v->weights[0] = 1.0f;
    return (int32_t)m->vertex_count++;
}

/**
 * Appends one triangle corner.
 * @param m The collection.
 * @param index The vertex index.
 * @return 0 on success, -1 when memory is gone.
 */
static int add_index(Mesh *m, uint32_t index)
{
    if (m->index_count == m->index_capacity) {
        const size_t capacity = m->index_capacity ? 2 * m->index_capacity : 768;
        uint16_t *grown = realloc(m->indices, capacity * sizeof *grown);
        if (!grown) return -1;
        m->indices = grown;
        m->index_capacity = capacity;
    }
    m->indices[m->index_count++] = (uint16_t)index;
    return 0;
}

/**
 * Decodes the packed commands of one part.
 * @param m The collection.
 * @param in The command bytes.
 * @param bytes Their length.
 * @param records The vertex records.
 * @param record_count Their count.
 * @param tex_w The part texture's width in pixels, 0 when untextured.
 * @param tex_h Its height in pixels.
 * @param scale_s The u0.16 gSPTexture s scale of the part (inst_uv_scale).
 * @param scale_t Its t scale.
 * @param flags The part material flag word.
 * @return 0 on success, -1 with errno EILSEQ for a command that cannot run and ENOMEM when memory is gone.
 */
static int decode_part(Mesh *m, const uint8_t *in, size_t bytes, const uint8_t *records, size_t record_count,
                       uint32_t tex_w, uint32_t tex_h, uint32_t scale_s, uint32_t scale_t, uint32_t flags)
{
    int32_t slot[SLOTS];
    uint16_t bone = 0;
    for (int i = 0; i < SLOTS; ++i) slot[i] = -1;
    size_t at = 0;
    while (at < bytes && in[at] != 0) {
        const uint8_t tag = in[at];
        if (tag & 0x80) {
            for (int triangle = 0; triangle < 2; ++triangle) {
                if (triangle == 1 && !(at < bytes && (in[at] & 0x80))) break;
                if (at + 2 > bytes) goto bad;
                const uint32_t pair = (uint32_t)in[at] << 8 | in[at + 1];
                at += 2;
                const uint32_t corner[3] = {pair >> 10 & 31, pair >> 5 & 31, pair & 31};
                for (int k = 0; k < 3; ++k)
                    if (slot[corner[k]] < 0) goto bad;
                for (int k = 0; k < 3; ++k)
                    if (add_index(m, (uint32_t)slot[corner[k]])) goto nomem;
            }
            continue;
        }
        switch (tag & 0x60u) {
        case 0x20: {
            if (at + 2 > bytes) goto bad;
            const uint32_t pair = (uint32_t)in[at] << 8 | in[at + 1];
            at += 2;
            const uint32_t first = pair >> 5 & 31;
            uint32_t n = pair & 31;
            if (!n) n = 32;
            if (m->record + n > record_count) goto bad;
            for (uint32_t k = 0; k < n; ++k) {
                const int32_t index =
                    add_vertex(m, records + (m->record + k) * RECORD_BYTES, bone, nullptr, tex_w, tex_h, scale_s, scale_t, flags);
                if (index < 0) goto nomem;
                if (m->baked) inst_model_baked_light(be32(m->baked + (m->record + k) * 4), m->vertices[index].baked);
                slot[(first + k) % SLOTS] = index;
            }
            m->record += n;
            break;
        }
        case 0x40:
            if (at + 2 > bytes) goto bad;
            bone = in[at + 1];
            if (bone + 1u > m->bones) m->bones = bone + 1u;
            at += 2;
            break;
        case 0x60: {
            if (at + 5 > bytes || slot[tag & 31] < 0) goto bad;
            const uint32_t value = be32(in + at + 1);
            const int16_t st[2] = {(int16_t)(value >> 16), (int16_t)(value & 0xFFFFu)};
            at += 5;
            /* G_MWO_POINT_ST writes the vertex after the RSP scaled it: the value is final s10.5 texels, so it takes the
             * tile size and not the gSPTexture scale again */
            const InstGlbVertex old = m->vertices[slot[tag & 31]];
            const int32_t index =
                add_vertex(m, (const uint8_t[RECORD_BYTES]){0}, old.joints[0], st, tex_w, tex_h, 65536u, 65536u, flags);
            if (index < 0) goto nomem;
            InstGlbVertex *v = &m->vertices[index];
            const float uv[2] = {v->uv[0], v->uv[1]};
            *v = old;
            v->uv[0] = uv[0];
            v->uv[1] = uv[1];
            slot[tag & 31] = index;
            break;
        }
        default: goto bad;
        }
    }
    return 0;
bad:
    errno = EILSEQ;
    return -1;
nomem:
    errno = ENOMEM;
    return -1;
}

/**
 * Names the image of one texture variation. The game draws variation n as frame n modulo the frames in palette n modulo
 * the palettes.
 * @param block The unpacked texture resource.
 * @param size Its length.
 * @param shape The shape of the texture.
 * @param variation The variation.
 * @param out Receives the pack relative path.
 * @return 0 on success, -1 when the frame or the palette does not read.
 */
static int variation_path(const uint8_t *block, size_t size, const InstWorldTexture *shape, size_t variation,
                          char out[INST_GLB_IMAGE_BYTES])
{
    uint64_t frame_key, palette_key = 0;
    char name[48];
    if (inst_world_texture_frame_key(block, size, variation % shape->frames, &frame_key)) return -1;
    if (inst_world_paletted(shape->format)) {
        const uint8_t *palette;
        size_t palette_size;
        if (!shape->palettes ||
            inst_world_texture_palette(block, size, variation % shape->palettes, &palette, &palette_size))
            return -1;
        palette_key = inst_world_palette_key(palette, palette_size);
    }
    if (inst_images_name(name, sizeof name, frame_key, palette_key)) return -1;
    return snprintf(out, INST_GLB_IMAGE_BYTES, INST_IMAGES_DIR "/%s", name) < INST_GLB_IMAGE_BYTES ? 0 : -1;
}

/**
 * Resolves the image path of every variation of a texture in the world's texture group and its pixel dimensions. The
 * variations repeat after the least common multiple of the frames and the palettes.
 * @param world The world slice.
 * @param size Its length.
 * @param id The entry of the texture group.
 * @param material Receives the images and the time each one shows.
 * @param shape Receives the texture's pixel size and its info shift bytes.
 * @return 0 on success, -1 with errno EILSEQ when the texture does not read and ENOMEM when memory is gone.
 */
static int texture_info(const uint8_t *world, size_t size, size_t id, InstGlbMaterial *material, InstWorldTexture *shape)
{
    uint8_t *owned = nullptr;
    const uint8_t *block;
    size_t block_size;
    int result = -1;
    errno = EILSEQ;
    if (inst_world_texture_block(world, size, id, &owned, &block, &block_size) ||
        inst_world_texture_shape(block, block_size, shape))
        goto done;
    size_t count = shape->frames;
    if (inst_world_paletted(shape->format) && shape->palettes)
        while (count <= VARIATIONS_MAX && count % shape->palettes) count += shape->frames;
    if (count > VARIATIONS_MAX || (count > 1 && !shape->frame_ticks)) goto done;
    material->images = calloc(count, sizeof *material->images);
    if (!material->images) {
        errno = ENOMEM;
        goto done;
    }
    for (size_t i = 0; i < count; ++i)
        if (variation_path(block, block_size, shape, i, material->images[i])) goto done;
    material->image_count = (uint32_t)count;
    material->frame_ticks = shape->frame_ticks;
    result = 0;
done:
    free(owned);
    return result;
}

/**
 * Builds the material and part of one part pack.
 * @param m The collection.
 * @param world The world slice.
 * @param size Its length.
 * @param material The 24 byte material record.
 * @param commands The part's command bytes.
 * @param commands_size Their length.
 * @param records The vertex records.
 * @param record_count Their count.
 * @return 0 on success, -1 with errno set, EILSEQ for a material with a flag of INST_MODEL_FLAGS_UNSUPPORTED.
 */
static int add_part(Mesh *m, const uint8_t *world, size_t size, const uint8_t *material, const uint8_t *commands,
                    size_t commands_size, const uint8_t *records, size_t record_count)
{
    const int32_t texture = (int32_t)be32(material);
    const uint32_t flags = be32(material + 4);
    const uint32_t scale_s = be16(material + 20), scale_t = be16(material + 22);
    if (flags & INST_MODEL_FLAGS_UNSUPPORTED) {
        errno = EILSEQ;
        return -1;
    }
    InstWorldTexture shape = {0};
    InstGlbMaterial *a = &m->materials[m->part_count];
    InstGlbPart *p = &m->parts[m->part_count];
    free(a->images); /* a part before this one that drew no triangle left its images in the slot */
    *a = (InstGlbMaterial){.wrap_s = INST_GLB_REPEAT, .wrap_t = INST_GLB_REPEAT, .filter = INST_GLB_LINEAR,
                           .alpha_cutoff = 0.5f, .double_sided = true};
    memcpy(a->prim, material + 12, sizeof a->prim);
    memcpy(a->env, material + 16, sizeof a->env);
    inst_uv_wrap(flags, &a->wrap_s, &a->wrap_t);
    if (flags & FLAG_TRANSLUCENT) {
        a->alpha = INST_GLB_BLEND;
        a->blend_mode = 1; /* R_BLEND_ALPHA */
    }
    if (texture != TEXTURE_GROUP_NONE && texture_info(world, size, (size_t)texture, a, &shape)) return -1;
    const uint32_t eff_scale_s = inst_uv_scale(flags, scale_s, shape.shift_s);
    const uint32_t eff_scale_t = inst_uv_scale(flags, scale_t, shape.shift_t);
    *p = (InstGlbPart){.first_index = (uint32_t)m->index_count, .material = m->part_count, .flags = flags,
                       .mode = material[10]};
    const size_t first_vertex = m->vertex_count;
    if (decode_part(m, commands, commands_size, records, record_count, shape.width, shape.height, eff_scale_s,
                    eff_scale_t, flags))
        return -1;
    p->index_count = (uint32_t)(m->index_count - p->first_index);
    if (m->vertex_count > first_vertex) p->bone = m->vertices[first_vertex].joints[0];
    if (p->index_count) ++m->part_count; /* a part that draws no triangle is no primitive */
    return 0;
}

/**
 * Counts the objects of the world slice.
 * @param world The world slice, big endian.
 * @param size Its length.
 * @param count Receives the object count.
 * @return 0 on success, -1 for a slice with no objects group.
 */
int inst_model_count(const uint8_t *world, size_t size, size_t *count)
{
    return world && count ? inst_world_group_count(world, size, INST_MODEL_GROUP, count) : -1;
}

/**
 * Finds the model pack of an object entry and unpacks it.
 * @param entry The object entry.
 * @param entry_size Its length.
 * @param owned Receives the buffer to free.
 * @param pack Receives the model pack.
 * @param pack_size Receives its length.
 * @return 0 on success, -1 with errno ENOENT when the object has no model pack and EILSEQ when it does not unpack.
 */
static int model_pack(const uint8_t *entry, size_t entry_size, size_t variant, uint8_t **owned, const uint8_t **pack,
                      size_t *pack_size)
{
    const uint8_t *resource, *stream;
    size_t resource_size, stream_size;
    *owned = nullptr;
    if (inst_world_pack_section(entry, entry_size, 1, &resource, &resource_size) ||
        inst_world_pack_section(resource, resource_size, variant, &stream, &stream_size) || stream_size < 4 ||
        memcmp(stream, "RNC", 3)) {
        errno = ENOENT;
        return -1;
    }
    *pack = inst_rnc_unpack_block(stream, stream_size, owned, pack_size);
    if (!*pack) {
        errno = EILSEQ;
        return -1;
    }
    const size_t count = inst_world_pack_count(*pack, *pack_size);
    const uint8_t *parts;
    size_t parts_size;
    if ((count != 3 && count != 4 && count != 6) || inst_world_pack_section(*pack, *pack_size, 2, &parts, &parts_size)) {
        free(*owned);
        *owned = nullptr;
        errno = ENOENT;
        return -1;
    }
    return 0;
}

int inst_model_path(char *out, size_t capacity, size_t object, size_t variant)
{
    const int n = variant ? snprintf(out, capacity, "models/%04zu_%02zu.glb", object, variant)
                          : snprintf(out, capacity, "models/%04zu.glb", object);
    return n < 0 || (size_t)n >= capacity ? -1 : 0;
}

int inst_model_variant_count(const uint8_t *world, size_t size, size_t object, size_t *count)
{
    if (!world || !count) {
        errno = EINVAL;
        return -1;
    }
    *count = 0;
    uint8_t *entry_owned = nullptr;
    const uint8_t *entry = nullptr, *resource = nullptr;
    size_t entry_size = 0, resource_size = 0;
    if (inst_world_group_entry(world, size, INST_MODEL_GROUP, object, &entry_owned, &entry, &entry_size)) {
        errno = ENOENT;
        return -1;
    }
    if (!inst_world_pack_section(entry, entry_size, 1, &resource, &resource_size))
        *count = inst_world_pack_count(resource, resource_size);
    free(entry_owned);
    return 0;
}

int inst_model_build_variant(const uint8_t *world, size_t size, size_t object, size_t variant, uint8_t **glb,
                             size_t *glb_size)
{
    uint8_t *entry_owned = nullptr, *pack_owned = nullptr;
    const uint8_t *entry, *pack, *vertex_section, *parts;
    size_t entry_size, pack_size, vertex_bytes, parts_size;
    Mesh m = {0};
    float (*bind)[16] = nullptr;
    int result = -1;
    if (!world || !glb || !glb_size) {
        errno = EINVAL;
        return -1;
    }
    if (inst_world_group_entry(world, size, INST_MODEL_GROUP, object, &entry_owned, &entry, &entry_size)) {
        errno = ENOENT;
        return -1;
    }
    if (model_pack(entry, entry_size, variant, &pack_owned, &pack, &pack_size)) goto done;
    errno = EILSEQ;
    if (inst_world_pack_section(pack, pack_size, 0, &vertex_section, &vertex_bytes) || vertex_bytes < VERTEX_HEADER ||
        inst_world_pack_section(pack, pack_size, 2, &parts, &parts_size))
        goto done;
    const size_t parts_n = inst_world_pack_count(parts, parts_size);
    const size_t record_count = (vertex_bytes - VERTEX_HEADER) / RECORD_BYTES;
    /* section 1: a stride and a count word, then one packed colour for each vertex record. A count of zero is no light. */
    const uint8_t *baked;
    size_t baked_bytes;
    if (inst_world_pack_section(pack, pack_size, 1, &baked, &baked_bytes) || baked_bytes < BAKED_HEADER) goto done;
    if (be32(baked + 4)) {
        if ((baked_bytes - BAKED_HEADER) / 4 < record_count) goto done;
        m.baked = baked + BAKED_HEADER;
    }
    m.parts = calloc(parts_n ? parts_n : 1, sizeof *m.parts);
    m.materials = calloc(parts_n ? parts_n : 1, sizeof *m.materials);
    m.part_total = (uint32_t)parts_n;
    if (!m.parts || !m.materials || !parts_n) {
        errno = parts_n ? ENOMEM : ENOENT;
        goto done;
    }
    for (size_t i = 0; i < parts_n; ++i) {
        const uint8_t *part, *material, *commands;
        size_t part_size, material_size, commands_size;
        if (inst_world_pack_section(parts, parts_size, i, &part, &part_size) ||
            inst_world_pack_section(part, part_size, 0, &material, &material_size) || material_size != MATERIAL_BYTES ||
            inst_world_pack_section(part, part_size, 1, &commands, &commands_size)) {
            errno = EILSEQ;
            goto done;
        }
        if (add_part(&m, world, size, material, commands, commands_size, vertex_section + VERTEX_HEADER, record_count))
            goto done;
    }
    if (inst_world_pack_count(pack, pack_size) == 6) {
        const uint8_t *bones;
        size_t bones_size;
        if (!inst_world_pack_section(pack, pack_size, 5, &bones, &bones_size) && bones_size >= 8 && be32(bones + 4) > m.bones &&
            be32(bones + 4) <= 256)
            m.bones = be32(bones + 4);
    }
    if (m.bones) {
        bind = calloc(m.bones, sizeof *bind);
        if (!bind) {
            errno = ENOMEM;
            goto done;
        }
        /* the game poses raw vertex positions by each bone's matrix, so the bind pose is the identity */
        for (uint32_t b = 0; b < m.bones; ++b) bind[b][0] = bind[b][5] = bind[b][10] = bind[b][15] = 1.0f;
    }
    const InstGlbModel model = {.vertices = m.vertices, .vertex_count = (uint32_t)m.vertex_count, .indices = m.indices,
                                .index_count = (uint32_t)m.index_count, .parts = m.parts, .part_count = m.part_count,
                                .materials = m.materials, .material_count = m.part_count,
                                .bind = (const float (*)[16])bind, .bone_count = m.bones};
    if (inst_glb_build(&model, glb, glb_size)) goto done;
    result = 0;
done:
    free(bind);
    mesh_free(&m);
    free(pack_owned);
    free(entry_owned);
    return result;
}

int inst_model_build(const uint8_t *world, size_t size, size_t object, uint8_t **glb, size_t *glb_size)
{
    return inst_model_build_variant(world, size, object, 0u, glb, glb_size);
}
