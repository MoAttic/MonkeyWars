#ifndef GAMEFLOW_SPAWN_MODEL_EFFECT_H
#define GAMEFLOW_SPAWN_MODEL_EFFECT_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"

struct EffectSlotPool;
struct SceneEffect;
struct Node75;

/**
 * Takes a slot of the effect pool and spawns a model effect in it. This is the one declaration every caller uses: the room
 * is a pointer in a stack argument, so a caller that declared it narrower would leave half of it unset on Windows x64.
 * @param pool Effect pool.
 * @param referenceCounter Spawn count of the spawner, or null.
 * @param modelId Model of the effect.
 * @param rotation Rotation or velocity of the effect.
 * @param position Start position.
 * @param room Floor polygon the effect starts in, or null.
 * @param initialLifetime Lifetime in seconds, 0 for none.
 * @return The effect, or null when the model is not in the level.
 */
extern struct SceneEffect *SpawnModelEffect(struct EffectSlotPool *pool, s32 *referenceCounter, s32 modelId,
                                            CVector3 rotation, CVector3 position, struct Node75 *room,
                                            f32 initialLifetime);
#endif
