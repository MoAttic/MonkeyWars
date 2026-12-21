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

/**
 * Material description parsed from a pack GLB model.
 */
typedef struct R_MaterialDef {
    char image_path[128];
    uint32_t wrap_u;
    uint32_t wrap_v;
    uint32_t filter;
    uint32_t alpha_mode;
    float alpha_cutoff;
    uint32_t blend_mode;
    uint32_t cull_mode;
} R_MaterialDef;

/**
 * One indexed mesh primitive belonging to a bone and material.
 */
typedef struct Pack_ModelPart {
    uint32_t first_index;
    uint32_t index_count;
    uint32_t material;
    uint32_t bone;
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
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND, or MOTECH_ERR_INVALID.
 */
int Pack_ModelLoad(MoTechVfs *vfs, uint32_t id, Pack_Model *out);

/**
 * Releases all heap arrays owned by a Pack_Model and zeros the struct.
 * @param model Model to release.
 */
void Pack_ModelFree(Pack_Model *model);

#ifdef __cplusplus
}
#endif

#endif
