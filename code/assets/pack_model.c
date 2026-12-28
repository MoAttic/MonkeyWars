/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file pack_model.c
 * @brief The GLB reader of the pack: meshes, one skin, materials by image URI and animation cues in the root extras,
 *        and the one model for each mesh of a level file, whose materials name their images in their extras.
 *        The JSON chunk is read with com_json and the binary chunk is read in place. Every defect of the file is
 *        MOTECH_ERR_FORMAT, there is no default model.
 */
#include "assets/pack_model.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "qcommon/com_format.h"
#include "qcommon/com_json.h"

/** The GLB container constants and the glTF component type codes the reader accepts. */
enum {
    GLB_MAGIC = 0x46546C67u,
    GLB_VERSION = 2,
    GLB_CHUNK_JSON = 0x4E4F534Au,
    GLB_CHUNK_BIN = 0x004E4942u,
    GLB_HEADER_BYTES = 12,
    GLB_CHUNK_HEADER_BYTES = 8,
    GLTF_BYTE = 5120,
    GLTF_UNSIGNED_BYTE = 5121,
    GLTF_SHORT = 5122,
    GLTF_UNSIGNED_SHORT = 5123,
    GLTF_UNSIGNED_INT = 5125,
    GLTF_FLOAT = 5126,
    GLTF_REPEAT = 10497,
    GLTF_CLAMP = 33071,
    GLTF_MIRROR = 33648,
    GLTF_NEAREST = 9728,
    GLTF_LINEAR = 9729,
    GLTF_TRIANGLES = 4,
    MODEL_VERTEX_LIMIT = 65536
};

/** The two chunks of a GLB file, pointing into the file bytes. */
typedef struct {
    const char *json;
    size_t json_size;
    const uint8_t *bin;
    size_t bin_size;
} Glb;

/** One accessor resolved to its bytes in the binary chunk. */
typedef struct {
    const uint8_t *data;
    size_t stride;
    uint32_t count;
    uint32_t components;
    uint32_t type;
    bool normalized;
} Accessor;

/**
 * Reads a little endian 32 bit value.
 * @param p Four bytes.
 * @return The value.
 */
static uint32_t le32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8u | (uint32_t)p[2] << 16u | (uint32_t)p[3] << 24u;
}

/**
 * Splits a GLB file into its JSON and binary chunks.
 * @param bytes The file.
 * @param size The file length.
 * @param glb Receives the chunks.
 * @return MOTECH_OK or MOTECH_ERR_FORMAT.
 */
static int glb_split(const uint8_t *bytes, size_t size, Glb *glb)
{
    *glb = (Glb){0};
    if (size < GLB_HEADER_BYTES + GLB_CHUNK_HEADER_BYTES || le32(bytes) != GLB_MAGIC || le32(bytes + 4) != GLB_VERSION)
        return MOTECH_ERR_FORMAT;
    const size_t total = le32(bytes + 8);
    if (total > size || total < GLB_HEADER_BYTES + GLB_CHUNK_HEADER_BYTES) return MOTECH_ERR_FORMAT;
    size_t at = GLB_HEADER_BYTES;
    while (at + GLB_CHUNK_HEADER_BYTES <= total) {
        const size_t length = le32(bytes + at);
        const uint32_t type = le32(bytes + at + 4);
        at += GLB_CHUNK_HEADER_BYTES;
        if (length > total - at || (length & 3u)) return MOTECH_ERR_FORMAT;
        if (type == GLB_CHUNK_JSON && !glb->json) {
            glb->json = (const char *)bytes + at;
            glb->json_size = length;
        } else if (type == GLB_CHUNK_BIN && !glb->bin) {
            glb->bin = bytes + at;
            glb->bin_size = length;
        }
        at += length;
    }
    return glb->json && glb->json_size ? MOTECH_OK : MOTECH_ERR_FORMAT;
}

/**
 * Reads a required unsigned member of an object.
 * @param object The JSON object.
 * @param key The member name.
 * @param out Receives the value.
 * @return true when the member is a whole number in the 32 bit range.
 */
static bool get_uint(const Com_Json *object, const char *key, uint32_t *out)
{
    const Com_Json *value = Com_JsonMember(object, key);
    if (!Com_JsonIsInteger(value)) return false;
    const long long number = Com_JsonGetInteger(value);
    if (number < 0 || number > UINT32_MAX) return false;
    *out = (uint32_t)number;
    return true;
}

/**
 * Reads an optional unsigned member of an object. An absent member takes the glTF default, a bad one is refused.
 * @param object The JSON object.
 * @param key The member name.
 * @param fallback The value of an absent member.
 * @param out Receives the value.
 * @return true when the member is absent or a whole number in the 32 bit range.
 */
static bool get_uint_or(const Com_Json *object, const char *key, uint32_t fallback, uint32_t *out)
{
    if (!Com_JsonContains(object, key)) {
        *out = fallback;
        return true;
    }
    return get_uint(object, key, out);
}

/**
 * Looks up one item of an array member of the document root.
 * @param container The array.
 * @param index The item.
 * @return The item, nullptr when the index is out of range.
 */
static const Com_Json *item(const Com_Json *container, uint32_t index)
{
    return Com_JsonIsArray(container) && index < Com_JsonSize(container) ? Com_JsonAt(container, index) : nullptr;
}

/**
 * Gives the byte size of a glTF component type.
 * @param type The component type code.
 * @return The size, 0 for a type the reader does not take.
 */
static size_t component_size(uint32_t type)
{
    switch (type) {
    case GLTF_BYTE:
    case GLTF_UNSIGNED_BYTE: return 1;
    case GLTF_SHORT:
    case GLTF_UNSIGNED_SHORT: return 2;
    case GLTF_UNSIGNED_INT:
    case GLTF_FLOAT: return 4;
    default: return 0;
    }
}

