/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The GLB writer of inst_glb.h. */
#include "packaging/native/inst_glb.h"

#include <errno.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/** A growing JSON text. */
typedef struct {
    char *text;
    size_t size, capacity;
} Text;

/** A growing binary buffer. */
typedef struct {
    uint8_t *bytes;
    size_t size, capacity;
} Blob;

/**
 * Appends formatted text.
 * @param t The text.
 * @param format A printf format.
 * @return 0 on success, -1 when memory is gone.
 */
static int put(Text *t, const char *format, ...)
{
    char piece[512];
    va_list args;
    va_start(args, format);
    const int n = vsnprintf(piece, sizeof piece, format, args);
    va_end(args);
    if (n < 0 || (size_t)n >= sizeof piece) return -1;
    if (t->size + (size_t)n + 1 > t->capacity) {
        size_t capacity = t->capacity ? 2 * t->capacity : 4096;
        while (capacity < t->size + (size_t)n + 1) capacity *= 2;
        char *grown = realloc(t->text, capacity);
        if (!grown) return -1;
        t->text = grown;
        t->capacity = capacity;
    }
    memcpy(t->text + t->size, piece, (size_t)n + 1);
    t->size += (size_t)n;
    return 0;
}

/**
 * Appends a float as a JSON number whatever the C locale says.
 * @param t The text.
 * @param value The value, finite.
 * @return 0 on success, -1 for a value that is not finite or when memory is gone.
 */
static int put_float(Text *t, float value)
{
    char number[48];
    if (!isfinite(value) || snprintf(number, sizeof number, "%.9g", (double)value) < 0) return -1;
    for (char *c = number; *c; ++c)
        if (*c == ',') *c = '.';
    return put(t, "%s", number);
}

/**
 * Appends bytes to the binary buffer.
 * @param b The buffer.
 * @param data The bytes.
 * @param size Their length.
 * @return 0 on success, -1 when memory is gone.
 */
static int blob_add(Blob *b, const void *data, size_t size)
{
    if (b->size + size > b->capacity) {
        size_t capacity = b->capacity ? 2 * b->capacity : 4096;
        while (capacity < b->size + size) capacity *= 2;
        uint8_t *grown = realloc(b->bytes, capacity);
        if (!grown) return -1;
        b->bytes = grown;
        b->capacity = capacity;
    }
    if (size) memcpy(b->bytes + b->size, data, size);
    b->size += size;
    return 0;
}

/**
 * Pads the binary buffer with zeros to a multiple of four.
 * @param b The buffer.
 * @return 0 on success, -1 when memory is gone.
 */
static int blob_align(Blob *b)
{
    static const uint8_t zeros[4] = {0};
    return blob_add(b, zeros, (4 - b->size % 4) % 4);
}

/**
 * Stores a little endian word.
 * @param p Four writable bytes.
 * @param v The word.
 */
static void le32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

/**
 * Checks the images of a material: paths that end inside their room, need no JSON escape and are not empty, and a time
 * for each when there is more than one.
 * @param a The material.
 * @return True when they can be written.
 */
static bool images_ok(const InstGlbMaterial *a)
{
    bool ok = !a->image_count || (a->images && (a->image_count == 1 || a->frame_ticks));
    for (uint32_t k = 0; ok && k < a->image_count; ++k) {
        ok = a->images[k][0] && memchr(a->images[k], 0, sizeof a->images[k]) && !strpbrk(a->images[k], "\"\\");
        for (const char *c = a->images[k]; ok && *c; ++c) ok = (unsigned char)*c >= 0x20;
    }
    return ok;
}

/**
 * Checks that a model holds together before anything is written.
 * @param m The model.
 * @return 0 when it does, -1 with errno EINVAL otherwise.
 */
