#ifndef RENDER_GEOMETRY_DRAWPARTS_H
#define RENDER_GEOMETRY_DRAWPARTS_H
/**
 * @module Part drawing of model resources: the look the game state asks for and the sweeps that draw parts through
 * Geometry_ModelDrawPart.
 */
#include <stdbool.h>
#include <stdint.h>

#include "RENDER/GEOMETRY_MODEL.H"
#include "RENDER/GEOMETRY_PART_LOOK.H"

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
 * Reads what the global game state asks of every part: the fill, the primitive overrides and the monochrome view.
 * @param tint Receives it.
 */
void Geometry_TintCurrent(GeometryTint *tint);

/**
 * Sets the blend and the depth test the global game state asks for: a draw with a fill blends.
 * @param draw Draw to fill. The other fields are left alone.
 */
void Geometry_BlendCurrent(GeometryDraw *draw);

/**
 * Draws the parts of a model resource that pass a filter, opaque parts first, then intensity parts, then translucent.
 * @param resource Cache handle of a model resource.
 * @param matrix Packed matrix record, or the bone records when segment is 0.
 * @param segment Non zero when matrix is one record for the whole model.
 * @param lights Light record or null.
 * @param variation Texture variation: from 0 up, or R_VARIATION_CYCLE or GEOMETRY_VARIATION_FLICKER.
 * @param look One look for every part, or null to give each part the look of its material.
 * @param filter Part filter, or null to draw every part.
 * @param context Filter context.
 */
void Geometry_DrawResourceParts(void **resource, void *matrix, int segment, void *lights, int32_t variation,
                                const GeometryLook *look, GeometryPartFilter filter, void *context);

/**
 * Names the thing the following model draws show, so every picture between two built frames shows its bones between their
 * last two poses. A draw with no owner stands in the pose of its built frame until the next one. An owner draws a model at
 * one place in a frame, never the same model at two.
 * @param owner Any address that stays with the thing, or null to end.
 */
void Geometry_PoseOwner(const void *owner);

/**
 * Says how far the thing the following models, effects and contact shadows show moved since the frame before, so every picture
 * between two built frames shows it on the way. A queued model keeps the step it was queued with.
 * @param step World units, or null to end.
 */
void Geometry_StepSet(const float step[3]);

/**
 * Gives the step the draws have now.
 * @param step Receives it, zero outside Geometry_StepSet.
 */
void Geometry_StepGet(float step[3]);

/**
 * Publishes where an actor stands in this frame and gives the following draws the step it made since the frame before.
 * Geometry_StepSet(NULL) ends it.
 * @param object The actor.
 */
struct LevelActor;
void Gobjinst_StepBegin(const struct LevelActor *object);

/**
 * Names a model of a menu or a notice as Geometry_PoseOwner does. Until the end its draws take the light they are given and
 * none of a level that is loaded behind them.
 * @param owner Any address that stays with the model, or null to end.
 */
void Geometry_PreviewOwner(const void *owner);

/**
 * Draws a round patch on the plane y = 0 of a matrix that fades from its middle to nothing before its rim.
 * @param matrix Packed matrix record. It is read at once. The patch has a radius of 1 before it.
 * @param color Red, green, blue and alpha of the middle.
 * @param depth_tested True for a patch in a level, which what stands before it hides.
 */
void Geometry_DrawSoftDisc(const void *matrix, const uint8_t color[4], bool depth_tested);

/**
 * Measures the model queued last, in its own space.
 * @param low Receives the smallest x, y and z.
 * @param high Receives the largest x, y and z.
 * @return False when no model is queued.
 */
bool Geometry_QueuedExtent(float low[3], float high[3]);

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
 * @param variation Texture variation: from 0 up, or R_VARIATION_CYCLE or GEOMETRY_VARIATION_FLICKER.
 * @param level True for a placed level prop, welded to the level lattice.
 * @param caster The body the model belongs to, which casts one shadow, or 0 to cast none.
 * @param bake Its piece of the level's baked light, counted from 1, or 0 for none.
 */
void Geometry_QueueKey(uint32_t key, const void *matrix, int segment, const void *lights, struct LitModel *lit,
                       int32_t variation, bool level, uint64_t caster, uint32_t bake);

/**
 * Draws a character model, choosing each part by its mode bits and the owner's fade, bonus and glow state.
 * @param resource Cache handle of the model resource.
 * @param owner Player that owns the model.
 * @param matrix Packed matrix record, or the bone records when segment is non zero.
 * @param segment Non zero when matrix is the array of bone records.
 * @param lights Light record or null.
 * @param variation Texture variation: from 0 up, or R_VARIATION_CYCLE or GEOMETRY_VARIATION_FLICKER.
 */
struct SharedPlayer;
void Geometry_DrawCharacterParts(void **resource, struct SharedPlayer *owner, void *matrix, int segment, void *lights,
                                 int32_t variation);

/**
 * Draws the body of a dead character with the parts its record asks for and none of a fade, a bonus or a glow.
 * @param resource Cache handle of the model resource.
 * @param record The settings record its player had as it died.
 * @param matrix The bone records.
 * @param lights Light record.
 * @param variation Texture variation: from 0 up, or R_VARIATION_CYCLE or GEOMETRY_VARIATION_FLICKER.
 */
struct Shared_PlayerSettingsRecord;
void Geometry_DrawFallenParts(void **resource, const struct Shared_PlayerSettingsRecord *record, void *matrix, void *lights,
                              int32_t variation);

/**
 * Tells whether Geometry_DrawFallenParts draws a part. A model also holds a shield, a flag, a glow and other variants.
 * @param record The settings record its player had as it died.
 * @param mode Byte 6 mode selector of the part.
 * @return True for a part that shows.
 */
bool Geometry_FallenPartShows(const struct Shared_PlayerSettingsRecord *record, uint32_t mode);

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
