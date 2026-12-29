/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Pack GLB model reader for meshes, skins, materials, and animation cue events.
 */
#ifndef PACK_MODEL_H
#define PACK_MODEL_H

#include <stdint.h>

#include "motech/pack.h"
#include "motech/status.h"
#include "renderer/r_public.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Texture wrap of a material axis, from the glTF sampler. */
enum {
    PACK_WRAP_REPEAT = 0,
    PACK_WRAP_CLAMP = 1,
    PACK_WRAP_MIRROR = 2
};

/** Texture filter of a material, from the glTF sampler magnification filter. */
enum {
    PACK_FILTER_NEAREST = 0,
    PACK_FILTER_LINEAR = 1
};

/** Alpha mode of a material, from the glTF alphaMode. */
enum {
    PACK_ALPHA_OPAQUE = 0,
    PACK_ALPHA_MASK = 1,
    PACK_ALPHA_BLEND = 2
};

/** How a material passes from one image to the next while a draw cycles them, from the extras member interp. */
enum {
    PACK_INTERP_AUTO = 0,  /* as the setting r_texAnimInterp says */
    PACK_INTERP_BLEND = 1, /* always fades each image into the next */
    PACK_INTERP_STEP = 2   /* always shows one whole image at a time */
};

/** Face culling of a material, from the glTF doubleSided flag. Matches R_CullMode so R_ModelRegister forwards it directly. */
enum {
    PACK_CULL_NONE = R_CULL_NONE,
    PACK_CULL_BACK = R_CULL_BACK
};
_Static_assert(PACK_WRAP_REPEAT == R_WRAP_REPEAT && PACK_WRAP_CLAMP == R_WRAP_CLAMP && PACK_WRAP_MIRROR == R_WRAP_MIRROR,
               "PACK_WRAP must match R_Wrap");
_Static_assert(PACK_FILTER_NEAREST == R_FILTER_NEAREST && PACK_FILTER_LINEAR == R_FILTER_LINEAR,
               "PACK_FILTER must match R_Filter");
_Static_assert(PACK_ALPHA_OPAQUE == R_ALPHA_OPAQUE && PACK_ALPHA_MASK == R_ALPHA_MASK && PACK_ALPHA_BLEND == R_ALPHA_BLEND,
               "PACK_ALPHA must match R_AlphaMode");
_Static_assert(PACK_CULL_NONE == R_CULL_NONE && PACK_CULL_BACK == R_CULL_BACK, "PACK_CULL must match R_CullMode");

/** Room for one image path of a material, its end included. */
enum { PACK_IMAGE_PATH_BYTES = 128 };

typedef struct Com_Json Com_Json;

/**
 * Material description parsed from a pack GLB model.
 * images holds the pack path of every variation of the texture, image_count of them, null for an untextured material.
 * A draw asks for one by number (R_ModelState variation), so one wall model is stone in one arena and metal in another.
 * The first is the glTF base color image. frame_ticks is how many game frames each image shows when a draw cycles them.
 * interp says whether such a draw fades each image into the next, PACK_INTERP_AUTO when the extras name no mode.
 * prim and env are the two colours of the material in the cartridge. The part flags say how the draw mixes them.
 * normal_image is the pack path of the glTF normalTexture, empty for a material that names none. It then takes the map beside
 * each image, if there is one (Pack_NormalLoad).
 * blend_mode is the importer's own blend selector from the material extras, 0 when the extras name none.
 */
typedef struct R_MaterialDef {
    char (*images)[PACK_IMAGE_PATH_BYTES];
    char normal_image[PACK_IMAGE_PATH_BYTES];
    uint32_t image_count;
    uint32_t frame_ticks;
    uint32_t interp;
    uint32_t wrap_u;
    uint32_t wrap_v;
    uint32_t filter;
    uint32_t alpha_mode;
    float alpha_cutoff;
    uint32_t blend_mode;
    uint32_t cull_mode;
    uint8_t prim[4];
    uint8_t env[4];
} R_MaterialDef;

/** The lit slot of a vertex the game does not light. */
#define PACK_LIT_NONE UINT32_MAX

/** Part flag bits that choose the shading. A part with neither is lit by the light record of its draw. */
enum {
    PACK_PART_UNSHADED = 0x02, /* the combiner has no shade term, nothing lights the vertices */
    PACK_PART_CPU_LIT = 0x40,  /* the game lights the vertices from the light volumes and the baked light */
    PACK_PART_FADES = 0x100,   /* the prim alpha fades the part, and at zero the part is not drawn */
    PACK_PART_DUOTONE = 0x400, /* the texel runs from the env colour to the prim colour */
    PACK_PART_SIGNAL = 0x8000  /* the monochrome view draws the part in one bright colour with no texture */
};

/**
 * One indexed mesh primitive belonging to a bone and material.
 */
