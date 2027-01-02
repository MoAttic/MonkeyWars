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

#include "renderer/r_model.h"
#include "renderer/r_public.h"

typedef struct MoTechVfs MoTechVfs;
struct Pack_Model;
struct LitModel;
struct GeometryLook;

/**
 * The texture variation of a draw that flickers: the images of a material step by the game clock as in
 * R_VARIATION_CYCLE, counted in one byte, and the first frame of every step shows a random image.
 */
enum { GEOMETRY_VARIATION_FLICKER = -2 };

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
    struct LitModel *lit;   /* light of the placed model for the vertices the game lights, or null */
    int32_t variation;      /* texture variation: from 0 up, R_VARIATION_CYCLE or GEOMETRY_VARIATION_FLICKER */
    const struct GeometryLook *look; /* one look for every part, or null to give each part the look of its material */
    R_BlendMode blend;      /* blend of the part */
    bool blend_forced;      /* true to use blend, false to take it from the part flags */
    bool zbuffer;           /* depth test */
    uint64_t caster;        /* the body the part belongs to, which casts one shadow, or 0 to cast none */
    bool pickup;            /* an item to pick up, which the light of a level never leaves dark */
    uint32_t bake;          /* piece of the level's baked light, counted from 1, or 0 */
    bool level;             /* a placed level prop, welded to the level lattice (renderer/r_weld.h) */
    bool solid;             /* nothing shows through: its translucent parts draw with the opaque ones */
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
 * Tells the registry which object index and model variant a cache source key names. Idempotent for equal triples.
 * @param key Cartridge source key the cache requests the model by.
 * @param object_index Portable 0 based object index in root group 0.
 * @param variant_index Portable 0 based variant index in section 1 of the object.
 */
void Geometry_ModelKeyRegisterVariant(uint32_t key, uint32_t object_index, uint32_t variant_index);

/**
 * Resolves a cartridge object directory key through the world's indexed directory and registers the model key.
 * Stops the game when the object directory key is not present in the indexed directory.
 * @param key Cartridge source key the cache requests the model by.
 * @param resource_key Object directory key returned by Scene_GetIndexedModelResource.
 */
void Geometry_ModelKeyRegisterIndexedResource(uint32_t key, int32_t resource_key);

/**
 * Resolves a cartridge object directory key through the world's indexed directory and registers the model key and variant.
 * @param key Cartridge source key the cache requests the model by.
 * @param resource_key Object directory key returned by Scene_GetIndexedModelResource.
 * @param variant_index Portable 0 based variant index in section 1 of the object.
 */
void Geometry_ModelKeyRegisterIndexedVariant(uint32_t key, int32_t resource_key, uint32_t variant_index);

/**
 * Loads the model of a registered key through Pack_ModelLoad as one Sys_Jobs job and waits for it. Stops the game
 * when the key was never registered or the pack has no such model.
 * @param key Cartridge source key.
 */
void Geometry_ModelLoad(uint32_t key);

/** Keys from here up name pack models, beside the cartridge keys. */
#define GEOMETRY_PACK_KEY 0xF0000000u
/* Takes a loaded model under a key from GEOMETRY_PACK_KEY up, with the handle R_ModelRegister gave for it on any thread. The
 * registry owns the arrays and the handle from then on and *model is empty. It stops the game when the key is taken or the
 * renderer refused the model. */
void Geometry_ModelAdopt(uint32_t key, R_ModelHandle handle, struct Pack_Model *model);
bool Geometry_ModelHeld(uint32_t key); /* false after a live reload released the models */
/* Releases one adopted model and its renderer handle. A key that holds no model is left as it is. */
void Geometry_ModelDrop(uint32_t key);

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
 * Returns the loaded Pack_Model for a model key (for collision mesh traversal).
 * @param key Cartridge source key of a loaded model.
 * @return Pointer to the loaded Pack_Model. Stops the game when the model is not loaded.
 */
