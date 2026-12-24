#ifndef RENDER_GEOMETRY_DRAWPARTS_H
#define RENDER_GEOMETRY_DRAWPARTS_H
/**
 * @module Part drawing of model resources: the look the game state asks for and the sweeps that draw parts through
 * Geometry_ModelDrawPart.
 */
#include <stdbool.h>
#include <stdint.h>

#include "RENDER/GEOMETRY_MODEL.H"

/** Part flag bits the sweeps read, as the pack stores them. */
enum {
    GEOMETRY_PART_MODE_MASK = 0x38,
    GEOMETRY_PART_TRANSLUCENT = 0x700,
    GEOMETRY_PART_INTENSITY = 0x4000
};

/**
 * Chooses whether a part is drawn.
 * @param mode Byte 6 mode selector of the part.
 * @param part Part index.
 * @param context Caller context.
 * @return True to draw the part.
 */
typedef bool (*GeometryPartFilter)(uint32_t mode, uint32_t part, void *context);

/**
 * Fills a draw with the look the global game state asks for: primitive colour and alpha overrides, the view effect
 * grey, and the menu fill colour with its blend.
 * @param draw Draw to fill. Placement fields are left alone.
 * @param prim Primitive colour of a shared material, or null for white.
 * @param env Environment colour of a shared material, or null for white.
 */
void Geometry_LookCurrent(GeometryDraw *draw, const uint8_t *prim, const uint8_t *env);

/**
 * Draws the parts of a model resource that pass a filter, opaque parts first, then intensity parts, then translucent.
 * @param resource Cache handle of a model resource.
 * @param matrix Packed matrix record, or the bone records when segment is 0.
 * @param segment Non zero when matrix is one record for the whole model.
 * @param lights Light record or null.
 * @param variation Texture variation: from 0 up, or R_VARIATION_CYCLE or R_VARIATION_FLICKER.
 * @param prim Primitive colour of a shared material, or null.
 * @param env Environment colour of a shared material, or null.
 * @param filter Part filter, or null to draw every part.
 * @param context Filter context.
 */
void Geometry_DrawResourceParts(void **resource, void *matrix, int segment, void *lights, int32_t variation,
                                const uint8_t *prim, const uint8_t *env, GeometryPartFilter filter, void *context);

/**
 * Empties the model queue.
 */
void Geometry_QueueReset(void);

/**
 * Queues one model draw for the next flush.
 * @param key Cartridge source key of a loaded model.
 * @param matrix Packed matrix record, or the bone records when segment is non zero.
 * @param segment Non zero when matrix is the array of bone records.
 * @param lights Light record or null.
 * @param lit Light of the placed model, which lives to the flush, or null.
 * @param variation Texture variation: from 0 up, or R_VARIATION_CYCLE or R_VARIATION_FLICKER.
 */
void Geometry_QueueKey(uint32_t key, const void *matrix, int segment, const void *lights, struct LitModel *lit,
                       int32_t variation);

/**
 * Draws a character model, choosing each part by its mode bits and the owner's fade, bonus and glow state.
 * @param resource Cache handle of the model resource.
 * @param owner Player that owns the model.
 * @param matrix Packed matrix record, or the bone records when segment is non zero.
 * @param segment Non zero when matrix is the array of bone records.
 * @param lights Light record or null.
 * @param variation Texture variation: from 0 up, or R_VARIATION_CYCLE or R_VARIATION_FLICKER.
 * @param prim Primitive colour of a shared material, or null.
 * @param env Environment colour of a shared material, or null.
 * @param effect True for the effect pass part choice, false for the body pass.
 */
struct SharedPlayer;
void Geometry_DrawCharacterParts(void **resource, struct SharedPlayer *owner, void *matrix, int segment, void *lights,
                                 int32_t variation, const uint8_t *prim, const uint8_t *env, bool effect);

/**
 * Draws one sweep of the parts of a model key.
 * @param key Cartridge source key of a loaded model.
 * @param draw Look and placement of the draw.
 * @param sweep 0 opaque, 1 intensity, 2 translucent.
 * @param filter Part filter, or null to draw every part.
 * @param context Filter context.
 */
void Geometry_DrawKeySweep(uint32_t key, const GeometryDraw *draw, int sweep, GeometryPartFilter filter, void *context);

#endif