typedef struct Pack_ModelPart {
    uint32_t first_index;
    uint32_t index_count;
    uint32_t material;
    uint32_t bone;
    uint32_t flags; /* primitive extras.flags: the part material flag word, 0 when the extras name none */
    uint32_t mode;  /* primitive extras.mode: the part material byte 6 mode selector, 0 when the extras name none */
} Pack_ModelPart;

/**
 * Audio cue trigger attached to an animation clip and frame in GLB extras.
 */
typedef struct Pack_AnimEvent {
    uint32_t clip;
    uint32_t frame;
    uint32_t cue;
    float gain;
} Pack_AnimEvent;

/**
 * Loaded native mesh, skeleton bind pose, materials, and animation cue table.
 */
typedef struct Pack_Model {
    R_Vertex *vertices;
    float (*normals)[3]; /* per-vertex authored normal, zero for a stored colour or a normal that faces no light */
    float (*baked)[3];   /* per-vertex signed baked light, 255 is full scale, zero without one */
    uint32_t *lit_slots; /* per-vertex index below lit_count of a vertex the game lights, PACK_LIT_NONE for the rest */
    uint32_t lit_count;
    uint16_t *vertex_bones; /* per-vertex bone index from JOINTS_0 component 0, or nullptr when unskinned */
    uint32_t vertex_count;
    uint16_t *indices;
    uint32_t index_count;
    Pack_ModelPart *parts;
    uint32_t part_count;
    R_MaterialDef *materials;
    uint32_t material_count;
    float (*bind)[16];
    uint32_t bone_count;
    Pack_AnimEvent *events;
    uint32_t event_count;
} Pack_Model;

/**
 * Loads models/NNNN.glb from the mounted MoTech VFS.
 * @param vfs Mounted MoTech virtual file system.
 * @param id Numeric model identifier.
 * @param out Destination Pack_Model populated on success.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for a missing file (reported on stderr), MOTECH_ERR_INVALID for a bad
 * argument, MOTECH_ERR_FORMAT for a file that is no valid GLB model, or MOTECH_ERR_NOMEM. The model is empty on failure.
 */
int Pack_ModelLoad(MoTechVfs *vfs, uint32_t id, Pack_Model *out);

/**
 * Loads models/NNNN.glb (variant 0) or models/NNNN_VV.glb (variant > 0) from the mounted MoTech VFS.
 * @param vfs Mounted MoTech virtual file system.
 * @param id Numeric model identifier.
 * @param variant 0 based variant index within the object.
 * @param out Destination Pack_Model populated on success.
 * @return The statuses of Pack_ModelLoad.
 */
int Pack_ModelLoadVariant(MoTechVfs *vfs, uint32_t id, uint32_t variant, Pack_Model *out);

/**
 * Loads one GLB model from any pack path, the reader that Pack_ModelLoad and Pack_LevelOpen share.
 * Bones come from skins[0] (the inverse bind matrices), a part names its bone in the primitive extras, and the
 * animation cues are the events array of the root extras.
 * @param vfs Mounted MoTech virtual file system.
 * @param path Pack-relative path of a .glb file.
 * @param out Destination Pack_Model populated on success.
 * @return The statuses of Pack_ModelLoad.
 */
int Pack_ModelLoadPath(const MoTechVfs *vfs, const char *path, Pack_Model *out);

/**
 * Reads a model from the bytes of a .glb file already in memory.
 * @param bytes The file.
 * @param size Its length.
 * @param name What a refusal calls it on stderr.
 * @param out Destination Pack_Model populated on success.
 * @return The statuses of Pack_ModelLoad.
 */
int Pack_ModelLoadBytes(const void *bytes, size_t size, const char *name, Pack_Model *out);

/**
 * Builds one model for each mesh of a level GLB held in memory. A level material names its images in its extras and
 * has no prim, env or glTF texture: it gets white prim and black env, and a plain one puts its baseColorFactor into
 * the vertex colours.
 * @param bytes The file.
 * @param size The file length.
 * @param models Receives the models, one for each mesh. Each is freed with Pack_ModelFree, the array with free.
 * @param count Receives their number.
 * @param doc Receives the glTF document for the nodes, freed with Com_JsonFree.
 * @param why Receives the reason that refuses a material extra the reader does not know, unchanged otherwise.
 * @param capacity Size of why.
 * @return MOTECH_OK, MOTECH_ERR_FORMAT or MOTECH_ERR_NOMEM. All other outputs are empty on failure.
 */
int Pack_ModelLoadLevel(const void *bytes, size_t size, Pack_Model **models, uint32_t *count, Com_Json **doc,
                        char *why, size_t capacity);

/**
 * Releases all heap arrays owned by a Pack_Model and zeros the struct.
 * @param model Model to release.
 */
void Pack_ModelFree(Pack_Model *model);

#ifdef __cplusplus
}
#endif

#endif
