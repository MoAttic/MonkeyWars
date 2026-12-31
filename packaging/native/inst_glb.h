/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef INST_GLB_H
#define INST_GLB_H
/**
 * @module The pack's glTF 2.0 binary writer for models and level geometry.
 *
 * One mesh holds one primitive for each part. Vertex attributes are POSITION, NORMAL, TEXCOORD_0, COLOR_0 (unsigned
 * byte, normalized), with a skeleton JOINTS_0 and WEIGHTS_0, and last _BAKED_LIGHT (four floats: the signed light the
 * cartridge baked for the vertex, zero without one, and 1 for a vertex the game lights itself). Indices are unsigned short. skins[0] holds the inverse
 * bind matrices. A material names its first image by pack relative uri and carries its sampler, alpha mode, double sided
 * flag and extras.blend_mode. A textured material lists the image of every texture variation in extras.variations and the
 * game frames each one shows in extras.frame_ticks. A primitive carries extras.bone. The root extras hold the animation
 * events.
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* glTF sampler codes. */
enum {
    INST_GLB_REPEAT = 10497,
    INST_GLB_CLAMP = 33071,
    INST_GLB_MIRROR = 33648,
    INST_GLB_NEAREST = 9728,
    INST_GLB_LINEAR = 9729
};

typedef enum { INST_GLB_OPAQUE, INST_GLB_MASK, INST_GLB_BLEND } InstGlbAlpha;

/** One vertex with its final normalized UV. */
typedef struct {
    float position[3];
    float normal[3];
    float uv[2];
    uint8_t color[4];
    float baked[4]; /* _BAKED_LIGHT: the signed baked light, 255 is full scale, then 1 for a vertex the game lights */
    uint16_t joints[4];
    float weights[4];
} InstGlbVertex;

/** One indexed run of triangles drawn with one material under one bone. */
typedef struct {
    uint32_t first_index, index_count, material, bone;
    uint32_t flags; /* the cartridge's part material flag word, written as primitive extras.flags */
    uint32_t mode;  /* the cartridge's part material mode byte, written as primitive extras.mode */
} InstGlbPart;

/** Room for one image path, its end included. */
enum { INST_GLB_IMAGE_BYTES = 128 };

/** One material. images holds the pack relative PNG path of every texture variation, none for an untextured material. */
typedef struct {
    char (*images)[INST_GLB_IMAGE_BYTES];
    uint32_t image_count;
    uint32_t frame_ticks; /* game frames each image shows when a draw cycles them, not 0 with more than one image */
    uint32_t wrap_s, wrap_t, filter;
    InstGlbAlpha alpha;
    float alpha_cutoff;
    uint32_t blend_mode;
    bool double_sided;
    uint8_t prim[4], env[4]; /* the two colours of the cartridge material, written as extras.prim and extras.env */
} InstGlbMaterial;

/** One audio cue fired at a frame of an animation clip. */
typedef struct {
    uint32_t clip, frame, cue;
    float gain;
} InstGlbEvent;

/** A model as the writer takes it. The arrays are borrowed. bind holds bone_count inverse bind matrices in glTF
 * (column major) order. */
typedef struct {
    const InstGlbVertex *vertices;
    uint32_t vertex_count;
    const uint16_t *indices;
    uint32_t index_count;
    const InstGlbPart *parts;
    uint32_t part_count;
    const InstGlbMaterial *materials;
    uint32_t material_count;
    const float (*bind)[16];
    uint32_t bone_count;
    const InstGlbEvent *events;
    uint32_t event_count;
} InstGlbModel;

/**
 * Builds the GLB file of a model.
 *
 * @param model The model. Counts, indices, parts, materials, bones and joints are all checked.
 * @param out Receives a malloc'd file, freed by the caller.
 * @param size Receives its length.
 * @return 0 on success, -1 with errno EINVAL for a model that does not hold together, ENOMEM when memory is gone.
 */
int inst_glb_build(const InstGlbModel *model, uint8_t **out, size_t *size);
#endif
