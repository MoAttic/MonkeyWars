/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "fixtures.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "support.h"
#include "../test_text.h"

const char *const FX_MODEL_JSON =
    "{\"asset\":{\"version\":\"2.0\"},"
    "\"extras\":{\"events\":[{\"clip\":1,\"frame\":4,\"cue\":9,\"gain\":0.5},"
    "{\"clip\":2,\"frame\":0,\"cue\":3,\"gain\":1}]},"
    /* views 0 to 10 */
    "\"bufferViews\":[{\"buffer\":0,\"byteOffset\":0,\"byteLength\":48},"
    "{\"buffer\":0,\"byteOffset\":48,\"byteLength\":32},"
    "{\"buffer\":0,\"byteOffset\":80,\"byteLength\":12},"
    "{\"buffer\":0,\"byteOffset\":92,\"byteLength\":16},"
    "{\"buffer\":0,\"byteOffset\":108,\"byteLength\":16},"
    "{\"buffer\":0,\"byteOffset\":124,\"byteLength\":64},"
    "{\"buffer\":0,\"byteOffset\":188,\"byteLength\":128},"
    "{\"buffer\":0,\"byteOffset\":316,\"byteLength\":48},"
    "{\"buffer\":0,\"byteOffset\":364,\"byteLength\":3},"
    "{\"buffer\":0,\"byteOffset\":368,\"byteLength\":12},"
    "{\"buffer\":0,\"byteOffset\":380,\"byteLength\":32,\"byteStride\":8}],"
    /* accessors 0 to 10 */
    "\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":4,\"type\":\"VEC3\"},"
    "{\"bufferView\":1,\"componentType\":5126,\"count\":4,\"type\":\"VEC2\"},"
    "{\"bufferView\":2,\"componentType\":5123,\"count\":6,\"type\":\"SCALAR\"},"
    "{\"bufferView\":3,\"componentType\":5121,\"count\":4,\"type\":\"VEC4\",\"normalized\":true},"
    "{\"bufferView\":4,\"componentType\":5121,\"count\":4,\"type\":\"VEC4\"},"
    "{\"bufferView\":5,\"componentType\":5126,\"count\":4,\"type\":\"VEC4\"},"
    "{\"bufferView\":6,\"componentType\":5126,\"count\":2,\"type\":\"MAT4\"},"
    "{\"bufferView\":7,\"componentType\":5126,\"count\":4,\"type\":\"VEC3\"},"
    "{\"bufferView\":8,\"componentType\":5121,\"count\":3,\"type\":\"SCALAR\"},"
    "{\"bufferView\":9,\"componentType\":5125,\"count\":3,\"type\":\"SCALAR\"},"
    "{\"bufferView\":10,\"componentType\":5123,\"count\":4,\"type\":\"VEC2\",\"normalized\":true}],"
    "\"skins\":[{\"joints\":[0,1],\"inverseBindMatrices\":6}],"
    "\"images\":[{\"uri\":\"textures/fx/a.png\"},{\"uri\":\"textures/fx/c.png\"}],"
    "\"samplers\":[{\"wrapS\":33071,\"wrapT\":33648,\"magFilter\":9728}],"
    "\"textures\":[{\"sampler\":0,\"source\":0},{\"source\":1}],"
    "\"materials\":[{\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":0}},"
    "\"alphaMode\":\"MASK\",\"alphaCutoff\":0.25,\"doubleSided\":true,"
    "\"extras\":{\"blend_mode\":3,\"prim\":[255,40,20,178],\"env\":[60,0,0,127],"
    "\"frame_ticks\":5,\"variations\":[\"textures/fx/a.png\",\"textures/fx/b.png\"]}},"
    "{\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":1}},\"alphaMode\":\"BLEND\","
    "\"extras\":{\"prim\":[255,40,20,178],\"env\":[60,0,0,127],"
    "\"frame_ticks\":0,\"variations\":[\"textures/fx/c.png\"]}}],"
    "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0,\"TEXCOORD_0\":1,\"NORMAL\":7},"
    "\"indices\":2,\"material\":0,\"extras\":{\"bone\":0}}]},"
    "{\"primitives\":[{\"attributes\":{\"POSITION\":0,\"COLOR_0\":3,\"JOINTS_0\":4,"
    "\"_BAKED_LIGHT\":5},\"indices\":8,\"material\":1,"
    "\"extras\":{\"bone\":1,\"flags\":64,\"mode\":2}},"
    "{\"attributes\":{\"POSITION\":0,\"TEXCOORD_0\":10},\"indices\":9,\"material\":0,\"mode\":4,"
    "\"extras\":{\"bone\":1}}]}]}";

static void put_floats(uint8_t *at, const float *values, size_t count) {
    memcpy(at, values, count * sizeof *values);
}

