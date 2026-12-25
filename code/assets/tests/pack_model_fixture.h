/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module One triangle model as a GLB file: a skin of one bone, one textured material and one animation cue.
 */
#ifndef PACK_MODEL_FIXTURE_H
#define PACK_MODEL_FIXTURE_H

#include "pack_fixture.h"

/** The texture variations of the fixture material. */
#define FX_MODEL_VARIATIONS "\"textures/ui/skin.png\",\"textures/ui/skin_1.png\""

/** The glTF JSON of the fixture model, the binary chunk is 168 bytes. */
#define FX_MODEL_JSON                                                                                              \
    "{\"asset\":{\"version\":\"2.0\"},"                                                                            \
    "\"extras\":{\"events\":[{\"clip\":1,\"frame\":4,\"cue\":9,\"gain\":0.5}]},"                                   \
    "\"buffers\":[{\"byteLength\":168}],"                                                                          \
    "\"bufferViews\":[{\"buffer\":0,\"byteOffset\":0,\"byteLength\":36},{\"buffer\":0,\"byteOffset\":36,"          \
    "\"byteLength\":24},{\"buffer\":0,\"byteOffset\":60,\"byteLength\":6},{\"buffer\":0,\"byteOffset\":68,"        \
    "\"byteLength\":64},{\"buffer\":0,\"byteOffset\":132,\"byteLength\":36}],"                                                                                         \
    "\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\"},"                      \
    "{\"bufferView\":1,\"componentType\":5126,\"count\":3,\"type\":\"VEC2\"},"                                     \
    "{\"bufferView\":2,\"componentType\":5123,\"count\":3,\"type\":\"SCALAR\"},"                                   \
    "{\"bufferView\":3,\"componentType\":5126,\"count\":1,\"type\":\"MAT4\"},"                                    \
    "{\"bufferView\":4,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\"}],"                      \
    "\"skins\":[{\"joints\":[0],\"inverseBindMatrices\":3}],"                                                      \
    "\"images\":[{\"uri\":\"textures/ui/skin.png\"}],"                                                             \
    "\"samplers\":[{\"wrapS\":33071,\"wrapT\":10497,\"magFilter\":9728}],"                                         \
    "\"textures\":[{\"sampler\":0,\"source\":0}],"                                                                 \
    "\"materials\":[{\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":0}},\"alphaMode\":\"MASK\","        \
    "\"alphaCutoff\":0.25,\"doubleSided\":true,\"extras\":{\"blend_mode\":3,"                                        \
    "\"prim\":[255,40,20,178],\"env\":[60,0,0,127],"                                                            \
    "\"frame_ticks\":5,\"variations\":[" FX_MODEL_VARIATIONS "]}}],"                                              \
    "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0,\"TEXCOORD_0\":1,\"NORMAL\":4},\"indices\":2,"                \
    "\"material\":0,\"extras\":{\"bone\":0,\"flags\":16640}}]}]}"

/**
 * Builds the fixture model.
 * @param out The file buffer, at least 4096 bytes.
 * @param last_index The third index of the triangle, 2 for a valid file and 7 for an index past the vertices.
 * @return The file size.
 */
[[maybe_unused]] static size_t fx_model(uint8_t *out, uint16_t last_index)
{
    uint8_t bin[168] = {0};
    const float vertices[9] = {0, 0, 0, 1, 0, 0, 0, 1, 0};
    const float uvs[6] = {0, 0, 1, 0, 0, 1};
    const float normals[9] = {0, 0, 1, 0, 0, 0, 0, 1, 0}; /* vertex 1 is baked: no normal */
    const uint16_t indices[3] = {0, 1, last_index};
    float identity[16] = {0};
    for (size_t i = 0; i < 4; ++i) identity[i * 5] = 1.0f;
    memcpy(bin, vertices, sizeof vertices);
    memcpy(bin + 36, uvs, sizeof uvs);
    memcpy(bin + 60, indices, sizeof indices);
    memcpy(bin + 68, identity, sizeof identity);
    memcpy(bin + 132, normals, sizeof normals);
    return fx_glb(out, FX_MODEL_JSON, bin, sizeof bin);
}

#endif