/**
 * Gives the component count of a glTF accessor type.
 * @param name The type name such as VEC3.
 * @return The count, 0 for a type the reader does not take.
 */
static uint32_t type_components(const char *name)
{
    static const struct {
        const char *name;
        uint32_t count;
    } types[] = {{"SCALAR", 1}, {"VEC2", 2}, {"VEC3", 3}, {"VEC4", 4}, {"MAT4", 16}};
    if (!name) return 0;
    for (size_t i = 0; i < sizeof types / sizeof *types; ++i)
        if (strcmp(name, types[i].name) == 0) return types[i].count;
    return 0;
}

/**
 * Resolves an accessor to its bytes and checks that every element lies inside the binary chunk.
 * @param doc The glTF document.
 * @param glb The chunks.
 * @param index The accessor index.
 * @param accessor Receives the view.
 * @return MOTECH_OK or MOTECH_ERR_FORMAT.
 */
static int accessor_open(const Com_Json *doc, const Glb *glb, uint32_t index, Accessor *accessor)
{
    const Com_Json *entry = item(Com_JsonMember(doc, "accessors"), index);
    uint32_t view_index = 0, type = 0, count = 0, offset = 0;
    if (!Com_JsonIsObject(entry) || !get_uint(entry, "bufferView", &view_index) ||
        !get_uint(entry, "componentType", &type) || !get_uint(entry, "count", &count) ||
        !get_uint_or(entry, "byteOffset", 0, &offset))
        return MOTECH_ERR_FORMAT;
    const char *kind = Com_JsonGetString(Com_JsonMember(entry, "type"), nullptr);
    const uint32_t components = type_components(kind);
    const size_t csize = component_size(type);
    const Com_Json *view = item(Com_JsonMember(doc, "bufferViews"), view_index);
    uint32_t buffer = 0, view_offset = 0, view_length = 0, stride = 0;
    if (!components || !csize || !Com_JsonIsObject(view) || !glb->bin || !get_uint(view, "buffer", &buffer) ||
        buffer != 0 || !get_uint_or(view, "byteOffset", 0, &view_offset) || !get_uint(view, "byteLength", &view_length) ||
        !get_uint_or(view, "byteStride", 0, &stride))
        return MOTECH_ERR_FORMAT;
    const uint64_t element = (uint64_t)csize * components;
    if (!stride) stride = (uint32_t)element;
    if (stride < element || (uint64_t)view_offset + view_length > glb->bin_size) return MOTECH_ERR_FORMAT;
    if (offset > view_length || (count && (uint64_t)offset + (uint64_t)(count - 1) * stride + element > view_length))
        return MOTECH_ERR_FORMAT;
    *accessor = (Accessor){glb->bin + view_offset + offset, stride, count, components, type,
                           Com_JsonGetBool(Com_JsonMember(entry, "normalized"))};
    return MOTECH_OK;
}

/**
 * Tells whether an accessor can be read as floats: float, or an unsigned byte or short that is normalized.
 * @param accessor The view.
 * @return true when accessor_float reads it.
 */
static bool float_readable(const Accessor *accessor)
{
    return accessor->type == GLTF_FLOAT ||
           (accessor->normalized && (accessor->type == GLTF_UNSIGNED_BYTE || accessor->type == GLTF_UNSIGNED_SHORT));
}

/**
 * Reads one component of one element as a float.
 * @param accessor A view that float_readable accepts.
 * @param element The element index, below the accessor count.
 * @param component The component index, below the component count.
 * @return The value, normalized types mapped to 0..1.
 */
static float accessor_float(const Accessor *accessor, uint32_t element, uint32_t component)
{
    const size_t csize = component_size(accessor->type);
    const uint8_t *p = accessor->data + (size_t)element * accessor->stride + (size_t)component * csize;
    if (accessor->type == GLTF_FLOAT) {
        float value;
        memcpy(&value, p, sizeof value);
        return value;
    }
    if (accessor->type == GLTF_UNSIGNED_BYTE) return (float)p[0] / 255.0f;
    return (float)((unsigned)p[0] | (unsigned)p[1] << 8u) / 65535.0f;
}

/**
 * Reads one index of an index accessor.
 * @param accessor An index view of unsigned byte, short or int.
 * @param element The index position.
 * @return The index value.
 */
static uint32_t accessor_index(const Accessor *accessor, uint32_t element)
{
    const uint8_t *p = accessor->data + (size_t)element * accessor->stride;
    if (accessor->type == GLTF_UNSIGNED_BYTE) return p[0];
    if (accessor->type == GLTF_UNSIGNED_SHORT) return (uint32_t)p[0] | (uint32_t)p[1] << 8u;
    return le32(p);
}

/**
 * Reads one component of a JOINTS_0 accessor.
 * @param accessor Joint index view of unsigned byte or short.
 * @param element Vertex position in the accessor.
 * @param component Component index, below the component count.
 * @return The joint index.
 */
static uint32_t accessor_joint(const Accessor *accessor, uint32_t element, uint32_t component)
{
    const size_t csize = component_size(accessor->type);
    const uint8_t *p = accessor->data + (size_t)element * accessor->stride + (size_t)component * csize;
    if (accessor->type == GLTF_UNSIGNED_BYTE) return p[0];
    return (uint32_t)p[0] | (uint32_t)p[1] << 8u;
}

/**
 * Reads the skin: the bone count and the inverse bind matrices of skins[0].
 * @param doc The glTF document.
 * @param glb The chunks.
 * @param model Receives bind and bone_count.
 * @return MOTECH_OK or MOTECH_ERR_FORMAT or MOTECH_ERR_NOMEM.
 */