void Fx_ModelBin(uint8_t bin[static FX_BIN_BYTES]) {
    static const float positions[12] = {0, 0, 0, 1, 0, 0, 0, 1, 0, 1, 1, 0};
    static const float uvs[8] = {0, 0, 1, 0, 0, 1, 1, 1};
    static const uint16_t indices[6] = {0, 1, 2, 2, 1, 3};
    static const uint8_t colors[16] = {255, 0, 0,   255, 0,  255, 0,   255,
                                       0,   0, 255, 255, 51, 102, 153, 204};
    static const uint8_t joints[16] = {0, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0};
    static const float baked[16] = {255, 0, 0, 1, 0, 255, 0, 0, 0, 0, 255, 1, -255, 0, 0, 1};
    static const float normals[12] = {0, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0, 0};
    static const uint8_t byte_indices[3] = {0, 1, 2};
    static const uint32_t word_indices[3] = {1, 2, 3};
    float bind[32] = {0};
    for (size_t i = 0; i < 4; ++i)
        bind[i * 5] = bind[16 + i * 5] = 1.0f;
    bind[28] = 2.5f;
    memset(bin, 0, FX_BIN_BYTES);
    put_floats(bin, positions, 12);
    put_floats(bin + 48, uvs, 8);
    memcpy(bin + 80, indices, sizeof indices);
    memcpy(bin + 92, colors, sizeof colors);
    memcpy(bin + 108, joints, sizeof joints);
    put_floats(bin + 124, baked, 16);
    put_floats(bin + 188, bind, 32);
    put_floats(bin + 316, normals, 12);
    memcpy(bin + 364, byte_indices, sizeof byte_indices);
    memcpy(bin + 368, word_indices, sizeof word_indices);
    for (size_t i = 0; i < 4; ++i) {
        const uint16_t uv[2] = {(uint16_t)(i * 21845u), 65535u};
        memcpy(bin + 380 + i * 8u, uv, sizeof uv);
    }
}

static void put_le(uint8_t *out, size_t *at, uint32_t value, unsigned bytes) {
    for (unsigned i = 0; i < bytes; ++i)
        out[(*at)++] = (uint8_t)(value >> (8u * i));
}

size_t Fx_Glb(uint8_t out[static FX_GLB_CAP], const char *json, const uint8_t *bin,
              size_t bin_size) {
    const size_t length = strlen(json);
    const size_t padded = (length + 3u) / 4u * 4u;
    const size_t total = 12u + 8u + padded + 8u + bin_size;
    if (total > FX_GLB_CAP)
        abort();
    size_t at = 0;
    put_le(out, &at, 0x46546C67u, 4);
    put_le(out, &at, 2, 4);
    put_le(out, &at, (uint32_t)total, 4);
    put_le(out, &at, (uint32_t)padded, 4);
    put_le(out, &at, 0x4E4F534Au, 4);
    memset(out + at, ' ', padded);
    for (size_t i = 0; i < length; ++i)
        out[at + i] = (uint8_t)json[i];
    at += padded;
    put_le(out, &at, (uint32_t)bin_size, 4);
    put_le(out, &at, 0x004E4942u, 4);
    memcpy(out + at, bin, bin_size);
    return at + bin_size;
}

size_t Fx_Model(uint8_t out[static FX_GLB_CAP]) {
    uint8_t bin[FX_BIN_BYTES];
    Fx_ModelBin(bin);
    return Fx_Glb(out, FX_MODEL_JSON, bin, sizeof bin);
}

size_t Fx_ModelWith(uint8_t out[static FX_GLB_CAP], const char *needle, const char *replacement) {
    char json[FX_GLB_CAP];
    const char *found = strstr(FX_MODEL_JSON, needle);
    Check_That(found != nullptr, needle, __FILE__, __LINE__);
    if (!found)
        return Fx_Model(out);
    Test_Text(json, sizeof json, "%.*s%s%s", (int)(found - FX_MODEL_JSON), FX_MODEL_JSON,
                   replacement, found + strlen(needle));
    uint8_t bin[FX_BIN_BYTES];
    Fx_ModelBin(bin);
    return Fx_Glb(out, json, bin, sizeof bin);
}

/* Digest of an array that may be absent, its presence included. */
static uint64_t array(uint64_t hash, const void *data, size_t size) {
    const uint8_t present = data != nullptr;
    hash = Digest_Bytes(hash, &present, 1);
    return data ? Digest_Bytes(hash, data, size) : hash;
}