static int check(const InstGlbModel *m)
{
    bool ok = m && m->vertices && m->vertex_count && m->vertex_count <= 65535u && m->indices && m->index_count &&
              m->index_count % 3 == 0 && m->parts && m->part_count && m->materials && m->material_count &&
              (!m->bone_count || m->bind) && (!m->event_count || m->events);
    for (uint32_t i = 0; ok && i < m->index_count; ++i) ok = m->indices[i] < m->vertex_count;
    for (uint32_t i = 0; ok && i < m->part_count; ++i) {
        const InstGlbPart *p = &m->parts[i];
        ok = p->index_count && p->index_count % 3 == 0 && p->first_index <= m->index_count &&
             p->index_count <= m->index_count - p->first_index && p->material < m->material_count &&
             (!m->bone_count || p->bone < m->bone_count);
    }
    for (uint32_t i = 0; ok && i < m->material_count; ++i) {
        const InstGlbMaterial *a = &m->materials[i];
        ok = images_ok(a) && a->alpha <= INST_GLB_BLEND && (a->alpha != INST_GLB_MASK || isfinite(a->alpha_cutoff)) &&
             (a->wrap_s == INST_GLB_REPEAT || a->wrap_s == INST_GLB_CLAMP || a->wrap_s == INST_GLB_MIRROR) &&
             (a->wrap_t == INST_GLB_REPEAT || a->wrap_t == INST_GLB_CLAMP || a->wrap_t == INST_GLB_MIRROR) &&
             (a->filter == INST_GLB_NEAREST || a->filter == INST_GLB_LINEAR);
    }
    for (uint32_t i = 0; ok && i < m->vertex_count; ++i) {
        const InstGlbVertex *v = &m->vertices[i];
        for (int k = 0; k < 3; ++k)
            ok = ok && isfinite(v->position[k]) && isfinite(v->normal[k]);
        for (int k = 0; k < 4; ++k) ok = ok && isfinite(v->baked[k]);
        ok = ok && isfinite(v->uv[0]) && isfinite(v->uv[1]);
        for (int k = 0; m->bone_count && k < 4; ++k) ok = ok && v->joints[k] < m->bone_count && isfinite(v->weights[k]);
    }
    for (uint32_t i = 0; ok && i < m->bone_count; ++i)
        for (int k = 0; k < 16; ++k) ok = ok && isfinite(m->bind[i][k]);
    for (uint32_t i = 0; ok && i < m->event_count; ++i) ok = isfinite(m->events[i].gain);
    if (ok) return 0;
    errno = EINVAL;
    return -1;
}

/**
 * Appends the attribute and index data and records where each piece went.
 * @param m The model.
 * @param bin The binary buffer.
 * @param views Receives the byte offset and length of each buffer view, in order position, normal, uv, color, joints,
 *              weights, indices, inverse bind, baked light. Pieces a model lacks have length 0.
 * @return 0 on success, -1 when memory is gone.
 */
static int fill(const InstGlbModel *m, Blob *bin, size_t views[9][2])
{
    float *f = malloc((size_t)m->vertex_count * 4 * sizeof *f);
    uint16_t *j = malloc((size_t)m->vertex_count * 4 * sizeof *j);
    uint8_t *c = malloc((size_t)m->vertex_count * 4);
    int bad = !f || !j || !c;
    for (int piece = 0; !bad && piece < 6; ++piece) {
        if ((piece == 4 || piece == 5) && !m->bone_count) continue;
        size_t bytes = 0;
        const void *data = f;
        for (uint32_t i = 0; i < m->vertex_count; ++i) {
            const InstGlbVertex *v = &m->vertices[i];
            switch (piece) {
            case 0: memcpy(f + 3 * i, v->position, 12); bytes = 12; break;
            case 1: memcpy(f + 3 * i, v->normal, 12); bytes = 12; break;
            case 2: memcpy(f + 2 * i, v->uv, 8); bytes = 8; break;
            case 3: memcpy(c + 4 * i, v->color, 4); data = c; bytes = 4; break;
            case 4: memcpy(j + 4 * i, v->joints, 8); data = j; bytes = 8; break;
            default: memcpy(f + 4 * i, v->weights, 16); bytes = 16; break;
            }
        }
        views[piece][0] = bin->size;
        views[piece][1] = bytes * m->vertex_count;
        bad = blob_add(bin, data, bytes * m->vertex_count) || blob_align(bin);
    }
    free(f);
    free(j);
    free(c);
    if (bad) return -1;
    views[6][0] = bin->size;
    views[6][1] = (size_t)m->index_count * 2;
    if (blob_add(bin, m->indices, views[6][1]) || blob_align(bin)) return -1;
    if (m->bone_count) {
        views[7][0] = bin->size;
        views[7][1] = (size_t)m->bone_count * 64;
        if (blob_add(bin, m->bind, views[7][1])) return -1;
    }
    views[8][0] = bin->size;
    views[8][1] = (size_t)m->vertex_count * sizeof m->vertices[0].baked;
    for (uint32_t i = 0; i < m->vertex_count; ++i)
        if (blob_add(bin, m->vertices[i].baked, sizeof m->vertices[i].baked)) return -1;
    return 0;
}

