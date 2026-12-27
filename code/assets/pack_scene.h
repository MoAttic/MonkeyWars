/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The scene of a level GLB: one model for each mesh and one placed node for each node with a mesh.
 */
#ifndef PACK_SCENE_H
#define PACK_SCENE_H

#include <stddef.h>
#include <stdint.h>

#include "assets/pack_model.h"

#ifdef __cplusplus
extern "C" {
#endif

/** One drawn node. */
typedef struct Pack_SceneNode {
    uint32_t model;        /* index into models */
    float matrix[16];      /* column major, metres, the matrices of the parents multiplied in */
    float low[3], high[3]; /* world box in metres */
    int32_t variation;     /* the image each material shows, or R_VARIATION_CYCLE to run through them */
    char name[32];         /* empty for most */
} Pack_SceneNode;

/** The models and nodes of one level file. */
typedef struct Pack_Scene {
    Pack_Model *models; /* one for each mesh of the file */
    uint32_t model_count;
    Pack_SceneNode *nodes; /* one for each node with a mesh, in file order */
    uint32_t node_count;
} Pack_Scene;

/**
 * Loads a level GLB.
 * @param vfs Mounted MoTech virtual file system.
 * @param path Pack path of the file.
 * @param out Receives the scene, empty on failure.
 * @param why Receives one line with the file and the reason on failure. A refused node is named by number and name.
 * @param capacity Size of why.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
int Pack_SceneLoad(MoTechVfs *vfs, const char *path, Pack_Scene *out, char *why, size_t capacity);

/**
 * Releases a scene and zeros the struct.
 * @param scene Scene to release.
 */
void Pack_SceneFree(Pack_Scene *scene);

#ifdef __cplusplus
}
#endif

#endif
