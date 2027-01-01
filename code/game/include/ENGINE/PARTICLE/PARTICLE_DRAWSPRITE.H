#ifndef ENGINE_PARTICLE_PARTICLE_DRAWSPRITE_H
#define ENGINE_PARTICLE_PARTICLE_DRAWSPRITE_H
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/GAMEPLAY_CAMERA.H"

struct EffectSystem;

void Particle_DrawSprite(Shared_Particle *particle, GameplayCamera *view);

/**
 * Steps what the sprites of the draw list change over time: a sprite that fades by sight does not age and fades for each
 * view, and one that plays once ends with its last frame. A draw changes neither.
 *
 * @param world The particle system of the world.
 */
void Particle_StepSprites(struct EffectSystem *world);
#endif
