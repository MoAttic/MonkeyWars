/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The GLB writer of inst_glb.h. */
#include "packaging/native/inst_glb.h"

#include <errno.h>
#include <math.h>
#include <stdarg.h>
#include <stddef.h>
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
[[gnu::format(printf, 2, 3)]] static int put(Text *t, const char *format, ...)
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
 * Checks that numbers are finite.
 * @param values The numbers.
 * @param count How many.
 * @return True when each is.
 */
static bool all_finite(const float *values, size_t count)
{
    for (size_t i = 0; i < count; ++i)
        if (!isfinite(values[i])) return false;
    return true;
}

/**
 * Checks one image path: it ends inside its room, needs no JSON escape and is not empty.
 * @param image The path, INST_GLB_IMAGE_BYTES of room.
 * @return True when it can be written.
 */
static bool image_ok(const char *image)
{
    if (!image[0] || !memchr(image, 0, INST_GLB_IMAGE_BYTES) || strpbrk(image, "\"\\")) return false;
    for (const char *c = image; *c; ++c)
        if ((unsigned char)*c < 0x20) return false;
    return true;
}

/**
 * Checks the images of a material: paths that can be written, and a time for each when there is more than one.
 * @param a The material.
 * @return True when they can be written.
 */
static bool images_ok(const InstGlbMaterial *a)
{
    if (!a->image_count) return true;
    if (!a->images) return false;
    if (a->image_count > 1 && !a->frame_ticks) return false;
    for (uint32_t k = 0; k < a->image_count; ++k)
        if (!image_ok(a->images[k])) return false;
    return true;
}

/**
 * Checks that a model has every array it counts.
 * @param m The model.
 * @return True when it does.
 */
static bool arrays_ok(const InstGlbModel *m)
{
    if (!m) return false;
    if (!m->vertices || !m->vertex_count || m->vertex_count > 65535u) return false;
    if (!m->indices || !m->index_count || m->index_count % 3) return false;
    if (!m->parts || !m->part_count) return false;
    if (!m->materials || !m->material_count) return false;
    if (m->bone_count && !m->bind) return false;
    return !m->event_count || m->events;
}

/**
 * Checks one part: whole triangles inside the index list, and a material and a bone that are there.
 * @param m The model.
 * @param p The part.
 * @return True when it holds.
 */
static bool part_ok(const InstGlbModel *m, const InstGlbPart *p)
{
    if (!p->index_count || p->index_count % 3) return false;
    if (p->first_index > m->index_count || p->index_count > m->index_count - p->first_index) return false;
    if (p->material >= m->material_count) return false;
    return !m->bone_count || p->bone < m->bone_count;
}

/**
 * Checks a texture wrap mode.
 * @param wrap The mode.
 * @return True for one of the three modes.
 */
static bool wrap_ok(uint32_t wrap)
{
    return wrap == INST_GLB_REPEAT || wrap == INST_GLB_CLAMP || wrap == INST_GLB_MIRROR;
}

/**
 * Checks one material.
 * @param a The material.
 * @return True when it can be written.
 */
static bool material_ok(const InstGlbMaterial *a)
{
    if (!images_ok(a) || a->alpha > INST_GLB_BLEND) return false;
    if (a->alpha == INST_GLB_MASK && !isfinite(a->alpha_cutoff)) return false;
    if (!wrap_ok(a->wrap_s) || !wrap_ok(a->wrap_t)) return false;
    return a->filter == INST_GLB_NEAREST || a->filter == INST_GLB_LINEAR;
}

/**
 * Checks one vertex: finite numbers, and joints that are there when the model has bones.
 * @param m The model.
 * @param v The vertex.
 * @return True when it holds.
 */
static bool vertex_ok(const InstGlbModel *m, const InstGlbVertex *v)
{
    if (!all_finite(v->position, 3) || !all_finite(v->normal, 3)) return false;
    if (!all_finite(v->baked, 4) || !all_finite(v->uv, 2)) return false;
    if (!m->bone_count) return true;
    for (int k = 0; k < 4; ++k)
        if (v->joints[k] >= m->bone_count) return false;
    return all_finite(v->weights, 4);
}

/**
 * Checks every element of a model whose arrays are there.
 * @param m The model.
 * @return True when each holds.
 */