static int read_skin(const Com_Json *doc, const Glb *glb, Pack_Model *model)
{
    const Com_Json *skins = Com_JsonMember(doc, "skins");
    if (!Com_JsonContains(doc, "skins")) return MOTECH_OK;
    const Com_Json *skin = item(skins, 0);
    const Com_Json *joints = Com_JsonMember(skin, "joints");
    uint32_t matrices = 0;
    Accessor accessor;
    if (!Com_JsonIsObject(skin) || !Com_JsonIsArray(joints) || !Com_JsonSize(joints) ||
        !get_uint(skin, "inverseBindMatrices", &matrices) || accessor_open(doc, glb, matrices, &accessor) != MOTECH_OK ||
        accessor.components != 16 || accessor.type != GLTF_FLOAT || !accessor.count ||
        accessor.count > MODEL_VERTEX_LIMIT || accessor.count != Com_JsonSize(joints))
        return MOTECH_ERR_FORMAT;
    model->bind = malloc((size_t)accessor.count * sizeof *model->bind);
    if (!model->bind) return MOTECH_ERR_NOMEM;
    model->bone_count = accessor.count;
    for (uint32_t i = 0; i < accessor.count; ++i)
        for (uint32_t c = 0; c < 16; ++c) model->bind[i][c] = accessor_float(&accessor, i, c);
    return MOTECH_OK;
}

/**
 * Maps a glTF sampler wrap code to a PACK_WRAP value.
 * @param code The glTF code.
 * @param out Receives the wrap.
 * @return true for a code the reader takes.
 */
static bool wrap_of(uint32_t code, uint32_t *out)
{
    switch (code) {
    case GLTF_REPEAT: *out = PACK_WRAP_REPEAT; return true;
    case GLTF_CLAMP: *out = PACK_WRAP_CLAMP; return true;
    case GLTF_MIRROR: *out = PACK_WRAP_MIRROR; return true;
    default: return false;
    }
}

/**
 * Reads the image list of a material.
 * @param list The paths.
 * @param base The path that must stand first.
 * @param def The material being filled.
 * @return MOTECH_OK, MOTECH_ERR_FORMAT or MOTECH_ERR_NOMEM.
 */
static int read_images(const Com_Json *list, const char *base, R_MaterialDef *def)
{
    const size_t count = Com_JsonIsArray(list) ? Com_JsonSize(list) : 0;
    if (!count || count > UINT32_MAX) return MOTECH_ERR_FORMAT;
    def->images = calloc(count, sizeof *def->images);
    if (!def->images) return MOTECH_ERR_NOMEM;
    for (size_t i = 0; i < count; ++i) {
        size_t length = 0;
        const char *path = Com_JsonGetString(Com_JsonAt(list, i), &length);
        if (!path || length >= sizeof def->images[i] || !motech_pack_path_valid(path)) return MOTECH_ERR_FORMAT;
        memcpy(def->images[i], path, length + 1);
        def->image_count = (uint32_t)(i + 1);
    }
    return strcmp(def->images[0], base) == 0 ? MOTECH_OK : MOTECH_ERR_FORMAT;
}

/**
 * Reads the texture variations of a textured material: the image paths and how long each shows when a draw cycles them.
 * A pack from before the variations has no list, and its walls would all wear the first image, so it is refused.
 * @param material The glTF material object.
 * @param base The path of the base color image, which must be the first variation.
 * @param def The material being filled.
 * @return MOTECH_OK, MOTECH_ERR_FORMAT or MOTECH_ERR_NOMEM.
 */
static int read_variations(const Com_Json *material, const char *base, R_MaterialDef *def)
{
    const Com_Json *extras = Com_JsonMember(material, "extras");
    const Com_Json *list = Com_JsonMember(extras, "variations");
    const size_t count = Com_JsonIsArray(list) ? Com_JsonSize(list) : 0;
    if (!get_uint(extras, "frame_ticks", &def->frame_ticks) || (count > 1 && def->frame_ticks == 0))
        return MOTECH_ERR_FORMAT;
    return read_images(list, base, def);
}

/**
 * Reads one colour of a material, four bytes. A pack from before the material colours has none, and its two colour
 * textures would all draw grey, so it is refused.
 * @param material The glTF material object.
 * @param key The member of its extras.
 * @param out Receives red, green, blue and alpha.
 * @return true when the member holds four numbers from 0 to 255.
 */
static bool read_color(const Com_Json *material, const char *key, uint8_t out[4])
{
    const Com_Json *list = Com_JsonMember(Com_JsonMember(material, "extras"), key);
    if (!Com_JsonIsArray(list) || Com_JsonSize(list) != 4) return false;
    for (size_t i = 0; i < 4; ++i) {
        const Com_Json *channel = Com_JsonAt(list, i);
        const double value = Com_JsonIsNumber(channel) ? Com_JsonGetNumber(channel) : -1.0;
        if (!(value >= 0.0 && value <= 255.0) || value != (double)(uint8_t)value) return false;
        out[i] = (uint8_t)value;
    }
    return true;
}

/**
 * Reads the images and the sampler of a material.
 * @param doc The glTF document.
 * @param material The glTF material object.
 * @param def The material being filled, which holds the glTF defaults on entry.
 * @return MOTECH_OK, MOTECH_ERR_FORMAT or MOTECH_ERR_NOMEM.
 */
