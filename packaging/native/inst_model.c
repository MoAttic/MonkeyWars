/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The ROM model decoder of inst_model.h. */
#include "packaging/native/inst_model.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "code/qcommon/com_hash.h"
#include "packaging/native/inst_glb.h"
#include "packaging/native/inst_images.h"
#include "packaging/native/inst_model_uv.h"
#include "packaging/native/inst_sprite.h"
#include "packaging/native/inst_world.h"

enum { RECORD_BYTES = 16, VERTEX_HEADER = 8, BAKED_HEADER = 8, MATERIAL_BYTES = 24, SLOTS = 32, TEXTURE_GROUP_NONE = -1 };

/* The most images one material cycles through: a damaged texture's frame and palette counts can ask for billions. */
enum { VARIATIONS_MAX = 4096 };

/* The cartridge's part flag bits the importer reads here. The addressing and scale bits are in inst_model_uv.h. */
enum { FLAG_TRANSLUCENT = 0x700, FLAG_CUTOUT = 0x80 };

/** One added vertex: the record it copies, the record whose texture point it takes, its bone and its place on that bone. */
typedef struct {
    uint16_t record, texel, bone;
    float position[3];
} FillVertex;

/** How far the vertices of one bone move, in the space of that bone. */
typedef struct {
    uint16_t bone;
    float delta[3];
} BoneShift;

/**
 * What closes the holes of one fighter's bust in the wide preview bay. It belongs to the model whose vertex records hash to
 * records, so no other model can take it. The triangles draw with the texture of one part, after that part's own.
 */
typedef struct {
    uint64_t records;
    uint32_t part;
    const FillVertex *vertices;
    size_t vertex_count;
    const uint8_t *corners; /* three indices into vertices for each triangle */
    size_t corner_count;
    const BoneShift *shifts;
    size_t shift_count;
} Fill;

#define COUNT(a) (sizeof(a) / sizeof(a)[0])

/* Turok's arms end at the biceps, so each runs on below the floor of the bay, and both move towards the chest. Syra has a
 * web under the left sleeve and the Lord of the Dead one between each shoulder and the chest. */
