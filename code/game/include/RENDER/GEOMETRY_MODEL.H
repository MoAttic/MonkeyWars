#ifndef RENDER_GEOMETRY_MODEL_H
#define RENDER_GEOMETRY_MODEL_H
/**
 * @module Model registry of the game: imported GLB models loaded through Pack_ModelLoad on Sys_Jobs and drawn
 * through R_ModelDraw.
 *
 * A cache resource of a model holds one small block, the model key. The key is the cartridge source key the cache
 * requests the model by. Every request site registers the key with the portable object index of the model, the
 * 0 based index in root group 0 that names models/NNNN.glb. The registry keeps the Pack_Model and its renderer
 * handle for the session until Geometry_ModelsRelease.
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "renderer/r_public.h"

typedef struct MoTechVfs MoTechVfs;

/** Magic word that starts a model block held in a cache resource. */
#define GEOMETRY_MODEL_BLOCK_MAGIC 0x4D444C4Bu

/** Size in bytes of the block a model resource holds: the magic word and the key. */
#define GEOMETRY_MODEL_BLOCK_BYTES 8u

/**
 * One draw of a model part: placement, lighting and colours already chosen by the game.
 */
typedef struct GeometryDraw {
    const void *matrix;     /* one packed matrix record, or an array of bone records when bones is true */
    bool bones;             /* true when matrix is the array of bone records the model selects from */
    const uint8_t *lights;  /* light record: ambient bytes at 0, diffuse bytes at +8, signed direction bytes at +16, or null */
    uint8_t prim[4];        /* primitive colour */
    uint8_t env[4];         /* environment colour */
    R_BlendMode blend;      /* blend of the part */
    bool blend_forced;      /* true to use blend, false to take it from the part flags */
    bool zbuffer;           /* depth test */
    uint64_t owner;         /* interpolation owner key */
} GeometryDraw;

/**
 * Binds the virtual file system that Pack_ModelLoad reads models from. Called once at startup.
 * @param vfs Mounted MoTech virtual file system.
 */
void Geometry_ModelsBind(MoTechVfs *vfs);

/**
 * Returns the bound virtual file system.
 * @return The pointer given to Geometry_ModelsBind. Stops the game when none was bound.
 */
MoTechVfs *Geometry_ModelsVfs(void);

/**
 * Tells the registry which object index a cache source key names. Idempotent for equal pairs.
 * @param key Cartridge source key the cache requests the model by.
 * @param object_index Portable 0 based object index in root group 0.
 */
void Geometry_ModelKeyRegister(uint32_t key, uint32_t object_index);

/**
 * Loads the model of a registered key through Pack_ModelLoad as one Sys_Jobs job and waits for it. Stops the game
 * when the key was never registered or the pack has no such model.
 * @param key Cartridge source key.
 */
void Geometry_ModelLoad(uint32_t key);

/**
 * Releases every loaded model and its renderer handle.
 */
void Geometry_ModelsRelease(void);

/**
 * Returns how many parts a loaded model has.
 * @param key Cartridge source key of a loaded model.
 * @return Part count. Stops the game when the model is not loaded.
 */
uint32_t Geometry_ModelPartCount(uint32_t key);

/**
 * Returns the flag word of one part: 0x38 fade, bonus and glow bits, 3 and 4 owner visibility, 0x700 translucent,
 * 0x4000 intensity pass.
 * @param key Cartridge source key of a loaded model.
 * @param part Part index.
 * @return Flag word of the part.
 */
uint32_t Geometry_ModelPartFlags(uint32_t key, uint32_t part);

/**
 * Draws one part of a loaded model through R_ModelDraw.
 * @param key Cartridge source key of a loaded model.
 * @param part Part index.
 * @param draw Placement, lighting and colours.
 * @return MOTECH_OK or a negative MoTechStatus code.
 */
int Geometry_ModelDrawPart(uint32_t key, uint32_t part, const GeometryDraw *draw);

/**
 * Reads the key out of the model block of a cache resource.
 * @param pack Resource bytes of the model.
 * @return The key. Stops the game when the block magic is wrong.
 */
uint32_t Geometry_ModelBlockKey(const void *pack);

/**
 * Writes the model block into resource bytes.
 * @param pack Destination of at least GEOMETRY_MODEL_BLOCK_BYTES bytes.
 * @param key Cartridge source key.
 */
void Geometry_ModelBlockWrite(void *pack, uint32_t key);

#endif