static int read_material_image(const Com_Json *doc, const Com_Json *material, R_MaterialDef *def)
{
    const Com_Json *base = Com_JsonMember(Com_JsonMember(material, "pbrMetallicRoughness"), "baseColorTexture");
    if (!Com_JsonContains(Com_JsonMember(material, "pbrMetallicRoughness"), "baseColorTexture"))
        return Com_JsonContains(Com_JsonMember(material, "extras"), "variations") ? MOTECH_ERR_FORMAT : MOTECH_OK;
    uint32_t texture_index = 0, source = 0, sampler = 0;
    if (!get_uint(base, "index", &texture_index)) return MOTECH_ERR_FORMAT;
    const Com_Json *texture = item(Com_JsonMember(doc, "textures"), texture_index);
    if (!texture || !get_uint(texture, "source", &source)) return MOTECH_ERR_FORMAT;
    const char *uri = Com_JsonGetString(Com_JsonMember(item(Com_JsonMember(doc, "images"), source), "uri"), nullptr);
    if (!uri) return MOTECH_ERR_FORMAT;
    const int status = read_variations(material, uri, def);
    if (status != MOTECH_OK) return status;
    if (!Com_JsonContains(texture, "sampler")) return MOTECH_OK;
    uint32_t wrap_s = GLTF_REPEAT, wrap_t = GLTF_REPEAT, mag = GLTF_LINEAR;
    if (!get_uint(texture, "sampler", &sampler)) return MOTECH_ERR_FORMAT;
    const Com_Json *entry = item(Com_JsonMember(doc, "samplers"), sampler);
    if (!entry || !get_uint_or(entry, "wrapS", GLTF_REPEAT, &wrap_s) || !get_uint_or(entry, "wrapT", GLTF_REPEAT, &wrap_t) ||
        !get_uint_or(entry, "magFilter", GLTF_LINEAR, &mag) || !wrap_of(wrap_s, &def->wrap_u) ||
        !wrap_of(wrap_t, &def->wrap_v) || (mag != GLTF_NEAREST && mag != GLTF_LINEAR))
        return MOTECH_ERR_FORMAT;
    def->filter = mag == GLTF_NEAREST ? PACK_FILTER_NEAREST : PACK_FILTER_LINEAR;
    return MOTECH_OK;
}

/**
 * Reads the normal map a textured material names. A map in a second set of coordinates or with a strength of its own is
 * refused, since the renderer draws neither.
 * @param doc The glTF document.
 * @param material The glTF material object.
 * @param def The material being filled, whose images are read.
 * @return MOTECH_OK, also for a material with no map, or MOTECH_ERR_FORMAT.
 */
static int read_normal_image(const Com_Json *doc, const Com_Json *material, R_MaterialDef *def)
{
    if (!Com_JsonContains(material, "normalTexture")) return MOTECH_OK;
    const Com_Json *normal = Com_JsonMember(material, "normalTexture");
    const Com_Json *scale = Com_JsonMember(normal, "scale");
    uint32_t index = 0, source = 0, set = 0;
    if (!def->image_count || !get_uint(normal, "index", &index) || !get_uint_or(normal, "texCoord", 0, &set) || set != 0 ||
        (Com_JsonContains(normal, "scale") && (!Com_JsonIsNumber(scale) || !(Com_JsonGetNumber(scale) == 1.0))))
        return MOTECH_ERR_FORMAT;
    const Com_Json *texture = item(Com_JsonMember(doc, "textures"), index);
    if (!texture || !get_uint(texture, "source", &source)) return MOTECH_ERR_FORMAT;
    size_t length = 0;
    const char *uri = Com_JsonGetString(Com_JsonMember(item(Com_JsonMember(doc, "images"), source), "uri"), &length);
    if (!uri || length >= sizeof def->normal_image || !motech_pack_path_valid(uri)) return MOTECH_ERR_FORMAT;
    memcpy(def->normal_image, uri, length + 1);
    return MOTECH_OK;
}

/**
 * Sets the glTF defaults of a material.
 * @param def The material.
 */
static void material_defaults(R_MaterialDef *def)
{
    def->wrap_u = PACK_WRAP_REPEAT;
    def->wrap_v = PACK_WRAP_REPEAT;
    def->filter = PACK_FILTER_LINEAR;
    def->alpha_mode = PACK_ALPHA_OPAQUE;
    def->alpha_cutoff = 0.5f;
}

/**
 * Reads the alpha mode, the alpha cutoff and the face culling of a material.
 * @param material The glTF material object.
 * @param def The material being filled.
 * @return MOTECH_OK or MOTECH_ERR_FORMAT.
 */
static int read_material_state(const Com_Json *material, R_MaterialDef *def)
{
    if (Com_JsonContains(material, "alphaMode")) {
        const char *mode = Com_JsonGetString(Com_JsonMember(material, "alphaMode"), nullptr);
        if (mode && strcmp(mode, "OPAQUE") == 0) def->alpha_mode = PACK_ALPHA_OPAQUE;
        else if (mode && strcmp(mode, "MASK") == 0) def->alpha_mode = PACK_ALPHA_MASK;
        else if (mode && strcmp(mode, "BLEND") == 0) def->alpha_mode = PACK_ALPHA_BLEND;
        else return MOTECH_ERR_FORMAT;
    }
    if (Com_JsonContains(material, "alphaCutoff")) {
        const Com_Json *cutoff = Com_JsonMember(material, "alphaCutoff");
        if (!Com_JsonIsNumber(cutoff)) return MOTECH_ERR_FORMAT;
        def->alpha_cutoff = (float)Com_JsonGetNumber(cutoff);
    }
    def->cull_mode = Com_JsonGetBool(Com_JsonMember(material, "doubleSided")) ? PACK_CULL_NONE : PACK_CULL_BACK;
    return MOTECH_OK;
}

/**
 * Reads one material of a level file.
 * @param material The glTF material object.
 * @param source The number of the material in the file.
 * @param def The material being filled.
 * @param tint Receives the colour factor of the vertices, white for a textured material.
 * @param why Receives the reason that refuses an extra the reader does not know.
 * @param capacity Size of why.
 * @return MOTECH_OK, MOTECH_ERR_FORMAT or MOTECH_ERR_NOMEM.
 */