static bool elements_ok(const InstGlbModel *m)
{
    for (uint32_t i = 0; i < m->index_count; ++i)
        if (m->indices[i] >= m->vertex_count) return false;
    for (uint32_t i = 0; i < m->part_count; ++i)
        if (!part_ok(m, &m->parts[i])) return false;
    for (uint32_t i = 0; i < m->material_count; ++i)
        if (!material_ok(&m->materials[i])) return false;
    for (uint32_t i = 0; i < m->vertex_count; ++i)
        if (!vertex_ok(m, &m->vertices[i])) return false;
    for (uint32_t i = 0; i < m->bone_count; ++i)
        if (!all_finite(m->bind[i], 16)) return false;
    for (uint32_t i = 0; i < m->event_count; ++i)
        if (!isfinite(m->events[i].gain)) return false;
    return true;
}

/**
 * Checks that a model holds together before anything is written.
 * @param m The model.
 * @return 0 when it does, -1 with errno EINVAL otherwise.
 */
static int check(const InstGlbModel *m)
{
    if (arrays_ok(m) && elements_ok(m)) return 0;
    errno = EINVAL;
    return -1;
}

/** The buffer views, in the order the binary buffer holds them. A model with no bones has no joints, weights and bind. */
enum { VIEW_POSITION, VIEW_NORMAL, VIEW_UV, VIEW_COLOR, VIEW_JOINTS, VIEW_WEIGHTS, VIEW_INDICES, VIEW_BIND, VIEW_BAKED, VIEWS };

/** The place of one buffer view, of length 0 for a piece the model lacks. */
typedef struct {
    size_t at, size;
} View;

/** The place and the size of one attribute in a vertex. */
typedef struct {
    size_t offset, size;
} Field;

/**
 * Appends one attribute of every vertex and records its view.
 * @param m The model.
 * @param field The attribute.
 * @param bin The binary buffer.
 * @param view Receives the view.
 * @return 0 on success, -1 when memory is gone.
 */
static int fill_attribute(const InstGlbModel *m, const Field *field, Blob *bin, View *view)
{
    *view = (View){bin->size, field->size * m->vertex_count};
    for (uint32_t i = 0; i < m->vertex_count; ++i)
        if (blob_add(bin, (const uint8_t *)&m->vertices[i] + field->offset, field->size)) return -1;
    return blob_align(bin);
}

/**
 * Appends the attribute and index data and records where each piece went.
 * @param m The model.
 * @param bin The binary buffer.
 * @param views Receives each buffer view.
 * @return 0 on success, -1 when memory is gone.
 */
static int fill(const InstGlbModel *m, Blob *bin, View views[VIEWS])
{
    static const Field fields[VIEW_INDICES] = {
        [VIEW_POSITION] = {offsetof(InstGlbVertex, position), sizeof m->vertices->position},
        [VIEW_NORMAL] = {offsetof(InstGlbVertex, normal), sizeof m->vertices->normal},
        [VIEW_UV] = {offsetof(InstGlbVertex, uv), sizeof m->vertices->uv},
        [VIEW_COLOR] = {offsetof(InstGlbVertex, color), sizeof m->vertices->color},
        [VIEW_JOINTS] = {offsetof(InstGlbVertex, joints), sizeof m->vertices->joints},
        [VIEW_WEIGHTS] = {offsetof(InstGlbVertex, weights), sizeof m->vertices->weights},
    };
    static const Field baked = {offsetof(InstGlbVertex, baked), sizeof m->vertices->baked};
    const int pieces = m->bone_count ? VIEW_INDICES : VIEW_JOINTS;
    for (int piece = 0; piece < pieces; ++piece)
        if (fill_attribute(m, &fields[piece], bin, &views[piece])) return -1;
    views[VIEW_INDICES] = (View){bin->size, (size_t)m->index_count * 2};
    if (blob_add(bin, m->indices, views[VIEW_INDICES].size) || blob_align(bin)) return -1;
    if (m->bone_count) {
        views[VIEW_BIND] = (View){bin->size, (size_t)m->bone_count * 64};
        if (blob_add(bin, m->bind, views[VIEW_BIND].size)) return -1;
    }
    return fill_attribute(m, &baked, bin, &views[VIEW_BAKED]);
}

/** The accessor and view numbers of a model: 0 to 3 attributes, 4 and 5 joints and weights, then one accessor for each
 * part, then the inverse bind, then the baked light. */
typedef struct {
    bool skin;
    uint32_t attributes;     /* also the view of the indices */
    uint32_t bind_accessor;
    uint32_t baked_accessor, baked_view;
} Numbers;

/**
 * Numbers the accessors and views of a model.
 * @param m The model.
 * @return The numbers.
 */