/**
 * Writes the JSON chunk text of a model.
 * @param m The model.
 * @param views The buffer view table of fill.
 * @param total The binary buffer's length.
 * @param t Receives the JSON.
 * @return 0 on success, -1 when memory is gone or a value is not finite.
 */
static int describe(const InstGlbModel *m, size_t views[9][2], size_t total, Text *t)
{
    float lo[3] = {INFINITY, INFINITY, INFINITY}, hi[3] = {-INFINITY, -INFINITY, -INFINITY};
    for (uint32_t i = 0; i < m->vertex_count; ++i)
        for (int k = 0; k < 3; ++k) {
            if (m->vertices[i].position[k] < lo[k]) lo[k] = m->vertices[i].position[k];
            if (m->vertices[i].position[k] > hi[k]) hi[k] = m->vertices[i].position[k];
        }
    const bool skin = m->bone_count != 0;
    int bad = put(t, "{\"asset\":{\"version\":\"2.0\",\"generator\":\"MoTech importer\"},\"scene\":0,\"scenes\":[{\"nodes\":[0");
    for (uint32_t b = 0; !bad && b < m->bone_count; ++b) bad = put(t, ",%u", b + 1);
    bad = bad || put(t, "]}],\"nodes\":[{\"name\":\"mesh\",\"mesh\":0%s}", skin ? ",\"skin\":0" : "");
    for (uint32_t b = 0; !bad && b < m->bone_count; ++b) bad = put(t, ",{\"name\":\"bone%u\"}", b);
    /* the accessors: 0 to 3 attributes, 4 and 5 joints and weights, then one per part, then the inverse bind, then the
     * baked light */
    const uint32_t attributes = skin ? 6u : 4u;
    const uint32_t baked_accessor = attributes + m->part_count + (skin ? 1u : 0u);
    const uint32_t baked_view = attributes + (skin ? 2u : 1u);
    bad = bad || put(t, "],\"meshes\":[{\"primitives\":[");
    for (uint32_t i = 0; !bad && i < m->part_count; ++i) {
        bad = put(t, "%s{\"attributes\":{\"POSITION\":0,\"NORMAL\":1,\"TEXCOORD_0\":2,\"COLOR_0\":3", i ? "," : "");
        if (skin) bad = bad || put(t, ",\"JOINTS_0\":4,\"WEIGHTS_0\":5");
        bad = bad || put(t, ",\"_BAKED_LIGHT\":%u", baked_accessor);
        bad = bad || put(t, "},\"indices\":%u,\"material\":%u,\"mode\":4,\"extras\":{\"bone\":%u,\"flags\":%u,\"mode\":%u}}",
                         attributes + i, m->parts[i].material, m->parts[i].bone, m->parts[i].flags, m->parts[i].mode);
    }
    bad = bad || put(t, "]}]");
    if (skin) {
        bad = bad || put(t, ",\"skins\":[{\"inverseBindMatrices\":%u,\"joints\":[", attributes + m->part_count);
        for (uint32_t b = 0; !bad && b < m->bone_count; ++b) bad = put(t, "%s%u", b ? "," : "", b + 1);
        bad = bad || put(t, "]}]");
    }
    bad = bad || put(t, ",\"materials\":[");
    uint32_t textures = 0;
    for (uint32_t i = 0; !bad && i < m->material_count; ++i) {
        const InstGlbMaterial *a = &m->materials[i];
        static const char *const mode[] = {"OPAQUE", "MASK", "BLEND"};
        bad = put(t, "%s{\"pbrMetallicRoughness\":{", i ? "," : "");
        if (a->image_count) bad = bad || put(t, "\"baseColorTexture\":{\"index\":%u},", textures++);
        bad = bad || put(t, "\"metallicFactor\":0,\"roughnessFactor\":1},\"alphaMode\":\"%s\"", mode[a->alpha]);
        if (a->alpha == INST_GLB_MASK) {
            bad = bad || put(t, ",\"alphaCutoff\":") || put_float(t, a->alpha_cutoff);
        }
        bad = bad || put(t, ",\"doubleSided\":%s,\"extras\":{\"blend_mode\":%u", a->double_sided ? "true" : "false",
                         a->blend_mode);
        bad = bad || put(t, ",\"prim\":[%u,%u,%u,%u],\"env\":[%u,%u,%u,%u]", a->prim[0], a->prim[1], a->prim[2],
                         a->prim[3], a->env[0], a->env[1], a->env[2], a->env[3]);
        if (a->image_count) bad = bad || put(t, ",\"frame_ticks\":%u,\"variations\":[", a->frame_ticks);
        for (uint32_t k = 0; !bad && k < a->image_count; ++k) bad = put(t, "%s\"%s\"", k ? "," : "", a->images[k]);
        bad = bad || put(t, "%s}}", a->image_count ? "]" : "");
    }
    bad = bad || put(t, "]");
    if (textures) {
        bad = bad || put(t, ",\"textures\":[");
        for (uint32_t i = 0, k = 0; !bad && i < m->material_count; ++i)
            if (m->materials[i].image_count) {
                bad = put(t, "%s{\"sampler\":%u,\"source\":%u}", k ? "," : "", i, k);
                ++k;
            }
        bad = bad || put(t, "],\"images\":[");
        for (uint32_t i = 0, k = 0; !bad && i < m->material_count; ++i)
            if (m->materials[i].image_count) bad = put(t, "%s{\"uri\":\"%s\"}", k++ ? "," : "", m->materials[i].images[0]);
        bad = bad || put(t, "]");
    }
    bad = bad || put(t, ",\"samplers\":[");
    for (uint32_t i = 0; !bad && i < m->material_count; ++i) {
        const InstGlbMaterial *a = &m->materials[i];
        bad = put(t, "%s{\"wrapS\":%u,\"wrapT\":%u,\"magFilter\":%u,\"minFilter\":%u}", i ? "," : "", a->wrap_s,
                  a->wrap_t, a->filter, a->filter);
    }
    bad = bad || put(t, "]");
    static const char *const kind[4] = {"VEC3", "VEC3", "VEC2", "VEC4"};
    static const unsigned component[6] = {5126, 5126, 5126, 5121, 5123, 5126};
    static const char *const joint_kind[2] = {"VEC4", "VEC4"};
    bad = bad || put(t, ",\"accessors\":[");
    for (uint32_t a = 0; !bad && a < attributes; ++a) {
        const char *type = a < 4 ? kind[a] : joint_kind[a - 4];
        bad = put(t, "%s{\"bufferView\":%u,\"componentType\":%u,\"count\":%u,\"type\":\"%s\"", a ? "," : "", a, component[a],
                  m->vertex_count, type);
        if (a == 3) bad = bad || put(t, ",\"normalized\":true");
        if (a == 0) {
            bad = bad || put(t, ",\"min\":[") || put_float(t, lo[0]) || put(t, ",") || put_float(t, lo[1]) ||
                  put(t, ",") || put_float(t, lo[2]) || put(t, "],\"max\":[") || put_float(t, hi[0]) || put(t, ",") ||
                  put_float(t, hi[1]) || put(t, ",") || put_float(t, hi[2]) || put(t, "]");
        }
        bad = bad || put(t, "}");
    }
    for (uint32_t i = 0; !bad && i < m->part_count; ++i)
        bad = put(t, ",{\"bufferView\":%u,\"byteOffset\":%zu,\"componentType\":5123,\"count\":%u,\"type\":\"SCALAR\"}",
                  attributes, (size_t)m->parts[i].first_index * 2, m->parts[i].index_count);
    if (skin) bad = bad || put(t, ",{\"bufferView\":%u,\"componentType\":5126,\"count\":%u,\"type\":\"MAT4\"}", attributes + 1, m->bone_count);
    bad = bad || put(t, ",{\"bufferView\":%u,\"componentType\":5126,\"count\":%u,\"type\":\"VEC4\"}", baked_view, m->vertex_count);
    bad = bad || put(t, "],\"bufferViews\":[");
    for (uint32_t a = 0; !bad && a < attributes; ++a)
        bad = put(t, "%s{\"buffer\":0,\"byteOffset\":%zu,\"byteLength\":%zu,\"target\":34962}", a ? "," : "", views[a][0],
                  views[a][1]);
    bad = bad || put(t, ",{\"buffer\":0,\"byteOffset\":%zu,\"byteLength\":%zu,\"target\":34963}", views[6][0], views[6][1]);
    if (skin) bad = bad || put(t, ",{\"buffer\":0,\"byteOffset\":%zu,\"byteLength\":%zu}", views[7][0], views[7][1]);
    bad = bad || put(t, ",{\"buffer\":0,\"byteOffset\":%zu,\"byteLength\":%zu,\"target\":34962}", views[8][0], views[8][1]);
    bad = bad || put(t, "],\"buffers\":[{\"byteLength\":%zu}],\"extras\":{\"events\":[", total);
    for (uint32_t i = 0; !bad && i < m->event_count; ++i) {
        bad = put(t, "%s{\"clip\":%u,\"frame\":%u,\"cue\":%u,\"gain\":", i ? "," : "", m->events[i].clip,
                  m->events[i].frame, m->events[i].cue);
        bad = bad || put_float(t, m->events[i].gain) || put(t, "}");
    }
    return bad || put(t, "]}}");
}