static int read_level_material(const Com_Json *material, uint32_t source, R_MaterialDef *def, float tint[4], char *why,
                               size_t capacity)
{
    static const char *const known[] = {"image", "variations", "frame_ticks", "mirror_s", "source_flags"};
    const Com_Json *pbr = Com_JsonMember(material, "pbrMetallicRoughness");
    const Com_Json *extras = Com_JsonMember(material, "extras");
    if (!Com_JsonIsObject(material) || Com_JsonContains(pbr, "baseColorTexture") ||
        (Com_JsonContains(material, "extras") && !Com_JsonIsObject(extras)))
        return MOTECH_ERR_FORMAT;
    for (size_t i = 0; i < Com_JsonSize(extras); ++i) {
        const char *key = Com_JsonKeyAt(extras, i, nullptr);
        size_t k = 0;
        while (k < sizeof known / sizeof *known && strcmp(key, known[k]) != 0) ++k;
        if (k == sizeof known / sizeof *known) {
            Com_Format(why, capacity,
                       "material %u has the extra \"%.31s\" that this game does not read. Make the pack again with the "
                       "current ModInstaller",
                       source, key);
            return MOTECH_ERR_FORMAT;
        }
    }
    material_defaults(def);
    memset(def->prim, 255, sizeof def->prim);
    def->env[3] = 255;
    const Com_Json *factor = Com_JsonMember(pbr, "baseColorFactor");
    if (factor && (!Com_JsonIsArray(factor) || Com_JsonSize(factor) != 4)) return MOTECH_ERR_FORMAT;
    for (size_t c = 0; c < 4; ++c) {
        const Com_Json *channel = Com_JsonAt(factor, c);
        double value = 1.0;
        if (factor)
            value = Com_JsonIsNumber(channel) ? Com_JsonGetNumber(channel) : -1.0;
        if (!(value >= 0.0 && value <= 1.0)) return MOTECH_ERR_FORMAT;
        tint[c] = (float)value;
    }
    if (Com_JsonContains(extras, "mirror_s")) {
        const Com_Json *mirror = Com_JsonMember(extras, "mirror_s");
        if (!Com_JsonIsBool(mirror)) return MOTECH_ERR_FORMAT;
        if (Com_JsonGetBool(mirror)) def->wrap_u = PACK_WRAP_MIRROR;
    }
    if (Com_JsonContains(extras, "image")) {
        const char *image = Com_JsonGetString(Com_JsonMember(extras, "image"), nullptr);
        const int status = image ? read_variations(material, image, def) : MOTECH_ERR_FORMAT;
        if (status != MOTECH_OK) return status;
    } else if (Com_JsonContains(extras, "variations") || Com_JsonContains(extras, "frame_ticks")) {
        return MOTECH_ERR_FORMAT;
    }
    return read_material_state(material, def);
}

/**
 * Reads every material of the document.
 * @param doc The glTF document.
 * @param model Receives materials and material_count.
 * @return MOTECH_OK or MOTECH_ERR_FORMAT or MOTECH_ERR_NOMEM.
 */
static int read_materials(const Com_Json *doc, Pack_Model *model)
{
    const Com_Json *list = Com_JsonMember(doc, "materials");
    if (!Com_JsonContains(doc, "materials")) return MOTECH_OK;
    const size_t count = Com_JsonSize(list);
    if (!Com_JsonIsArray(list) || !count) return MOTECH_ERR_FORMAT;
    model->materials = calloc(count, sizeof *model->materials);
    if (!model->materials) return MOTECH_ERR_NOMEM;
    model->material_count = (uint32_t)count;
    for (size_t i = 0; i < count; ++i) {
        const Com_Json *material = Com_JsonAt(list, i);
        R_MaterialDef *def = &model->materials[i];
        material_defaults(def);
        if (!Com_JsonIsObject(material) || !read_color(material, "prim", def->prim) ||
            !read_color(material, "env", def->env))
            return MOTECH_ERR_FORMAT;
        int status = read_material_image(doc, material, def);
        if (status == MOTECH_OK) status = read_normal_image(doc, material, def);
        if (status == MOTECH_OK) status = read_material_state(material, def);
        if (status != MOTECH_OK) return status;
        if (!get_uint_or(Com_JsonMember(material, "extras"), "blend_mode", 0, &def->blend_mode)) return MOTECH_ERR_FORMAT;
    }
    return MOTECH_OK;
}

/**
 * Appends one mesh primitive to the model: its vertices, its indices rebased onto the model vertex array, and a part.
 * @param doc The glTF document.
 * @param glb The chunks.
 * @param primitive The glTF primitive object.
 * @param material The material of the model that the part wears.
 * @param model The model being built.
 * @return MOTECH_OK, MOTECH_ERR_FORMAT or MOTECH_ERR_NOMEM.
 */