static const FillVertex TUROK_VERTICES[] = {
    {125, 125, 10, {16.00f, 31.00f, -35.00f}},
    {125, 123, 10, {42.25f, 0.20f, -141.47f}},
    {124, 124, 10, {-3.00f, 35.00f, -34.00f}},
    {124, 123, 10, {27.05f, 3.40f, -140.67f}},
    {92, 126, 10, {-18.00f, 7.00f, -31.00f}},
    {92, 127, 10, {15.05f, -19.00f, -138.27f}},
    {91, 127, 10, {-5.00f, -11.00f, -22.00f}},
    {91, 127, 10, {25.45f, -33.40f, -131.07f}},
    {53, 125, 2, {-66.00f, 16.00f, 55.00f}},
    {53, 123, 10, {42.05f, -30.84f, -124.98f}},
    {133, 133, 12, {6.00f, 35.00f, -32.00f}},
    {133, 131, 12, {-18.27f, -19.90f, -131.69f}},
    {78, 136, 12, {21.00f, 7.00f, -30.00f}},
    {78, 135, 12, {-6.27f, -42.30f, -130.09f}},
    {77, 132, 12, {7.00f, -11.00f, -21.00f}},
    {77, 132, 12, {-17.47f, -56.70f, -122.89f}},
    {35, 134, 2, {66.00f, 16.00f, 55.00f}},
    {35, 132, 12, {-33.52f, -56.08f, -115.82f}},
    {134, 134, 12, {-13.00f, 31.00f, -33.00f}},
    {134, 131, 12, {-33.47f, -23.10f, -132.49f}},
};
static const uint8_t TUROK_CORNERS[] = {0, 2, 1, 2, 3, 1, 2, 4, 3, 4, 5, 3, 4, 6, 5, 6, 7, 5, 6, 8, 7, 8, 9, 7, 8, 0, 9, 0, 1, 9, 10, 12, 11, 12, 13, 11, 12, 14, 13, 14, 15, 13, 14, 16, 15, 16, 17, 15, 16, 18, 17, 18, 19, 17, 18, 10, 19, 10, 11, 19};
static const BoneShift TUROK_SHIFTS[] = {
    {9, {2.96f, 0.19f, 0.22f}},
    {10, {2.83f, 0.58f, 0.70f}},
    {11, {-2.96f, -0.13f, 0.21f}},
    {12, {-2.89f, 0.45f, 0.53f}},
};
static const FillVertex SYRA_VERTICES[] = {
    {144, 144, 7, {-23.00f, -14.00f, -4.00f}},
    {106, 106, 4, {-30.00f, -44.00f, -6.00f}},
    {108, 108, 4, {-33.00f, -57.00f, -22.00f}},
    {145, 145, 7, {-18.00f, -17.00f, -21.00f}},
    {111, 111, 3, {-49.00f, -19.00f, 7.00f}},
    {5, 143, 8, {-3.00f, -20.00f, -55.00f}},
    {7, 141, 8, {-5.00f, -14.00f, -80.00f}},
};
static const uint8_t SYRA_CORNERS[] = {0, 1, 2, 0, 2, 3, 3, 2, 4, 3, 4, 5, 5, 4, 6};
static const FillVertex LOTD_VERTICES[] = {
    {184, 504, 10, {-127.00f, -128.00f, 794.00f}},
    {501, 501, 1, {-55.00f, 4.00f, 60.00f}},
    {188, 503, 10, {-89.00f, -201.00f, 743.00f}},
    {180, 503, 9, {-100.00f, -201.00f, 665.00f}},
    {37, 502, 1, {-55.00f, 12.00f, 38.00f}},
    {116, 503, 9, {-129.00f, -200.00f, 606.00f}},
    {500, 500, 1, {55.00f, 4.00f, 60.00f}},
    {201, 504, 12, {-44.00f, 0.00f, -125.00f}},
    {122, 503, 12, {-15.00f, 1.00f, -184.00f}},
    {41, 499, 1, {55.00f, 12.00f, 38.00f}},
};
static const uint8_t LOTD_CORNERS[] = {0, 1, 2, 2, 1, 3, 3, 1, 4, 3, 4, 5, 6, 7, 8, 6, 8, 9};
static const Fill FILLS[] = {
    {0xF1D019690BF30ACEu, 2, TUROK_VERTICES, COUNT(TUROK_VERTICES), TUROK_CORNERS, COUNT(TUROK_CORNERS), TUROK_SHIFTS, COUNT(TUROK_SHIFTS)},
    {0x7AECE18EE51101AAu, 3, SYRA_VERTICES, COUNT(SYRA_VERTICES), SYRA_CORNERS, COUNT(SYRA_CORNERS), nullptr, 0},
    {0x4D7ABF81926AF77Du, 8, LOTD_VERTICES, COUNT(LOTD_VERTICES), LOTD_CORNERS, COUNT(LOTD_CORNERS), nullptr, 0},
};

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
    const Fill *fill;     /* nullptr for a model that needs none */
    uint32_t *loaded;     /* with a fill: for each record, one more than the index of the vertex that loaded it, or 0 */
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
    free(m->loaded);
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
 * Appends one vertex.
 * @param m The collection.
 * @param vertex The vertex.
 * @return The vertex index, -1 when memory is gone or the model has too many vertices.
 */