uint64_t Fx_ModelDigest(uint64_t hash, const Pack_Model *model) {
    const uint32_t counts[] = {model->vertex_count,   model->index_count, model->part_count,
                               model->material_count, model->bone_count,  model->lit_count,
                               model->event_count};
    hash = Digest_Bytes(hash, counts, sizeof counts);
    hash = array(hash, model->vertices, model->vertex_count * sizeof *model->vertices);
    hash = array(hash, model->normals, model->vertex_count * sizeof *model->normals);
    hash = array(hash, model->baked, model->vertex_count * sizeof *model->baked);
    hash = array(hash, model->lit_slots, model->vertex_count * sizeof *model->lit_slots);
    hash = array(hash, model->vertex_bones, model->vertex_count * sizeof *model->vertex_bones);
    hash = array(hash, model->indices, model->index_count * sizeof *model->indices);
    hash = array(hash, model->parts, model->part_count * sizeof *model->parts);
    hash = array(hash, model->bind, model->bone_count * sizeof *model->bind);
    hash = array(hash, model->events, model->event_count * sizeof *model->events);
    for (uint32_t i = 0; i < model->material_count; ++i) {
        const R_MaterialDef *m = &model->materials[i];
        const uint32_t fields[] = {m->image_count, m->frame_ticks, m->wrap_u,     m->wrap_v,
                                   m->filter,      m->alpha_mode,  m->blend_mode, m->cull_mode};
        hash = Digest_Bytes(hash, fields, sizeof fields);
        hash = Digest_Bytes(hash, &m->alpha_cutoff, sizeof m->alpha_cutoff);
        hash = Digest_Bytes(hash, m->prim, sizeof m->prim);
        hash = Digest_Bytes(hash, m->env, sizeof m->env);
        hash = array(hash, m->images, m->image_count * sizeof *m->images);
    }
    return hash;
}

static uint32_t crc32_of(const uint8_t *data, size_t size) {
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < size; ++i) {
        crc ^= data[i];
        for (int bit = 0; bit < 8; ++bit)
            crc = crc >> 1u ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
    return ~crc;
}

size_t Fx_Zip(uint8_t out[static FX_ZIP_CAP], const FxEntry *entries, size_t count) {
    uint32_t offsets[16];
    size_t at = 0;
    if (count > 16u)
        abort();
    for (size_t i = 0; i < count; ++i) {
        const size_t name = strlen(entries[i].name);
        if (at + 30u + name + entries[i].size > FX_ZIP_CAP)
            abort();
        offsets[i] = (uint32_t)at;
        put_le(out, &at, 0x04034b50u, 4);
        put_le(out, &at, 20, 2);
        put_le(out, &at, 0, 4); /* flags, method */
        put_le(out, &at, 0, 4); /* time, date */
        put_le(out, &at, crc32_of(entries[i].data, entries[i].size), 4);
        put_le(out, &at, (uint32_t)entries[i].size, 4);
        put_le(out, &at, (uint32_t)entries[i].size, 4);
        put_le(out, &at, (uint32_t)name, 2);
        put_le(out, &at, 0, 2);
        memcpy(out + at, entries[i].name, name);
        at += name;
        if (entries[i].size)
            memcpy(out + at, entries[i].data, entries[i].size);
        at += entries[i].size;
    }
    const size_t directory = at;
    for (size_t i = 0; i < count; ++i) {
        const size_t name = strlen(entries[i].name);
        if (at + 46u + name + 22u > FX_ZIP_CAP)
            abort();
        put_le(out, &at, 0x02014b50u, 4);
        put_le(out, &at, 20, 2);
        put_le(out, &at, 20, 2);
        put_le(out, &at, 0, 4);
        put_le(out, &at, 0, 4);
        put_le(out, &at, crc32_of(entries[i].data, entries[i].size), 4);
        put_le(out, &at, (uint32_t)entries[i].size, 4);
        put_le(out, &at, (uint32_t)entries[i].size, 4);
        put_le(out, &at, (uint32_t)name, 2);
        put_le(out, &at, 0, 4); /* extra and comment lengths */
        put_le(out, &at, 0, 4); /* disk, internal attributes */
        put_le(out, &at, 0, 4); /* external attributes */
        put_le(out, &at, offsets[i], 4);
        memcpy(out + at, entries[i].name, name);
        at += name;
    }
    const size_t directory_size = at - directory;
    put_le(out, &at, 0x06054b50u, 4);
    put_le(out, &at, 0, 4);
    put_le(out, &at, (uint32_t)count, 2);
    put_le(out, &at, (uint32_t)count, 2);
    put_le(out, &at, (uint32_t)directory_size, 4);
    put_le(out, &at, (uint32_t)directory, 4);
    put_le(out, &at, 0, 2);
    return at;
}

size_t Fx_ZipDirectory(const uint8_t *zip, size_t size) {
    const uint8_t *p = zip + size - 6u;
    return (size_t)p[0] | (size_t)p[1] << 8u | (size_t)p[2] << 16u | (size_t)p[3] << 24u;
}

void Fx_WriteFile(const char *path, const void *data, size_t size) {
    /* A new file each time: rewriting one in place makes ext4 flush it on close. */
    (void)unlink(path);
    FILE *file = fopen(path, "wb");
    if (!file) {
        perror(path);
        exit(2);
    }
    const size_t written = size ? fwrite(data, 1, size, file) : 0;
    if (fclose(file) != 0 || written != size) {
        perror(path);
        exit(2);
    }
}