static int add_primitive(const Com_Json *doc, const Glb *glb, const Com_Json *primitive, uint32_t material,
                         Pack_Model *model)
{
    const Com_Json *attributes = Com_JsonMember(primitive, "attributes");
    uint32_t position_index = 0, uv_index = 0, color_index = 0, joints_index = 0, index_index = 0, normal_index = 0;
    uint32_t mode = 0, bone = 0;
    Accessor position, uv = {0}, color = {0}, joints = {0}, indices, normal = {0};
    if (!Com_JsonIsObject(primitive) || !get_uint(attributes, "POSITION", &position_index) ||
        !get_uint_or(primitive, "mode", GLTF_TRIANGLES, &mode) || mode != GLTF_TRIANGLES ||
        !get_uint(primitive, "indices", &index_index) || material >= model->material_count ||
        accessor_open(doc, glb, position_index, &position) != MOTECH_OK ||
        accessor_open(doc, glb, index_index, &indices) != MOTECH_OK)
        return MOTECH_ERR_FORMAT;
    if (position.components != 3 || position.type != GLTF_FLOAT || indices.components != 1 ||
        (indices.type != GLTF_UNSIGNED_BYTE && indices.type != GLTF_UNSIGNED_SHORT && indices.type != GLTF_UNSIGNED_INT) ||
        !indices.count || indices.count % 3 != 0 || indices.count > UINT32_MAX - model->index_count || !position.count ||
        position.count > MODEL_VERTEX_LIMIT - model->vertex_count)
        return MOTECH_ERR_FORMAT;
    if (Com_JsonContains(attributes, "TEXCOORD_0") &&
        (!get_uint(attributes, "TEXCOORD_0", &uv_index) || accessor_open(doc, glb, uv_index, &uv) != MOTECH_OK ||
         uv.components != 2 || uv.count != position.count || !float_readable(&uv)))
        return MOTECH_ERR_FORMAT;
    if (Com_JsonContains(attributes, "NORMAL") &&
        (!get_uint(attributes, "NORMAL", &normal_index) || accessor_open(doc, glb, normal_index, &normal) != MOTECH_OK ||
         normal.components != 3 || normal.type != GLTF_FLOAT || normal.count != position.count))
        return MOTECH_ERR_FORMAT;
    if (Com_JsonContains(attributes, "COLOR_0") &&
        (!get_uint(attributes, "COLOR_0", &color_index) || accessor_open(doc, glb, color_index, &color) != MOTECH_OK ||
         (color.components != 3 && color.components != 4) || color.count != position.count || !float_readable(&color)))
        return MOTECH_ERR_FORMAT;
    if (Com_JsonContains(attributes, "JOINTS_0") &&
        (!get_uint(attributes, "JOINTS_0", &joints_index) || accessor_open(doc, glb, joints_index, &joints) != MOTECH_OK ||
         joints.components != 4 || joints.count != position.count ||
         (joints.type != GLTF_UNSIGNED_BYTE && joints.type != GLTF_UNSIGNED_SHORT)))
        return MOTECH_ERR_FORMAT;
    if (model->bone_count) {
        if (!get_uint(Com_JsonMember(primitive, "extras"), "bone", &bone) || bone >= model->bone_count)
            return MOTECH_ERR_FORMAT;
    } else if (joints.data || !get_uint_or(Com_JsonMember(primitive, "extras"), "bone", 0, &bone) || bone != 0) {
        return MOTECH_ERR_FORMAT;
    }
    if (joints.data) {
        for (uint32_t i = 0; i < position.count; ++i)
            if (accessor_joint(&joints, i, 0) >= model->bone_count) return MOTECH_ERR_FORMAT;
    }
    uint32_t flags = 0;
    uint32_t part_mode = 0;
    if (!get_uint_or(Com_JsonMember(primitive, "extras"), "flags", 0, &flags) ||
        !get_uint_or(Com_JsonMember(primitive, "extras"), "mode", 0, &part_mode))
        return MOTECH_ERR_FORMAT;
    for (uint32_t i = 0; i < indices.count; ++i)
        if (accessor_index(&indices, i) >= position.count) return MOTECH_ERR_FORMAT;
    /* A part the game lights itself must carry its baked light: without it the walls would lose their colour unseen. */
    uint32_t baked_index = 0;
    Accessor baked = {0};
    if (Com_JsonContains(attributes, "_BAKED_LIGHT")) {
        if (!get_uint(attributes, "_BAKED_LIGHT", &baked_index) ||
            accessor_open(doc, glb, baked_index, &baked) != MOTECH_OK || baked.components != 4 ||
            baked.type != GLTF_FLOAT || baked.count != position.count)
            return MOTECH_ERR_FORMAT;
    } else if ((flags & (uint32_t)PACK_PART_CPU_LIT) != 0u && (flags & (uint32_t)PACK_PART_UNSHADED) == 0u) {
        return MOTECH_ERR_FORMAT;
    }

    R_Vertex *vertices = realloc(model->vertices, (size_t)(model->vertex_count + position.count) * sizeof *vertices);
    if (!vertices) return MOTECH_ERR_NOMEM;
    model->vertices = vertices;
    float (*normals)[3] = realloc(model->normals, (size_t)(model->vertex_count + position.count) * sizeof *normals);
    if (!normals) return MOTECH_ERR_NOMEM;
    model->normals = normals;
    float (*baked_light)[3] =
        realloc(model->baked, (size_t)(model->vertex_count + position.count) * sizeof *baked_light);
    if (!baked_light) return MOTECH_ERR_NOMEM;
    model->baked = baked_light;
    uint32_t *lit_slots = realloc(model->lit_slots, (size_t)(model->vertex_count + position.count) * sizeof *lit_slots);
    if (!lit_slots) return MOTECH_ERR_NOMEM;
    model->lit_slots = lit_slots;
    if (joints.data || model->vertex_bones) {
        const bool had_bones = model->vertex_bones != nullptr;
        uint16_t *vertex_bones =
            realloc(model->vertex_bones, (size_t)(model->vertex_count + position.count) * sizeof *vertex_bones);
        if (!vertex_bones) return MOTECH_ERR_NOMEM;
        model->vertex_bones = vertex_bones;
        if (!had_bones && model->vertex_count) {
            memset(model->vertex_bones, 0, (size_t)model->vertex_count * sizeof *model->vertex_bones);
            for (uint32_t p = 0; p < model->part_count; ++p) {
                const Pack_ModelPart *prev = &model->parts[p];
                for (uint32_t k = 0; k < prev->index_count; ++k)
                    model->vertex_bones[model->indices[prev->first_index + k]] = (uint16_t)prev->bone;
            }
        }
    }
    uint16_t *grown = realloc(model->indices, ((size_t)model->index_count + indices.count) * sizeof *grown);
    if (!grown) return MOTECH_ERR_NOMEM;
    model->indices = grown;
    Pack_ModelPart *parts = realloc(model->parts, ((size_t)model->part_count + 1) * sizeof *parts);
    if (!parts) return MOTECH_ERR_NOMEM;
    model->parts = parts;

    for (uint32_t i = 0; i < position.count; ++i) {
        R_Vertex *vertex = &model->vertices[model->vertex_count + i];
        for (uint32_t c = 0; c < 3; ++c) vertex->position[c] = accessor_float(&position, i, c);
        for (uint32_t c = 0; c < 4; ++c)
            vertex->color[c] = color.data && c < color.components ? accessor_float(&color, i, c) : 1.0f;
        for (uint32_t c = 0; c < 2; ++c) vertex->uv[c] = uv.data ? accessor_float(&uv, i, c) : 0.0f;
        for (uint32_t c = 0; c < 3; ++c)
            model->normals[model->vertex_count + i][c] = normal.data ? accessor_float(&normal, i, c) : 0.0f;
        for (uint32_t c = 0; c < 3; ++c)
            model->baked[model->vertex_count + i][c] = baked.data ? accessor_float(&baked, i, c) : 0.0f;
        model->lit_slots[model->vertex_count + i] = PACK_LIT_NONE;
        if (model->vertex_bones)
            model->vertex_bones[model->vertex_count + i] =
                joints.data ? (uint16_t)accessor_joint(&joints, i, 0) : (uint16_t)bone;
    }
    /* The primitives share their accessors, so only a vertex this part draws takes a slot. */
    for (uint32_t i = 0; i < indices.count; ++i) {
        const uint32_t source = accessor_index(&indices, i), vertex = model->vertex_count + source;
        model->indices[model->index_count + i] = (uint16_t)vertex;
        if (baked.data && accessor_float(&baked, source, 3) > 0.0f && model->lit_slots[vertex] == PACK_LIT_NONE)
            model->lit_slots[vertex] = model->lit_count++;
    }
    model->parts[model->part_count++] =
        (Pack_ModelPart){model->index_count, indices.count, material, bone, flags, part_mode};
    model->vertex_count += position.count;
    model->index_count += indices.count;
    return MOTECH_OK;
}

