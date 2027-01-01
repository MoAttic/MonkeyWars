#ifndef PORT_DEPARTURE_FLASH_H
#define PORT_DEPARTURE_FLASH_H
/**
 * @module The mark a fighter leaves at the place the Teleportation power takes it from.
 */
#include "COMMON/VECTOR3.H"

/**
 * Shows the blue spark of effect 1001 where a fighter left, for about half a second. It is a picture alone: it hurts
 * nobody, makes no sound and leaves nothing behind.
 * @param at Centre of the spark.
 * @param size Width and height of the spark.
 */
void Particle_SpawnDepartureFlash(CVector3 at, f32 size);

#endif