/**
 * Builds the GLB file of a model.
 * @param m The model, checked before anything is written.
 * @param out Receives a malloc'd file, freed by the caller.
 * @param size Receives its length.
 * @return 0 on success, -1 with errno EINVAL for a model that does not hold together, ENOMEM when memory is gone.
 */
int inst_glb_build(const InstGlbModel *m, uint8_t **out, size_t *size)
{
    Blob bin = {0};
    Text json = {0};
    size_t views[9][2] = {{0}};
    int result = -1;
    if (!out || !size) {
        errno = EINVAL;
        return -1;
    }
    if (check(m)) return -1;
    *out = nullptr;
    if (fill(m, &bin, views) || describe(m, views, bin.size, &json)) {
        errno = ENOMEM;
        goto done;
    }
    while (json.size % 4)
        if (put(&json, " ")) {
            errno = ENOMEM;
            goto done;
        }
    const size_t total = 12 + 8 + json.size + 8 + bin.size;
    uint8_t *file = malloc(total);
    if (!file || total > 0xFFFFFFFFu) {
        free(file);
        errno = ENOMEM;
        goto done;
    }
    le32(file, 0x46546C67u);
    le32(file + 4, 2);
    le32(file + 8, (uint32_t)total);
    le32(file + 12, (uint32_t)json.size);
    le32(file + 16, 0x4E4F534Au);
    memcpy(file + 20, json.text, json.size);
    le32(file + 20 + json.size, (uint32_t)bin.size);
    le32(file + 24 + json.size, 0x004E4942u);
    memcpy(file + 28 + json.size, bin.bytes, bin.size);
    *out = file;
    *size = total;
    result = 0;
done:
    free(bin.bytes);
    free(json.text);
    return result;
}