/**
 * Appends every primitive of every mesh of the document.
 * @param doc The glTF document.
 * @param glb The chunks.
 * @param model The model being built.
 * @return MOTECH_OK, MOTECH_ERR_FORMAT or MOTECH_ERR_NOMEM.
 */
static int read_meshes(const Com_Json *doc, const Glb *glb, Pack_Model *model)
{
    const Com_Json *meshes = Com_JsonMember(doc, "meshes");
    if (!Com_JsonIsArray(meshes)) return MOTECH_ERR_FORMAT;
    for (size_t m = 0; m < Com_JsonSize(meshes); ++m) {
        const Com_Json *primitives = Com_JsonMember(Com_JsonAt(meshes, m), "primitives");
        if (!Com_JsonIsArray(primitives)) return MOTECH_ERR_FORMAT;
        for (size_t p = 0; p < Com_JsonSize(primitives); ++p) {
            const Com_Json *primitive = Com_JsonAt(primitives, p);
            uint32_t material = 0;
            if (!get_uint(primitive, "material", &material)) return MOTECH_ERR_FORMAT;
            const int status = add_primitive(doc, glb, primitive, material, model);
            if (status != MOTECH_OK) return status;
        }
    }
    return model->part_count ? MOTECH_OK : MOTECH_ERR_FORMAT;
}

/**
 * Builds the model of one mesh of a level file. It holds the materials its primitives use and no others.
 * @param doc The glTF document.
 * @param glb The chunks.
 * @param mesh The glTF mesh object.
 * @param model The model being built.
 * @param why Receives the reason that refuses a material, unchanged for any other defect.
 * @param capacity Size of why.
 * @return MOTECH_OK, MOTECH_ERR_FORMAT or MOTECH_ERR_NOMEM.
 */
static int read_level_mesh(const Com_Json *doc, const Glb *glb, const Com_Json *mesh, Pack_Model *model, char *why,
                           size_t capacity)
{
    const Com_Json *primitives = Com_JsonMember(mesh, "primitives");
    const size_t count = Com_JsonIsArray(primitives) ? Com_JsonSize(primitives) : 0;
    if (!count) return MOTECH_ERR_FORMAT;
    uint32_t *used = calloc(count, sizeof *used); /* the file material of each model material */
    float (*tint)[4] = calloc(count, sizeof *tint);
    model->materials = calloc(count, sizeof *model->materials);
    int status = used && tint && model->materials ? MOTECH_OK : MOTECH_ERR_NOMEM;
    for (size_t p = 0; status == MOTECH_OK && p < count; ++p) {
        const Com_Json *primitive = Com_JsonAt(primitives, p);
        uint32_t source = 0, local = 0;
        if (!get_uint(primitive, "material", &source)) {
            status = MOTECH_ERR_FORMAT;
            break;
        }
        while (local < model->material_count && used[local] != source) ++local;
        if (local == model->material_count) {
            used[local] = source;
            ++model->material_count;
            status = read_level_material(item(Com_JsonMember(doc, "materials"), source), source,
                                         &model->materials[local], tint[local], why, capacity);
        }
        const uint32_t first = model->vertex_count;
        if (status == MOTECH_OK) status = add_primitive(doc, glb, primitive, local, model);
        for (uint32_t v = first; status == MOTECH_OK && v < model->vertex_count; ++v)
            for (uint32_t c = 0; c < 4; ++c) model->vertices[v].color[c] *= tint[local][c];
    }
    free(used);
    free(tint);
    return status;
}

/**
 * Reads the animation cue table of the root extras.
 * @param doc The glTF document.
 * @param model Receives events and event_count.
 * @return MOTECH_OK, MOTECH_ERR_FORMAT or MOTECH_ERR_NOMEM.
 */