static Numbers number(const InstGlbModel *m)
{
    const bool skin = m->bone_count != 0;
    const uint32_t attributes = skin ? 6u : 4u;
    const uint32_t bind = skin ? 1u : 0u;
    return (Numbers){.skin = skin,
                     .attributes = attributes,
                     .bind_accessor = attributes + m->part_count,
                     .baked_accessor = attributes + m->part_count + bind,
                     .baked_view = attributes + 1u + bind};
}

/**
 * Appends the head of the document, the scene and the nodes: the mesh, then one for each bone.
 * @param t The text.
 * @param m The model.
 * @return 0 on success, -1 when memory is gone.
 */
static int put_nodes(Text *t, const InstGlbModel *m)
{
    if (put(t, "{\"asset\":{\"version\":\"2.0\",\"generator\":\"MoTech importer\"},\"scene\":0,\"scenes\":[{\"nodes\":[0")) return -1;
    for (uint32_t b = 0; b < m->bone_count; ++b)
        if (put(t, ",%u", b + 1)) return -1;
    if (put(t, "]}],\"nodes\":[{\"name\":\"mesh\",\"mesh\":0%s}", m->bone_count ? ",\"skin\":0" : "")) return -1;
    for (uint32_t b = 0; b < m->bone_count; ++b)
        if (put(t, ",{\"name\":\"bone%u\"}", b)) return -1;
    return put(t, "]");
}

/**
 * Appends the mesh, one primitive for each part.
 * @param t The text.
 * @param m The model.
 * @param n Its numbers.
 * @return 0 on success, -1 when memory is gone.
 */
static int put_mesh(Text *t, const InstGlbModel *m, const Numbers *n)
{
    if (put(t, ",\"meshes\":[{\"primitives\":[")) return -1;
    for (uint32_t i = 0; i < m->part_count; ++i) {
        const InstGlbPart *p = &m->parts[i];
        if (put(t, "%s{\"attributes\":{\"POSITION\":0,\"NORMAL\":1,\"TEXCOORD_0\":2,\"COLOR_0\":3", i ? "," : "")) return -1;
        if (n->skin && put(t, ",\"JOINTS_0\":4,\"WEIGHTS_0\":5")) return -1;
        if (put(t, ",\"_BAKED_LIGHT\":%u", n->baked_accessor)) return -1;
        if (put(t, "},\"indices\":%u,\"material\":%u,\"mode\":4,\"extras\":{\"bone\":%u,\"flags\":%u,\"mode\":%u}}",
                n->attributes + i, p->material, p->bone, p->flags, p->mode))
            return -1;
    }
    return put(t, "]}]");
}

/**
 * Appends the skin of a model with bones.
 * @param t The text.
 * @param m The model.
 * @param n Its numbers.
 * @return 0 on success, -1 when memory is gone.
 */
static int put_skin(Text *t, const InstGlbModel *m, const Numbers *n)
{
    if (!n->skin) return 0;
    if (put(t, ",\"skins\":[{\"inverseBindMatrices\":%u,\"joints\":[", n->bind_accessor)) return -1;
    for (uint32_t b = 0; b < m->bone_count; ++b)
        if (put(t, "%s%u", b ? "," : "", b + 1)) return -1;
    return put(t, "]}]");
}

/**
 * Appends the extras of a material: the blend mode, the two colours and the images it cycles.
 * @param t The text.
 * @param a The material.
 * @return 0 on success, -1 when memory is gone.
 */
static int put_material_extras(Text *t, const InstGlbMaterial *a)
{
    if (put(t, ",\"extras\":{\"blend_mode\":%u,\"prim\":[%u,%u,%u,%u],\"env\":[%u,%u,%u,%u]", a->blend_mode, a->prim[0],
            a->prim[1], a->prim[2], a->prim[3], a->env[0], a->env[1], a->env[2], a->env[3]))
        return -1;
    if (!a->image_count) return put(t, "}");
    if (put(t, ",\"frame_ticks\":%u,\"variations\":[", a->frame_ticks)) return -1;
    for (uint32_t k = 0; k < a->image_count; ++k)
        if (put(t, "%s\"%s\"", k ? "," : "", a->images[k])) return -1;
    return put(t, "]}");
}

/**
 * Appends one material.
 * @param t The text.
 * @param a The material.
 * @param textures The textures so far, counted on for a material with images.
 * @return 0 on success, -1 when memory is gone.
 */