const struct Pack_Model *Geometry_ModelPack(uint32_t key);

/** A model as a sweep meets it: the mesh, for each of its parts the tree of boxes over its triangles, and how far it all reaches. */
typedef struct Geometry_Solid {
    const struct Pack_Model *model;
    struct Com_TriTree *trees;
    float reach[3];
} Geometry_Solid;

/**
 * Returns the solid mesh of a loaded model.
 * @param key Cartridge source key of a loaded model.
 * @return The mesh, which stands until the model is dropped. Stops the game when the model is not loaded.
 */
const Geometry_Solid *Geometry_ModelSolid(uint32_t key);

/**
 * Makes the solid mesh of a model.
 * @param model The model, whose triangles stay as they are from now on.
 * @return The mesh, which Geometry_SolidFree ends. Stops the game when memory ran out.
 */
Geometry_Solid Geometry_SolidMake(const struct Pack_Model *model);

/**
 * Frees the trees of a solid mesh, before its model goes.
 * @param solid The mesh, empty afterwards. An empty one is left alone.
 */
void Geometry_SolidFree(Geometry_Solid *solid);

/**
 * Returns the flag word of one part: 0x38 fade, bonus and glow bits, 3 and 4 owner visibility, 0x700 translucent,
 * 0x4000 intensity pass.
 * @param key Cartridge source key of a loaded model.
 * @param part Part index.
 * @return Flag word of the part.
 */
uint32_t Geometry_ModelPartFlags(uint32_t key, uint32_t part);

/** A model looked up for the parts of one draw. It lasts until the next model is opened. */
typedef struct GeometryOpenModel {
    struct GeometryEntry *entry;
    const struct Pack_Model *pack;
    uint8_t sweeps[2];   /* one bit for each sweep that has a part (Geometry_PartSweep), of a draw that is not solid and of a solid one */
    float (*bones)[16];  /* the bones of the draw once its first part showed, else null */
} GeometryOpenModel;

/**
 * Looks a loaded model up. Stops the game when it is not loaded.
 * @param key Cartridge source key of a loaded model.
 * @param open Receives the model.
 */
void Geometry_ModelOpen(uint32_t key, GeometryOpenModel *open);

/**
 * Draws one part of an open model through R_ModelDraw. The first part that shows reads the bones and publishes them as poses
 * of the owner, and the others take the same ones.
 * @param open The model.
 * @param part Part index.
 * @param draw Placement, lighting and colours. Every part of an open model has the same placement and owner.
 * @return MOTECH_OK or a negative MoTechStatus code.
 */
int Geometry_ModelDrawPart(GeometryOpenModel *open, uint32_t part, const GeometryDraw *draw);

/**
 * Hands the walls of a placed level prop to the light of the level. Stops the game when they are refused.
 * @param key Cartridge source key of the loaded model that the prop shows.
 * @param matrix Packed matrix record that places it.
 * @param bake Its piece of the baked light, which R_LevelLightWallsWanted asks for.
 */
void Geometry_LevelWallsAdd(uint32_t key, const void *matrix, uint32_t bake);

/**
 * Stores a copy of the cartridge section 5 hit-box table for a loaded model key.
 * @param key Cartridge source key of the model.
 * @param data Pointer to the raw section 5 bytes.
 * @param bytes Size of the section 5 bytes.
 */
void Geometry_ModelHitboxesSet(uint32_t key, const void *data, uint32_t bytes);

/**
 * Returns the stored section 5 hit-box table of a loaded model key, or null when the model had none.
 * @param key Cartridge source key of a loaded model.
 * @return Pointer to the stored section 5 table, or null.
 */
void *Geometry_ModelHitboxes(uint32_t key);

void Geometry_ModelAttachmentsSet(uint32_t key, const void *data, uint32_t bytes);

void *Geometry_ModelAttachments(uint32_t key);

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