static int read_events(const Com_Json *doc, Pack_Model *model)
{
    const Com_Json *extras = Com_JsonMember(doc, "extras");
    if (!Com_JsonContains(extras, "events")) return MOTECH_OK;
    const Com_Json *list = Com_JsonMember(extras, "events");
    const size_t count = Com_JsonSize(list);
    if (!Com_JsonIsArray(list)) return MOTECH_ERR_FORMAT;
    if (!count) return MOTECH_OK;
    model->events = calloc(count, sizeof *model->events);
    if (!model->events) return MOTECH_ERR_NOMEM;
    for (size_t i = 0; i < count; ++i) {
        const Com_Json *entry = Com_JsonAt(list, i);
        Pack_AnimEvent *event = &model->events[i];
        if (!Com_JsonIsObject(entry) || !get_uint(entry, "clip", &event->clip) ||
            !get_uint(entry, "frame", &event->frame) || !get_uint(entry, "cue", &event->cue) ||
            !Com_JsonIsNumber(Com_JsonMember(entry, "gain")))
            return MOTECH_ERR_FORMAT;
        event->gain = (float)Com_JsonGetNumber(Com_JsonMember(entry, "gain"));
        model->event_count = (uint32_t)(i + 1);
    }
    return MOTECH_OK;
}

/**
 * Builds a model from a GLB file held in memory.
 * @param bytes The file.
 * @param size The file length.
 * @param model Receives the model, empty on failure.
 * @return MOTECH_OK, MOTECH_ERR_FORMAT or MOTECH_ERR_NOMEM.
 */
static int model_parse(const uint8_t *bytes, size_t size, Pack_Model *model)
{
    Glb glb;
    int status = glb_split(bytes, size, &glb);
    if (status != MOTECH_OK) return status;
    Com_Json *doc = Com_JsonParse(glb.json, glb.json_size);
    if (!Com_JsonIsObject(doc)) {
        Com_JsonFree(doc);
        return MOTECH_ERR_FORMAT;
    }
    status = read_skin(doc, &glb, model);
    if (status == MOTECH_OK) status = read_materials(doc, model);
    if (status == MOTECH_OK) status = read_meshes(doc, &glb, model);
    if (status == MOTECH_OK) status = read_events(doc, model);
    Com_JsonFree(doc);
    if (status != MOTECH_OK) Pack_ModelFree(model);
    return status;
}

int Pack_ModelLoadLevel(const void *bytes, size_t size, Pack_Model **models, uint32_t *count, Com_Json **doc,
                        char *why, size_t capacity)
{
    *models = nullptr;
    *count = 0;
    *doc = nullptr;
    Glb glb;
    int status = glb_split(bytes, size, &glb);
    if (status != MOTECH_OK) return status;
    Com_Json *json = Com_JsonParse(glb.json, glb.json_size);
    const Com_Json *meshes = Com_JsonMember(json, "meshes");
    const size_t total = Com_JsonIsArray(meshes) ? Com_JsonSize(meshes) : 0;
    Pack_Model *built = total && total <= UINT32_MAX ? calloc(total, sizeof *built) : nullptr;
    if (!built) status = total ? MOTECH_ERR_NOMEM : MOTECH_ERR_FORMAT;
    for (size_t m = 0; status == MOTECH_OK && m < total; ++m)
        status = read_level_mesh(json, &glb, Com_JsonAt(meshes, m), &built[m], why, capacity);
    if (status != MOTECH_OK) {
        for (size_t m = 0; built && m < total; ++m) Pack_ModelFree(&built[m]);
        free(built);
        Com_JsonFree(json);
        return status;
    }
    *models = built;
    *count = (uint32_t)total;
    *doc = json;
    return MOTECH_OK;
}

int Pack_ModelLoadPath(const MoTechVfs *vfs, const char *path, Pack_Model *out)
{
    if (!out) return MOTECH_ERR_INVALID;
    *out = (Pack_Model){0};
    if (!vfs || !path) return MOTECH_ERR_INVALID;
    void *bytes = nullptr;
    size_t size = 0;
    const int read = motech_vfs_read(vfs, path, &bytes, &size);
    if (read == MOTECH_ERR_NOT_FOUND) (void)fprintf(stderr,"pack: %s is not in the pack\n", path);
    if (read != MOTECH_OK) return read;
    const int status = Pack_ModelLoadBytes(bytes, size, path, out);
    motech_vfs_free(bytes);
    return status;
}

int Pack_ModelLoadBytes(const void *bytes, size_t size, const char *name, Pack_Model *out)
{
    if (!out) return MOTECH_ERR_INVALID;
    *out = (Pack_Model){0};
    if (!bytes || !name) return MOTECH_ERR_INVALID;
    const int status = model_parse(bytes, size, out);
    if (status != MOTECH_OK) (void)fprintf(stderr,"pack: %s is not a valid model (%s)\n", name, motech_status_name(status));
    return status;
}

int Pack_ModelLoadVariant(MoTechVfs *vfs, uint32_t id, uint32_t variant, Pack_Model *out)
{
    char path[48];
    const int length = variant == 0 ? snprintf(path, sizeof path, "models/%04" PRIu32 ".glb", id)
                                    : snprintf(path, sizeof path, "models/%04" PRIu32 "_%02" PRIu32 ".glb", id, variant);
    if (length < 0 || (size_t)length >= sizeof path) return MOTECH_ERR_INVALID;
    return Pack_ModelLoadPath(vfs, path, out);
}

int Pack_ModelLoad(MoTechVfs *vfs, uint32_t id, Pack_Model *out)
{
    return Pack_ModelLoadVariant(vfs, id, 0u, out);
}

void Pack_ModelFree(Pack_Model *model)
{
    if (!model) return;
    free(model->vertices);
    free(model->vertex_bones);
    free(model->normals);
    free(model->baked);
    free(model->lit_slots);
    free(model->indices);
    free(model->parts);
    for (uint32_t i = 0; i < model->material_count; ++i) free(model->materials[i].images);
    free(model->materials);
    free(model->bind);
    free(model->events);
    *model = (Pack_Model){0};
}