static int put_material(Text *t, const InstGlbMaterial *a, uint32_t *textures)
{
    static const char *const mode[] = {"OPAQUE", "MASK", "BLEND"};
    if (put(t, "{\"pbrMetallicRoughness\":{")) return -1;
    if (a->image_count && put(t, "\"baseColorTexture\":{\"index\":%u},", (*textures)++)) return -1;
    if (put(t, "\"metallicFactor\":0,\"roughnessFactor\":1},\"alphaMode\":\"%s\"", mode[a->alpha])) return -1;
    if (a->alpha == INST_GLB_MASK) {
        if (put(t, ",\"alphaCutoff\":") || put_float(t, a->alpha_cutoff)) return -1;
    }
    if (put(t, ",\"doubleSided\":%s", a->double_sided ? "true" : "false")) return -1;
    return put_material_extras(t, a) || put(t, "}") ? -1 : 0;
}

/**
 * Appends the textures and the first image of each material that has one.
 * @param t The text.
 * @param m The model.
 * @return 0 on success, -1 when memory is gone.
 */
static int put_textures(Text *t, const InstGlbModel *m)
{
    if (put(t, ",\"textures\":[")) return -1;
    for (uint32_t i = 0, k = 0; i < m->material_count; ++i) {
        if (!m->materials[i].image_count) continue;
        if (put(t, "%s{\"sampler\":%u,\"source\":%u}", k ? "," : "", i, k)) return -1;
        ++k;
    }
    if (put(t, "],\"images\":[")) return -1;
    for (uint32_t i = 0, k = 0; i < m->material_count; ++i) {
        if (!m->materials[i].image_count) continue;
        if (put(t, "%s{\"uri\":\"%s\"}", k++ ? "," : "", m->materials[i].images[0])) return -1;
    }
    return put(t, "]");
}

/**
 * Appends the materials, their textures and their samplers.
 * @param t The text.
 * @param m The model.
 * @return 0 on success, -1 when memory is gone.
 */
static int put_materials(Text *t, const InstGlbModel *m)
{
    uint32_t textures = 0;
    if (put(t, ",\"materials\":[")) return -1;
    for (uint32_t i = 0; i < m->material_count; ++i) {
        if (i && put(t, ",")) return -1;
        if (put_material(t, &m->materials[i], &textures)) return -1;
    }
    if (put(t, "]")) return -1;
    if (textures && put_textures(t, m)) return -1;
    if (put(t, ",\"samplers\":[")) return -1;
    for (uint32_t i = 0; i < m->material_count; ++i) {
        const InstGlbMaterial *a = &m->materials[i];
        if (put(t, "%s{\"wrapS\":%u,\"wrapT\":%u,\"magFilter\":%u,\"minFilter\":%u}", i ? "," : "", a->wrap_s, a->wrap_t,
                a->filter, a->filter))
            return -1;
    }
    return put(t, "]");
}

/**
 * Appends three numbers as a JSON array member.
 * @param t The text.
 * @param name The member's name.
 * @param v The numbers.
 * @return 0 on success, -1 for a value that is not finite or when memory is gone.
 */
static int put_corner(Text *t, const char *name, const float v[3])
{
    if (put(t, ",\"%s\":[", name)) return -1;
    for (int k = 0; k < 3; ++k) {
        if (k && put(t, ",")) return -1;
        if (put_float(t, v[k])) return -1;
    }
    return put(t, "]");
}

/**
 * Appends the lowest and the highest corner of the vertex positions.
 * @param t The text.
 * @param m The model.
 * @return 0 on success, -1 for a value that is not finite or when memory is gone.
 */
static int put_bounds(Text *t, const InstGlbModel *m)
{
    float lo[3] = {INFINITY, INFINITY, INFINITY}, hi[3] = {-INFINITY, -INFINITY, -INFINITY};
    for (uint32_t i = 0; i < m->vertex_count; ++i)
        for (int k = 0; k < 3; ++k) {
            if (m->vertices[i].position[k] < lo[k]) lo[k] = m->vertices[i].position[k];
            if (m->vertices[i].position[k] > hi[k]) hi[k] = m->vertices[i].position[k];
        }
    return put_corner(t, "min", lo) || put_corner(t, "max", hi) ? -1 : 0;
}

/**
 * Appends the accessors.
 * @param t The text.
 * @param m The model.
 * @param n Its numbers.
 * @return 0 on success, -1 when memory is gone or a value is not finite.
 */
