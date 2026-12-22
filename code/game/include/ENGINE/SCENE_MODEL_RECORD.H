#ifndef ENGINE_SCENE_MODEL_RECORD_H
#define ENGINE_SCENE_MODEL_RECORD_H
#include "TYPES.H"
#include "COMMON/GAMEPLAY_MOVEMENT.H"
#include "COMMON/WORLD.H"

/* Rows of section 0 of Shared_World.modelSections are 100 bytes. Each row starts with a Shared_Surface (84 bytes: flags at +0x44,
 * flags52 at +0x52), followed by 16 bytes this record does not name. The row holds no pointer, so it is the same on every target. */
#define SCENE_MODEL_RECORD_STRIDE 100

_Static_assert(sizeof(Shared_Surface) == 84, "Shared_Surface is the first 84 bytes of a model record");
_Static_assert(SCENE_MODEL_RECORD_STRIDE >= sizeof(Shared_Surface), "a model record holds a Shared_Surface");

/* The record a floor polygon or model index names, or 0 when the index names none. */
extern const Shared_Surface *Scene_GetModelRecordByIndexPointer(const Shared_World *world, const u16 *modelIndex);

#endif