static int32_t push_vertex(Mesh *m, const InstGlbVertex *vertex)
{
    if (m->vertex_count >= 65535u) return -1;
    if (m->vertex_count == m->vertex_capacity) {
        const size_t capacity = m->vertex_capacity ? 2 * m->vertex_capacity : 256;
        InstGlbVertex *grown = realloc(m->vertices, capacity * sizeof *grown);
        if (!grown) return -1;
        m->vertices = grown;
        m->vertex_capacity = capacity;
    }
    m->vertices[m->vertex_count] = *vertex;
    return (int32_t)m->vertex_count++;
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
    InstGlbVertex built = {0};
    InstGlbVertex *v = &built;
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
    return push_vertex(m, v);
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

/** The commands of one part while they run. */
typedef struct {
    const uint8_t *in;
    size_t bytes, at;
    const uint8_t *records;
    size_t record_count;
    uint32_t tex_w, tex_h, scale_s, scale_t, flags;
    int32_t slot[SLOTS]; /* the vertex each slot holds, -1 for none */
    uint16_t bone;
} Commands;

/** Refuses a command that cannot run. @return -1 with errno EILSEQ. */
static int unrunnable(void)
{
    errno = EILSEQ;
    return -1;
}

/** Reports that memory is gone. @return -1 with errno ENOMEM. */
static int no_memory(void)
{
    errno = ENOMEM;
    return -1;
}

/** Draws one or two triangles. @param m The collection. @param c The commands. @return 0, or -1 with errno set. */
static int draw_triangles(Mesh *m, Commands *c)
{
    for (int triangle = 0; triangle < 2; ++triangle) {
        if (triangle == 1 && !(c->at < c->bytes && (c->in[c->at] & 0x80))) break;
        if (c->at + 2 > c->bytes) return unrunnable();
        const uint32_t pair = (uint32_t)c->in[c->at] << 8 | c->in[c->at + 1];
        c->at += 2;
        const uint32_t corner[3] = {pair >> 10 & 31, pair >> 5 & 31, pair & 31};
        for (int k = 0; k < 3; ++k)
            if (c->slot[corner[k]] < 0) return unrunnable();
        for (int k = 0; k < 3; ++k)
            if (add_index(m, (uint32_t)c->slot[corner[k]])) return no_memory();
    }
    return 0;
}

/** Loads the next vertex records into slots. @param m The collection. @param c The commands. @return 0, or -1. */
static int load_vertices(Mesh *m, Commands *c)
{
    if (c->at + 2 > c->bytes) return unrunnable();
    const uint32_t pair = (uint32_t)c->in[c->at] << 8 | c->in[c->at + 1];
    c->at += 2;
    const uint32_t first = pair >> 5 & 31;
    uint32_t n = pair & 31;
    if (!n) n = 32;
    if (m->record + n > c->record_count) return unrunnable();
    for (uint32_t k = 0; k < n; ++k) {
        const int32_t index = add_vertex(m, c->records + (m->record + k) * RECORD_BYTES, c->bone, nullptr, c->tex_w,
                                         c->tex_h, c->scale_s, c->scale_t, c->flags);
        if (index < 0) return no_memory();
        if (m->baked) inst_model_baked_light(be32(m->baked + (m->record + k) * 4), m->vertices[index].baked);
        if (m->loaded) m->loaded[m->record + k] = (uint32_t)index + 1u;
        c->slot[(first + k) % SLOTS] = index;
    }
    m->record += n;
    return 0;
}

/** Selects the bone of the vertices that load next. @param m The collection. @param c The commands. @return 0, or -1. */
static int select_bone(Mesh *m, Commands *c)
{
    if (c->at + 2 > c->bytes) return unrunnable();
    c->bone = c->in[c->at + 1];
    if (c->bone + 1u > m->bones) m->bones = c->bone + 1u;
    c->at += 2;
    return 0;
}

/** Gives the vertex of a slot another texture point. @param m The collection. @param c The commands. @return 0, or -1. */
static int set_texture_point(Mesh *m, Commands *c)
{
    const uint8_t tag = c->in[c->at];
    if (c->at + 5 > c->bytes || c->slot[tag & 31] < 0) return unrunnable();
    const uint32_t value = be32(c->in + c->at + 1);
    const int16_t st[2] = {(int16_t)(value >> 16), (int16_t)(value & 0xFFFFu)};
    c->at += 5;
    /* G_MWO_POINT_ST writes the vertex after the RSP scaled it: the value is final s10.5 texels, so it takes the
     * tile size and not the gSPTexture scale again */
    const InstGlbVertex old = m->vertices[c->slot[tag & 31]];
    const int32_t index = add_vertex(m, (const uint8_t[RECORD_BYTES]){0}, old.joints[0], st, c->tex_w, c->tex_h, 65536u,
                                     65536u, c->flags);
    if (index < 0) return no_memory();
    InstGlbVertex *v = &m->vertices[index];
    const float uv[2] = {v->uv[0], v->uv[1]};
    *v = old;
    v->uv[0] = uv[0];
    v->uv[1] = uv[1];
    c->slot[tag & 31] = index;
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
    Commands c = {.in = in, .bytes = bytes, .records = records, .record_count = record_count, .tex_w = tex_w,
                  .tex_h = tex_h, .scale_s = scale_s, .scale_t = scale_t, .flags = flags};
    for (int i = 0; i < SLOTS; ++i) c.slot[i] = -1;
    while (c.at < bytes && in[c.at] != 0) {
        const uint8_t tag = in[c.at];
        int failed;
        if (tag & 0x80) {
            failed = draw_triangles(m, &c);
        } else {
            switch (tag & 0x60u) {
            case 0x20: failed = load_vertices(m, &c); break;
            case 0x40: failed = select_bone(m, &c); break;
            case 0x60: failed = set_texture_point(m, &c); break;
            default: failed = unrunnable(); break;
            }
        }
        if (failed) return -1;
    }
    return 0;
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
    const bool untimed = count > 1 && !shape->frame_ticks;
    if (count > VARIATIONS_MAX || untimed) goto done;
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
 * Finds the fill of a model.
 * @param records The vertex records.
 * @param record_count Their count.
 * @return The fill, or nullptr for a model that has none.
 */
static const Fill *fill_of(const uint8_t *records, size_t record_count)
{
    const uint64_t hash = Com_Fnv64Bytes(COM_FNV64_OFFSET, records, record_count * RECORD_BYTES);
    for (size_t i = 0; i < COUNT(FILLS); ++i)
        if (FILLS[i].records == hash) return &FILLS[i];
    return nullptr;
}

/**
 * Appends the triangles of the model's fill to the part being built, each wound both ways, since a web is seen from both sides
 * and the part it joins is not.
 * @param m The collection.
 * @param record_count The count of the model's vertex records.
 * @return 0 on success, -1 with errno EILSEQ for a record no part loaded and ENOMEM when memory is gone.
 */
static int add_fill(Mesh *m, size_t record_count)
{
    const Fill *fill = m->fill;
    const uint32_t first = (uint32_t)m->vertex_count;
    for (size_t i = 0; i < fill->vertex_count; ++i) {
        const FillVertex *add = &fill->vertices[i];
        const bool known = add->record < record_count && add->texel < record_count;
        if (!known || !m->loaded[add->record] || !m->loaded[add->texel]) {
            errno = EILSEQ;
            return -1;
        }
        InstGlbVertex v = m->vertices[m->loaded[add->record] - 1u];
        memcpy(v.uv, m->vertices[m->loaded[add->texel] - 1u].uv, sizeof v.uv);
        memcpy(v.position, add->position, sizeof v.position);
        v.joints[0] = add->bone;
        if (push_vertex(m, &v) < 0) goto nomem;
    }
    for (size_t i = 0; i < fill->corner_count; ++i)
        if (add_index(m, first + fill->corners[i])) goto nomem;
    for (size_t i = fill->corner_count; i-- > 0;)
        if (add_index(m, first + fill->corners[i])) goto nomem;
    return 0;
nomem:
    errno = ENOMEM;
    return -1;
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
 * @param number The number of the part pack.
 * @return 0 on success, -1 with errno set, EILSEQ for a material with a flag of INST_MODEL_FLAGS_UNSUPPORTED.
 */
static int add_part(Mesh *m, const uint8_t *world, size_t size, const uint8_t *material, const uint8_t *commands,
                    size_t commands_size, const uint8_t *records, size_t record_count, size_t number)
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
                           .alpha_cutoff = 0.5f, .double_sided = (flags & INST_MODEL_FLAG_TWO_SIDED) != 0};
    memcpy(a->prim, material + 12, sizeof a->prim);
    memcpy(a->env, material + 16, sizeof a->env);
    inst_uv_wrap(flags, &a->wrap_s, &a->wrap_t);
    if (flags & FLAG_TRANSLUCENT) {
        a->alpha = INST_GLB_BLEND;
        a->blend_mode = 1; /* R_BLEND_ALPHA */
    } else if (flags & FLAG_CUTOUT) {
        a->alpha = INST_GLB_MASK; /* the cartridge draws it as TEX_EDGE */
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
    if (m->fill && m->fill->part == number && add_fill(m, record_count)) return -1;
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

/** True when a variant of an object entry is a packed stream, which it then names. */
static bool packed_stream(const uint8_t *entry, size_t entry_size, size_t variant, const uint8_t **stream,
                          size_t *stream_size)
{
    const uint8_t *resource;
    size_t resource_size;
    if (inst_world_pack_section(entry, entry_size, 1, &resource, &resource_size) ||
        inst_world_pack_section(resource, resource_size, variant, stream, stream_size))
        return false;
    return *stream_size >= 4 && !memcmp(*stream, "RNC", 3);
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
    const uint8_t *stream;
    size_t stream_size;
    *owned = nullptr;
    if (!packed_stream(entry, entry_size, variant, &stream, &stream_size)) {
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
    const bool shaped = count == 3 || count == 4 || count == 6;
    if (!shaped || inst_world_pack_section(*pack, *pack_size, 2, &parts, &parts_size)) {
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

/** The sections of a model pack that the parts are decoded from. */
typedef struct {
    const uint8_t *records, *parts;
    size_t record_count, parts_size, parts_n;
} Geometry;

/** Finds the vertex records and the parts of a model pack. */
static bool model_geometry(const uint8_t *pack, size_t pack_size, Geometry *g)
{
    const uint8_t *vertex_section;
    size_t vertex_bytes;
    if (inst_world_pack_section(pack, pack_size, 0, &vertex_section, &vertex_bytes) || vertex_bytes < VERTEX_HEADER ||
        inst_world_pack_section(pack, pack_size, 2, &g->parts, &g->parts_size))
        return false;
    g->parts_n = inst_world_pack_count(g->parts, g->parts_size);
    g->record_count = (vertex_bytes - VERTEX_HEADER) / RECORD_BYTES;
    g->records = vertex_section + VERTEX_HEADER;
    return true;
}

/**
 * Takes the baked light and the fill of a model and makes room for its parts.
 * @return 0 on success, -1 with errno set.
 */
static int mesh_prepare(Mesh *m, const uint8_t *pack, size_t pack_size, const Geometry *g)
{
    /* section 1: a stride and a count word, then one packed colour for each vertex record. A count of zero is no light. */
    const uint8_t *baked;
    size_t baked_bytes;
    if (inst_world_pack_section(pack, pack_size, 1, &baked, &baked_bytes) || baked_bytes < BAKED_HEADER) return -1;
    if (be32(baked + 4)) {
        if ((baked_bytes - BAKED_HEADER) / 4 < g->record_count) return -1;
        m->baked = baked + BAKED_HEADER;
    }
    m->fill = fill_of(g->records, g->record_count);
    if (m->fill) {
        m->loaded = calloc(g->record_count, sizeof *m->loaded);
        if (!m->loaded) return no_memory();
    }
    m->parts = calloc(g->parts_n ? g->parts_n : 1, sizeof *m->parts);
    m->materials = calloc(g->parts_n ? g->parts_n : 1, sizeof *m->materials);
    m->part_total = (uint32_t)g->parts_n;
    if (!m->parts || !m->materials || !g->parts_n) {
        errno = g->parts_n ? ENOMEM : ENOENT;
        return -1;
    }
    return 0;
}

/** Finds the material and the commands of one part pack. */
static bool part_sections(const Geometry *g, size_t i, const uint8_t **material, const uint8_t **commands,
                          size_t *commands_size)
{
    const uint8_t *part;
    size_t part_size, material_size;
    if (inst_world_pack_section(g->parts, g->parts_size, i, &part, &part_size) ||
        inst_world_pack_section(part, part_size, 0, material, &material_size) || material_size != MATERIAL_BYTES)
        return false;
    return !inst_world_pack_section(part, part_size, 1, commands, commands_size);
}

/** Decodes every part of a model. @return 0 on success, -1 with errno set. */
static int add_parts(Mesh *m, const uint8_t *world, size_t size, const Geometry *g)
{
    for (size_t i = 0; i < g->parts_n; ++i) {
        const uint8_t *material, *commands;
        size_t commands_size;
        if (!part_sections(g, i, &material, &commands, &commands_size)) return unrunnable();
        if (add_part(m, world, size, material, commands, commands_size, g->records, g->record_count, i)) return -1;
    }
    return 0;
}

bool inst_model_bone_shift(uint64_t records, uint32_t bone, float delta[3])
{
    for (size_t i = 0; i < COUNT(FILLS); ++i)
        for (size_t s = 0; FILLS[i].records == records && s < FILLS[i].shift_count; ++s)
            if (FILLS[i].shifts[s].bone == bone) {
                memcpy(delta, FILLS[i].shifts[s].delta, sizeof FILLS[i].shifts[s].delta);
                return true;
            }
    return false;
}

/** Moves the vertices of the bones the fill shifts. */
static void shift_bones(Mesh *m)
{
    float delta[3];
    for (size_t i = 0; m->fill && i < m->vertex_count; ++i)
        if (inst_model_bone_shift(m->fill->records, m->vertices[i].joints[0], delta))
            for (int k = 0; k < 3; ++k) m->vertices[i].position[k] += delta[k];
}

/** Raises the bone count to the one a six section model pack states. */
static void count_posed_bones(Mesh *m, const uint8_t *pack, size_t pack_size)
{
    if (inst_world_pack_count(pack, pack_size) != 6) return;
    const uint8_t *bones;
    size_t bones_size;
    if (inst_world_pack_section(pack, pack_size, 5, &bones, &bones_size) || bones_size < 8) return;
    const uint32_t stated = be32(bones + 4);
    if (stated > m->bones && stated <= 256) m->bones = stated;
}

/** Builds the GLB file of a decoded model. @return 0 on success, -1 with errno set. */
static int write_glb(const Mesh *m, uint8_t **glb, size_t *glb_size)
{
    float (*bind)[16] = nullptr;
    if (m->bones) {
        bind = calloc(m->bones, sizeof *bind);
        if (!bind) return no_memory();
        /* the game poses raw vertex positions by each bone's matrix, so the bind pose is the identity */
        for (uint32_t b = 0; b < m->bones; ++b) bind[b][0] = bind[b][5] = bind[b][10] = bind[b][15] = 1.0f;
    }
    const InstGlbModel model = {.vertices = m->vertices, .vertex_count = (uint32_t)m->vertex_count, .indices = m->indices,
                                .index_count = (uint32_t)m->index_count, .parts = m->parts, .part_count = m->part_count,
                                .materials = m->materials, .material_count = m->part_count,
                                .bind = (const float (*)[16])bind, .bone_count = m->bones};
    const int result = inst_glb_build(&model, glb, glb_size) ? -1 : 0;
    free(bind);
    return result;
}

int inst_model_build_variant(const uint8_t *world, size_t size, size_t object, size_t variant, uint8_t **glb,
                             size_t *glb_size)
{
    uint8_t *entry_owned = nullptr, *pack_owned = nullptr;
    const uint8_t *entry, *pack;
    size_t entry_size, pack_size;
    Geometry g;
    Mesh m = {0};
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
    if (!model_geometry(pack, pack_size, &g)) goto done;
    if (mesh_prepare(&m, pack, pack_size, &g)) goto done;
    if (add_parts(&m, world, size, &g)) goto done;
    shift_bones(&m);
    count_posed_bones(&m, pack, pack_size);
    if (write_glb(&m, glb, glb_size)) goto done;
    result = 0;
done:
    mesh_free(&m);
    free(pack_owned);
    free(entry_owned);
    return result;
}

int inst_model_build(const uint8_t *world, size_t size, size_t object, uint8_t **glb, size_t *glb_size)
{
    return inst_model_build_variant(world, size, object, 0u, glb, glb_size);
}
