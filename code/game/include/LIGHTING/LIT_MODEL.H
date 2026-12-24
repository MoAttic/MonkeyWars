#ifndef LIGHTING_LIT_MODEL_H
#define LIGHTING_LIT_MODEL_H
/**
 * @module The light of one placed model: a colour for each vertex the game lights itself (Pack_Model lit_slots).
 *
 * The colour of a vertex is its baked light plus what every light volume around it adds. A cache resource holds the
 * block, which the heap may move, so its arrays are reached through the functions here and never kept as pointers.
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "TYPES.H"

struct CachedResource;
struct PackedMatrixWords;
struct SceneLightVolume;
struct Pack_Model;

/** The light of one placed model. bytes holds count colours, then count resting colours, then count pulse bytes. */
typedef struct LitModel {
    uint32_t model;  /* key of the model the block was built for */
    uint32_t count;  /* lit slots of the model */
    bool animated;   /* a flickering light volume reaches the model */
    uint8_t bytes[]; /* read through LitModel_Colors, LitModel_Resting and LitModel_Pulse */
} LitModel;

/** Bits of a pulse byte: the phase of the flicker, 0 for a vertex that rests, and how far it is damped. */
enum { LIT_PULSE_PHASE = 0x70, LIT_PULSE_LEVEL = 0x0C, LIT_PULSE_LEVEL_SHIFT = 2 };

/**
 * Returns the size of a block.
 * @param count Lit slots of the model.
 * @return Bytes.
 */
static inline size_t LitModel_Bytes(uint32_t count) { return offsetof(LitModel, bytes) + (size_t)count * 7u; }

/**
 * Returns the colours to draw with.
 * @param lit The block.
 * @return count colours, 255 is full scale.
 */
static inline uint8_t (*LitModel_Colors(LitModel *lit))[3] { return (uint8_t (*)[3])lit->bytes; }

/**
 * Returns the colours a flicker moves around.
 * @param lit The block.
 * @return count colours.
 */
static inline uint8_t (*LitModel_Resting(LitModel *lit))[3] { return LitModel_Colors(lit) + lit->count; }

/**
 * Returns the pulse bytes.
 * @param lit The block.
 * @return count bytes of LIT_PULSE_PHASE and LIT_PULSE_LEVEL.
 */
static inline uint8_t *LitModel_Pulse(LitModel *lit) { return (uint8_t *)(LitModel_Resting(lit) + lit->count); }

/**
 * Lights every lit slot of a model: baked light, then the light volumes or the level's directional light, then the
 * brightness setting.
 * @param pack Model.
 * @param matrices Packed matrix record of the model, or its bone records when skinned.
 * @param skinned Non zero when matrices is the array of bone records.
 * @param lights Light volumes that reach the model.
 * @param lightCount Number of volumes.
 * @param directional Non zero to add the level's directional light. Used by a level that has no light volumes.
 * @param lit Block of pack->lit_count slots whose colours, resting colours and pulse bytes are written.
 */
void Lighting_LightModel(const struct Pack_Model *pack, struct PackedMatrixWords *matrices, s32 skinned,
                         struct SceneLightVolume **lights, s32 lightCount, s32 directional, LitModel *lit);

/**
 * Moves the flickering colours of a block to a game frame. Only even frames move them.
 * @param lit The block.
 * @param frame Game frame counter.
 */
void Lighting_AnimateModel(LitModel *lit, s32 frame);

/**
 * Builds the light of a placed model as a cache resource.
 * @param modelResource Model block of the model.
 * @param lightResource Pack of the world sector that holds the model, or null to look in every sector it touches.
 * @param bounds World bounds of the model.
 * @param matrices Packed matrix record of the model, or its bone records when skinned.
 * @param skinned Non zero when matrices is the array of bone records.
 * @param wanted Placed record the volumes may be restricted to.
 * @return Cache handle whose data is a LitModel.
 */
void *Lighting_BuildLitModel(void *modelResource, void *lightResource, void *bounds, void *matrices, s32 skinned,
                             void *wanted);

/** Decoder that replaces a queued model with its light, called with the owner of the model and the resource pair. */
typedef void (*LitModelDecoder)(void *owner, s32 **resourcePair);

/**
 * Returns the light of a placed model for this frame, building it when the model, the brightness or the owner is new.
 * @param serial Cache serial of the owner. It moves on when the owner shows another model.
 * @param shown Model key the serial stands for, 0 before the first draw.
 * @param geometry Cache handle of the model.
 * @param sector Cache handle that holds the owner, or null.
 * @param mode Activity state of the resource.
 * @param owner Owner passed to the decoder.
 * @param decoder Builder of the light.
 * @return The light, or null for a model with no vertex the game lights.
 */
LitModel *Lighting_RequestLitModel(s32 *serial, u32 *shown, void **geometry, void *sector, s32 mode, void *owner,
                                   LitModelDecoder decoder);

#endif