static int put_accessors(Text *t, const InstGlbModel *m, const Numbers *n)
{
    static const char *const kind[VIEW_INDICES] = {"VEC3", "VEC3", "VEC2", "VEC4", "VEC4", "VEC4"};
    static const unsigned component[VIEW_INDICES] = {5126, 5126, 5126, 5121, 5123, 5126};
    if (put(t, ",\"accessors\":[")) return -1;
    for (uint32_t a = 0; a < n->attributes; ++a) {
        if (put(t, "%s{\"bufferView\":%u,\"componentType\":%u,\"count\":%u,\"type\":\"%s\"", a ? "," : "", a, component[a],
                m->vertex_count, kind[a]))
            return -1;
        if (a == VIEW_COLOR && put(t, ",\"normalized\":true")) return -1;
        if (a == VIEW_POSITION && put_bounds(t, m)) return -1;
        if (put(t, "}")) return -1;
    }
    for (uint32_t i = 0; i < m->part_count; ++i)
        if (put(t, ",{\"bufferView\":%u,\"byteOffset\":%zu,\"componentType\":5123,\"count\":%u,\"type\":\"SCALAR\"}",
                n->attributes, (size_t)m->parts[i].first_index * 2, m->parts[i].index_count))
            return -1;
    if (n->skin && put(t, ",{\"bufferView\":%u,\"componentType\":5126,\"count\":%u,\"type\":\"MAT4\"}", n->attributes + 1, m->bone_count))
        return -1;
    return put(t, ",{\"bufferView\":%u,\"componentType\":5126,\"count\":%u,\"type\":\"VEC4\"}]", n->baked_view, m->vertex_count);
}

/** The buffer targets of a view: vertex attributes, indices, and none for data the renderer reads by itself. */
enum { TARGET_NONE = 0, TARGET_ATTRIBUTES = 34962, TARGET_INDICES = 34963 };

/**
 * Appends one buffer view.
 * @param t The text.
 * @param view The view.
 * @param target Its target.
 * @return 0 on success, -1 when memory is gone.
 */
static int put_view(Text *t, const View *view, int target)
{
    if (put(t, "{\"buffer\":0,\"byteOffset\":%zu,\"byteLength\":%zu", view->at, view->size)) return -1;
    return target == TARGET_NONE ? put(t, "}") : put(t, ",\"target\":%d}", target);
}

/**
 * Appends the buffer views and the buffer.
 * @param t The text.
 * @param n The model's numbers.
 * @param views The views.
 * @param total The binary buffer's length.
 * @return 0 on success, -1 when memory is gone.
 */
static int put_views(Text *t, const Numbers *n, const View views[VIEWS], size_t total)
{
    if (put(t, ",\"bufferViews\":[")) return -1;
    for (uint32_t a = 0; a < n->attributes; ++a)
        if (put_view(t, &views[a], TARGET_ATTRIBUTES) || put(t, ",")) return -1;
    if (put_view(t, &views[VIEW_INDICES], TARGET_INDICES) || put(t, ",")) return -1;
    if (n->skin) {
        if (put_view(t, &views[VIEW_BIND], TARGET_NONE) || put(t, ",")) return -1;
    }
    if (put_view(t, &views[VIEW_BAKED], TARGET_ATTRIBUTES)) return -1;
    return put(t, "],\"buffers\":[{\"byteLength\":%zu}]", total);
}

/**
 * Appends the model's extras, its animation events, and the end of the document.
 * @param t The text.
 * @param m The model.
 * @return 0 on success, -1 when memory is gone or a value is not finite.
 */
static int put_events(Text *t, const InstGlbModel *m)
{
    if (put(t, ",\"extras\":{\"events\":[")) return -1;
    for (uint32_t i = 0; i < m->event_count; ++i) {
        const InstGlbEvent *e = &m->events[i];
        if (put(t, "%s{\"clip\":%u,\"frame\":%u,\"cue\":%u,\"gain\":", i ? "," : "", e->clip, e->frame, e->cue) ||
            put_float(t, e->gain) || put(t, "}"))
            return -1;
    }
    return put(t, "]}}");
}

/**
 * Writes the JSON chunk text of a model.
 * @param m The model.
 * @param views The buffer views of fill.
 * @param total The binary buffer's length.
 * @param t Receives the JSON.
 * @return 0 on success, -1 when memory is gone or a value is not finite.
 */
static int describe(const InstGlbModel *m, const View views[VIEWS], size_t total, Text *t)
{
    const Numbers n = number(m);
    if (put_nodes(t, m) || put_mesh(t, m, &n) || put_skin(t, m, &n)) return -1;
    if (put_materials(t, m) || put_accessors(t, m, &n)) return -1;
    return put_views(t, &n, views, total) || put_events(t, m) ? -1 : 0;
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
    View views[VIEWS] = {0};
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
